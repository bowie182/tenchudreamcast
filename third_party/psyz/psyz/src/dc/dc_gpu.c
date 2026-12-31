// Dreamcast GPU backend: PS1 primitives are replayed as PVR polygons over the
// CPU VRAM copy (Psyz_GpuSetVramCopy), which supplies the backdrop and textures.
#include <dc/video.h>
#include <dc/pvr.h>
#include <dc/maple.h>
#include <dc/maple/controller.h>
#include <dc/vblank.h>
#include <dc/sq.h>
#include <kos/genwait.h>
#include <kos/thread.h>
#include <arch/irq.h>
#include <stdio.h>
#include <arch/timer.h>
#include <psyz.h>
#include <psyz/log.h>
#include <psyz/gpu.h>
#include <libgpu.h>
#include <string.h>
#include <stdlib.h>
#include "../draw.h"
#include "dc_overlay.h"
#include "dc_mdec.h"
#include <libpress.h>

static PsyzVsyncMode vsync_mode = PSYZ_VSYNC_AUTO;
static PsyzDitherMode dither_mode = PSYZ_DITHER_AUTO;
static PsyzAspectMode aspect_mode = PSYZ_ASPECT_DISPLAY;
// Real vblanks from the IRQ, so game timers and FMV audio keep TV time even
// when a present takes longer than one blank.
static volatile unsigned vblanks;
// Something visible changed since the last present: VSync(n > 1) shows the
// same frame n times, and rebuilding an unchanged scene only costs time.
static int need_present = 1;

// Optional per-frame counters on the serial console: build with
// -DDC_GPU_STATS=1. Printed every 120 presents, averaged per present.
#ifndef DC_GPU_STATS
#define DC_GPU_STATS 0
#endif
#ifdef DC_WARP
#define DC_SERIAL_STATS 1
#else
#define DC_SERIAL_STATS DC_GPU_STATS
#endif
#define STAT(x) do { if (DC_GPU_STATS) { x; } } while (0)
static struct {
    unsigned presents, skipped, prims, hits, misses, drops, resets, inval;
    unsigned clipped, culled, vram_px, disp_px, late;
    uint64_t t_wait, t_upload, t_place, t_emit;
} st;
static uint64_t now_us(void) { return timer_us_gettime64(); }
static void stats_print(void) {
    unsigned n = st.presents ? st.presents : 1;
    printf("dc: gpu %u presents (%u skipped, %u late): prims %u, atlas hit %u miss %u "
           "drop %u reset %u inval %u, clip %u cull %u, px vram %u disp %u, "
           "us wait %u upload %u place %u emit %u\n",
           st.presents, st.skipped, st.late, st.prims / n, st.hits / n, st.misses / n,
           st.drops, st.resets, st.inval, st.clipped / n, st.culled / n,
           st.vram_px / n, st.disp_px / n, (unsigned)(st.t_wait / n),
           (unsigned)(st.t_upload / n), (unsigned)(st.t_place / n),
           (unsigned)(st.t_emit / n));
    memset(&st, 0, sizeof(st));
}

static float debug_r, debug_g, debug_b;

static unsigned hud_frames; // frames presented since boot
static int hud_room = -1;   // of the map (Psyz_DcSetRoom), -1 none
// Tenchu: the counter, the measures and their buttons are only for who builds with 1.
#ifndef DC_DEBUG_KEYS
#define DC_DEBUG_KEYS 0
#endif
// Presents per second, measured over at least a second of vblanks; L+R+up+X on
// port A shows or hides it, with the room.
static int fps_shown = DC_DEBUG_KEYS;
static unsigned fps, fps_presents, fps_vbl0;
int Psyz_DcAudioToggle(void); // dc_audio.c: X+A, returns 1 when mixing
int Psyz_DcAudioOn(void);     // Tenchu also turns it on by itself
static int audio_on;
// Always-on atlas counters, printed once a second while textures churn:
// resets (atlas full, started over), drops (textured prims skipped: they
// vanish), new entries, refills (stale after a VRAM write).
static unsigned atl_resets, atl_drops, atl_new, atl_refill;
// Same second: primitives lost to MAX_PRIMS,
// clipped ones, blend modes (opaque, then PS1 modes 0-3), and the time spent
// waiting for the PVR, uploading VRAM, filling the atlas and emitting.
// frame_px and idle_us: VRAM pixels uploaded and time asleep since the last present.
static unsigned frame_px, idle_us;
static unsigned dg_lost, dg_clip, dg_semi[5], dg_us[4];
// Start on port A: presents and display changes are traced for 5 s.
static unsigned start_vbl, start_presents;
static int start_tracing;
static volatile unsigned last_vsync_vbl; // read by Psyz_DcWatchdog (audio thread)

// Display area from PutDispEnv, outlined on the VRAM view.
#define PIC_H 480 // the picture takes all of the screen
static int disp_x, disp_y, disp_w = 320, disp_h = 240, disp_24;
// TV lines shown (GP1 07h range, NTSC first line 16): PE shows 224 of its
// 240-row buffers; the rows past them are never drawn (they showed as a
// garbage strip) and the TV has black borders instead.
static int disp_top, disp_lines = 240;
static int vis_h(void) {
    int h = disp_h > 256 ? disp_lines * 2 : disp_lines; // interlaced: 2 rows a line
    return h > 0 && h < disp_h ? h : (disp_h > 0 ? disp_h : 240);
}
// Where those lines land on the screen.
static float pic_y0(void) { return disp_top * (float)PIC_H / 240; }
static float pic_y1(void) {
    float y = pic_y0() + vis_h() * (float)PIC_H / (disp_h > 256 ? 480 : 240);
    return y < PIC_H ? y : PIC_H;
}

// The PS1 VRAM copy (uploads, fills, moves; see Psyz_GpuSetVramCopy) is kept
// as one 1024x512 RGB565 texture: the backdrop under the frame's primitives.
#define DC_VRAM_W 1024
#define DC_VRAM_H 512
// 0: display area, 1: whole VRAM (texture pages, CLUTs). L+R+B on port A toggles.
#ifndef DC_VRAM_VIEW_DEFAULT
#define DC_VRAM_VIEW_DEFAULT 0
#endif
static int vram_view = DC_VRAM_VIEW_DEFAULT;
static pvr_ptr_t vram_tex;
static pvr_ptr_t disp_tex; // 24bpp display area decoded to RGB565, same size
// Converted lazily, only the VRAM rectangles written since the last convert:
// vram_tex when the frame needs it; disp_tex for the 24bpp buffers.
// Rects are x0, y0, x1, y1 (exclusive); touching ones merge, and a full list
// collapses to its bounding box.
typedef struct {
    int n;
    int16_t r[8][4];
} Dirty;
// disp_d per 24bpp buffer (track_buf): only the shown one is decoded, the
// other keeps its rects until it is shown.
static Dirty disp_d[2] = {{1, {{0, 0, 1024, 512}}}, {1, {{0, 0, 1024, 512}}}};
static void dirty_add(Dirty* d, int x, int y, int w, int h) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > 1024 ? 1024 : x + w, y1 = y + h > 512 ? 512 : y + h;
    if (x0 >= x1 || y0 >= y1)
        return;
    need_present = 1;
    int i = 0;
    while (i < d->n && !(x0 <= d->r[i][2] && d->r[i][0] <= x1 &&
                         y0 <= d->r[i][3] && d->r[i][1] <= y1))
        i++;
    if (i == 8) { // full: one bounding box
        for (i = 1; i < 8; i++) {
            if (d->r[i][0] < x0) x0 = d->r[i][0];
            if (d->r[i][1] < y0) y0 = d->r[i][1];
            if (d->r[i][2] > x1) x1 = d->r[i][2];
            if (d->r[i][3] > y1) y1 = d->r[i][3];
        }
        d->n = 1;
        i = 0;
    } else if (i == d->n) {
        d->r[d->n++][0] = (int16_t)x0, d->r[i][1] = (int16_t)y0;
        d->r[i][2] = (int16_t)x1, d->r[i][3] = (int16_t)y1;
        return;
    }
    if (d->r[i][0] < x0) x0 = d->r[i][0];
    if (d->r[i][1] < y0) y0 = d->r[i][1];
    if (d->r[i][2] > x1) x1 = d->r[i][2];
    if (d->r[i][3] > y1) y1 = d->r[i][3];
    d->r[i][0] = (int16_t)x0, d->r[i][1] = (int16_t)y0;
    d->r[i][2] = (int16_t)x1, d->r[i][3] = (int16_t)y1;
}
// The two areas of VRAM last used as the backdrop: the game's double buffer.
// Only writes inside them reach vram_tex; the rest of VRAM (texture pages,
// CLUTs, already in the atlas) only matters to the whole-VRAM view.
static struct {
    int x0, y0, x1, y1;
    Dirty d;
    uint32_t fill; // colour, while a clear is the last thing written there, else 0
} back[2];
static int back_last;
static uint32_t backdrop_fill; // this frame's: one flat quad, no upload. 0: textured
static int frame_ax, frame_ay; // drawing area of the recorded frame
// 24bpp frame buffers (see track_buf), each decoded into disp_tex at its own
// VRAM position, so Mode 1 can cover both.
static int buf_x[2], buf_y[2], nbuf;
void Psyz_GpuFlushQueued(void);
static int nprims; // primitives recorded for the next present (rasterizer below)

// VRAM halfwords the display area spans: 24bpp packs 2 pixels in 3 halfwords.
static int disp_vram_w(void) { return disp_24 ? disp_w * 3 / 2 : disp_w; }

static void decode24(const unsigned short* src, int bx, int by, const int16_t* r);
static uint16_t sq_line[1024] __attribute__((aligned(32))); // one converted row

static void upload_rect(const unsigned short* src, const int16_t* r) {
    // PS1 0BBBBBGGGGGRRRRR -> PVR RRRRRGGGGGGBBBBB, a row at a time
    // through the store queues (32-byte bursts: 16-pixel aligned spans)
    int x0 = r[0] & ~15, x1 = (r[2] + 15) & ~15;
    frame_px += (x1 - x0) * (r[3] - r[1]);
    STAT(st.vram_px += (x1 - x0) * (r[3] - r[1]));
    for (int y = r[1]; y < r[3]; y++) {
        // two pixels per 32-bit word (x0 is 16-pixel aligned)
        const uint32_t* s = (const uint32_t*)(src + y * DC_VRAM_W + x0);
        uint32_t* d = (uint32_t*)sq_line;
        for (int i = 0; i < (x1 - x0) / 2; i++) {
            uint32_t p = s[i];
            d[i] = (p & 0x001F001F) << 11 | (p & 0x03E003E0) << 1 | (p >> 10 & 0x001F001F);
        }
        sq_cpy((uint16_t*)vram_tex + y * DC_VRAM_W + x0, sq_line, (x1 - x0) * 2);
    }
}

// The backdrop's part of VRAM: the drawing area under primitives, or the
// display area without them.
static void upload_backdrop(const unsigned short* src) {
    int x0 = nprims ? frame_ax : disp_x, y0 = nprims ? frame_ay : disp_y;
    int x1 = x0 + disp_w > DC_VRAM_W ? DC_VRAM_W : x0 + disp_w;
    int y1 = y0 + vis_h() > DC_VRAM_H ? DC_VRAM_H : y0 + vis_h();
    int i = 0;
    while (i < 2 && (back[i].x0 != x0 || back[i].y0 != y0 || back[i].x1 != x1 || back[i].y1 != y1))
        i++;
    if (i == 2) { // a new area: nothing known about it yet
        i = !back_last;
        back[i].x0 = x0, back[i].y0 = y0, back[i].x1 = x1, back[i].y1 = y1;
        back[i].fill = 0;
        back[i].d.n = 0;
        dirty_add(&back[i].d, x0, y0, x1 - x0, y1 - y0);
        need_present = 0; // this present shows it
    }
    back_last = i;
    backdrop_fill = back[i].fill;
    if (backdrop_fill)
        return; // the rects wait: a later write over the clear needs them
    for (int k = 0; k < back[i].d.n; k++)
        upload_rect(src, back[i].d.r[k]);
    back[i].d.n = 0;
}

