// FPS and ms per frame of every room without audio (AOFF) and with it (AON),
// the difference, and a note, all measured in this session. Tenchu: a room is a
// square of the map (main.c). The figures of another game that this file came
// with, shown in grey as a reference, are gone.
#include <dc/pvr.h>
#include <arch/timer.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "dc_overlay.h"
#include "dc_mdec.h"

extern unsigned Psyz_DcRepaired; // dc_gpu.c
const int* Psyz_DcAudioStats(void); // dc_audio.c: [0] audio thread, % of the CPU

#define SETTLE_US 2000000 // skipped after entering a room or toggling audio
#define MIN_US 3000000    // shown as measured from here on
#define PAGE_ROWS 19

typedef struct {
    unsigned frames;
    uint64_t us;
    int lowest, highest; // FPS of one-second windows
} Side;
typedef struct {
    short room;
    Side side[2];                  // audio off, on
    uint64_t cost[6];              // DcFrameCost, summed over both sides
    unsigned audio_pct, audio_n;
} Room;

static Room rooms[64];
static int nrooms;
static Room* now;     // the room being measured
static int now_audio, last_room = -1;
static uint64_t settle_until, last_us, window_us;
static unsigned window_frames;
static int live_fps10; // the last one-second window
static int view;       // 0 off, 1 this room, then the table's pages, then costs

static int table_pages(void) { return (nrooms + PAGE_ROWS - 1) / PAGE_ROWS; }
static int views(void) { return 1 + 2 * table_pages(); }
int DcOverlay_Shown(void) { return view; }
void DcOverlay_Next(void) {
    view = view < views() ? view + 1 : 0;
    settle_until = timer_us_gettime64() + SETTLE_US / 4;
    window_us = window_frames = 0;
}

static Room* find(int room) {
    for (int i = 0; i < nrooms; i++)
        if (rooms[i].room == room)
            return &rooms[i];
    if (room < 0 || nrooms == 64)
        return NULL;
    rooms[nrooms].room = (short)room;
    return &rooms[nrooms++];
}

// FPS x10: 1 measured, -1 nothing yet.
static int fps10(const Room* r, int audio, int* fps) {
    const Side* s = &r->side[audio];
    if (s->us >= MIN_US) {
        *fps = (int)(s->frames * 10000000ull / s->us);
        return 1;
    }
    *fps = 0;
    return -1;
}
static int ms10(int fps) { return fps ? 100000 / fps : 0; }

static const char* note(const Room* r) {
    int off, on, a = fps10(r, 0, &off), b = fps10(r, 1, &on);
    if (a < 0 && b < 0)
        return "SIN DATOS";
    if (a < 0 || b < 0)
        return a < 0 ? "FALTA AOFF" : "FALTA AON";
    // movies are 15 FPS at most
    return off < (r->room == DC_ROOM_FMV ? 140 : 200) ? "ESCENA LENTA" : off - on >= 30 ? "AUDIO PESA" : "OK";
}

static void leave(void) {
    if (!now || (now->side[0].us < MIN_US && now->side[1].us < MIN_US))
        return;
    int off, on, a = fps10(now, 0, &off), b = fps10(now, 1, &on);
    static const char* const from[3] = {" (nothing yet)", "", ""};
    printf("dc: room %d: AOFF %d.%d fps%s, AON %d.%d fps%s, %s\n", now->room, off / 10, off % 10,
           from[a + 1], on / 10, on % 10, from[b + 1], note(now));
}

static void enter(int room) {
    if (now && now->room == room)
        return;
    leave();
    now = find(room);
    settle_until = timer_us_gettime64() + SETTLE_US;
    window_us = window_frames = 0;
}

void DcOverlay_Room(int room) { enter(last_room = room); }

