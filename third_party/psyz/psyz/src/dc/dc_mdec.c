// MDEC for movies: the path through the emulated chip decoded to 24bpp slices,
// copied them twice and converted them again (~90 ms a frame). Here each
// macroblock goes from coefficients to RGB565 in the texture, one store queue
// burst a row. The IDCT is the MDEC's own matrix in floating point, within a
// level or two of libpress.c's integer one (tests/test_dc_mdec.c).
#include <string.h>
#include "dc_mdec.h"
#ifdef __DREAMCAST__
#include <arch/timer.h>
#include <dc/sq.h>
#define NOW_NS() timer_ns_gettime64()
#else
#define NOW_NS() 0ull
#endif

unsigned dc_mdec_idct_us, dc_mdec_store_us;

static const uint8_t zigzag[64] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};

// Half of an 8-point IDCT each: input j (frequencies 0 2 4 6, or 1 3 5 7) to
// output i (samples 0-3). Sample 7 - i is even[i] - odd[i].
// cos(k pi / 16) / 2, k = 1-7; frequency 0 is scaled as k = 4.
#define C1 0.49039264f
#define C2 0.46193977f
#define C3 0.41573481f
#define C4 0.35355339f
#define C5 0.27778512f
#define C6 0.19134172f
#define C7 0.09754516f
typedef float Half[4][4] __attribute__((aligned(32)));
static const Half even_half = {{C4, C4, C4, C4}, {C2, C6, -C6, -C2}, {C4, -C4, -C4, C4}, {C6, -C2, C2, -C6}};
static const Half odd_half = {{C1, C3, C5, C7}, {C3, -C7, -C1, -C5}, {C5, -C1, C7, C3}, {C7, -C5, C3, -C1}};

#ifdef __sh__
static inline void half_load(const Half m) { // into XMTRX
    __asm__ __volatile__("fschg\n\t"
                         "fmov @%0+, xd0\n\t"
                         "fmov @%0+, xd2\n\t"
                         "fmov @%0+, xd4\n\t"
                         "fmov @%0+, xd6\n\t"
                         "fmov @%0+, xd8\n\t"
                         "fmov @%0+, xd10\n\t"
                         "fmov @%0+, xd12\n\t"
                         "fmov @%0+, xd14\n\t"
                         "fschg"
                         : "+r"(m) : "m"(*(const Half*)m));
}
#define HALF(a, b, c, d)                                                              \
    do {                                                                              \
        register float r0 __asm__("fr0") = (a), r1 __asm__("fr1") = (b);              \
        register float r2 __asm__("fr2") = (c), r3 __asm__("fr3") = (d);              \
        __asm__("ftrv xmtrx, fv0" : "+f"(r0), "+f"(r1), "+f"(r2), "+f"(r3));          \
        (a) = r0, (b) = r1, (c) = r2, (d) = r3;                                       \
    } while (0)
#else
static const float (*half)[4];
static void half_load(const Half m) { half = m; }
#define HALF(a, b, c, d)                                                              \
    do {                                                                              \
        float in_[4] = {(a), (b), (c), (d)}, o_[4] = {0};                             \
        for (int j_ = 0; j_ < 4; j_++)                                                \
            for (int i_ = 0; i_ < 4; i_++)                                            \
                o_[i_] += half[j_][i_] * in_[j_];                                     \
        (a) = o_[0], (b) = o_[1], (c) = o_[2], (d) = o_[3];                           \
    } while (0)
#endif

#define BIAS 1024
#define SAMPLE(v) ((int)(v) & (2 * BIAS - 1))

// 64 coefficients (row = vertical frequency) to samples; columns: bit x set when
// column x holds any. XMTRX holds even_half before and after.
static void idct(float* c, unsigned columns, int* out) {
    float t[64] __attribute__((aligned(32))); // transposed: t[x * 8 + y]
    for (int x = 0; x < 8; x++) {
        float *q = &t[x * 8], *p = &c[x];
        if (!(columns >> x & 1)) {
            for (int i = 0; i < 8; i++)
                q[i] = 0;
            continue;
        }
        float a = p[0], b = p[16], d = p[32], e = p[48];
        HALF(a, b, d, e);
        q[0] = a, q[1] = b, q[2] = d, q[3] = e;
    }
    half_load(odd_half);
    for (int x = 0; x < 8; x++) {
        if (!(columns >> x & 1))
            continue;
        float *q = &t[x * 8], *p = &c[x];
        float a = p[8], b = p[24], d = p[40], e = p[56];
        HALF(a, b, d, e);
        q[7] = q[0] - a, q[0] += a;
        q[6] = q[1] - b, q[1] += b;
        q[5] = q[2] - d, q[2] += d;
        q[4] = q[3] - e, q[3] += e;
    }
    // second pass, across: the odd half waits in c while its matrix is loaded
    for (int y = 0; y < 8; y++) {
        const float* q = &t[y];
        float *p = &c[y * 4], a = q[8], b = q[24], d = q[40], e = q[56];
        HALF(a, b, d, e);
        p[0] = a, p[1] = b, p[2] = d, p[3] = e;
    }
    half_load(even_half);
    for (int y = 0; y < 8; y++, out += 8) {
        const float *q = &t[y], *p = &c[y * 4];
        float a = q[0], b = q[16], d = q[32], e = q[48];
        HALF(a, b, d, e);
        out[0] = SAMPLE(a + p[0]), out[7] = SAMPLE(a - p[0]);
        out[1] = SAMPLE(b + p[1]), out[6] = SAMPLE(b - p[1]);
        out[2] = SAMPLE(d + p[2]), out[5] = SAMPLE(d - p[2]);
        out[3] = SAMPLE(e + p[3]), out[4] = SAMPLE(e - p[3]);
    }
}