static void upload_vram(void) {
    const unsigned short* src = Psyz_GpuGetVramCopy(NULL);
    backdrop_fill = 0;
    if (!vram_tex || !src)
        return;
    if (vram_view) {
        static const int16_t whole[4] = {0, 0, DC_VRAM_W, DC_VRAM_H};
        upload_rect(src, whole);
    } else if (!disp_24 || !disp_tex)
        upload_backdrop(src);
    for (int i = 0; i < 2; i++) {
        Dirty* d = &disp_d[i];
        if (!disp_tex || !disp_24 || i >= nbuf) {
            d->n = 0; // a switch to 24bpp or a new buffer pair marks all dirty
            continue;
        }
        if (!vram_view && (buf_x[i] != disp_x || buf_y[i] != disp_y))
            continue; // not shown: decoded when it is
        for (int k = 0; k < d->n; k++)
            decode24(src, buf_x[i], buf_y[i], d->r[k]);
        d->n = 0;
    }
}

// 24bpp: R,G,B bytes packed across the 16-bit VRAM, 3 bytes per pixel. The
// decoded width (disp_w) is below the footprint (1.5x), so buffers never overlap.
// Only the part of the buffer at (bx, by) that dirty rect r covers.
static void decode24(const unsigned short* src, int bx, int by, const int16_t* r) {
    int w = disp_w & ~1, h = disp_h;
    if (bx + w * 3 / 2 > DC_VRAM_W) w = ((DC_VRAM_W - bx) * 2 / 3) & ~1;
    if (by + h > DC_VRAM_H) h = DC_VRAM_H - by;
    // a pixel pair is 3 halfwords: halfwords [a, b) touch pairs a/3 .. ceil(b/3)
    int a = r[0] - bx, b = r[2] - bx;
    // spans widened to 16-pixel (32-byte) units of disp_tex for the store
    // queues; the pixels outside the buffer are written as black
    int x0 = (a > 0 ? a : 0) / 3 * 2, x1 = (b + 2) / 3 * 2;
    int y0 = r[1] > by ? r[1] - by : 0, y1 = r[3] - by;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    if (x1 <= x0 || y1 <= y0)
        return;
    frame_px += (x1 - x0) * (y1 - y0);
    STAT(st.disp_px += (x1 - x0) * (y1 - y0));
    int xs = ((bx + x0) & ~15) - bx, xe = ((bx + x1 + 15) & ~15) - bx;
    if (bx + xe > DC_VRAM_W)
        xe = DC_VRAM_W - bx; // never: bx + w * 1.5 fits
    for (int y = y0; y < y1; y++) {
        const unsigned char* p = (const unsigned char*)(src + (by + y) * DC_VRAM_W + bx);
        for (int x = xs; x < xe; x++) {
            const unsigned char* q = p + x * 3;
            sq_line[x - xs] = x < 0 || x >= w ? 0
                : (uint16_t)(((q[0] >> 3) << 11) | ((q[1] >> 2) << 5) | (q[2] >> 3));
        }
        sq_cpy((uint16_t*)disp_tex + (by + y) * DC_VRAM_W + bx + xs, sq_line, (xe - xs) * 2);
    }
}

// Dreamcast-only, from the movie player (video_step.inc): decodes a frame, w x h
// pixels, into the 24bpp buffer at VRAM (x, y) as shown, without going through
// VRAM. Returns 0 when it cannot (the caller takes the MDEC path). What follows
// the frame in the PS1 VRAM is never read as pixels again.
static unsigned movie_vbl; // of the last one, 0: none yet
int Psyz_DcMovieFrame(const void* words, int x, int y, int w, int h) {
    const unsigned short* src = Psyz_GpuGetVramCopy(NULL);
    if (!disp_tex || !src || !disp_24 || (x | w | h) & 15 || x < 0 || y < 0 || w <= 0 ||
        h <= 0 || x + w > DC_VRAM_W || y + h > DC_VRAM_H)
        return 0;
    static DECDCTENV env;
    static int have_env;
    if (!have_env) // the game never changes the tables
        DecDCTGetEnv(&env), have_env = 1;
    Psyz_GpuFlushQueued(); // clears queued before this frame go under it
    for (int i = 0; i < nbuf; i++) {
        if (buf_x[i] != x || buf_y[i] != y)
            continue;
        for (int k = 0; k < disp_d[i].n; k++) {
            const int16_t* r = disp_d[i].r[k];
            if (r[0] < x || r[1] < y || r[2] > x + w * 3 / 2 || r[3] > y + h)
                decode24(src, x, y, r);
        }
        disp_d[i].n = 0;
    }
    nprims = 0; // the last frame drawn before the movie would stay on top of it
    need_present = 1;
    movie_vbl = vblanks;
    frame_px += w * h;
    return DcMdec_Frame(words, env.iq_y, env.iq_c, (uint16_t*)disp_tex + y * DC_VRAM_W + x,
                        DC_VRAM_W, w, h);
}

static void quad(float x0, float y0, float x1, float y1, float z, uint32_t argb,
                 float u0, float v0, float u1, float v1) {
    pvr_vertex_t v;
    v.z = z;
    v.argb = argb;
    v.oargb = 0;
    v.flags = PVR_CMD_VERTEX;
    v.x = x0; v.y = y0; v.u = u0; v.v = v0;
    pvr_prim(&v, sizeof(v));
    v.x = x1; v.y = y0; v.u = u1; v.v = v0;
    pvr_prim(&v, sizeof(v));
    v.x = x0; v.y = y1; v.u = u0; v.v = v1;
    pvr_prim(&v, sizeof(v));
    v.flags = PVR_CMD_VERTEX_EOL;
    v.x = x1; v.y = y1; v.u = u1; v.v = v1;
    pvr_prim(&v, sizeof(v));
}

static void box(float x0, float y0, float x1, float y1, float z, uint32_t argb) {
    quad(x0, y0, x1, y1, z, argb, 0, 0, 0, 0);
}

// ===== Primitive rasterizer =====
// Draw_PushPrim records each PS1 primitive at its VRAM position (vertex +
// drawing offset) with the drawing area (E3/E4) as its clip rectangle; menus
// set one area per window as a scissor. The next present replays them as PVR
// TR polygons in submission order (presorted list), relative to the frame's
// largest drawing area, whose VRAM is the backdrop.
// shortcut: primitives never reach the VRAM copy, so render-to-texture and
// mask bits are ignored; draw them into a PVR render target
// when a scene needs them. Texture windows (E2) are applied when texels are
// decoded into the atlas.
typedef struct {
    float x, y, z, u, v;
    uint32_t argb;
} PVtx;
typedef struct {
    int16_t x, y, u, v;
    uint32_t argb;
} IVtx;
// Two cache lines exactly: a frame's are written once and read twice, and
// together they are several times the 16 KB cache.
typedef struct {
    uint8_t n, textured, semi; // semi: 0 opaque, 1 + PS1 blend mode
    uint8_t split; // in splits[], when only some of its texels are mixed; else 0
    uint16_t tpage, clut;
    uint8_t u0, v0, u1, v1; // texels its vertices span, textured only
    int16_t du, dv; // atlas position minus the UV origin, set at present
    IVtx v[4];
} __attribute__((aligned(32))) Prim;
_Static_assert(sizeof(Prim) == 64, "two cache lines");
// 2048 quads fit the default 512 KiB TR vertex buffer (32-byte vertices).
#define MAX_PRIMS 2048
static Prim prims[MAX_PRIMS];
// How far each corner is, from Psyz_DcDepth(); 0 in the first one: it has none, and is drawn over what came before, in the PS1 order.
// The solid scenery goes first, in that order too and leaving its depth, and the rest is compared with it point by point: sorting whole
// primitives, whoever was right behind a wall was drawn before it.
#define DEPTH_SCENERY 0x8000 // in the first one
static uint16_t prim_z[MAX_PRIMS][4];
enum { FLAT, SCENERY, SOLID, SEEN_THROUGH }; // its order, and the depth test: none; none but it leaves its depth; both; it leaves none
static uint8_t prim_mode[MAX_PRIMS];
static uint16_t next_z[4];
// What few primitives change: each entry holds from primitive `first` on.
typedef struct {
    int16_t cx0, cy0, cx1, cy1; // drawing area, inclusive VRAM coordinates
    uint32_t twin; // texture window (E2 bits 0-19)
    int first;
} PrimState;
static PrimState prim_states[MAX_PRIMS + 1]; // the last one only ends a search
static int nstates;
static int prims_shown, idle_presents, hold_frame;
static int area_x0, area_y0, area_x1 = 1023, area_y1 = 511, ofs_x, ofs_y;
static int frame_area; // frame_ax, frame_ay: the largest drawing area of the frame
static uint16_t cur_tpage;
static uint32_t cur_twin;

// Texture atlas: each textured primitive's UV rectangle, decoded from the VRAM
// copy through its CLUT (and texture window) to ARGB1555 and packed in
// shelves. Entries persist across frames (hashed by page, CLUT, window and
// rectangle) until the atlas fills; then new ones take the place of those no
// longer used, or it starts over when none fits. A VRAM write that
// hits an entry marks it stale, and its next use decodes it again in place:
// CLUT animations (a 16x1 upload every frame) no longer use up the atlas.
#define ATLAS_W 1024
#define ATLAS_MAX_ENTRIES 4096
#define ATLAS_HASH 8192 // power of two, twice the entries
static pvr_ptr_t atlas;
static int atlas_h; // 512 or 1024, from what PVR memory allows
// Shelves by height, in 4-row steps: mixing heights in one shelf wasted enough
// rows that room 21 plus the menu overflowed 1024 (menu text and icons dropped).
#define SHELF_ROWS 4
#define SHELF_CLASSES (258 / SHELF_ROWS + 2)
static int16_t cls_x[SHELF_CLASSES], cls_y[SHELF_CLASSES]; // open shelf, y -1 none
static int shelf_top, atlas_entries; // first row no shelf uses yet
#define ATLAS_STALE 0x8000 // in ax: decode again before use
#define ATLAS_AX 0x07FF // in ax: the position; between both, when it was last used
#define ATLAS_USED 0x7800
#define ATLAS_TWIN 0xFFFFF // in twin: the window; above it, the index in atlas_src
static struct {
    uint64_t key; // 0: empty
    uint32_t twin;
    uint16_t ax, ay;
} atlas_hash[ATLAS_HASH];
// Four presents to a step, so a frame's hits rarely write to the table. An
// entry two steps old is out of the frame being rendered, which still samples it.
static unsigned atlas_now(void) { return hud_frames / 4 << 11 & ATLAS_USED; }
static unsigned atl_reused;
// Source footprint of each entry, for invalidation, and the bounding box of
// them all to skip writes that touch none.
static struct {
    int16_t x, y, w, h, cy;
    uint8_t cx, cw; // sixteenths
    uint16_t slot;
    uint8_t pw, ph; // texels that fit in its place, minus one
    uint8_t kinds;  // of its texels, see texel_kinds(); 0: not looked at yet
    uint8_t holes;  // has texels that are not drawn: 1 no, 2 yes; 0: not looked at yet
} atlas_src[ATLAS_MAX_ENTRIES];
static int src_x0, src_y0, src_x1, src_y1;
// The PS1 mixes with the picture behind only the texels with the highest bit (STP), of a primitive that asks for it. One with
// texels of both kinds is drawn twice, from two entries: the solid ones, whose place is here, and then the mixed ones.
enum { ALL_TEXELS, SOLID_TEXELS, MIXED_TEXELS };
#define KEY_PART 58 // bits of the key
static int16_t splits[256][2]; // as du, dv
static int nsplits, atlas_last; // the entry that atlas_get() gave
// fminf/fmaxf are library calls on SH4 without -ffast-math
#define MINF(a, b) ((a) < (b) ? (a) : (b))
#define MAXF(a, b) ((a) > (b) ? (a) : (b))
static int sext11(int v) { return (int)((unsigned)v << 21) >> 21; }
static int tp_bpp(uint16_t tp) { int b = (tp >> 7) & 3; return b == 3 ? 2 : b; }

