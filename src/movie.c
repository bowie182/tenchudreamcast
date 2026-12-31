#include "movie.h"

#include <string.h>

const uint8_t *MovieNext(const uint8_t *block, size_t *at, size_t *size) {
    uint32_t bytes;
    if (*at > MOVIE_BLOCK - 4)
        return NULL;
    memcpy(&bytes, block + *at, 4);
    if (!bytes || bytes % 4 || bytes > MOVIE_BLOCK - 4 - *at)
        return NULL;
    const uint8_t *frame = block + *at + 4;
    *at += 4 + bytes;
    *size = bytes;
    return frame;
}

/* The codes of the coefficients in MPEG-1, without their sign: bits, code, run, level */
static const uint8_t codes[][4] = {
    {2, 3, 0, 1},    {3, 3, 1, 1},    {4, 4, 0, 2},    {4, 5, 2, 1},    {5, 5, 0, 3},    {5, 7, 3, 1},    {5, 6, 4, 1},    {6, 6, 1, 2},
    {6, 7, 5, 1},    {6, 5, 6, 1},    {6, 4, 7, 1},    {7, 6, 0, 4},    {7, 4, 2, 2},    {7, 7, 8, 1},    {7, 5, 9, 1},    {8, 38, 0, 5},
    {8, 33, 0, 6},   {8, 37, 1, 3},   {8, 36, 3, 2},   {8, 39, 10, 1},  {8, 35, 11, 1},  {8, 34, 12, 1},  {8, 32, 13, 1},  {10, 10, 0, 7},
    {10, 12, 1, 4},  {10, 11, 2, 3},  {10, 15, 4, 2},  {10, 9, 5, 2},   {10, 14, 14, 1}, {10, 13, 15, 1}, {10, 8, 16, 1},  {12, 29, 0, 8},
    {12, 24, 0, 9},  {12, 19, 0, 10}, {12, 16, 0, 11}, {12, 27, 1, 5},  {12, 20, 2, 4},  {12, 28, 3, 3},  {12, 18, 4, 3},  {12, 30, 6, 2},
    {12, 21, 7, 2},  {12, 17, 8, 2},  {12, 31, 17, 1}, {12, 26, 18, 1}, {12, 25, 19, 1}, {12, 23, 20, 1}, {12, 22, 21, 1}, {13, 26, 0, 12},
    {13, 25, 0, 13}, {13, 24, 0, 14}, {13, 23, 0, 15}, {13, 22, 1, 6},  {13, 21, 1, 7},  {13, 20, 2, 5},  {13, 19, 3, 4},  {13, 18, 5, 3},
    {13, 17, 9, 2},  {13, 16, 10, 2}, {13, 31, 22, 1}, {13, 30, 23, 1}, {13, 29, 24, 1}, {13, 28, 25, 1}, {13, 27, 26, 1}, {14, 31, 0, 16},
    {14, 30, 0, 17}, {14, 29, 0, 18}, {14, 28, 0, 19}, {14, 27, 0, 20}, {14, 26, 0, 21}, {14, 25, 0, 22}, {14, 24, 0, 23}, {14, 23, 0, 24},
    {14, 22, 0, 25}, {14, 21, 0, 26}, {14, 20, 0, 27}, {14, 19, 0, 28}, {14, 18, 0, 29}, {14, 17, 0, 30}, {14, 16, 0, 31}, {15, 24, 0, 32},
    {15, 23, 0, 33}, {15, 22, 0, 34}, {15, 21, 0, 35}, {15, 20, 0, 36}, {15, 19, 0, 37}, {15, 18, 0, 38}, {15, 17, 0, 39}, {15, 16, 0, 40},
    {15, 31, 1, 8},  {15, 30, 1, 9},  {15, 29, 1, 10}, {15, 28, 1, 11}, {15, 27, 1, 12}, {15, 26, 1, 13}, {15, 25, 1, 14}, {16, 19, 1, 15},
    {16, 18, 1, 16}, {16, 17, 1, 17}, {16, 16, 1, 18}, {16, 20, 6, 3},  {16, 26, 11, 2}, {16, 25, 12, 2}, {16, 24, 13, 2}, {16, 23, 14, 2},
    {16, 22, 15, 2}, {16, 21, 16, 2}, {16, 31, 27, 1}, {16, 30, 28, 1}, {16, 29, 29, 1}, {16, 28, 30, 1}, {16, 27, 31, 1}};

