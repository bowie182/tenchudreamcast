/* The texture atlas of third_party/psyz/psyz/src/dc/dc_gpu.c, taken from there by the Makefile: whatever is drawn, written to the
 * VRAM and thrown away, each primitive finds its own texels in its place, and of
 * one that asks to be mixed the solid texels apart from the mixed ones; and a place that something else damages is healed */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)
#define STAT(x) do { } while (0)
#define DC_VRAM_W 1024
#define DC_VRAM_H 512
#define MAX_PRIMS 2048
typedef uint16_t *pvr_ptr_t;
typedef struct { int16_t x, y, u, v; uint32_t argb; } IVtx;
typedef struct { IVtx v[4]; uint16_t tpage, clut; uint8_t n, textured, semi, split, u0, v0, u1, v1; int16_t du, dv; } Prim;
typedef struct { int16_t cx0, cy0, cx1, cy1; uint32_t twin; int first; } PrimState;
static Prim prims[MAX_PRIMS + 1];
static PrimState prim_states[MAX_PRIMS + 1];
static uint16_t prim_z[MAX_PRIMS][4];
static uint8_t prim_mode[MAX_PRIMS];
enum { FLAT, SCENERY, SOLID, SEEN_THROUGH, DEPTH_SCENERY = 0x8000 };
static int nprims, nstates;
static unsigned hud_frames, atl_resets, atl_drops, atl_new, atl_refill;
static unsigned short vram[DC_VRAM_W * DC_VRAM_H];
static unsigned short *Psyz_GpuGetVramCopy(int *size) { (void)size; return vram; }
#include "atlas.inc"

static uint16_t Texel(const Prim *p, int u, int v) {
    int b = tp_bpp(p->tpage), px = (p->tpage & 15) * 64, py = (p->tpage >> 4 & 1) * 256, cx = (p->clut & 63) * 16, cy = p->clut >> 6;
    unsigned word = vram[(py + v) * DC_VRAM_W + (px + (u >> (2 - b)) & 1023)];
    return vram[cy * DC_VRAM_W + (b ? cx + (word >> (u & 1) * 8 & 255) & 1023 : cx + (word >> (u & 3) * 4 & 15))];
}
/* As the PVR takes it: the highest bit is whether it is drawn */
static uint16_t Drawn(uint16_t c) { return c ? 0x8000 | (c & 31) << 10 | (c & 0x3E0) | (c >> 10 & 31) : 0; }
static uint16_t Wanted(const Prim *p, int u, int v) {
    uint16_t c = Texel(p, u, v);
    return p->split && !(c >> 15) ? 0 : Drawn(c);
}
/* The rows of palettes are solid, mixed, or both */
static uint16_t Colour(int row) { int c = rand() & 0xFFFF; return row % 5 == 0 && c % 16 == 0 ? 0 : row % 3 == 0 ? c & 0x7FFF : row % 3 == 1 ? c | 0x8000 : c; }
static void Write(int x, int y, int w, int h) {
    tex_invalidate(x, y, w, h);
    for (int i = 0; i < w * h; i++) vram[(y + i / w) * DC_VRAM_W + x + i % w] = h > 1 ? rand() : Colour(y);
}
static void Add(int tpage, int clut, int u, int v, int w, int h) {
    Prim *p = &prims[nprims++];
    *p = (Prim){.n = 4, .textured = 1, .tpage = tpage, .clut = clut, .u0 = u, .v0 = v, .u1 = u + w > 255 ? 255 : u + w, .v1 = v + h > 255 ? 255 : v + h};
}