static int overlaps(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

// CLUTs last converted by atlas_fill: the tiles of an animated background come
// by the hundred a frame with a few CLUTs, 256 colours each. Any VRAM write drops them.
static uint16_t pals[4][256];
static int pal_clut[4] = {-1, -1, -1, -1}; // clut | colours << 16

// A VRAM write marks stale only the entries whose texels or CLUT it touches.
static void tex_invalidate(int x, int y, int w, int h) {
    memset(pal_clut, -1, sizeof(pal_clut));
    if (!atlas_entries || !overlaps(x, y, w, h, src_x0, src_y0, src_x1 - src_x0, src_y1 - src_y0))
        return;
    for (int i = 0; i < atlas_entries; i++) {
        // the hash slot last: each is a cache miss, and few entries overlap
        if (overlaps(x, y, w, h, atlas_src[i].x, atlas_src[i].y, atlas_src[i].w, atlas_src[i].h) ||
            (atlas_src[i].cw && overlaps(x, y, w, h, atlas_src[i].cx * 16, atlas_src[i].cy, atlas_src[i].cw * 16, 1))) {
            atlas_hash[atlas_src[i].slot].ax |= ATLAS_STALE;
            STAT(st.inval++);
        }
    }
}

static void atlas_clear(void) {
    memset(atlas_hash, 0, sizeof(atlas_hash));
    for (int k = 0; k < SHELF_CLASSES; k++)
        cls_y[k] = -1;
    shelf_top = atlas_entries = 0;
    src_x0 = src_y0 = 0x7FFF;
    src_x1 = src_y1 = 0;
}

static void src_grow(int x, int y, int w, int h) {
    if (x < src_x0) src_x0 = x;
    if (y < src_y0) src_y0 = y;
    if (x + w > src_x1) src_x1 = x + w;
    if (y + h > src_y1) src_y1 = y + h;
}

typedef uint32_t __attribute__((may_alias)) Word32;
static uint16_t to1555(uint16_t c, int part) {
    if (part && (c >> 15) + 1 != part)
        return 0;
    // PS1 0x0000 is the transparent texel; everything else is drawn.
    return c ? (uint16_t)(0x8000 | (c & 0x1F) << 10 | (c & 0x3E0) | (c >> 10 & 0x1F)) : 0;
}

// Decodes texels [u0,u1]x[v0,v1] of (tpage, clut) through texture window
// twin into the atlas at (ax, ay), with the 1-texel border around them.
static void atlas_fill(uint16_t tpage, uint16_t clut, uint32_t twin, int u0, int v0,
                       int u1, int v1, int part, int ax, int ay) {
    int b = tp_bpp(tpage);
    const unsigned short* vram = Psyz_GpuGetVramCopy(NULL);
    int px = (tpage & 0xF) * 64, py = (tpage >> 4 & 1) * 256;
    int cx = (clut & 0x3F) * 16, cy = (clut >> 6) & 0x1FF, cw = b == 2 ? 0 : b ? 256 : 16;
    // E2: texel = (t & ~(mask * 8)) | ((offset & mask) * 8), per axis
    int mu = ~((int)(twin & 0x1F) << 3), ou = (int)((twin >> 10) & twin & 0x1F) << 3;
    int mv = ~((int)(twin >> 5 & 0x1F) << 3), ov = (int)((twin >> 15) & (twin >> 5) & 0x1F) << 3;
    int w = u1 - u0 + 1, hh = v1 - v0 + 1, pw = w + 2;
    const uint16_t* pal = NULL;
    if (cw) {
        int k = clut & 3, id = clut | cw << 16 | part << 28;
        if (pal_clut[k] != id) {
            pal_clut[k] = id;
            for (int i = 0; i < cw; i++)
                pals[k][i] = to1555(vram[cy * DC_VRAM_W + ((cx + i) & (DC_VRAM_W - 1))], part);
        }
        pal = pals[k];
    }
    // no window and no wrap at the right edge of VRAM: the texels are in a row
    int plain = !(twin & 0x3FF) && px + (u1 >> (2 - b)) < DC_VRAM_W;
    // as even or odd as its place in the atlas, to store it in 32-bit words:
    // half the bus writes
    uint32_t line32[131]; // 258 texels
    uint16_t* line = (uint16_t*)line32 + ((ax - 1) & 1);
    for (int y = 0; y < hh; y++) {
        const unsigned short* row =
            vram + ((py + (((v0 + y) & mv) | ov)) & (DC_VRAM_H - 1)) * DC_VRAM_W;
        uint16_t* l = line + 1;
        if (plain && b == 1) {
            const uint8_t* t = (const uint8_t*)(row + px) + u0;
            for (int n = w; n > 0; n--)
                *l++ = pal[*t++];
        } else if (plain && b == 0) {
            const uint8_t* t = (const uint8_t*)(row + px) + (u0 >> 1);
            int n = w;
            if (u0 & 1)
                *l++ = pal[*t++ >> 4], n--;
            for (; n > 1; n -= 2) {
                unsigned two = *t++;
                *l++ = pal[two & 0xF];
                *l++ = pal[two >> 4];
            }
            if (n)
                *l = pal[*t & 0xF];
        } else if (b == 0)
            for (int u = u0; u <= u1; u++) {
                int t = (u & mu) | ou;
                *l++ = pal[row[(px + (t >> 2)) & (DC_VRAM_W - 1)] >> ((t & 3) * 4) & 0xF];
            }
        else if (b == 1)
            for (int u = u0; u <= u1; u++) {
                int t = (u & mu) | ou;
                *l++ = pal[row[(px + (t >> 1)) & (DC_VRAM_W - 1)] >> ((t & 1) * 8) & 0xFF];
            }
        else
            for (int u = u0; u <= u1; u++)
                *l++ = to1555(row[(px + ((u & mu) | ou)) & (DC_VRAM_W - 1)], part);
        line[0] = line[1];
        line[w + 1] = line[w];
        // the first and last rows also fill the border row next to them
        for (int ry = y ? y : -1; ry <= (y == hh - 1 ? hh : y); ry++) {
            volatile uint16_t* d = (volatile uint16_t*)atlas + (ay + ry) * ATLAS_W + ax - 1;
            const uint16_t* f = line;
            int n = pw;
            if ((ax - 1) & 1)
                *d++ = *f++, n--;
            volatile Word32* d32 = (volatile Word32*)d;
            const Word32* f32 = (const Word32*)f;
            for (int i = 0; i < n / 2; i++)
                d32[i] = f32[i];
            if (n & 1)
                d[n - 1] = f[n - 1];
        }
    }
}

// Which kinds of texels there are: a bit for SOLID_TEXELS and another for MIXED_TEXELS
static int texel_kinds(uint16_t tpage, uint16_t clut, uint32_t twin, int u0, int v0, int u1, int v1) {
    const unsigned short* vram = Psyz_GpuGetVramCopy(NULL);
    int b = tp_bpp(tpage), px = (tpage & 0xF) * 64, py = (tpage >> 4 & 1) * 256;
    int cx = (clut & 0x3F) * 16, cy = (clut >> 6) & 0x1FF, cw = b == 2 ? 0 : b ? 256 : 16;
    int mu = ~((int)(twin & 0x1F) << 3), ou = (int)((twin >> 10) & twin & 0x1F) << 3;
    int mv = ~((int)(twin >> 5 & 0x1F) << 3), ov = (int)((twin >> 15) & (twin >> 5) & 0x1F) << 3;
    const int both = 1 << SOLID_TEXELS | 1 << MIXED_TEXELS;
#define KIND(c) ((c) ? 1 << (((c) >> 15) + 1) : 0)
    int kinds = 0;
    for (int i = 0; i < cw; i++) {
        unsigned c = vram[cy * DC_VRAM_W + ((cx + i) & (DC_VRAM_W - 1))];
        kinds |= KIND(c);
    }
    if (cw && kinds != both) // the usual: the palette is enough
        return kinds;
    kinds = 0;
    for (int v = v0; v <= v1 && kinds != both; v++) {
        const unsigned short* row = vram + ((py + ((v & mv) | ov)) & (DC_VRAM_H - 1)) * DC_VRAM_W;
        for (int u = u0; u <= u1; u++) {
            int t = (u & mu) | ou;
            unsigned c = row[(px + (t >> (2 - b))) & (DC_VRAM_W - 1)];
            if (cw)
                c = vram[cy * DC_VRAM_W + ((cx + (b ? c >> (t & 1) * 8 & 0xFF : c >> (t & 3) * 4 & 0xF)) & (DC_VRAM_W - 1))];
            kinds |= KIND(c);
        }
    }
#undef KIND
    return kinds;
}

static int texel_holes(uint16_t tpage, uint16_t clut, uint32_t twin, int u0, int v0, int u1, int v1) {
    const unsigned short* vram = Psyz_GpuGetVramCopy(NULL);
    int b = tp_bpp(tpage), px = (tpage & 0xF) * 64, py = (tpage >> 4 & 1) * 256;
    int cx = (clut & 0x3F) * 16, cy = (clut >> 6) & 0x1FF, cw = b == 2 ? 0 : b ? 256 : 16, any = !cw;
    int mu = ~((int)(twin & 0x1F) << 3), ou = (int)((twin >> 10) & twin & 0x1F) << 3;
    int mv = ~((int)(twin >> 5 & 0x1F) << 3), ov = (int)((twin >> 15) & (twin >> 5) & 0x1F) << 3;
    for (int i = 0; i < cw && !any; i++)
        any = !vram[cy * DC_VRAM_W + ((cx + i) & (DC_VRAM_W - 1))];
    if (!any) // the usual: the palette is enough
        return 0;
    for (int v = v0; v <= v1; v++) {
        const unsigned short* row = vram + ((py + ((v & mv) | ov)) & (DC_VRAM_H - 1)) * DC_VRAM_W;
        for (int u = u0; u <= u1; u++) {
            int t = (u & mu) | ou;
            unsigned c = row[(px + (t >> (2 - b))) & (DC_VRAM_W - 1)];
            if (cw)
                c = vram[cy * DC_VRAM_W + ((cx + (b ? c >> (t & 1) * 8 & 0xFF : c >> (t & 3) * 4 & 0xF)) & (DC_VRAM_W - 1))];
            if (!c)
                return 1;
        }
    }
    return 0;
}

static unsigned atlas_slot(uint64_t key, uint32_t twin) {
    // 32-bit multiply: a 64-bit one is a libgcc call on SH4
    return ((uint32_t)key ^ ((uint32_t)(key >> 32) ^ twin) * 0x85EBCA6Bu) * 0x9E3779B1u >> 19 &
           (ATLAS_HASH - 1);
}

// Empties a slot, moving back the entries whose search went through it.
static void atlas_remove(unsigned i) {
    for (unsigned j = (i + 1) & (ATLAS_HASH - 1); atlas_hash[j].key; j = (j + 1) & (ATLAS_HASH - 1)) {
        unsigned home = atlas_slot(atlas_hash[j].key, atlas_hash[j].twin & ATLAS_TWIN);
        if (((j - home) & (ATLAS_HASH - 1)) < ((j - i) & (ATLAS_HASH - 1)))
            continue;
        atlas_hash[i] = atlas_hash[j];
        atlas_src[atlas_hash[i].twin >> 20].slot = (uint16_t)i;
        i = j;
    }
    atlas_hash[i].key = 0;
}

// The next entry out of use whose place fits w x h texels without wasting half
// of it, taken out of the table; -1 when there is none.
static int atlas_recycle(int w, int h, int* ax, int* ay) {
    static int hand;
    unsigned now = atlas_now();
    for (int n = atlas_entries; n > 0; n--) {
        if (++hand >= atlas_entries)
            hand = 0;
        int pw = atlas_src[hand].pw + 1, ph = atlas_src[hand].ph + 1;
        if (pw < w || ph < h || pw * ph > 2 * w * h)
            continue;
        unsigned slot = atlas_src[hand].slot;
        if (((now - (atlas_hash[slot].ax & ATLAS_USED)) & ATLAS_USED) < 2 << 11)
            continue;
        *ax = atlas_hash[slot].ax & ATLAS_AX;
        *ay = atlas_hash[slot].ay;
        atlas_remove(slot);
        atl_reused++;
        return hand;
    }
    return -1;
}

// Places texels [u0,u1]x[v0,v1] of (tpage, clut, twin); returns 0 when the atlas is full.
static int atlas_get(uint16_t tpage, uint16_t clut, uint32_t twin, int u0, int v0,
                     int u1, int v1, int part, int* ax, int* ay) {
    int b = tp_bpp(tpage);
    tpage &= 0x19F;
    if (b == 2)
        clut = 0;
    uint64_t key = 1 | (uint64_t)tpage << 1 | (uint64_t)clut << 10 |
                   (uint64_t)u0 << 26 | (uint64_t)v0 << 34 | (uint64_t)u1 << 42 |
                   (uint64_t)v1 << 50 | (uint64_t)part << KEY_PART;
    unsigned h = atlas_slot(key, twin), now = atlas_now();
    while (atlas_hash[h].key && (atlas_hash[h].key != key || (atlas_hash[h].twin & ATLAS_TWIN) != twin))
        h = (h + 1) & (ATLAS_HASH - 1);
    if (atlas_hash[h].key) {
        atlas_last = atlas_hash[h].twin >> 20;
        if ((atlas_hash[h].ax & ATLAS_USED) != now)
            atlas_hash[h].ax = (uint16_t)((atlas_hash[h].ax & ~ATLAS_USED) | now);
        int hx = atlas_hash[h].ax & ATLAS_AX;
        if (atlas_hash[h].ax & ATLAS_STALE) { // its texels changed: same place
            atlas_hash[h].ax &= ~ATLAS_STALE;
            atlas_fill(tpage, clut, twin, u0, v0, u1, v1, part, hx, atlas_hash[h].ay);
            atlas_src[atlas_last].kinds = atlas_src[atlas_last].holes = 0;
            atl_refill++;
            STAT(st.misses++);
        } else
            STAT(st.hits++);
        *ax = hx;
        *ay = atlas_hash[h].ay;
        return 1;
    }
    int at = atlas_entries; // its index in atlas_src
    // each entry keeps a 1-texel border repeating its edge texels, so
    // sampling that rounds past an edge never picks a neighbour's texels
    int hh = v1 - v0 + 1, pw = u1 - u0 + 3, ph = hh + 2;
    int k = (ph + SHELF_ROWS - 1) / SHELF_ROWS;
    // The tall ones are few, a model's: a shelf for each height left three quarters
    // of the atlas empty. They go in any open one up to twice their height.
    int t = k > 6 && (cls_y[k] < 0 || cls_x[k] + pw > ATLAS_W) ? k + 1 : SHELF_CLASSES;
    while (t < SHELF_CLASSES && t <= 2 * k && (cls_y[t] < 0 || cls_x[t] + pw > ATLAS_W))
        t++;
    if (t < SHELF_CLASSES && t <= 2 * k)
        k = t;
    if (atlas_entries >= ATLAS_MAX_ENTRIES)
        k = SHELF_CLASSES;
    else if (cls_y[k] < 0 || cls_x[k] + pw > ATLAS_W) {
        if (shelf_top + k * SHELF_ROWS <= atlas_h) {
            cls_x[k] = 0;
            cls_y[k] = (int16_t)shelf_top;
            shelf_top += k * SHELF_ROWS;
        } else { // no rows left: any taller open shelf with room
            while (++k < SHELF_CLASSES && (cls_y[k] < 0 || cls_x[k] + pw > ATLAS_W))
                ;
        }
    }
    if (k == SHELF_CLASSES) { // full: the place of one out of use
        at = atlas_recycle(pw - 2, hh, ax, ay);
        if (at < 0)
            return 0;
        for (h = atlas_slot(key, twin); atlas_hash[h].key;) // the table moved
            h = (h + 1) & (ATLAS_HASH - 1);
    } else {
        *ax = cls_x[k] + 1;
        *ay = cls_y[k] + 1;
        cls_x[k] += pw;
        atlas_src[at].pw = (uint8_t)(pw - 3);
        atlas_src[at].ph = (uint8_t)(hh - 1);
    }
    atl_new++;
    STAT(st.misses++);
    atlas_hash[h].key = key;
    atlas_hash[h].twin = twin | (uint32_t)at << 20;
    atlas_hash[h].ax = (uint16_t)(*ax | now);
    atlas_hash[h].ay = (uint16_t)*ay;

    // a window can reach any texel of the page on its masked axis
    int fu0 = twin & 0x1F ? 0 : u0, fu1 = twin & 0x1F ? 255 : u1;
    int fv0 = twin >> 5 & 0x1F ? 0 : v0, fv1 = twin >> 5 & 0x1F ? 255 : v1;
    int px = (tpage & 0xF) * 64, py = (tpage >> 4 & 1) * 256;
    int cx = (clut & 0x3F) * 16, cy = (clut >> 6) & 0x1FF, cw = b == 2 ? 0 : b ? 256 : 16;
    atlas_src[at].x = (int16_t)(px + (fu0 >> (2 - b)));
    atlas_src[at].y = (int16_t)(py + fv0);
    atlas_src[at].w = (int16_t)(((fu1 - fu0) >> (2 - b)) + 2);
    atlas_src[at].h = (int16_t)(fv1 - fv0 + 1);
    atlas_src[at].cx = (uint8_t)(cx / 16);
    atlas_src[at].cy = (int16_t)cy;
    atlas_src[at].cw = (uint8_t)(cw / 16);
    atlas_src[at].slot = (uint16_t)h;
    atlas_src[at].kinds = atlas_src[at].holes = 0;
    atlas_last = at;
    src_grow(atlas_src[at].x, atlas_src[at].y, atlas_src[at].w, atlas_src[at].h);
    if (cw)
        src_grow(cx, cy, cw, 1);
    if (at == atlas_entries)
        atlas_entries++;
    atlas_fill(tpage, clut, twin, u0, v0, u1, v1, part, *ax, *ay);
    return 1;
}

// Tenchu: on the console the frame and the filling of the life bar went away for good, with
// their primitives still sent (never seen in Flycast, nor in tests/test_atlas.c). A place is
// only written once, so whatever damages it stays: each present looks at a few of the places
// in use, decodes again those that differ, and counts them (L+R+Y).
// shortcut: the cause is not known, only healed in some seconds; look for it if the count grows.
unsigned Psyz_DcRepaired;
static void atlas_check(void) {
    static int next;
    static uint16_t sample[24];
    unsigned now = atlas_now();
    for (int n = 0, checked = 0; n < atlas_entries && n < 256 && checked < 8; n++) {
        if (++next >= atlas_entries)
            next = 0;
        unsigned slot = atlas_src[next].slot;
        if ((atlas_hash[slot].ax & (ATLAS_USED | ATLAS_STALE)) != now)
            continue;
        checked++;
        uint64_t key = atlas_hash[slot].key;
        int u0 = key >> 26 & 255, v0 = key >> 34 & 255, u1 = key >> 42 & 255, v1 = key >> 50 & 255;
        int ax = atlas_hash[slot].ax & ATLAS_AX, ay = atlas_hash[slot].ay, count = sizeof(sample) / sizeof(sample[0]);
        volatile uint16_t* at = (volatile uint16_t*)atlas;
        for (int i = 0; i < count; i++)
            sample[i] = at[(ay + (v1 - v0) * i / (count - 1)) * ATLAS_W + ax + (u1 - u0) * (i * 7 % count) / (count - 1)];
        atlas_fill(key >> 1 & 0x1FF, key >> 10 & 0xFFFF, atlas_hash[slot].twin & ATLAS_TWIN, u0, v0, u1, v1, key >> KEY_PART & 3, ax, ay);
        for (int i = 0; i < count; i++)
            if (sample[i] != at[(ay + (v1 - v0) * i / (count - 1)) * ATLAS_W + ax + (u1 - u0) * (i * 7 % count) / (count - 1)]) {
                Psyz_DcRepaired++;
                printf("dc: atlas: repaired %dx%d at %d,%d\n", u1 - u0 + 1, v1 - v0 + 1, ax, ay);
                break;
            }
    }
}

static uint32_t prim_argb(uint32_t c, int textured, int raw, int semi) {
    if (raw)
        c = 0xFFFFFF;
    else if (textured) { // 0x80 is the texture's own brightness: each doubled, up to 0xFF
        uint32_t top = c & 0x808080;
        c = (c & 0x7F7F7F) << 1 | ((top << 1) - (top >> 7));
    }
    uint32_t a = semi == 1 ? 0x80000000 : semi == 4 ? 0x40000000 : 0xFF000000;
    return a | (c & 0xFF) << 16 | (c & 0xFF00) | (c >> 16 & 0xFF);
}

// Words a primitive takes, from its command byte (psx-spx GP0 20h-7Fh).
static int prim_len(const u_long* p, int max_len, int code) {
    int tex = code >> 2 & 1, g = code >> 4 & 1;
    if (code < 0x40) {
        int n = code & 8 ? 4 : 3;
        return 1 + n * (1 + tex) + (g ? n - 1 : 0);
    }
    if (code < 0x60) {
        if (!(code & 8))
            return 3 + g;
        for (int i = 2 + g; i < max_len; i += 1 + g)
            if (((uint32_t)p[i] & 0xF000F000) == 0x50005000)
                return i + 1;
        return max_len;
    }
    return 2 + tex + ((code >> 3 & 3) == 0);
}

static Prim* prim_new(int n, int textured, int semi_on, uint16_t tpage, uint16_t clut) {
    if (prims_shown) { // first primitive of a new frame
        prims_shown = 0;
        hold_frame = 0;
        nprims = 0;
        frame_area = -1;
    }
    idle_presents = 0;
    need_present = 1;
    int area = (area_x1 - area_x0 + 1) * (area_y1 - area_y0 + 1);
    if (area > frame_area) { // the frame buffer; menus clip to smaller areas
        frame_area = area;
        frame_ax = area_x0;
        frame_ay = area_y0;
    }
    if (nprims >= MAX_PRIMS) {
        dg_lost++;
        return NULL;
    }
    if (!nprims)
        nstates = 0;
    PrimState* s = &prim_states[nstates ? nstates - 1 : 0];
    if (!nstates || s->cx0 != area_x0 || s->cy0 != area_y0 || s->cx1 != area_x1 ||
        s->cy1 != area_y1 || s->twin != cur_twin) {
        // one that no kept primitive uses (all culled) is replaced
        if (!nstates || s->first != nprims)
            s = &prim_states[nstates++];
        *s = (PrimState){(int16_t)area_x0, (int16_t)area_y0, (int16_t)area_x1,
                         (int16_t)area_y1, cur_twin, nprims};
    }
    Prim* r = &prims[nprims++];
    // all of it that is ever read gets written: take the lines without loading them
    __asm__ volatile("movca.l r0, @%0\n\tmovca.l r0, @%1" : : "r"(r), "r"((char*)r + 32)
                     : "memory");
    r->n = (uint8_t)n;
    r->textured = (uint8_t)textured;
    r->semi = (uint8_t)(semi_on ? 1 + (tpage >> 5 & 3) : 0);
    r->split = 0;
    r->tpage = tpage;
    r->clut = clut;
    memcpy(prim_z[nprims - 1], next_z, sizeof(next_z));
    next_z[0] = 0;
    return r;
}

// VRAM position: the drawing area only clips, it does not move vertices.
static void vtx(IVtx* v, uint32_t xy, int dx, int dy) {
    v->x = (int16_t)(sext11((int)(xy & 0xFFFF)) + ofs_x + dx);
    v->y = (int16_t)(sext11((int)(xy >> 16)) + ofs_y + dy);
}

// The PS1 GPU skips a triangle wider than 1023 or taller than 511 pixels
// (GTE overflow near the camera); drawn, they show as spikes across the screen.
static int tri_too_big(const IVtx* a, const IVtx* b, const IVtx* c) {
    int x0 = MINF(a->x, MINF(b->x, c->x)), x1 = MAXF(a->x, MAXF(b->x, c->x));
    int y0 = MINF(a->y, MINF(b->y, c->y)), y1 = MAXF(a->y, MAXF(b->y, c->y));
    return x1 - x0 > 1023 || y1 - y0 > 511;
}

static void push_poly(const u_long* p, int code) {
    int n = code & 8 ? 4 : 3, tex = code >> 2 & 1, g = code >> 4 & 1;
    int raw = tex && (code & 1), semi = code >> 1 & 1;
    uint16_t clut = tex ? (uint16_t)(p[2] >> 16) : 0;
    uint16_t tpage = tex ? (uint16_t)(p[g ? 5 : 4] >> 16) : cur_tpage;
    Prim* r = prim_new(n, tex, semi, tpage, clut);
    if (!r)
        return;
    uint32_t argb = prim_argb((uint32_t)p[0], tex, raw, r->semi);
    const u_long* w = p + 1;
    for (int i = 0; i < n; i++) {
        if (g && i)
            argb = prim_argb((uint32_t)*w++, tex, raw, r->semi);
        vtx(&r->v[i], (uint32_t)*w++, 0, 0);
        r->v[i].argb = argb;
        r->v[i].u = r->v[i].v = 0;
        if (tex) {
            r->v[i].u = (int16_t)(*w & 0xFF);
            r->v[i].v = (int16_t)(*w >> 8 & 0xFF);
            w++;
        }
    }
    int a = tri_too_big(&r->v[0], &r->v[1], &r->v[2]);
    int b = n == 4 ? tri_too_big(&r->v[1], &r->v[2], &r->v[3]) : a;
    if (a && b) {
        nprims--;
        STAT(st.culled++);
        return;
    } else if (b) {
        r->n = 3;
    } else if (a) { // keep the second triangle of the quad
        r->v[0] = r->v[3];
        prim_z[r - prims][0] = prim_z[r - prims][3] | (prim_z[r - prims][0] & DEPTH_SCENERY);
        r->n = 3;
    }
    if (!tex)
        return;
    int u0 = r->v[0].u, v0 = r->v[0].v, u1 = u0, v1 = v0;
    for (int i = 1; i < r->n; i++) {
        int u = r->v[i].u, v = r->v[i].v;
        if (u < u0) u0 = u;
        if (u > u1) u1 = u;
        if (v < v0) v0 = v;
        if (v > v1) v1 = v;
    }
    r->u0 = (uint8_t)u0, r->v0 = (uint8_t)v0;
    r->u1 = (uint8_t)u1, r->v1 = (uint8_t)v1;
}

static void push_rect(const u_long* p, int code) {
    static const short fixed[4] = {0, 1, 8, 16};
    int tex = code >> 2 & 1, raw = tex && (code & 1), semi = code >> 1 & 1;
    int sz = code >> 3 & 3;
    uint16_t clut = tex ? (uint16_t)(p[2] >> 16) : 0;
    Prim* r = prim_new(4, tex, semi, cur_tpage, clut);
    if (!r)
        return;
    int w = fixed[sz], h = fixed[sz];
    if (!sz) {
        uint32_t wh = (uint32_t)p[2 + tex];
        w = wh & 0x3FF;
        h = wh >> 16 & 0x1FF;
    }
    int u0 = tex ? p[2] & 0xFF : 0, v0 = tex ? p[2] >> 8 & 0xFF : 0;
    // sprites end one texel past their last one; clamp to the page
    r->u0 = (uint8_t)u0, r->v0 = (uint8_t)v0;
    r->u1 = (uint8_t)MINF(u0 + w, 255), r->v1 = (uint8_t)MINF(v0 + h, 255);
    uint32_t c = prim_argb((uint32_t)p[0], tex, raw, r->semi);
    for (int i = 0; i < 4; i++) {
        int dx = i & 1 ? w : 0, dy = i & 2 ? h : 0;
        vtx(&r->v[i], (uint32_t)p[1], dx, dy);
        r->v[i].u = (int16_t)(u0 + dx);
        r->v[i].v = (int16_t)(v0 + dy);
        r->v[i].argb = c;
    }
}

// Each segment as a one-pixel-wide quad.
static void push_line(const u_long* p, int len, int code) {
    int g = code >> 4 & 1, semi = code >> 1 & 1;
    uint32_t c0 = (uint32_t)p[0], c1 = c0;
    uint32_t a = (uint32_t)p[1];
    for (int i = 2; i + g < len; i += 1 + g) {
        if (g)
            c1 = (uint32_t)p[i];
        uint32_t b = (uint32_t)p[i + g];
        if ((code & 8) && ((g ? c1 : b) & 0xF000F000) == 0x50005000)
            break;
        Prim* r = prim_new(4, 0, semi, cur_tpage, 0);
        if (!r)
            return;
        vtx(&r->v[0], a, 0, 0);
        vtx(&r->v[1], b, 0, 0);
        int horiz = abs(r->v[1].x - r->v[0].x) >= abs(r->v[1].y - r->v[0].y);
        vtx(&r->v[2], a, !horiz, horiz);
        vtx(&r->v[3], b, !horiz, horiz);
        r->v[0].argb = r->v[2].argb = prim_argb(c0, 0, 0, r->semi);
        r->v[1].argb = r->v[3].argb = prim_argb(c1, 0, 0, r->semi);
        for (int k = 0; k < 4; k++)
            r->v[k].u = r->v[k].v = 0;
        a = b;
        c0 = c1;
        if (!(code & 8))
            break;
    }
}

// Before the scene: place every textured primitive's texels in the atlas.
// Returns the first primitive that did not fit, or -1.
static int prims_place(void) {
    const PrimState* s = prim_states;
    prim_states[nstates].first = MAX_PRIMS;
    nsplits = 0;
    for (int i = 0; i < nprims; i++) {
        Prim* r = &prims[i];
        while (s[1].first <= i)
            s++;
        __builtin_prefetch(r + 2);
        int depth = prim_z[i][0];
        prim_mode[i] = !depth ? FLAT : r->semi ? SEEN_THROUGH : depth & DEPTH_SCENERY ? SCENERY : SOLID;
        if (!r->textured)
            continue;
        int ax, ay;
        if (!atlas_get(r->tpage, r->clut, s->twin, r->u0, r->v0, r->u1, r->v1, ALL_TEXELS, &ax, &ay))
            return i;
        if (depth) { // the PVR leaves the depth of the whole primitive, also where the texel is not drawn
            if (!atlas_src[atlas_last].holes)
                atlas_src[atlas_last].holes = (uint8_t)(1 + texel_holes(r->tpage, r->clut, s->twin, r->u0, r->v0, r->u1, r->v1));
            if (atlas_src[atlas_last].holes == 2)
                prim_mode[i] = SEEN_THROUGH;
        }
        r->split = 0;
        if (r->semi) {
            int kinds = atlas_src[atlas_last].kinds;
            if (!kinds)
                kinds = atlas_src[atlas_last].kinds = (uint8_t)(1 | texel_kinds(r->tpage, r->clut, s->twin, r->u0, r->v0, r->u1, r->v1));
            if (!(kinds >> MIXED_TEXELS & 1)) { // as if it had not asked
                r->semi = 0;
                for (int k = 0; k < r->n; k++)
                    r->v[k].argb |= 0xFF000000;
            } else if (kinds >> SOLID_TEXELS & 1 && nsplits < 255) {
                if (!atlas_get(r->tpage, r->clut, s->twin, r->u0, r->v0, r->u1, r->v1, SOLID_TEXELS, &ax, &ay))
                    return i;
                r->split = (uint8_t)++nsplits;
                splits[nsplits][0] = (int16_t)(ax - r->u0);
                splits[nsplits][1] = (int16_t)(ay - r->v0);
                if (!atlas_get(r->tpage, r->clut, s->twin, r->u0, r->v0, r->u1, r->v1, MIXED_TEXELS, &ax, &ay))
                    return i;
            }
        }
        r->du = (int16_t)(ax - r->u0);
        r->dv = (int16_t)(ay - r->v0);
    }
    return -1;
}

static void prims_prepare(void) {
    if (!atlas) { // no PVR memory for the atlas: flat shaded
        for (int i = 0; i < nprims; i++)
            prims[i].textured = 0;
        return;
    }
    if (prims_place() < 0) {
        atlas_check();
        return;
    }
    atlas_clear(); // full: start over with only this frame's texels
    atl_resets++;
    STAT(st.resets++);
    // shortcut: a frame needing more than the whole atlas skips the rest of
    // its textured primitives (drawn flat they flashed white); grow the atlas
    // if that shows.
    for (int i = prims_place(); i >= 0 && i < nprims; i++)
        if (prims[i].textured) {
            atl_drops++;
            STAT(st.drops++);
            prims[i].n = 0;
        }
}

// 0x1C in the highest byte, and whether it is the scenery; and how far the corners of the next primitive are, 16 bits each
static int depth_command(const u_long* words, int len, void* unused) {
    const uint32_t* w = words;
    (void)unused;
    if (len < 3)
        return len;
    for (int i = 0; i < 4; i++) {
        int z = w[1 + i / 2] >> (i % 2 * 16) & 0x7FFF;
        next_z[i] = (uint16_t)(z ? z : 1);
    }
    if (w[0] & 1)
        next_z[0] |= DEPTH_SCENERY;
    return 3;
}

// TR headers per (textured, semi), compiled once the atlas exists.
static pvr_poly_hdr_t prim_hdr[4][2][5];
static void prim_hdrs_init(void) {
    for (int mode = 0; mode < 4; mode++)
      for (int t = 0; t < 2; t++)
        for (int semi = 0; semi < 5; semi++) {
            pvr_poly_cxt_t cxt;
            if (t)
                pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY,
                                 PVR_TXRFMT_ARGB1555 | PVR_TXRFMT_NONTWIDDLED,
                                 ATLAS_W, atlas_h, atlas, PVR_FILTER_NONE);
            else
                pvr_poly_cxt_col(&cxt, PVR_LIST_TR_POLY);
            cxt.gen.culling = PVR_CULLING_NONE;
            // presorted: in submission order, that of the PS1; see prim_mode
            cxt.depth.comparison = mode <= SCENERY ? PVR_DEPTHCMP_ALWAYS : PVR_DEPTHCMP_GEQUAL;
            cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
            cxt.blend.src = PVR_BLEND_SRCALPHA;
            cxt.blend.dst = PVR_BLEND_INVSRCALPHA;
            if (semi == 2 || semi == 4) // B+F, B+F/4
                cxt.blend.dst = PVR_BLEND_ONE;
            else if (semi == 3) { // B-F: no subtract on PVR, darken by F
                cxt.blend.src = PVR_BLEND_ZERO;
                cxt.blend.dst = PVR_BLEND_INVDESTCOLOR; // dst side: 1 - source colour
            }
            pvr_poly_compile(&prim_hdr[mode][t][semi], &cxt);
            // cxt.depth.write: PsyZ has a macro with that name
            uint32_t* words = (uint32_t*)&prim_hdr[mode][t][semi];
            words[1] = (words[1] & ~(1u << 26)) | (uint32_t)(mode != SCENERY && mode != SOLID) << 26;
        }
}

