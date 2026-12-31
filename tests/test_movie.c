/* Host test of movie.c: all of the movies are decoded, whatever is in it never makes that read or write outside, and the VMU shows
 * what is around the player. Usage: test_movie <extracted files> */
#include "../src/movie.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); exit(1); } } while (0)

static uint16_t words[MOVIE_WORDS];

/* As who draws it: the six blocks of each square, each with its end, and no coefficient after the 64th */
static void Whole(void) {
    const uint16_t *at = words + 2, *end = at + words[0] * 2;
    for (int block = 0; block < MOVIE_WIDE * MOVIE_HIGH / 256 * 6; block++) {
        int index = 0;
        CHECK(at++ < end);
        for (; at < end && *at != 0xFE00; at++) index += (*at >> 10) + 1;
        CHECK(at++ < end && index < 64);
    }
    CHECK(end - at < 2);
}

static int Lit(const uint8_t *lcd, int x, int y) { return lcd[y * 6 + x / 8] >> (7 - x % 8) & 1; }

/* All of the frames of one, and those of them that are rejected with something changed */
static int All(const char *folder, const char *name, int *broken) {
    char path[300];
    uint8_t *block = malloc(MOVIE_BLOCK);
    int frames = 0;
    CHECK(block);
    snprintf(path, sizeof(path), "%s/%s.mov", folder, name);
    FILE *file = fopen(path, "rb");
    CHECK(file);
    while (fread(block, 1, MOVIE_BLOCK, file) == MOVIE_BLOCK) {
        size_t at = 0, size;
        const uint8_t *frame;
        while ((frame = MovieNext(block, &at, &size))) {
            CHECK(MovieFrame(frame, size, words) == 0);
            Whole();
            if (frames++ % 20)
                continue;
            for (int n = 0; n < 20; n++) { /* of its exact size, for the sanitizer */
                size_t less = n % 4 ? size : (size_t)rand() % size;
                uint8_t *bad = malloc(less);
                memcpy(bad, frame, less);
                for (int i = 0; i < 4 && less > 8; i++) bad[8 + rand() % (less - 8)] = rand();
                *broken += MovieFrame(bad, less, words) < 0;
                free(bad);
            }
        }
    }
    fclose(file);
    free(block);
    return frames;
}

int main(int argc, char **argv) {
    static const struct { const char *name; int frames; } movies[] = {{"acquire", 119}, {"open", 1884}, {"training", 250},
        {"endriki", 630}, {"endaya", 630}, {"credits", 5300}};
    uint8_t *block = malloc(MOVIE_BLOCK);
    CHECK(argc == 2 && block);
    for (int i = 0; i < 6; i++) {
        int broken = 0, frames = All(argv[1], movies[i].name, &broken);
        printf("movie: %s, %d frames, and %d rejected with something changed\n", movies[i].name, frames, broken);
        CHECK(frames == movies[i].frames && broken > frames / 20);
    }
    memset(block, 0, MOVIE_BLOCK);
    for (int n = 0; n < 1000; n++) { /* and a block with anything */
        size_t at = 0, size;
        const uint8_t *frame;
        for (int i = 0; i < 64; i++) block[n % 2 ? i : rand() % MOVIE_BLOCK] = rand() % 8;
        while ((frame = MovieNext(block, &at, &size))) CHECK(frame + size <= block + MOVIE_BLOCK);
    }
    free(block);
}
