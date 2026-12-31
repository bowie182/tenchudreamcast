// PS1 reverb as an AICA DSP program (no SH4 time). The PS1 runs it at 22050 Hz,
// the DSP at 44100, so every delay is doubled: same equations, same decay.
// Kept free of KOS so tests/test_aica_dsp.c can run it on the host.
#ifndef DC_AICA_DSP_H
#define DC_AICA_DSP_H
#include <stdint.h>
#include <string.h>

typedef struct {
    uint16_t mpro[128][4];
    uint16_t coef[128], madrs[64];
} AicaDsp;

// Voices reach the DSP 12 dB down: its input sum has no overflow protection.
// The two x2 shifts below give it back, saturating as the PS1 does.
#define AICA_DSP_SEND 0xB
// 0 in the ring's floating point format (0x0000 is half of full scale).
#define AICA_DSP_ZERO 0x6000

enum { SH_X1 = 0, SH_X2 = 1 << 4, BSEL = 1, ZERO = 2, EWT = 1 << 12, MRD = 1 << 13, MWT = 1 << 14 };
enum { XSEL = 1 << 15, YCOEF = 1 << 13, IWT = 1 << 6 };
#define RD_TEMP(a) ((a) << 9)
#define WR_TEMP(a) (1 << 8 | (a) << 1)
#define RD_IN(a) ((a) << 7)
#define DSP_MIXS 0x20

static uint16_t dsp_q15(int v) {
    return (uint16_t)((v > 32767 ? 32767 : v < -32768 ? -32768 : v) & 0xFFF8);
}

typedef struct {
    AicaDsp* d;
    int s;
} DspAsm;

// One step: ACC = X * coef + B. in >= 0 selects INPUTS as X, else TEMP[temp].
// Whatever the step also stores (TEMP, memory, EFREG) is the previous ACC.
static uint16_t* dsp_mac(DspAsm* a, int in, int temp, int coef, int b) {
    uint16_t* m = a->d->mpro[a->s];
    m[0] |= RD_TEMP(temp);
    m[1] |= YCOEF | (in >= 0 ? XSEL | RD_IN(in) : 0);
    m[2] |= b;
    a->d->coef[a->s++] = dsp_q15(coef);
    return m;
}
// Keeps ACC until the next step is odd: memory is only written on those.
static void dsp_to_odd(DspAsm* a) {
    if (!(a->s & 1))
        dsp_mac(a, -1, 0, 0, BSEL);
}

// Offsets as in the SPU registers (8 byte units; 4 samples, so 8 of ours).
typedef struct {
    int vLIN[2], vIIR, vWALL, vCOMB[4], vAPF[2], vOUT[2];
    uint16_t dAPF[2], mSAME[2], dSAME[2], mDIFF[2], dDIFF[2], mCOMB[4][2], mAPF[2][2];
} SpuReverb;

static void aica_dsp_reverb(AicaDsp* d, const SpuReverb* r) {
    memset(d, 0, sizeof(*d));
    // the ring is read at MADRS + counter, and the counter goes down: a lower
    // SPU offset (older data) is a higher address here
#define AT(ofs, extra) (uint16_t)(-((int)(ofs) * 8) + (extra))
    enum { SAME, SAMEP, DIFF, DIFFP, C1, C2, C3, C4, F1, F2, NREAD };
    enum { W_SAME = 2 * NREAD, W_DIFF, W_A1, W_A2, NADDR = 4 };
    for (int ch = 0; ch < 2; ch++) {
        uint16_t* m = &d->madrs[ch * NREAD];
        m[SAME] = AT(r->dSAME[ch], 0);
        m[SAMEP] = AT(r->mSAME[ch], 2); // one PS1 sample ago
        m[DIFF] = AT(r->dDIFF[ch ^ 1], 0);
        m[DIFFP] = AT(r->mDIFF[ch], 2);
        for (int i = 0; i < 4; i++)
            m[C1 + i] = AT(r->mCOMB[i][ch], 0);
        m[F1] = AT((uint16_t)(r->mAPF[0][ch] - r->dAPF[0]), 0);
        m[F2] = AT((uint16_t)(r->mAPF[1][ch] - r->dAPF[1]), 0);
        m = &d->madrs[ch * NADDR];
        m[W_SAME] = AT(r->mSAME[ch], 0);
        m[W_DIFF] = AT(r->mDIFF[ch], 0);
        m[W_A1] = AT(r->mAPF[0][ch], 0);
        m[W_A2] = AT(r->mAPF[1][ch], 0);
    }
    // all reads first: memory read i into MEMS[i], usable three steps later
    for (int i = 0; i < 2 * NREAD; i++) {
        d->mpro[1 + 2 * i][2] |= MRD;
        d->mpro[1 + 2 * i][3] |= (uint16_t)(i << 9);
        d->mpro[3 + 2 * i][1] |= (uint16_t)(IWT | i << 1);
    }
    DspAsm a = {d, 0};
    // TEMP 0: input; its mean with the last one keeps aliases above 11 kHz low
    dsp_mac(&a, DSP_MIXS, 0, 32767, ZERO);
    dsp_mac(&a, DSP_MIXS, 0, 16384, ZERO)[0] |= WR_TEMP(0);
    dsp_mac(&a, -1, 1, 16384, BSEL);
    dsp_mac(&a, -1, 0, 0, BSEL);
    d->mpro[a.s - 1][0] |= WR_TEMP(2);
    d->mpro[a.s - 1][2] |= SH_X2;
    while (a.s < 4 * NREAD + 2) // until the last read is in; nothing in ACC
        dsp_mac(&a, -1, 0, 0, ZERO);
    for (int ch = 0; ch < 2; ch++) {
        const int rd = ch * NREAD, wr = ch * NADDR;
        for (int k = 0; k < 2; k++) { // the same side and cross reflections
            dsp_mac(&a, -1, 2, r->vLIN[ch] * r->vIIR >> 15, ZERO);
            dsp_mac(&a, rd + SAME + 2 * k, 0, r->vWALL * r->vIIR >> 15, BSEL);
            dsp_mac(&a, rd + SAMEP + 2 * k, 0, 32768 - r->vIIR, BSEL);
            dsp_to_odd(&a);
            uint16_t* m = dsp_mac(&a, -1, 0, 0, ZERO);
            m[2] |= MWT;
            m[3] |= (uint16_t)((wr + W_SAME + k) << 9);
        }
        for (int i = 0; i < 4; i++)
            dsp_mac(&a, rd + C1 + i, 0, r->vCOMB[i], i ? BSEL : ZERO);
        for (int k = 0; k < 2; k++) { // all-pass: y = x - g*old; out = old + g*y
            dsp_mac(&a, rd + F1 + k, 0, -r->vAPF[k], BSEL);
            dsp_to_odd(&a);
            uint16_t* m = dsp_mac(&a, rd + F1 + k, 0, 32767, ZERO);
            m[0] |= WR_TEMP(3 + k);
            m[2] |= MWT;
            m[3] |= (uint16_t)((wr + W_A1 + k) << 9);
            dsp_mac(&a, -1, 3 + k, r->vAPF[k], BSEL);
        }
        dsp_mac(&a, -1, 0, 0, ZERO)[0] |= WR_TEMP(5);
        dsp_mac(&a, -1, 5, r->vOUT[ch], ZERO);
        dsp_mac(&a, -1, 0, 0, ZERO)[2] |= (uint16_t)(EWT | SH_X2 | ch << 8);
    }
#undef AT
}
#undef BSEL
#undef ZERO
#undef EWT
#undef MRD
#undef MWT
#undef XSEL
#undef YCOEF
#undef IWT
#endif
