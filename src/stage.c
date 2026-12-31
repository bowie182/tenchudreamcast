#include "stage.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Rows of STAGE.CON; the other kinds are enemies, items and effects */
typedef struct {
    short kind, id; /* id: row whose model is repeated, when there is no name */
    char name[12];
    int x, y, z, turn;
} Row;
enum { ROW_OBJECT = 2 };

#define NEAR 100.0f
#define SPLIT_DEPTH 4000.0f /* further away, textures bend too little to notice */
#define MAX_SPLITS 4
/* the game's CONSTRUCTION_LOCAL_OT_OFFSET, 55, whose table has a place per 16 of depth and not per 4: floors go
 * below the feet and whoever lies on them */
#define OT_BEHIND (55 * 4)
/* The bushes, which people walk through: they are no farther across than what they would go behind, so all of the
 * leaves would always be drawn behind whoever is inside */
#define BUSH "TUTUZI"
#define WIDTH 160.0f /* half of the screen, and its centre */
#define HEIGHT 120.0f

/* A corner of a polygon as the camera sees it */
enum { X, Y, Z, U, V, R, G, B, CORNER };
typedef float Corner[CORNER];

typedef struct {
    OT_TYPE *ot;
    u_char *next;
    int ot_length, room, drawn, lost, mode, behind;
    unsigned attributes[2]; /* CLUT and texture page, in the high half */
    float screen;
} Draw;

static int AddPiece(Stage *stage, const Mad *mad, int index, int x, int y, int z, int turn, int behind) {
    const TmdObject *object = MadObject(mad, index);
    const SVECTOR *v = (const SVECTOR *)((const u_char *)object + object->vertices);
    StagePiece *piece = &stage->pieces[stage->count];
    float low[3] = {0}, high[3] = {0}, square = 0;

    for (unsigned i = 0; i < object->vertex_count; i++) {
        float at[3] = {v[i].vx, v[i].vy, v[i].vz};
        for (int k = 0; k < 3; k++) {
            low[k] = i ? fminf(low[k], at[k]) : at[k];
            high[k] = i ? fmaxf(high[k], at[k]) : at[k];
        }
    }
    for (int k = 0; k < 3; k++) {
        piece->center[k] = (low[k] + high[k]) / 2;
        square += (high[k] - low[k]) * (high[k] - low[k]) / 4;
    }
    piece->radius = sqrtf(square);
    piece->object = object;
    piece->behind = behind;
    piece->position[0] = x;
    piece->position[1] = y;
    piece->position[2] = z;
    piece->cosine = rcos(turn & 4095) / 4096.0f;
    piece->sine = rsin(turn & 4095) / 4096.0f;
    stage->count++;
    return 0;
}

int StageOpen(Stage *stage, const void *map, size_t map_size, const void *objects,
              size_t objects_size, const void *con, size_t con_size) {
    const Row *rows = con;
    int row_count = con_size / sizeof(Row), named = 0;

    memset(stage, 0, sizeof(*stage));
    if (MadOpen(&stage->map, map, map_size) < 0 || MadOpen(&stage->objects, objects, objects_size) < 0)
        return -1;
    stage->pieces = malloc((stage->map.pieces + row_count) * sizeof(StagePiece));
    int *model = malloc((row_count + 1) * sizeof(int)); /* of each row, -1 without one */
    if (!stage->pieces || !model)
        goto bad;
    for (int i = 0; i < stage->map.pieces; i++) {
        const short *at = stage->map.offset[i];
        if (AddPiece(stage, &stage->map, i, at[0] * 10, at[1] * 10, at[2] * 10, 0, OT_BEHIND) < 0)
            goto bad;
    }
    for (int i = 0; i < row_count; i++) {
        const Row *row = &rows[i];
        model[i] = -1;
        if (row->kind != ROW_OBJECT)
            continue;
        int use;
        if (row->name[0]) /* the models come in the order of the rows that name them */
            use = model[i] = named++;
        else
            use = row->id >= 0 && row->id < i ? model[row->id] : -1;
        const char *name = row->name[0] || use < 0 ? row->name : rows[row->id].name;
        if (use < 0 || use >= stage->objects.pieces ||
            AddPiece(stage, &stage->objects, use, row->x, row->y, row->z, row->turn, strncmp(name, BUSH, strlen(BUSH)) ? OT_BEHIND : 0) < 0)
            goto bad;
    }
    free(model);
    return 0;
bad:
    free(model);
    free(stage->pieces);
    stage->pieces = NULL;
    stage->count = 0;
    return -1;
}

