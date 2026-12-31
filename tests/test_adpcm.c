/* src/adpcm.h gives what ffmpeg does, in pieces as the music is played: test_adpcm <file.adpcm> <the same by ffmpeg, s16le> <sides> */
#include "../src/adpcm.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

int main(int count, char **args) {
    assert(count == 4);
    FILE *from = fopen(args[1], "rb"), *right = fopen(args[2], "rb");
    assert(from && right);
    AdpcmSide sides[2] = {{0, ADPCM_STEP}, {0, ADPCM_STEP}};
    uint8_t bytes[4096];
    int16_t mine[8192], theirs[8192];
    size_t size, all = 0;
    while ((size = fread(bytes, 1, 64 * (1 + all % 63), from))) {
        AdpcmDecode(sides, atoi(args[3]) == 2, bytes, size, mine);
        size_t there = fread(theirs, 2, 2 * size, right);
        for (size_t i = 0; i < there; i++)
            assert(mine[i] == theirs[i]);
        assert(there == 2 * size || feof(right));
        all += there;
    }
    assert(all > 100000);
    printf("%s: %zu samples as ffmpeg\n", args[1], all);
}
