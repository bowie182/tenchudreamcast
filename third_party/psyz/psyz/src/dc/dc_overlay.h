// Per-room performance overlay (L+R+Y), drawn by dc_gpu.c over the game.
#ifndef DC_OVERLAY_H
#define DC_OVERLAY_H

#define DC_ROOM_FMV 1000 // movies, whatever room plays them

// Where one presented frame's time went, in microseconds.
typedef struct {
    unsigned wait, upload, atlas, draw; // PVR busy, VRAM to texture, texture cache, polygons
    unsigned idle;                      // asleep until the vblank
    unsigned pixels;                    // VRAM pixels uploaded
} DcFrameCost;

void DcOverlay_Init(void);   // after pvr_init: the font texture
void DcOverlay_Next(void);   // off, this room, table pages, costs, off
int DcOverlay_Shown(void);
void DcOverlay_Room(int room); // -1: none; logs the one being left
void DcOverlay_Frame(int movie, int audio_on, const DcFrameCost* cost);
void DcOverlay_Counter(unsigned fps, int room); // in the TR list too, with the other one off; room -1: none
void DcOverlay_Draw(void);   // inside the TR list, after everything else

#endif