// Movies: disc read, bit stream, IDCT, colour + store, summed; frames dropped.
static uint64_t movie_us[4];
static unsigned movie_frames, movie_skipped;
void Psyz_DcMovieCost(unsigned read_us, unsigned vlc_us, unsigned skipped) {
    const unsigned c[4] = {read_us, vlc_us, dc_mdec_idct_us, dc_mdec_store_us};
    for (int i = 0; i < 4; i++)
        movie_us[i] += c[i];
    movie_frames++;
    movie_skipped += skipped;
#ifdef DC_WARP
    static uint64_t since;
    static unsigned n, sum[4];
    for (int i = 0; i < 4; i++)
        sum[i] += c[i];
    if (++n == 30) {
        uint64_t t = timer_us_gettime64();
        printf("dc: fmv 30 frames in %u ms, us each: read %u vlc %u idct %u store %u, %u dropped so far\n",
               (unsigned)((t - since) / 1000), sum[0] / n, sum[1] / n, sum[2] / n, sum[3] / n,
               movie_skipped);
        since = t;
        memset(sum, 0, sizeof(sum));
        n = 0;
    }
#endif
}

void DcOverlay_Frame(int movie, int audio_on, const DcFrameCost* cost) {
    uint64_t t = timer_us_gettime64(), us = t - last_us;
    last_us = t;
    enter(movie ? DC_ROOM_FMV : last_room);
    if (audio_on != now_audio) {
        now_audio = audio_on;
        settle_until = t + SETTLE_US;
        window_us = window_frames = 0;
    }
    // the tables cost time to draw, and a second without frames is a load
    if (!now || t < settle_until || view > 1 || us > 1000000)
        return;
    Side* s = &now->side[audio_on];
    s->frames++;
    s->us += us;
    window_frames++;
    window_us += us;
    const unsigned c[6] = {cost->upload, cost->atlas, cost->draw, cost->wait, cost->idle, cost->pixels};
    for (int i = 0; i < 6; i++)
        now->cost[i] += c[i];
#ifdef DC_WARP
    static unsigned sum[6];
    for (int i = 0; i < 6; i++)
        sum[i] += c[i];
    if (window_us >= 1000000) {
        unsigned n = window_frames, busy = (unsigned)window_us;
        for (int i = 0; i < 5; i++)
            busy -= sum[i] < busy ? sum[i] : busy;
        printf("dc: cost room %d: %u frames in %u ms, us each: game %u upload %u atlas %u draw %u "
               "wait %u idle %u\n", now->room, n, (unsigned)window_us / 1000, busy / n,
               sum[0] / n, sum[1] / n, sum[2] / n, sum[3] / n, sum[4] / n);
        memset(sum, 0, sizeof(sum));
    }
#endif
    if (window_us < 1000000)
        return;
    live_fps10 = (int)(window_frames * 10000000ull / window_us);
    if (!s->lowest || live_fps10 < s->lowest)
        s->lowest = live_fps10;
    if (live_fps10 > s->highest)
        s->highest = live_fps10;
    if (audio_on) {
        now->audio_pct += (unsigned)Psyz_DcAudioStats()[0];
        now->audio_n++;
    }
    window_us = window_frames = 0;
}

