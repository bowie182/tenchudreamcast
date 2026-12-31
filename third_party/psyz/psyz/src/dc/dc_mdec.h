// Movie macroblocks straight to an RGB565 texture (dc_mdec.c). Free of KOS on
// the host, so tests/test_dc_mdec.c can compare it with libpress.c.
#ifndef DC_MDEC_H
#define DC_MDEC_H
#include <stdint.h>

// Decodes the run-level words of DecDCTvlc2 (header word first) into w x h
// pixels at out, stride pixels a row; macroblocks go down each 16-pixel column.
// iq_y, iq_c: MDEC quantization tables. out must be 32-byte aligned: on the
// SH4 it is written through the store queues. Returns 0 on a broken stream.
int DcMdec_Frame(const uint16_t* words, const uint8_t* iq_y, const uint8_t* iq_c, uint16_t* out,
                 int stride, int w, int h);

// Microseconds of the last frame: dequantization + IDCT, and colour + store
// (one macroblock in eight is timed).
extern unsigned dc_mdec_idct_us, dc_mdec_store_us;
#endif