static PVtx lerp_vtx(const PVtx* a, const PVtx* b, float t) {
    PVtx o;
    o.x = a->x + (b->x - a->x) * t;
    o.y = a->y + (b->y - a->y) * t;
    o.z = a->z + (b->z - a->z) * t;
    o.u = (a->u * a->z * (1 - t) + b->u * b->z * t) / o.z;
    o.v = (a->v * a->z * (1 - t) + b->v * b->z * t) / o.z;
    o.argb = 0;
    for (int s = 0; s < 32; s += 8) {
        int ca = a->argb >> s & 0xFF, cb = b->argb >> s & 0xFF;
        o.argb |= (uint32_t)(ca + (int)((cb - ca) * t)) << s;
    }
    return o;
}

// One Sutherland-Hodgman pass: keeps the side where sign * (coord - lim) >= 0.
static int clip_edge(const PVtx* in, int n, PVtx* out, int axis, float lim, float sign) {
    int m = 0;
    for (int i = 0; i < n; i++) {
        const PVtx* a = &in[i];
        const PVtx* b = &in[i + 1 < n ? i + 1 : 0];
        float da = sign * ((axis ? a->y : a->x) - lim);
        float db = sign * ((axis ? b->y : b->x) - lim);
        if (da >= 0)
            out[m++] = *a;
        if ((da >= 0) != (db >= 0))
            out[m++] = lerp_vtx(a, b, da / (da - db));
    }
    return m;
}

