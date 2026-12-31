#ifndef STAGE_H
#define STAGE_H

#include "mad.h"

/* A stage: the map (MAP.MAD) and the objects (OBJECTS.MAD) placed on it by STAGE.CON.
 * Layout from tenchu-decomp, LoadConstruction(). */
typedef struct {
    const TmdObject *object;
    float position[3], cosine, sine; /* turned around the vertical axis */
    float center[3], radius;         /* of its vertices, before turning */
    int behind; /* of the ordering table, how much farther than it is it is drawn */
} StagePiece;

typedef struct {
    Mad map, objects;
    StagePiece *pieces;
    int count;
} Stage;

#define STAGE_FAR 17000 /* what is further away is not drawn, as in IsVisible() */

/* Returns 0, or -1 when a file is malformed or there is no memory. The files stay in use. */
int StageOpen(Stage *stage, const void *map, size_t map_size, const void *objects,
              size_t objects_size, const void *con, size_t con_size);

/* Or with that map and models by themselves: the first one of them goes after the pieces of the map, and StageMove() leaves one elsewhere */
typedef struct {
    const Mad *model;
    int x, y, z, turn;
} StageProp;
int StageBuild(Stage *stage, const void *map, size_t map_size, const StageProp *props, int count);
void StageMove(Stage *stage, int prop, int x, int y, int z);

/* Draws what the camera sees. `view` turns the world around `origin`; `packets` has room for
 * `room` of MAD_PACKET_BYTES. Returns the primitives sent; `*lost` counts those that did not
 * fit. */
int StageDraw(const Stage *stage, const MATRIX *view, const int origin[3], int screen,
              OT_TYPE *ot, int ot_length, void *packets, int room, int *lost);

#endif
