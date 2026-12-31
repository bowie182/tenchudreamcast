#ifndef MOVIE_H
#define MOVIE_H
#include <stddef.h>
#include <stdint.h>

/* The movies, open.mov and the like: tools/extract.py takes them from the .STR of the disc. Blocks of MOVIE_BLOCK bytes, each with some whole frames: the size of
 * one, 32 bits, and its bit stream, both to 4 bytes; and a size of 0, or the end of the block, when there are no more in it */
enum { MOVIE_BLOCK = 65536, MOVIE_WIDE = 320, MOVIE_HIGH = 240, MOVIE_WORDS = 0x14000 };

/* The next frame of a block, from `*at` on, or NULL. Never outside of it, whatever it has */
const uint8_t *MovieNext(const uint8_t *block, size_t *at, size_t *size);
/* A frame, version 2 or 3 of the bit stream of the PS1, to the words that Psyz_DcMovieFrame() takes. Returns 0, or -1 when it is broken */
int MovieFrame(const uint8_t *stream, size_t size, uint16_t words[MOVIE_WORDS]);
#endif