int main(void) {
    for (int seed = 0; seed < 8; seed++) {
        unsigned long texels = 0, kinds[3] = {0}, whole[2] = {0};
        srand(seed);
        for (int i = 0; i < DC_VRAM_W * DC_VRAM_H; i++) vram[i] = i / DC_VRAM_W < 448 ? rand() : Colour(i / DC_VRAM_W);
        atlas_h = seed & 1 ? 512 : 1024;
        atlas = calloc(ATLAS_W * atlas_h, 2);
        atl_resets = atl_reused = atl_drops = 0;
        atlas_clear();
        static int asked[MAX_PRIMS];
        for (int frame = 0, place = 0; frame < 300; frame++) {
            hud_frames++;
            nprims = nstates = 0;
            nstates = 1;
            if (frame % 90 == 0) place = rand(); /* the player goes somewhere else */
            for (int i = 0; i < 300 + 20 * seed; i++) {
                unsigned at = (place + (i + frame / 3) * 7919u) * 2654435761u; /* what is seen changes little by little */
                int w = 8 << (at >> 4 & 3), h = 8 << (at >> 6 & 3);
                Add((at >> 9 & 1) << 4 | (at >> 10 & 15) | (at >> 14 & 1) << 7, 6 + (at >> 20 & 7) | (448 + (at >> 15 & 31)) << 6, at >> 24 & 0xF8, at >> 17 & 0xF8, w - 1, h - 1);
                prims[nprims - 1].semi = (at >> 5) * 7 % 5;
                for (int k = 0; k < 4; k++) prims[nprims - 1].v[k].argb = 0x40808080;
                asked[nprims - 1] = prims[nprims - 1].semi;
                prim_z[nprims - 1][0] = i % 3 == 0 ? 0 : i % 3 == 1 ? 500 : 500 | DEPTH_SCENERY;
            }
            Add(6, 481 << 6 | 22, 0, 0, 28, 80); /* the bar of life, the last one */
            Add(16 | 5, 480 << 6 | 22, 152, 136, 28, 80);
            Write(704, 320, 32, 32); /* the water */
            Write(736, 256, 32, 32);
            if (frame % 7 == 0) Write((22 + rand() % 3) * 16, 448 + rand() % 40, 16, 1);
            prims_prepare();
            CHECK(atl_drops == 0 || seed & 1);
            for (int i = 0; i < nprims; i++) {
                const Prim *p = &prims[i];
                if (!p->n) continue;
                int solid = 0, mixed = 0;
                if (i < nprims - 2 && !asked[i] && frame % 6 == 0) { /* whoever leaves its depth has no holes */
                    int holes = 0;
                    for (int v = p->v0; v <= p->v1; v++) for (int u = p->u0; u <= p->u1; u++) holes |= !Texel(p, u, v);
                    CHECK(prim_mode[i] == (!prim_z[i][0] ? FLAT : holes ? SEEN_THROUGH : prim_z[i][0] == 500 ? SOLID : SCENERY));
                    whole[holes]++;
                }
                if (i < nprims - 2 && asked[i] && frame % 6 == 0) {
                    for (int v = p->v0; v <= p->v1; v++) for (int u = p->u0; u <= p->u1; u++) {
                        uint16_t c = Texel(p, u, v);
                        solid |= c && !(c >> 15), mixed |= c >> 15;
                        if (p->split) CHECK(atlas[(v + splits[p->split][1]) * ATLAS_W + u + splits[p->split][0]] == (c >> 15 ? 0 : Drawn(c)));
                    }
                    CHECK(p->semi == (mixed ? asked[i] : 0) && (p->split != 0) == (solid && mixed));
                    CHECK(p->v[3].argb >> 24 == (mixed ? 0x40 : 0xFF));
                    kinds[solid + 2 * mixed - (solid | mixed)]++;
                }
                for (int v = p->v0; v <= p->v1; v += 1 + (i < nprims - 2) * 3) for (int u = p->u0; u <= p->u1; u += 1 + (i < nprims - 2) * 3, texels++)
                    if (atlas[(v + p->dv) * ATLAS_W + u + p->du] != Wanted(p, u, v)) {
                        printf("atlas: seed %d, frame %d, primitive %d of %d, %d x %d at %d %d: texel %d %d is not its own\n", seed, frame, i, nprims, p->u1 - p->u0 + 1, p->v1 - p->v0 + 1, p->u0 + p->du, p->v0 + p->dv, u, v);
                        exit(1);
                    }
            }
        }
        for (int i = 0; i < ATLAS_W * atlas_h; i++) atlas[i] = 0;
        unsigned before = Psyz_DcRepaired;
        int left = 1, frames = 0;
        for (; left && frames < 400; frames++) {
            hud_frames++;
            prims_prepare();
            left = 0;
            for (int i = nprims - 2; i < nprims; i++)
                for (int v = prims[i].v0; v <= prims[i].v1 && prims[i].n; v++) for (int u = prims[i].u0; u <= prims[i].u1; u++)
                    left += atlas[(v + prims[i].dv) * ATLAS_W + u + prims[i].du] != Wanted(&prims[i], u, v);
        }
        CHECK(!left && (seed & 1 || Psyz_DcRepaired > before));
        printf("atlas: the bar is back %d frames after losing all of it\n", frames);
        free(atlas);
        printf("atlas: that ask to be mixed, %lu solid, %lu mixed and %lu of both\n", kinds[0], kinds[1], kinds[2]);
        CHECK(kinds[0] && kinds[1] && kinds[2] && whole[0] && whole[1]);
        printf("atlas: %lu texels, %u places reused, %u times full, %u dropped\n", texels, atl_reused, atl_resets, atl_drops);
    }
    return 0;
}