int StageBuild(Stage *stage, const void *map, size_t map_size, const StageProp *props, int count) {
    memset(stage, 0, sizeof(*stage));
    if (MadOpen(&stage->map, map, map_size) < 0 || !(stage->pieces = malloc((stage->map.pieces + count) * sizeof(StagePiece))))
        return -1;
    for (int i = 0; i < stage->map.pieces; i++) {
        const short *at = stage->map.offset[i];
        AddPiece(stage, &stage->map, i, at[0] * 10, at[1] * 10, at[2] * 10, 0, OT_BEHIND);
    }
    for (int i = 0; i < count; i++)
        AddPiece(stage, props[i].model, 0, props[i].x, props[i].y, props[i].z, props[i].turn, OT_BEHIND);
    return 0;
}

void StageMove(Stage *stage, int prop, int x, int y, int z) {
    float *position = stage->pieces[stage->map.pieces + prop].position;
    position[0] = x, position[1] = y, position[2] = z;
}

static void Mix(const Corner a, const Corner b, float t, Corner out) {
    for (int k = 0; k < CORNER; k++)
        out[k] = a[k] + (b[k] - a[k]) * t;
}

/* 3 or 4 corners in front of the camera and within the reach of the GPU */
static void Emit(Draw *draw, Corner *const *corner, int corners) {
    if (draw->drawn == draw->room) {
        draw->lost++;
        return;
    }
    unsigned *out = (unsigned *)(draw->next + sizeof(OT_TYPE)), *start = out;
    float depth = 0;
    /* what is mixed or has holes is compared with the rest, which may be a wall that it is on */
    int far[4] = {0};
    for (int c = 0; c < corners; c++)
        far[c] = (int)fminf(fmaxf((*corner[c])[Z], 1), 0x7FFF);
    *out++ = MAD_DEPTH(1);
    *out++ = far[0] | (unsigned)far[1] << 16;
    *out++ = far[2] | (unsigned)far[3] << 16;
    unsigned *command = out;
    for (int c = 0; c < corners; c++) {
        const float *p = *corner[c];
        float scale = draw->screen / p[Z];
        /* the game's fog, to black: FOG_DQA and FOG_DQB of tuning.h */
        float light = fminf(fmaxf(38086.0f / p[Z] - 1.9473f, 0), 1);
        unsigned color = (unsigned)(p[R] * light) | (unsigned)(p[G] * light) << 8 |
                         (unsigned)(p[B] * light) << 16;
        /* always with a colour per corner, for the fog */
        *out++ = color | (c ? 0 : (unsigned)((draw->mode & ~1) | MODE_GOURAUD) << 24);
        *out++ = ((int)floorf(p[X] * scale + WIDTH + 0.5f) & 0xFFFF) |
                 (unsigned)(int)floorf(p[Y] * scale + HEIGHT + 0.5f) << 16;
        if (draw->mode & MODE_TEXTURED)
            *out++ = (unsigned)(p[U] + 0.5f) | (unsigned)(p[V] + 0.5f) << 8 |
                     (c < 2 ? draw->attributes[c] : 0);
        depth += p[Z];
    }
    int at = (int)(depth / (4 * corners)) + draw->behind;
    setlen(draw->next, out - start);
    /* the command says how many corners there are */
    ((u_char *)command)[3] = (((u_char *)command)[3] & ~MODE_QUAD) | (corners == 4 ? MODE_QUAD : 0);
    AddPrim(&draw->ot[at < draw->ot_length ? at : draw->ot_length - 1], draw->next);
    draw->next += MAD_PACKET_BYTES;
    draw->drawn++;
}

/* Cuts a triangle by the near plane, and by the sides of a pyramid somewhat wider than the
 * screen: the GPU skips triangles of more than 1023 x 511 pixels */