// ===== Drawing: 12x16 pixel characters, 53 to a line =====
// 5x7 font, ASCII 32-95, a byte a column, top bit lowest.
static const unsigned char font[64][5] = {
    {0}, {0, 0, 0x5F}, {0, 7, 0, 7}, {0x14, 0x7F, 0x14, 0x7F, 0x14}, {0x24, 0x2A, 0x7F, 0x2A, 0x12},
    {0x23, 0x13, 8, 0x64, 0x62}, {0x36, 0x49, 0x56, 0x20, 0x50}, {0, 8, 7, 3}, {0, 0x1C, 0x22, 0x41},
    {0, 0x41, 0x22, 0x1C}, {0x2A, 0x1C, 0x7F, 0x1C, 0x2A}, {8, 8, 0x3E, 8, 8}, {0, 0x40, 0x30},
    {8, 8, 8, 8, 8}, {0, 0, 0x60, 0x60}, {0x20, 0x10, 8, 4, 2},
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0, 0x42, 0x7F, 0x40}, {0x72, 0x49, 0x49, 0x49, 0x46},
    {0x21, 0x41, 0x49, 0x4D, 0x33}, {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3C, 0x4A, 0x49, 0x49, 0x31}, {0x41, 0x21, 0x11, 9, 7}, {0x36, 0x49, 0x49, 0x49, 0x36},
    {0x46, 0x49, 0x49, 0x29, 0x1E}, {0, 0, 0x14}, {0, 0x40, 0x34}, {0, 8, 0x14, 0x22, 0x41},
    {0x14, 0x14, 0x14, 0x14, 0x14}, {0, 0x41, 0x22, 0x14, 8}, {2, 1, 0x59, 9, 6},
    {0x3E, 0x41, 0x5D, 0x59, 0x4E}, {0x7C, 0x12, 0x11, 0x12, 0x7C}, {0x7F, 0x49, 0x49, 0x49, 0x36},
    {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7F, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x49, 0x49, 0x49, 0x41},
    {0x7F, 9, 9, 9, 1}, {0x3E, 0x41, 0x41, 0x51, 0x73}, {0x7F, 8, 8, 8, 0x7F}, {0, 0x41, 0x7F, 0x41},
    {0x20, 0x40, 0x41, 0x3F, 1}, {0x7F, 8, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
    {0x7F, 2, 0x1C, 2, 0x7F}, {0x7F, 4, 8, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
    {0x7F, 9, 9, 9, 6}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 9, 0x19, 0x29, 0x46},
    {0x26, 0x49, 0x49, 0x49, 0x32}, {3, 1, 0x7F, 1, 3}, {0x3F, 0x40, 0x40, 0x40, 0x3F},
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 8, 0x14, 0x63},
    {3, 4, 0x78, 4, 3}, {0x61, 0x59, 0x49, 0x4D, 0x43}};
#define FONT_W 128 // 16 cells of 8x8 a row, 4 rows
#define FONT_H 32
#define CW 115 // tenths
#define CH 17
enum { WHITE = 0xFFFFFFFF, GREY = 0xFFA0A0A0, YELLOW = 0xFFFFFF00, GREEN = 0xFF40FF40,
       CYAN = 0xFF60FFFF, RED = 0xFFFF7060 };
static pvr_ptr_t font_tex;

void DcOverlay_Init(void) {
    font_tex = pvr_mem_malloc(FONT_W * FONT_H * 2);
    if (!font_tex)
        return;
    static uint16_t px[FONT_W * FONT_H] __attribute__((aligned(32)));
    for (int c = 0; c < 64; c++)
        for (int x = 0; x < 5; x++)
            for (int y = 0; y < 7; y++)
                if (font[c][x] >> y & 1)
                    px[(c / 16 * 8 + y) * FONT_W + c % 16 * 8 + x] = 0xFFFF;
    pvr_txr_load(px, font_tex, sizeof(px));
}

static void quad(float x0, float y0, float x1, float y1, uint32_t argb, float u0, float v0,
                 float u1, float v1) {
    pvr_vertex_t v = {.flags = PVR_CMD_VERTEX, .z = 110, .argb = argb};
    v.x = x0, v.y = y0, v.u = u0, v.v = v0;
    pvr_prim(&v, sizeof(v));
    v.x = x1, v.u = u1;
    pvr_prim(&v, sizeof(v));
    v.x = x0, v.y = y1, v.u = u0, v.v = v1;
    pvr_prim(&v, sizeof(v));
    v.flags = PVR_CMD_VERTEX_EOL;
    v.x = x1, v.u = u1;
    pvr_prim(&v, sizeof(v));
}

static void letters(void) {
    pvr_poly_cxt_t cxt;
    pvr_poly_hdr_t hdr;
    pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, PVR_TXRFMT_ARGB1555 | PVR_TXRFMT_NONTWIDDLED,
                     FONT_W, FONT_H, font_tex, PVR_FILTER_NONE);
    cxt.gen.culling = PVR_CULLING_NONE;
    cxt.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    pvr_poly_compile(&hdr, &cxt);
    pvr_prim(&hdr, sizeof(hdr));
}

