#ifndef ADPCM_H
#define ADPCM_H
#include <stddef.h>
#include <stdint.h>

/* The music and the voices, adpcm_yamaha of ffmpeg: each sample is a change from the one before, so what decodes it cannot miss any */
typedef struct {
    int value, step; /* {0, ADPCM_STEP} at the start */
} AdpcmSide;
enum { ADPCM_STEP = 127 };

static inline int16_t AdpcmNext(AdpcmSide *side, unsigned code) {
    static const int16_t scale[8] = {230, 230, 230, 230, 307, 409, 512, 614};
    int change = side->step * (2 * (int)(code & 7) + 1) / 8;
    int value = side->value + (code & 8 ? -change : change), step = side->step * scale[code & 7] >> 8;
    side->step = step < ADPCM_STEP ? ADPCM_STEP : step > 24576 ? 24576 : step;
    return side->value = value > 32767 ? 32767 : value < -32768 ? -32768 : value;
}
/* Two samples from each byte: the next two of the only side, or left and right */
static inline void AdpcmDecode(AdpcmSide sides[2], int stereo, const uint8_t *from, size_t bytes, int16_t *to) {
    AdpcmSide *second = &sides[stereo != 0];
    for (; bytes; bytes--, from++) {
        *to++ = AdpcmNext(&sides[0], *from & 15);
        *to++ = AdpcmNext(second, *from >> 4);
    }
}
#endif