static void EmitCut(Draw *draw, const Corner *a, const Corner *b, const Corner *c) {
    enum { ROOM = 16 }; /* a triangle cut by 5 planes has at most 8 corners */
    const float planes[5][4] = {{0, 0, 1, -NEAR},
                                {draw->screen, 0, 400, 0}, {-draw->screen, 0, 400, 0},
                                {0, draw->screen, 240, 0}, {0, -draw->screen, 240, 0}};
    Corner buffer[2][ROOM];
    Corner *in = buffer[0], *out = buffer[1];
    int count = 3;
    memcpy(in[0], *a, sizeof(Corner));
    memcpy(in[1], *b, sizeof(Corner));
    memcpy(in[2], *c, sizeof(Corner));
    for (int k = 0; k < 5; k++) {
        const float *plane = planes[k];
        int kept = 0;
        for (int i = 0; i < count && kept < ROOM - 1; i++) {
            const float *p = in[i], *q = in[i + 1 < count ? i + 1 : 0];
            float dp = p[X] * plane[0] + p[Y] * plane[1] + p[Z] * plane[2] + plane[3];
            float dq = q[X] * plane[0] + q[Y] * plane[1] + q[Z] * plane[2] + plane[3];
            if (dp >= 0)
                memcpy(out[kept++], p, sizeof(Corner));
            if ((dp >= 0) != (dq >= 0))
                Mix(p, q, dp / (dp - dq), out[kept++]);
        }
        Corner *swap = in;
        in = out;
        out = swap;
        count = kept;
    }
    for (int i = 0; i < count; i++) /* the cut can round to just behind the plane */
        in[i][Z] = fmaxf(in[i][Z], NEAR);
    for (int i = 2; i < count; i++) {
        Corner *fan[3] = {&in[0], &in[i - 1], &in[i]};
        Emit(draw, fan, 3);
    }
}

/* A polygon of 4 corners in the order of the GPU, or 3 with the last one repeated. The PS1
 * and PsyZ stretch textures without perspective, so those near the camera are divided. */
static void Polygon(Draw *draw, Corner *const *q, int corners, int splits) {
    float low = (*q[0])[Z], high = low;
    int left = 0, right = 0, top = 0, bottom = 0, cut = 0;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;

    for (int c = 0; c < 4; c++) {
        const float *p = *q[c];
        float x = p[X] * draw->screen, y = p[Y] * draw->screen, z = p[Z];
        low = fminf(low, z);
        high = fmaxf(high, z);
        left += x < -WIDTH * z;
        right += x > WIDTH * z;
        top += y < -HEIGHT * z;
        bottom += y > HEIGHT * z;
        if (z >= NEAR) {
            x0 = fminf(x0, x / z), x1 = fmaxf(x1, x / z);
            y0 = fminf(y0, y / z), y1 = fmaxf(y1, y / z);
        }
    }
    if (high < NEAR || left == 4 || right == 4 || top == 4 || bottom == 4)
        return;
    if (splits < MAX_SPLITS && low < SPLIT_DEPTH && high > 1.5f * fmaxf(low, NEAR)) {
        Corner side[4], middle;
        Mix(*q[0], *q[1], 0.5f, side[0]);
        Mix(*q[0], *q[2], 0.5f, side[1]);
        Mix(*q[1], *q[3], 0.5f, side[2]);
        Mix(*q[2], *q[3], 0.5f, side[3]);
        Mix(side[0], side[3], 0.5f, middle);
        Corner *quarter[4][4] = {{q[0], &side[0], &side[1], &middle},
                                 {&side[0], q[1], &middle, &side[2]},
                                 {&side[1], &middle, q[2], &side[3]},
                                 {&middle, &side[2], &side[3], q[3]}};
        for (int i = 0; i < 4; i++)
            Polygon(draw, quarter[i], 4, splits + 1);
        return;
    }
    cut = low < NEAR || x0 < -800 || x1 > 800 || y0 < -800 || y1 > 800 || x1 - x0 > 1000 ||
          y1 - y0 > 500;
    if (!cut) {
        Emit(draw, q, corners);
        return;
    }
    EmitCut(draw, q[0], q[1], q[2]);
    if (corners == 4)
        EmitCut(draw, q[1], q[2], q[3]);
}