static void panel(int rows) {
    pvr_poly_cxt_t cxt;
    pvr_poly_hdr_t hdr;
    pvr_poly_cxt_col(&cxt, PVR_LIST_TR_POLY);
    cxt.gen.culling = PVR_CULLING_NONE;
    cxt.depth.comparison = PVR_DEPTHCMP_ALWAYS;
    pvr_poly_compile(&hdr, &cxt);
    pvr_prim(&hdr, sizeof(hdr));
    quad(0, 0, 640, rows * CH + 18, view > 1 ? 0xE8000000 : 0xB0000000, 0, 0, 0, 0);
    letters();
}

static void __attribute__((format(printf, 4, 5)))
text(int col, int row, uint32_t argb, const char* fmt, ...) {
    char s[64];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s, sizeof(s), fmt, ap);
    va_end(ap);
    for (int i = 0; s[i] && col + i < 53; i++) {
        int c = s[i] - 32;
        if (c <= 0 || c > 63)
            continue;
        float x = 14 + (col + i) * CW / 10, y = 14 + row * CH; // clear of the TV's overscan
        float u = c % 16 * 8 / (float)FONT_W, v = c / 16 * 8 / (float)FONT_H;
        quad(x, y, x + 12, y + 16, argb, u, v, u + 6.0f / FONT_W, v + 8.0f / FONT_H);
    }
}

// In the upper right corner, plain.
void DcOverlay_Counter(unsigned fps, int room) {
    if (!font_tex)
        return;
    letters();
    if (room < 0)
        text(47, 0, WHITE, "FPS %u", fps);
    else
        text(38, 0, WHITE, "FPS %2u ROOM %3d", fps, room);
}

static void room_name(const Room* r, int col, int row, uint32_t argb) {
    if (r->room == DC_ROOM_FMV)
        text(col, row, argb, "FMV");
    else
        text(col, row, argb, "%3d", r->room);
}

// AOFF, AON and their difference, from col on: 34 characters.
static void values(const Room* r, int col, int row) {
    int off, on, a = fps10(r, 0, &off), b = fps10(r, 1, &on);
    if (a >= 0)
        text(col, row, a ? GREEN : GREY, "%2d.%d %4d", off / 10, off % 10, (ms10(off) + 5) / 10);
    else
        text(col, row, GREY, "  --   --");
    if (b >= 0)
        text(col + 11, row, b ? YELLOW : GREY, "%2d.%d %4d", on / 10, on % 10, (ms10(on) + 5) / 10);
    else
        text(col + 11, row, GREY, "  --   --");
    if (a < 0 || b < 0 || !off)
        return;
    int d = on - off, ad = d < 0 ? -d : d;
    text(col + 21, row, a && b ? (d <= -30 ? RED : WHITE) : GREY, "%c%2d.%d %+4d %+4d%%",
         d < 0 ? '-' : '+', ad / 10, ad % 10, (ms10(on) - ms10(off)) / 10, d * 100 / off);
}

static void movie_line(int row) {
    unsigned t[4];
    for (int i = 0; i < 4; i++)
        t[i] = (unsigned)(movie_us[i] / movie_frames / 100);
    text(0, row, YELLOW, "FMV LECT %u.%u VLC %u.%u IDCT %u.%u COLOR %u.%u SALTOS %u", t[0] / 10, t[0] % 10,
         t[1] / 10, t[1] % 10, t[2] / 10, t[2] % 10, t[3] / 10, t[3] % 10, movie_skipped);
}