// TR vertex budget: the 512 KiB buffer holds 16384 32-byte entries.
#define MAX_TR_VERTS 16000
static int tr_verts;

// Straight into the store queue the open list locked (direct rendering).
// A macro: the vertices are IVtx, or PVtx when clipped.
#define PUT_VTX(a, z_, last)                                                 \
    do {                                                                     \
        pvr_vertex_t* o_ = pvr_dr_target();                                  \
        o_->flags = (last) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;            \
        o_->x = ox + (float)(a)->x * kx;                                     \
        o_->y = oy + (float)(a)->y * ky;                                     \
        o_->z = (z_);                                                        \
        o_->u = (float)((a)->u + du) * (1.0f / ATLAS_W);                  \
        o_->v = (float)((a)->v + dv) * inv_h;                             \
        o_->argb = (a)->argb | solid;                                              \
        o_->oargb = 0;                                                       \
        pvr_dr_commit(o_);                                                   \
        tr_verts++;                                                          \
    } while (0)

// Replays the frame into the TR list; (ox, oy) + k * position relative to the
// frame's drawing area, each primitive clipped to its own drawing area and
// to the frame (w x h).
static void prims_emit(float ox, float oy, float kx, float ky, int fw, int fh) {
    int last_semi = -1, last_tex = -1, last_mode = -1;
    float inv_h = 1.0f / atlas_h;
    tr_verts = 0;
    // vertices stay in VRAM coordinates: fold the frame origin into the offset
    ox -= frame_ax * kx;
    oy -= frame_ay * ky;
    prim_states[nstates].first = MAX_PRIMS;
  for (int turn = 0; turn < 2; turn++) { // the solid scenery, and the rest
    const PrimState* s = prim_states - 1;
    int cx0 = 0, cy0 = 0, cx1 = 0, cy1 = 0;
    for (int i = 0; i < nprims && tr_verts < MAX_TR_VERTS; i++) {
        if ((prim_mode[i] != SCENERY) != turn)
            continue;
        const Prim* r = &prims[i];
        if (s[1].first <= i) {
            do
                s++;
            while (s[1].first <= i);
            // its drawing area within the frame, in VRAM coordinates
            cx0 = MAXF(s->cx0, frame_ax), cy0 = MAXF(s->cy0, frame_ay);
            cx1 = MINF(s->cx1 + 1, frame_ax + fw), cy1 = MINF(s->cy1 + 1, frame_ay + fh);
        }
        __builtin_prefetch(r + 1);
        __builtin_prefetch((const char*)(r + 1) + 32);
        if (!r->n) // dropped by prims_prepare
            continue;
        int x0 = r->v[0].x, y0 = r->v[0].y, x1 = x0, y1 = y0;
        for (int k = 1; k < r->n; k++) {
            int x = r->v[k].x, y = r->v[k].y;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
        if (x1 <= cx0 || x0 >= cx1 || y1 <= cy0 || y0 >= cy1)
            continue; // outside its area or off the frame (offscreen render)
        dg_semi[r->semi]++;
        int n = r->n;
        PVtx a[12], b[12];
        float z[4] = {10.0f + i * 0.01f};
        z[1] = z[2] = z[3] = z[0];
        if (prim_mode[i])
            for (int k = 0; k < n; k++) // over the backdrop, which is at 1; also what the PVR needs for the perspective of the textures
{
                int far = prim_z[i][k] & ~DEPTH_SCENERY;
                if (turn && prim_z[i][0] & DEPTH_SCENERY) // with holes, on a wall or the floor
                    far -= far > 80 ? 40 : far / 2;
                z[k] = 1e5f / far;
            }
        int clipped = x0 < cx0 || x1 > cx1 || y0 < cy0 || y1 > cy1;
        if (clipped) {
            dg_clip++;
            STAT(st.clipped++);
            // strip order 0 1 2 3 is polygon order 0 1 3 2
            for (int k = 0; k < n; k++) {
                int from = n == 4 && k >= 2 ? 5 - k : k;
                const IVtx* v = &r->v[from];
                a[k] = (PVtx){v->x, v->y, z[from], v->u, v->v, v->argb};
            }
            n = clip_edge(a, n, b, 0, (float)cx0, 1);
            n = clip_edge(b, n, a, 0, (float)cx1, -1);
            n = clip_edge(a, n, b, 1, (float)cy0, 1);
            n = clip_edge(b, n, a, 1, (float)cy1, -1);
            if (n < 3)
                continue;
            // convex polygon back to a strip: 0 1 n-1 2 n-2 ...
            for (int k = 0, lo = 1, hi = n - 1; k < n; k++)
                b[k] = k == 0 ? a[0] : (k & 1) ? a[lo++] : a[hi--];
        }
        for (int part = r->split ? 0 : 1; part < 2; part++) { // the solid texels, if they are apart, and the rest
            int semi = part ? r->semi : 0, du = part ? r->du : splits[r->split][0], dv = part ? r->dv : splits[r->split][1];
            uint32_t solid = part ? 0 : 0xFF000000;
            if (r->textured != last_tex || semi != last_semi || prim_mode[i] != last_mode) {
                pvr_prim(&prim_hdr[last_mode = prim_mode[i]][r->textured][semi], sizeof(pvr_poly_hdr_t));
                last_tex = r->textured;
                last_semi = semi;
            }
            if (clipped)
                for (int k = 0; k < n; k++)
                    PUT_VTX(&b[k], b[k].z, k == n - 1);
            else
                for (int k = 0; k < n; k++)
                    PUT_VTX(&r->v[k], z[k], k == n - 1);
        }
    }
  }
}

// Port A debug chords. Sampled at every vblank (on_vblank): polled once a game
// frame, a short tap was lost at 7 FPS. One action per press: the face buttons
// must be released before the next, so a trigger wavering around its threshold
// does not toggle twice.
enum { CH_DIAG = 1, CH_VRAM = 2, CH_AUDIO = 4, CH_FPS = 8 };
static volatile unsigned chord_fired;
unsigned Psyz_DcTriggers(const cont_state_t* st); // dc_input.c
static void chord_sample(void) {
    static unsigned held;
    maple_device_t* pad = maple_enum_dev(0, 0);
    const cont_state_t* st = pad && (pad->info.functions & MAPLE_FUNC_CONTROLLER)
                                 ? (const cont_state_t*)maple_dev_status(pad)
                                 : NULL;
    if (!st)
        return;
    uint32_t b = st->buttons;
    unsigned c = 0;
    if (DC_DEBUG_KEYS && Psyz_DcTriggers(st) == 3 && (b & CONT_DPAD_UP)) // up: L+R alone is of the game. Tenchu presses X with A and with B
        c = b & CONT_Y ? CH_DIAG : b & CONT_B ? CH_VRAM : b & CONT_A ? CH_AUDIO : b & CONT_X ? CH_FPS : 0;
    if (!(b & (CONT_A | CONT_B | CONT_X | CONT_Y)))
        held = 0;
    else if (c && !held)
        chord_fired |= held = c;
}

static void on_vblank(uint32_t code, void* data) {
    (void)code;
    (void)data;
    vblanks++;
    chord_sample();
    // Psyz_VideoVSync sleeps on this: the mixer gets the idle time
    genwait_wake_all((void*)&vblanks);
    thd_schedule(true);
}

static void gpu_init(void) {
    static int pvr_ready;
    if (pvr_ready)
        return;
    pvr_ready = 1;
    pvr_init_params_t params = pvr_default_params;
    params.autosort_disabled = 1; // TR list drawn in submission (OT) order
    pvr_init(&params);
    vblank_handler_add(on_vblank, NULL);
    vram_tex = pvr_mem_malloc(DC_VRAM_W * DC_VRAM_H * 2);
    disp_tex = pvr_mem_malloc(DC_VRAM_W * DC_VRAM_H * 2);
    // the atlas takes what is left, keeping 64 KiB spare
    atlas_h = pvr_mem_available() > ATLAS_W * 1024 * 2 + 65536 ? 1024 : 512;
    atlas = pvr_mem_malloc(ATLAS_W * atlas_h * 2);
    printf("dc: PVR texture atlas %dx%d %s\n", ATLAS_W, atlas_h, atlas ? "ok" : "failed");
    atlas_clear();
    if (atlas)
        prim_hdrs_init();
    DcOverlay_Init();
    Psyz_GpuRegisterCommandHandler(0x1C, depth_command, NULL);
}

// Acts on the chords.
static void pad_poll(void) {
    maple_device_t* pad = maple_enum_dev(0, 0);
    cont_state_t* st = pad && (pad->info.functions & MAPLE_FUNC_CONTROLLER)
                           ? (cont_state_t*)maple_dev_status(pad)
                           : NULL;
    int old = irq_disable();
    unsigned fired = chord_fired;
    chord_fired = 0;
    irq_restore(old);
    if (fired)
        need_present = 1;
    if (fired & CH_VRAM) {
        vram_view ^= 1;
        printf("dc: VRAM view %s, room %d\n", vram_view ? "on" : "off", hud_room);
    }
    if (fired & CH_FPS)
        fps_shown ^= 1;
    if (fired & CH_AUDIO) {
        Psyz_DcAudioToggle();
    }
    if (fired & CH_DIAG)
        DcOverlay_Next();
    static int start_held;
    int start = st && (st->buttons & CONT_START);
    if (DC_SERIAL_STATS && start && !start_held) { // Tenchu plays with START
        printf("dc: START frame %u room %d vbl %u, prims %d, disp %d,%d %dx%d 24bpp %d "
               "lines %d+%d\n", hud_frames, hud_room, vblanks, nprims, disp_x, disp_y,
               disp_w, disp_h, disp_24, disp_top, disp_lines);
        start_vbl = vblanks;
        start_presents = hud_frames;
        start_tracing = 1;
    }
    start_held = start;
}

static void present_debug_frame(void) {
    gpu_init();
    pad_poll();
    audio_on = Psyz_DcAudioOn();
    // a colour is the fatal error of the game: nothing else is drawn
    int stopped = debug_r + debug_g + debug_b > 0;
    pvr_set_bg_color(debug_r, debug_g, debug_b);
    hud_frames++;
    fps_presents++;
    if (vblanks - fps_vbl0 >= 60) {
        fps = (fps_presents * 60 + 30) / (vblanks - fps_vbl0);
        fps_presents = 0;
        fps_vbl0 = vblanks;
        // Debug builds only: the serial port sends 11 KB/s and blocks, cable or
        // not, so these lines cost ~30 ms of every second below 20 FPS.
        if (DC_SERIAL_STATS && (atl_resets || atl_drops || dg_lost || atl_refill >= 64 || atl_new >= 256 ||
            (nprims && fps < 20))) {
            printf("dc: atlas room %d: resets %u drops %u new %u (reused %u) refill %u, entries %d "
                   "shelf %d/%d, fps %u\n", hud_room, atl_resets, atl_drops, atl_new,
                   atl_reused, atl_refill, atlas_entries, shelf_top, atlas_h, fps);
            printf("dc: gfx room %d: prims %d lost %u clip %u, op %u semi %u/%u/%u/%u, "
                   "ms/s ready %u upload %u place %u emit %u\n", hud_room,
                   nprims, dg_lost, dg_clip, dg_semi[0], dg_semi[1],
                   dg_semi[2], dg_semi[3], dg_semi[4], dg_us[0] / 1000,
                   dg_us[1] / 1000, dg_us[2] / 1000, dg_us[3] / 1000);
        }
        dg_lost = dg_clip = 0;
        memset(dg_semi, 0, sizeof(dg_semi));
        memset(dg_us, 0, sizeof(dg_us));
        atl_resets = atl_drops = atl_new = atl_reused = atl_refill = 0;
    }

    // a frame that stopped drawing (movie, load) drops its last primitives
    if (nprims && !hold_frame && ++idle_presents > 8)
        nprims = 0;
    need_present = 0;
    uint64_t t0 = now_us();
    pvr_wait_ready();
    uint64_t t1 = now_us();
    upload_vram();
    uint64_t t2 = now_us();
    prims_prepare();
    uint64_t t3 = now_us();
    dg_us[0] += (unsigned)(t1 - t0);
    dg_us[1] += (unsigned)(t2 - t1);
    dg_us[2] += (unsigned)(t3 - t2);
    STAT(st.t_wait += t1 - t0; st.t_upload += t2 - t1; st.t_place += t3 - t2;
         st.prims += nprims);
    pvr_scene_begin();
    pvr_list_begin(PVR_LIST_OP_POLY);

    pvr_poly_cxt_t cxt;
    pvr_poly_hdr_t hdr;
    if (vram_tex && !backdrop_fill && Psyz_GpuGetVramCopy(NULL)) {
        int dec = !vram_view && disp_24 && disp_tex;
        pvr_poly_cxt_txr(&cxt, PVR_LIST_OP_POLY,
                         PVR_TXRFMT_RGB565 | PVR_TXRFMT_NONTWIDDLED, DC_VRAM_W,
                         DC_VRAM_H, dec ? disp_tex : vram_tex, PVR_FILTER_NONE);
        pvr_poly_compile(&hdr, &cxt);
        pvr_prim(&hdr, sizeof(hdr));
        if (vram_view) {
            quad(0, 0, 640, 320, 1, 0xFFFFFFFF, 0, 0, 1, 1);
            if (disp_24 && disp_tex) {
                // 24bpp bytes read as 16-bit are noise: cover every 24bpp
                // buffer's VRAM footprint with its decoded picture instead.
                const float k = 0.625f;
                pvr_poly_cxt_txr(&cxt, PVR_LIST_OP_POLY,
                                 PVR_TXRFMT_RGB565 | PVR_TXRFMT_NONTWIDDLED,
                                 DC_VRAM_W, DC_VRAM_H, disp_tex, PVR_FILTER_NONE);
                pvr_poly_compile(&hdr, &cxt);
                pvr_prim(&hdr, sizeof(hdr));
                for (int i = 0; i < nbuf; i++) {
                    int bx = buf_x[i], by = buf_y[i], fw = disp_vram_w();
                    int h = by + disp_h > DC_VRAM_H ? DC_VRAM_H - by : disp_h;
                    if (bx + fw > DC_VRAM_W) fw = DC_VRAM_W - bx;
                    quad(bx * k, by * k, (bx + fw) * k, (by + h) * k, 1.5f,
                         0xFFFFFFFF, bx / (float)DC_VRAM_W, by / (float)DC_VRAM_H,
                         (bx + fw * 2 / 3) / (float)DC_VRAM_W,
                         (by + h) / (float)DC_VRAM_H);
                }
            }
        } else if (nprims) {
            // drawing area under this frame's primitives
            int x1 = frame_ax + disp_w, y1 = frame_ay + vis_h();
            quad(0, pic_y0(), 640, pic_y1(), 1, 0xFFFFFFFF, frame_ax / (float)DC_VRAM_W,
                 frame_ay / (float)DC_VRAM_H,
                 (x1 > DC_VRAM_W ? DC_VRAM_W : x1) / (float)DC_VRAM_W,
                 (y1 > DC_VRAM_H ? DC_VRAM_H : y1) / (float)DC_VRAM_H);
        } else if (dec) {
            quad(0, pic_y0(), 640, pic_y1(), 1, 0xFFFFFFFF, disp_x / (float)DC_VRAM_W,
                 disp_y / (float)DC_VRAM_H, (disp_x + disp_w) / (float)DC_VRAM_W,
                 (disp_y + vis_h()) / (float)DC_VRAM_H);
        } else {
            // Only the shown buffer: the full VRAM view repeats both PS1
            // frame buffers and shows 4/8bpp texture pages as 16-bit noise.
            int x0 = disp_x, y0 = disp_y;
            int x1 = disp_x + (disp_w > 0 ? disp_w : 320);
            int y1 = disp_y + vis_h();
            if (x1 > DC_VRAM_W) x1 = DC_VRAM_W;
            if (y1 > DC_VRAM_H) y1 = DC_VRAM_H;
            quad(0, pic_y0(), 640, pic_y1(), 1, 0xFFFFFFFF, x0 / (float)DC_VRAM_W,
                 y0 / (float)DC_VRAM_H, x1 / (float)DC_VRAM_W,
                 y1 / (float)DC_VRAM_H);
        }
    }

    pvr_poly_cxt_col(&cxt, PVR_LIST_OP_POLY);
    pvr_poly_compile(&hdr, &cxt);
    pvr_prim(&hdr, sizeof(hdr));
    if (stopped)
        box(0, 0, 640, PIC_H, 200, 0xFF000000 | (uint32_t)(debug_r * 255) << 16 |
                                        (uint32_t)(debug_g * 255) << 8 | (uint32_t)(debug_b * 255));
    if (!vram_view)
        box(0, 0, 640, PIC_H, 0.5f, 0xFF000000); // TV border around the shown lines
    if (backdrop_fill)
        box(0, pic_y0(), 640, pic_y1(), 1, backdrop_fill);
    if (vram_view) { // display area outline on the 0.625 scaled VRAM
        const float k = 0.625f, t = 2;
        box(0, 320, 640, PIC_H, 1, 0xFF000000); // blank below the VRAM
        float x0 = disp_x * k, y0 = disp_y * k;
        float x1 = (disp_x + disp_vram_w()) * k, y1 = (disp_y + disp_h) * k;
        uint32_t c = 0xFF00FF00;
        box(x0, y0, x1, y0 + t, 100, c);
        box(x0, y1 - t, x1, y1, 100, c);
        box(x0, y0, x0 + t, y1, 100, c);
        box(x1 - t, y0, x1, y1, 100, c);
    }
    pvr_list_finish();
    if (!stopped && (nprims || DcOverlay_Shown() || fps_shown)) {
        pvr_list_begin(PVR_LIST_TR_POLY);
        int fw = disp_w > 0 ? disp_w : 320;
        if (!nprims)
            ;
        else if (vram_view) // at their VRAM position on the 0.625 scaled view
            prims_emit(frame_ax * 0.625f, frame_ay * 0.625f, 0.625f, 0.625f, fw, vis_h());
        else
            prims_emit(0, pic_y0(), 640.0f / fw, (pic_y1() - pic_y0()) / vis_h(),
                       fw, vis_h());
        if (fps_shown && !DcOverlay_Shown())
            DcOverlay_Counter(fps > 99 ? 99 : fps, hud_room);
        DcOverlay_Draw(); // last in the presorted TR list: over the game's primitives
        pvr_list_finish();
    }
    prims_shown = 1;
    pvr_scene_finish();
    uint64_t t4 = now_us();
    dg_us[3] += (unsigned)(t4 - t3);
    // the title is 24bpp too, but not a movie
    DcOverlay_Frame(disp_24 && movie_vbl && vblanks - movie_vbl < 30, audio_on, &(DcFrameCost){
        .wait = (unsigned)(t1 - t0), .upload = (unsigned)(t2 - t1), .atlas = (unsigned)(t3 - t2),
        .draw = (unsigned)(t4 - t3), .idle = idle_us, .pixels = frame_px});
    idle_us = frame_px = 0;
    STAT(st.t_emit += now_us() - t3; if (++st.presents >= 120) stats_print());
}

// Dreamcast-only: the room for the counter and for DcOverlay; -1 hides it.
void Psyz_DcSetRoom(int room) {
    if (hud_room != room)
        DcOverlay_Room(room);
    need_present |= hud_room != room;
    hud_room = room;
}

// Dreamcast-only boot probe called from the game's dc_main.c.
void Psyz_DcDebugColor(float r, float g, float b) {
    debug_r = r;
    debug_g = g;
    debug_b = b;
    need_present = 1;
    present_debug_frame();
    vid_waitvbl();
}

// Dreamcast-only, from Boot_FinishFrame: the game pauses by darkening the frame
// buffer it stopped redrawing. Primitives never reach that buffer here, so the
// recorded frame stays, and what follows is drawn over it instead of replacing it.
void Psyz_DcHoldFrame(int on) {
    Psyz_GpuFlushQueued();
    hold_frame = on;
    if (on)
        prims_shown = 0;
}

int Psyz_VideoVSync(int mode) {
    gpu_init();
    if (mode < 0) {
        return (int)vblanks;
    }
    if (mode == 0) {
        unsigned start = vblanks;
        last_vsync_vbl = start;
        Psyz_GpuFlushQueued(); // queued OT packets belong to this frame
        pad_poll();
        if (need_present)
            present_debug_frame();
        else
            STAT(st.skipped++);
        static unsigned trace_vbl;
        if (start_tracing && (start == start_vbl || start - trace_vbl >= 30)) {
            trace_vbl = start;
            printf("dc: start+%u vbl: presents %u, prims %d, disp %d,%d %dx%d 24bpp %d "
                   "lines %d+%d, view %d\n", start - start_vbl, hud_frames - start_presents,
                   nprims, disp_x, disp_y, disp_w, disp_h, disp_24, disp_top, disp_lines,
                   vram_view);
            start_tracing = start - start_vbl < 300;
        }
        // The next blank, unless presenting already took past it. Sleep
        // rather than spin on the sync register: the audio thread mixes
        // meanwhile, and the vblank IRQ reschedules this thread at once.
        if (vblanks == start) {
            uint64_t t0 = now_us();
            int old = irq_disable();
            while (vblanks == start)
                genwait_wait((void*)&vblanks, "vblank", 50);
            irq_restore(old);
            idle_us += (unsigned)(now_us() - t0);
        } else
            STAT(st.late++);
    }
    return 0;
}

int Psyz_VideoSetVsyncMode(PsyzVsyncMode mode) {
    vsync_mode = mode;
    return 0;
}
PsyzVsyncMode Psyz_VideoGetVsyncMode(void) { return vsync_mode; }

int Psyz_VideoSetDitheringMode(PsyzDitherMode mode) {
    dither_mode = mode;
    return 0;
}
PsyzDitherMode Psyz_VideoGetDitheringMode(void) { return dither_mode; }

int Psyz_VideoSetAspectMode(PsyzAspectMode mode) {
    aspect_mode = mode;
    return 0;
}
PsyzAspectMode Psyz_VideoGetAspectMode(void) { return aspect_mode; }

PsyzSize Psyz_VideoGetDisplaySize(void) {
    PsyzSize s = {640, 480};
    return s;
}

void Psyz_GpuCopyInterpolationPacket(const void* from, const void* to) {
    (void)from;
    (void)to;
}

int Psyz_GpuGetExtraTextureBankCount(void) { return 0; }
int Psyz_GpuLoadExtraTexture(
    int bank, int x, int y, int w, int h, const unsigned short* pixels) {
    (void)bank;
    (void)x;
    (void)y;
    (void)w;
    (void)h;
    (void)pixels;
    return -1;
}
int Psyz_GpuClearExtraTextureBank(int bank) {
    (void)bank;
    return -1;
}

void Psyz_VideoSetDrawArea(PsyzRect rect) { (void)rect; }

int Psyz_VideoStats(PsyzVideoStats* stats) {
    if (!stats) {
        return -1;
    }
    memset(stats, 0, sizeof(*stats));
    stats->target_frame_time_us = 1000000.0 / 60.0;
    return 0;
}

unsigned char* Psyz_VideoAllocCapturedFrame(int* w, int* h) {
    (void)w;
    (void)h;
    return NULL;
}
unsigned char* Psyz_VideoAllocRenderedFrame(int* w, int* h) {
    if (w)
        *w = 0;
    if (h)
        *h = 0;
    return NULL;
}
unsigned char* Psyz_VideoAllocVramDump(int* w, int* h) {
    (void)w;
    (void)h;
    return NULL;
}

void Draw_Reset(void) {}
void Draw_DisplayEnable(unsigned int on) {
    if (start_tracing)
        printf("dc: start+%u vbl: display %s\n", vblanks - start_vbl, on ? "on" : "off");
}
void Draw_DisplayArea(unsigned int x, unsigned int y) {
    need_present |= disp_x != (int)x || disp_y != (int)y;
    disp_x = (int)x;
    disp_y = (int)y;
}
void Draw_DisplayHorizontalRange(unsigned int start, unsigned int end) {
    (void)start;
    (void)end;
}
void Draw_DisplayVerticalRange(unsigned int start, unsigned int end) {
    disp_top = start > 16 && start < 256 ? (int)start - 16 : 0;
    disp_lines = (int)end - (int)start;
    need_present = 1;
}
// The shown buffer and its double-buffer partner one display height away
// (the title shows y=240 only, the game draws into y=0 too), kept in y order
// so flipping between them keeps the same pair and needs no new decode.
// shortcut: assumes vertically stacked buffers, add the x partner if a scene
// double buffers side by side.
static void track_buf(void) {
    int py = disp_y >= disp_h ? disp_y - disp_h : disp_y + disp_h;
    int n = disp_h > 0 && py + disp_h <= DC_VRAM_H ? 2 : 1;
    int y0 = n == 2 && py < disp_y ? py : disp_y;
    int y1 = n == 2 && py > disp_y ? py : disp_y;
    if (nbuf == n && buf_x[0] == disp_x && buf_y[0] == y0 && buf_y[n - 1] == y1)
        return;
    buf_x[0] = buf_x[1] = disp_x;
    buf_y[0] = y0;
    buf_y[1] = y1;
    nbuf = n;
    dirty_add(&disp_d[0], 0, 0, DC_VRAM_W, DC_VRAM_H);
    dirty_add(&disp_d[1], 0, 0, DC_VRAM_W, DC_VRAM_H);
}
void Draw_SetDisplayMode(DisplayMode* mode) {
    static const short hres[4] = {256, 320, 512, 640};
    int w0 = disp_w, h0 = disp_h;
    disp_w = mode->horizontal_resolution_368 ? 368 : hres[mode->horizontal_resolution];
    disp_h = mode->vertical_resolution && mode->interlaced ? 480 : 240;
    if (start_tracing && (disp_w != w0 || disp_h != h0 || disp_24 != mode->rgb24))
        printf("dc: start+%u vbl: display mode %dx%d 24bpp %d\n", vblanks - start_vbl,
               disp_w, disp_h, mode->rgb24);
    // Sent with every flip: only a new size or depth decodes the buffers again.
    if (disp_w != w0 || disp_h != h0 || disp_24 != mode->rgb24)
        nbuf = 0;
    disp_24 = mode->rgb24;
    need_present = 1;
    track_buf();
}
void Draw_PutDispEnv(DISPENV* disp) {
    if (!disp)
        return;
    // Games call this every frame: track_buf only marks a new buffer pair dirty.
    if (disp_w != disp->disp.w || disp_h != disp->disp.h ||
        disp_24 != disp->isrgb24)
        dirty_add(&disp_d[0], 0, 0, DC_VRAM_W, DC_VRAM_H),
            dirty_add(&disp_d[1], 0, 0, DC_VRAM_W, DC_VRAM_H);
    need_present |= disp_x != disp->disp.x || disp_y != disp->disp.y;
    disp_x = disp->disp.x;
    disp_y = disp->disp.y;
    disp_w = disp->disp.w;
    disp_h = disp->disp.h;
    disp_24 = disp->isrgb24;
    track_buf();
}
void Draw_SetTexpageMode(ParamDrawTexpageMode* p) {
    cur_tpage = (uint16_t)(*(uint32_t*)p & 0x1FF);
}
void Draw_SetTextureWindow(unsigned int mask_x, unsigned int mask_y,
                           unsigned int off_x, unsigned int off_y) {
    cur_twin = (mask_x & 0x1F) | (mask_y & 0x1F) << 5 | (off_x & 0x1F) << 10 |
               (off_y & 0x1F) << 15;
}
void Draw_SetAreaStart(int x, int y) {
    area_x0 = x;
    area_y0 = y;
}
void Draw_SetAreaEnd(int x, int y) {
    area_x1 = x;
    area_y1 = y;
}
void Draw_SetOffset(int x, int y) {
    ofs_x = sext11(x);
    ofs_y = sext11(y);
}
void Draw_SetMask(int bit0, int bit1) {
    (void)bit0;
    (void)bit1;
}
static void vram_written(int x, int y, int w, int h) {
    need_present = 1;
    for (int i = 0; i < 2; i++) { // the part inside each backdrop
        int x0 = x > back[i].x0 ? x : back[i].x0, x1 = x + w < back[i].x1 ? x + w : back[i].x1;
        int y0 = y > back[i].y0 ? y : back[i].y0, y1 = y + h < back[i].y1 ? y + h : back[i].y1;
        if (x0 < x1 && y0 < y1) {
            dirty_add(&back[i].d, x0, y0, x1 - x0, y1 - y0);
            back[i].fill = 0;
        }
    }
    dirty_add(&disp_d[0], x, y, w, h);
    dirty_add(&disp_d[1], x, y, w, h);
}
void Draw_ClearImage(RECT* rect, u_char r, u_char g, u_char b) {
    vram_written(rect->x, rect->y, rect->w, rect->h);
    tex_invalidate(rect->x, rect->y, rect->w, rect->h);
    for (int i = 0; i < 2; i++)
        if (rect->x <= back[i].x0 && rect->x + rect->w >= back[i].x1 &&
            rect->y <= back[i].y0 && rect->y + rect->h >= back[i].y1)
            back[i].fill = 0xFF000000 | (r & 0xF8u) << 16 | (g & 0xF8u) << 8 | (b & 0xF8u);
}
void Draw_LoadImage(RECT* rect, u_long* p) {
    vram_written(rect->x, rect->y, rect->w, rect->h);
    tex_invalidate(rect->x, rect->y, rect->w, rect->h);
    (void)p;
}
// Read back from the VRAM copy: the game reads CLUTs to fade or rotate them
// and uploads the result, so leaving the buffer as it was uploaded garbage
// palettes (noise over battle backgrounds, flashing models).
// shortcut: areas primitives drew into read as their last upload, since
// primitives never reach the copy.
void Draw_StoreImage(RECT* rect, u_long* p) {
    const unsigned short* src = Psyz_GpuGetVramCopy(NULL);
    if (!src || !p || rect->x < 0 || rect->y < 0 || rect->w <= 0 || rect->h <= 0 ||
        rect->x + rect->w > DC_VRAM_W || rect->y + rect->h > DC_VRAM_H)
        return;
    unsigned short* d = (unsigned short*)p;
    for (int y = 0; y < rect->h; y++)
        memcpy(d + y * rect->w, src + (rect->y + y) * DC_VRAM_W + rect->x, rect->w * 2);
}
void Draw_MoveImage(RECT* rect, unsigned int x, unsigned int y) {
    vram_written((int)(short)x, (int)(short)y, rect->w, rect->h);
    tex_invalidate((int)(short)x, (int)(short)y, rect->w, rect->h);
}
// Returns the words used: the dispatcher continues with the next command
// (E1-E6 state included) after them.
int Draw_PushPrim(u_long* packets, int max_len) {
    int code = (int)(packets[0] >> 24) & 0xFF;
    int len = prim_len(packets, max_len, code);
    if (len > max_len)
        return max_len; // truncated packet
    if (code < 0x40)
        push_poly(packets, code);
    else if (code < 0x60)
        push_line(packets, len, code);
    else
        push_rect(packets, code);
    return len;
}
void Draw_ResetBuffer(void) {}
void Draw_FlushBuffer(void) {}
int Draw_ExequeSync(void) { return 0; }

// Desktop presentation features (interpolation, HD sprite atlases, widescreen,
// filtering, RGB24 backdrops): none exist on the PVR path, so all report "off".
int Psyz_GpuSetFrameInterpolation(int enabled) { (void)enabled; return 0; }
int Psyz_GpuGetFrameInterpolation(void) { return 0; }
int Psyz_GpuGetFrameInterpolationRequested(void) { return 0; }
void Psyz_GpuEnsureInterpolationBackgroundPair(const void* a, const void* b) { (void)a; (void)b; }
void Psyz_GpuRegisterInterpolationPair(const void* a, const void* b) { (void)a; (void)b; }
void Psyz_GpuRegisterInterpolationBackgroundPair(const void* a, const void* b) { (void)a; (void)b; }
void Psyz_GpuSetInterpolationCamera(int x, int y) { (void)x; (void)y; }
void Psyz_GpuEnsureInterpolationPair(const void* a, const void* b) { (void)a; (void)b; }
void Psyz_GpuResetInterpolation(void) {}
void Psyz_GpuClearInterpolationPackets(void) {}
void Psyz_GpuBeginInterpolationFrame(void) {}

int Psyz_GpuLoadSpriteAtlas(uint64_t key, const char* filename) { (void)key; (void)filename; return 0; }
int Psyz_GpuLoadSpriteAtlasPixels(uint64_t key, const void* rgba, int width, int height, int pitch) {
    (void)key; (void)rgba; (void)width; (void)height; (void)pitch;
    return 0;
}
void Psyz_GpuResetSpriteAtlases(void) {}
void Psyz_GpuSetSpriteAtlasesEnabled(int enabled) { (void)enabled; }
int Psyz_GpuGetSpriteAtlasesEnabled(void) { return 0; }
void Psyz_GpuSelectSpriteAtlas(uint64_t key, unsigned int cell) { (void)key; (void)cell; }
void Psyz_GpuSelectSpriteAtlasTile(uint64_t key, unsigned int cell, unsigned int u0, unsigned int v0) {
    (void)key; (void)cell; (void)u0; (void)v0;
}

int Psyz_VideoSetWidescreen(int enabled) { (void)enabled; return 0; }
int Psyz_VideoGetWidescreen(void) { return 0; }
void Psyz_VideoSetWidescreenPicture(int buffer_y, int left, int right) { (void)buffer_y; (void)left; (void)right; }
void Psyz_VideoSetWidescreenCentred(int enabled) { (void)enabled; }
void Psyz_VideoSetWidescreenPictureShifted(int buffer_y, int left, int right, float dx, float dy, int camera_x) {
    (void)buffer_y; (void)left; (void)right; (void)dx; (void)dy; (void)camera_x;
}
void Psyz_VideoSetWidescreenField(int enabled) { (void)enabled; }
int Psyz_VideoGetAntialiasing(void) { return 0; }
int Psyz_VideoGetModelFiltering(void) { return 0; }
int Psyz_VideoSetRgb24Backdrop(const char* filename, const unsigned char* reference,
                               int width, int height, int top, int bottom) {
    (void)filename; (void)reference; (void)width; (void)height; (void)top; (void)bottom;
    return 0;
}
void Psyz_GpuPrepareInterpolatedPresent(int next_y) { (void)next_y; }
int Psyz_VideoSetMovieFrame(int page_y, const char* filename) { (void)page_y; (void)filename; return 0; }

// Called from dc_audio.c's thread (it runs while the game thread is stuck):
// reports once when no VSync came for 3 s, e.g. a black screen after Start.
void Psyz_DcWatchdog(void) {
    static unsigned reported;
    unsigned since = vblanks - last_vsync_vbl;
    if (last_vsync_vbl && since >= 180 && reported != last_vsync_vbl) {
        reported = last_vsync_vbl;
        printf("dc: watchdog: no VSync for %u vblanks (frame %u room %d, start pressed "
               "%u vbl ago)\n", since, hud_frames, hud_room, start_vbl ? vblanks - start_vbl : 0);
    }
}