#define END_OF_BLOCK 0xFE00 // also the padding between blocks

// One block to samples biased by +1024, so they truncate like the table index
// they become. NULL at the end of the words.
static const uint16_t* block(const uint16_t* p, const uint16_t* end, const uint8_t* iq,
                             const float* quant, int* out) {
    while (p < end && *p == END_OF_BLOCK)
        p++;
    if (p >= end)
        return NULL;
    unsigned code = *p++;
    float dc = (float)((int)(code << 22) >> 22) * (float)iq[0];
    dc += 8 * (BIAS + 0.5f); // DC gain is 1/8
    if (p >= end)
        return NULL;
    if (*p == END_OF_BLOCK) { // flat
        int v = SAMPLE(dc * 0.125f);
        for (int i = 0; i < 64; i += 4)
            out[i] = out[i + 1] = out[i + 2] = out[i + 3] = v;
        return p + 1;
    }
    static float c[64] __attribute__((aligned(32)));
    memset(c, 0, sizeof(c));
    c[0] = dc;
    unsigned columns = 1, index = 0;
    for (;;) {
        if (p >= end)
            return NULL;
        code = *p++;
        index += (code >> 10) + 1;
        if (index >= 64)
            break;
        unsigned at = zigzag[index];
        c[at] = (float)((int)(code << 22) >> 22) * quant[index];
        columns |= 1u << (at & 7);
    }
    idct(c, columns, out);
    return p;
}

// Level + BIAS + chroma to its RGB565 field, clamped. Samples are masked to
// LEVELS, so with this margin no stream can reach outside the tables.
#define LEVELS (2 * BIAS)
#define MARGIN 1824 // 454 / 256 * BIAS
static uint16_t red[LEVELS + 2 * MARGIN], green[LEVELS + 2 * MARGIN], blue[LEVELS + 2 * MARGIN];
static void tables_init(void) {
    for (int i = 0; i < LEVELS + 2 * MARGIN; i++) {
        int v = i - MARGIN - BIAS + 128;
        v = v < 0 ? 0 : v > 255 ? 255 : v;
        red[i] = (uint16_t)(v >> 3 << 11);
        green[i] = (uint16_t)(v >> 2 << 5);
        blue[i] = (uint16_t)(v >> 3);
    }
}

static void store(int s[6][64], uint16_t* out, int stride) {
#ifdef __DREAMCAST__
    uint32_t* d = sq_lock(out);
#else
    uint32_t* d = (uint32_t*)out;
#endif
    const int *cr = s[0], *cb = s[1];
    // two rows at a time, a burst each: a 2x2 square shares its chroma
    uint32_t below[8];
    for (int y = 0; y < 16; y += 2, d += stride / 2) {
        const int* l = &s[2 + (y >> 3) * 2][(y & 7) * 8];
        for (int i = 0; i < 8; i++, l += 2) {
            if (i == 4)
                l += 64 - 8; // the block to the right
            const int r = *cr++ - BIAS, b = *cb++ - BIAS;
            const uint16_t* rt = &red[MARGIN + ((359 * r + 128) >> 8)];
            const uint16_t* gt = &green[MARGIN + ((-88 * b - 183 * r + 128) >> 8)];
            const uint16_t* bt = &blue[MARGIN + ((454 * b + 128) >> 8)];
#define PIXEL(v) ((uint32_t)(rt[v] | gt[v] | bt[v]))
            d[i] = PIXEL(l[0]) | PIXEL(l[1]) << 16;
            below[i] = PIXEL(l[8]) | PIXEL(l[9]) << 16;
        }
#ifdef __DREAMCAST__
        sq_flush(d);
#endif
        d += stride / 2;
        for (int i = 0; i < 8; i++)
            d[i] = below[i];
#ifdef __DREAMCAST__
        sq_flush(d);
#endif
    }
#ifdef __DREAMCAST__
    sq_unlock();
#endif
}

int DcMdec_Frame(const uint16_t* words, const uint8_t* iq_y, const uint8_t* iq_c, uint16_t* out,
                 int stride, int w, int h) {
    static int s[6][64];
    if (!red[LEVELS + 2 * MARGIN - 1])
        tables_init();
    const uint16_t* end = words + 2 + words[0] * 2; // header: payload in 32-bit words
    const uint16_t* p = words + 2;
    while (p < end && *p == END_OF_BLOCK)
        p++;
    if (p == end)
        return 0;
    // one quantizer scale a frame
    float qy[64], qc[64];
    const float scale = (float)(*p >> 10) * 0.125f;
    for (int i = 0; i < 64; i++) {
        qy[i] = (float)iq_y[i] * scale;
        qc[i] = (float)iq_c[i] * scale;
    }
    uint64_t idct_ns = 0, store_ns = 0;
    unsigned mb = 0;
    half_load(even_half);
    for (int x = 0; x < w; x += 16)
        for (int y = 0; y < h; y += 16, mb++) {
            const int timed = !(mb & 7);
            uint64_t t0 = timed ? NOW_NS() : 0;
            for (int b = 0; b < 6; b++)
                if (!(p = block(p, end, b < 2 ? iq_c : iq_y, b < 2 ? qc : qy, s[b])))
                    return 0;
            uint64_t t1 = timed ? NOW_NS() : 0;
            store(s, out + y * stride + x, stride);
            if (timed) {
                idct_ns += t1 - t0;
                store_ns += NOW_NS() - t1;
            }
        }
    unsigned n = (mb + 7) / 8;
    dc_mdec_idct_us = (unsigned)(idct_ns * mb / n / 1000);
    dc_mdec_store_us = (unsigned)(store_ns * mb / n / 1000);
    return 1;
}