static void DrawPiece(Draw *draw, const TmdObject *object, const float m[3][3], const float t[3]) {
    static float seen[MAD_MAX_VERTICES][3];
    const SVECTOR *v = (const SVECTOR *)((const u_char *)object + object->vertices);
    const u_char *p = (const u_char *)object + object->primitives;

    for (unsigned i = 0; i < object->vertex_count; i++)
        for (int k = 0; k < 3; k++)
            seen[i][k] = m[k][0] * v[i].vx + m[k][1] * v[i].vy + m[k][2] * v[i].vz + t[k];

    for (unsigned i = 0; i < object->primitive_count; i++) {
        int mode = p[3], double_sided = p[2] & FLAG_DOUBLE_SIDED, words = MadPrimitiveWords(mode);
        int corners = mode & MODE_QUAD ? 4 : 3;
        const unsigned *uv = (const unsigned *)(p + 4);
        const unsigned *color = uv + (mode & MODE_TEXTURED ? corners : 0);
        const u_short *index = (const u_short *)(uv + words - 2);
        const float *a = seen[index[0]], *b = seen[index[1]], *c = seen[index[2]];
        p += 4 + words * 4;

        /* same sign as NormalClip(), also for what is behind the camera. From the sides, so that it is
         * exactly 0 when two corners are the same: some maps have such leftovers, never seen on the PS1 */
        float ux = b[X] - a[X], uy = b[Y] - a[Y], uz = b[Z] - a[Z];
        float vx = c[X] - a[X], vy = c[Y] - a[Y], vz = c[Z] - a[Z];
        if (!double_sided &&
            a[X] * (uy * vz - uz * vy) + a[Y] * (uz * vx - ux * vz) + a[Z] * (ux * vy - uy * vx) <= 0)
            continue;
        Corner corner[4];
        Corner *q[4] = {&corner[0], &corner[1], &corner[2], &corner[3]};
        for (int k = 0; k < 4; k++) {
            int from = k < corners ? k : 2;
            unsigned rgb = color[mode & MODE_GOURAUD ? from : 0];
            memcpy(corner[k], seen[index[from]], 3 * sizeof(float));
            corner[k][U] = mode & MODE_TEXTURED ? uv[from] & 0xFF : 0;
            corner[k][V] = mode & MODE_TEXTURED ? uv[from] >> 8 & 0xFF : 0;
            corner[k][R] = rgb & 0xFF;
            corner[k][G] = rgb >> 8 & 0xFF;
            corner[k][B] = rgb >> 16 & 0xFF;
        }
        draw->mode = mode;
        draw->attributes[0] = mode & MODE_TEXTURED ? uv[0] & 0xFFFF0000 : 0;
        draw->attributes[1] = mode & MODE_TEXTURED ? uv[1] & 0xFFFF0000 : 0;
        Polygon(draw, q, corners, 0);
    }
}

int StageDraw(const Stage *stage, const MATRIX *view, const int origin[3], int screen,
              OT_TYPE *ot, int ot_length, void *packets, int room, int *lost) {
    Draw draw = {.ot = ot, .next = packets, .ot_length = ot_length, .screen = screen, .room = room};
    /* how much further than its centre a sphere reaches over the sides of the screen */
    float wide = sqrtf(draw.screen * draw.screen + WIDTH * WIDTH);
    float tall = sqrtf(draw.screen * draw.screen + HEIGHT * HEIGHT);

    for (int i = 0; i < stage->count; i++) {
        const StagePiece *piece = &stage->pieces[i];
        float m[3][3], t[3], at[3], r = piece->radius;
        for (int k = 0; k < 3; k++) {
            float a = view->m[k][0] / 4096.0f, b = view->m[k][1] / 4096.0f, c = view->m[k][2] / 4096.0f;
            m[k][0] = a * piece->cosine - c * piece->sine;
            m[k][1] = b;
            m[k][2] = a * piece->sine + c * piece->cosine;
            t[k] = a * (piece->position[0] - origin[0]) + b * (piece->position[1] - origin[1]) +
                   c * (piece->position[2] - origin[2]) + view->t[k];
            at[k] = m[k][0] * piece->center[0] + m[k][1] * piece->center[1] +
                    m[k][2] * piece->center[2] + t[k];
        }
        if (at[Z] + r < NEAR || at[Z] - r > STAGE_FAR ||
            fabsf(at[X]) * draw.screen > WIDTH * at[Z] + r * wide ||
            fabsf(at[Y]) * draw.screen > HEIGHT * at[Z] + r * tall)
            continue;
        draw.behind = piece->behind;
        DrawPiece(&draw, piece->object, m, t);
    }
    *lost = draw.lost;
    return draw.drawn;
}