/* By the first 8 bits, and those that start with 6 zeros by the 10 that come after them */
typedef struct {
    uint8_t bits, run, level;
} Code;
static Code few[256], many[1024];
/* In version 3, how many bits the change of the first coefficient has, from 0 to 8: also as in MPEG-1, for the light and for the colour */
static const uint8_t sizes[2][9][2] = {{{3, 4}, {2, 0}, {2, 1}, {3, 5}, {3, 6}, {4, 14}, {5, 30}, {6, 62}, {7, 126}},
                                       {{2, 0}, {2, 1}, {2, 2}, {3, 6}, {4, 14}, {5, 30}, {6, 62}, {7, 126}, {8, 254}}};
static Code first[2][256];

static void Prepare(void) {
    for (size_t i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
        int bits = codes[i][0], whole = bits <= 8 ? 8 : 16;
        Code *table = bits <= 8 ? few : many, one = {bits, codes[i][2], codes[i][3]};
        for (int k = 0; k < 1 << (whole - bits); k++)
            table[(codes[i][1] << (whole - bits)) + k] = one;
    }
    for (int colour = 0; colour < 2; colour++)
        for (int size = 0; size < 9; size++)
            for (int bits = sizes[colour][size][0], k = 0; k < 1 << (8 - bits); k++)
                first[colour][(sizes[colour][size][1] << (8 - bits)) + k] = (Code){bits, 0, size};
}

int MovieFrame(const uint8_t *stream, size_t size, uint16_t words[MOVIE_WORDS]) {
    enum { BLOCKS = MOVIE_WIDE / 16 * MOVIE_HIGH / 16 * 6, END = 0xFE00 };
    const uint8_t *end = stream + size;
    uint16_t *out = words + 2, *last = words + MOVIE_WORDS - 4;
    uint32_t bits = 0; /* the next ones, from the highest */
    int left = 0, before[3] = {0}; /* the first coefficients: of the light, and of the two colours */

    if (!few[0xFF].bits)
        Prepare();
    if (size < 8 || stream[2] != 0 || stream[3] != 0x38 || (stream[6] != 2 && stream[6] != 3) || stream[7] != 0)
        return -1;
    int scale = (stream[4] & 63) << 10, changes = stream[6] == 3;
    stream += 8;
/* 16 at a time; after the end there are zeros, which no code has */
#define FILL()                                                                                      \
    if (left <= 16) {                                                                               \
        bits |= (uint32_t)(stream + 1 < end ? stream[0] | stream[1] << 8 : 0) << (16 - left);       \
        stream += 2;                                                                                \
        left += 16;                                                                                 \
    }
#define SKIP(n) (bits <<= (n), left -= (n))
    for (int block = 0; block < BLOCKS; block++) {
        FILL();
        if (changes) {
            int of = block % 6 < 2 ? 1 + block % 6 : 0;
            const Code *code = &first[of != 0][bits >> 24];
            int size = code->level, value = 0;
            if (!code->bits)
                return -1;
            SKIP(code->bits);
            if (size) {
                value = bits >> (32 - size);
                value = value >> (size - 1) ? value : value - (1 << size) + 1;
                SKIP(size);
            }
            before[of] += 4 * value;
            *out++ = scale | (before[of] & 0x3FF);
        } else {
            *out++ = scale | bits >> 22;
            SKIP(10);
        }
        for (;;) {
            if (out >= last || stream > end + 4)
                return -1;
            FILL();
            if (bits >> 30 == 2) {
                SKIP(2);
                break;
            }
            if (bits >> 26 == 1) { /* the run and the level as they are */
                SKIP(6);
                FILL();
                *out++ = bits >> 16;
                SKIP(16);
                continue;
            }
            const Code *code = bits >> 26 ? &few[bits >> 24] : &many[bits >> 16];
            if (!code->bits)
                return -1;
            SKIP(code->bits);
            FILL();
            *out++ = code->run << 10 | ((bits >> 31 ? -code->level : code->level) & 0x3FF);
            SKIP(1);
        }
        *out++ = END;
    }
    if ((out - words) & 1)
        *out++ = END;
    words[0] = (out - words - 2) / 2;
    words[1] = 0x3800;
    return 0;
}
