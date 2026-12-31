#ifndef MAD_H
#define MAD_H

#include <stddef.h>
#include <psyz.h>
#include <libgte.h>
#include <libgpu.h>

/* Model archive (.MAD): the pieces of a character, each with its parent, and
 * one TMD per piece. Layout from tenchu-decomp, LoadModelArchive(). */
#define MAD_MAX_PIECES 512 /* the largest map of a stage has 400 or so */
#define MAD_MAX_VERTICES 512 /* of a piece */

typedef struct {
    const u_char *data;
    size_t size;
    int pieces;
    int parent[MAD_MAX_PIECES]; /* index of an earlier piece, -1 for the root */
    short offset[MAD_MAX_PIECES][3]; /* where it joins its parent */
    int primitives;
} Mad;

typedef struct {
    unsigned vertices, vertex_count, normals, normal_count, primitives, primitive_count;
    int scale;
} TmdObject; /* the offsets are from here */

enum { MODE_TEXTURED = 4, MODE_QUAD = 8, MODE_GOURAUD = 16, MODE_LIT = 0x30 /* a triangle with three colours */ };
enum { FLAG_DOUBLE_SIDED = 2 };

/* A command of dc_gpu.c, before a primitive: how far each corner is, for the depth of each point. `scenery`: it goes before all that is not */
#define MAD_DEPTH_WORDS 3
#define MAD_DEPTH(scenery) (0x1Cu << 24 | (scenery))
/* Largest packet: GT4, 12 words after the tag and the depth */
#define MAD_PACKET_BYTES (sizeof(OT_TYPE) + (MAD_DEPTH_WORDS + 12) * 4)

const TmdObject *MadObject(const Mad *mad, int piece);

/* The words of an unlit primitive after its header: UVs, colours, vertex indices */
int MadPrimitiveWords(int mode);

/* Both return 0, or -1 when the file is malformed. */
int MadOpen(Mad *mad, const void *data, size_t size);
int TpdUpload(const void *data, size_t size);

/* Bytes of packet memory MadDraw() can use for this model. */
size_t MadPacketBytes(const Mad *mad);

/* While it is not 0, MadDraw() draws nothing below a height: {the vertical of the world as `view` sees it, down, of 4096; and how far down
 * that height is from the camera}. What crosses it ends there, flat */
extern const int *MadFloor;
/* While it is not 0, what is below that other height is as far as the ground that hides it, so it is seen: the soles, and whoever lies on it */
extern const int *MadGround;
/* How much nearer than it is MadDraw() draws all, so that what touches a wall or the floor is not cut by it */
enum { MAD_NEARER = 60 };
extern int MadNearer;

/* Draws the model under `view`; `pose` gives the matrix of each piece relative to its parent,
 * and `hidden` has a bit per piece not to draw.
 * Returns the primitives sent. */
int MadDraw(const Mad *mad, MATRIX *view, const void *(*pose)(int piece), unsigned hidden,
            OT_TYPE *ot, int ot_length, void *packets);

/* Where the last MadDraw() left a piece, under its `view` */
const MATRIX *MadWorld(int piece);

#endif