static void draw_room(void) {
    panel(4);
    if (!now) {
        text(0, 0, WHITE, "SIN ROOM");
        return;
    }
    text(0, 0, CYAN, "ROOM");
    room_name(now, 5, 0, CYAN);
    text(10, 0, now_audio ? YELLOW : GREEN, "AUDIO %s", now_audio ? "ON" : "OFF");
    text(21, 0, WHITE, "%2d.%d FPS %3d MS", live_fps10 / 10, live_fps10 % 10,
         ms10(live_fps10) / 10);
    const Side* s = &now->side[now_audio];
    if (s->us < MIN_US)
        text(38, 0, GREY, "MIDIENDO...");
    else
        text(38, 0, GREY, "MIN %d MAX %d", (s->lowest + 5) / 10, (s->highest + 5) / 10);
    text(0, 1, CYAN, "AOFF FPS MS  AON FPS MS   DIF FPS  MS    %%");
    values(now, 4, 2);
    if (now->room == DC_ROOM_FMV && movie_frames) {
        movie_line(3);
        return;
    }
    text(0, 3, strstr(note(now), "PRIO") ? RED : WHITE, "%s", note(now));
    text(17, 3, GREY, "L+R+ARR+Y: TABLA   TEXTURAS REPARADAS %u", Psyz_DcRepaired);
}

static void draw_table(int page, int costs) {
    panel(PAGE_ROWS + 5);
    text(0, 0, YELLOW, "POR ROOM  %s  PAG %d/%d", costs ? "COSTO MS POR CUADRO" : "AOFF VS AON",
         view - 1, views() - 1);
    if (costs) {
        text(0, 1, CYAN, "ROOM JUEGO VRAM TEXTU DIBUJ CHIP LIBRE  KPX AUDIO");
    } else {
        text(0, 1, CYAN, "     ---AOFF---  --AON---  ---DIFERENCIA---");
        text(0, 2, CYAN, "ROOM FPS    MS FPS    MS   FPS   MS    %% NOTA");
    }
    for (int i = page * PAGE_ROWS, row = 3; i < nrooms && row < 3 + PAGE_ROWS; i++, row++) {
        const Room* r = &rooms[i];
        room_name(r, 0, row, r == now ? CYAN : WHITE);
        if (!costs) {
            values(r, 4, row);
            text(41, row, strstr(note(r), "PRIO") ? RED : GREY, "%.12s", note(r));
            continue;
        }
        unsigned n = r->side[0].frames + r->side[1].frames;
        uint64_t us = r->side[0].us + r->side[1].us;
        if (us < MIN_US || !n) {
            text(5, row, GREY, "SIN DATOS: MENOS DE 3 S EN LA ROOM");
            continue;
        }
        unsigned c[6], game = (unsigned)(us / n);
        for (int k = 0; k < 6; k++) {
            c[k] = (unsigned)(r->cost[k] / n);
            if (k < 5)
                game = game > c[k] ? game - c[k] : 0;
        }
        static const char col[5] = {11, 16, 22, 27, 33};
        text(5, row, WHITE, "%3u.%u", game / 1000, game / 100 % 10);
        for (int k = 0; k < 5; k++) // red: over 5 ms of avoidable-looking work
            text(col[k] - (k > 0), row, k < 2 && c[k] > 5000 ? RED : WHITE, "%2u.%u", c[k] / 1000,
                 c[k] / 100 % 10);
        text(38, row, WHITE, "%4u", c[5] / 1000);
        if (r->audio_n)
            text(44, row, YELLOW, "%3u%%", r->audio_pct / r->audio_n);
    }
    if (costs && movie_frames)
        movie_line(PAGE_ROWS + 3);
    else
        text(0, PAGE_ROWS + 3, GREY, costs ? "VRAM: SUBIDA DE IMAGEN  KPX: MILES DE PIXELES"
                                           : "SOLO LO MEDIDO DESDE QUE SE ENCENDIO");
    text(0, PAGE_ROWS + 4, GREY, "MEDICION EN PAUSA CON LA TABLA ABIERTA  L+R+ARR+Y: SIGUE");
}

void DcOverlay_Draw(void) {
    if (!font_tex || !view)
        return;
    int pages = table_pages();
    if (view == 1)
        draw_room();
    else if (view < 2 + pages)
        draw_table(view - 2, 0);
    else
        draw_table(view - 2 - pages, 1);
}
