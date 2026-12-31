#include "mad.h"

#include <string.h>

/* Every offset comes from a file, so each one is checked once in MadOpen();
 * MadDraw() then trusts them. */
typedef struct {
    short np, nc;     /* parent id, own id */
    short x, y, z, pad;
    unsigned tmd;     /* offset from the first Piece */
} Piece;

#define MAD_HEADER 8
#define TMD_HEADER 12

static const Piece *Pieces(const Mad *mad) {
    return (const Piece *)(mad->data + MAD_HEADER);
}

const TmdObject *MadObject(const Mad *mad, int piece) {
    return (const TmdObject *)(mad->data + MAD_HEADER + Pieces(mad)[piece].tmd + TMD_HEADER);
}

static int Fits(size_t size, size_t offset, size_t count, size_t stride) {
    return (offset & 3) == 0 && offset <= size && count <= (size - offset) / stride;
}

int MadPrimitiveWords(int mode) {
    int corners = mode & MODE_QUAD ? 4 : 3;
    return (mode & MODE_TEXTURED ? corners : 0) + (mode & MODE_GOURAUD ? corners : 1) + 2;
}

static int CheckObject(const Mad *mad, size_t base) {
    if (!Fits(mad->size, base, 1, sizeof(TmdObject)))
        return -1;
    const TmdObject *object = (const TmdObject *)(mad->data + base);
    size_t left = mad->size - base;
    if (!Fits(left, object->vertices, object->vertex_count, sizeof(SVECTOR)))
        return -1;
    if (object->vertex_count > MAD_MAX_VERTICES)
        return -1;
    size_t at = object->primitives;
    for (unsigned i = 0; i < object->primitive_count; i++) {
        if (!Fits(left, at, 1, 4))
            return -1;
        const u_char *p = mad->data + base + at;
        int mode = p[3], words = MadPrimitiveWords(mode);
        /* only unlit polygons, 0x21 plus the four bits above, and the one of ANI.MAD that is not */
        int lit = mode == MODE_LIT && p[2] == 4;
        words += lit;
        if ((!lit && ((mode & ~0x1E) != 0x21 || !(p[2] & 1))) || p[1] != words || !Fits(left, at + 4, words, 4))
            return -1;
        const u_short *index = (const u_short *)(p + 4 + (lit ? 3 : words - 2) * 4) + lit;
        for (int c = 0; c < (mode & MODE_QUAD ? 4 : 3); c++)
            if (index[c << lit] >= object->vertex_count)
                return -1;
        at += 4 + words * 4;
    }
    return (int)object->primitive_count;
}

int MadOpen(Mad *mad, const void *data, size_t size) {
    memset(mad, 0, sizeof(*mad));
    mad->data = data;
    mad->size = size;
    if (size < MAD_HEADER)
        return -1;
    mad->pieces = *(const short *)(mad->data + 4);
    if (mad->pieces < 1 || mad->pieces > MAD_MAX_PIECES ||
        !Fits(size, MAD_HEADER, mad->pieces, sizeof(Piece)))
        return -1;
    const Piece *pieces = Pieces(mad);
    for (int i = 0; i < mad->pieces; i++) {
        mad->parent[i] = -1;
        memcpy(mad->offset[i], &pieces[i].x, sizeof(mad->offset[i]));
        for (int j = 0; j < i && pieces[i].np >= 0; j++)
            if (pieces[j].nc == pieces[i].np)
                mad->parent[i] = j;
        if (pieces[i].np >= 0 && mad->parent[i] < 0)
            return -1; /* no such parent, or it comes later */
        if (pieces[i].tmd > size)
            return -1;
        int count = CheckObject(mad, MAD_HEADER + pieces[i].tmd + TMD_HEADER);
        if (count < 0)
            return -1;
        mad->primitives += count;
    }
    return 0;
}

size_t MadPacketBytes(const Mad *mad) { return mad->primitives * MAD_PACKET_BYTES; }

const int *MadFloor, *MadGround;

int MadNearer = MAD_NEARER;

static int DrawObject(const TmdObject *object, const MATRIX *at, OT_TYPE *ot, int ot_length, u_char **packets) {
    /* each vertex once, as several polygons share it */
    static struct {
        int xy, depth, flag, far;
    } seen[MAD_MAX_VERTICES];
    SVECTOR *vertices = (SVECTOR *)((u_char *)object + object->vertices);
    const u_char *p = (const u_char *)object + object->primitives;
    int drawn = 0, dummy;

    static u_char below[MAD_MAX_VERTICES];
    int down[3] = {0}, from = 0, sole[3] = {0}, height = 0;

    if (MadFloor) { /* the vertical, as the piece sees it, and how far under the floor its origin is */
        for (int i = 0; i < 3; i++)
            for (int k = 0; k < 3; k++)
                down[i] += at->m[k][i] * MadFloor[k] / 4096;
        for (int k = 0; k < 3; k++)
            from += (int)((long long)at->t[k] * MadFloor[k] / 4096);
        from -= MadFloor[3];
    }
    if (MadGround && MadGround[3] > 0) { /* the same, from the camera */
        for (int i = 0; i < 3; i++)
            for (int k = 0; k < 3; k++)
                sole[i] += at->m[k][i] * MadGround[k] / 4096;
        for (int k = 0; k < 3; k++)
            height += (int)((long long)at->t[k] * MadGround[k] / 4096);
    }
    for (unsigned i = 0; i < object->vertex_count; i++) {
        SVECTOR vertex = vertices[i];
        if (MadFloor) {
            int under = from + (vertex.vx * down[0] + vertex.vy * down[1] + vertex.vz * down[2]) / 4096;
            below[i] = under > 0;
            if (under > 0) {
                vertex.vx -= down[0] * under / 4096;
                vertex.vy -= down[1] * under / 4096;
                vertex.vz -= down[2] * under / 4096;
            }
        }
        seen[i].depth = RotTransPers(&vertex, &seen[i].xy, &dummy, &seen[i].flag);
        int far = seen[i].depth * 4;
        if (MadGround && MadGround[3] > 0) {
            int under = height + (vertex.vx * sole[0] + vertex.vy * sole[1] + vertex.vz * sole[2]) / 4096;
            if (under > MadGround[3])
                far = (int)((float)far * MadGround[3] / under);
        }
        far -= far / 2 < MadNearer ? far / 2 : MadNearer; /* close to the camera, its own parts are still one before the other */
        seen[i].far = far < 1 ? 1 : far > 0x7FFF ? 0x7FFF : far;
    }
    for (unsigned i = 0; i < object->primitive_count; i++) {
        int mode = p[3], double_sided = p[2] & FLAG_DOUBLE_SIDED, words = MadPrimitiveWords(mode);
        int corners = mode & MODE_QUAD ? 4 : 3, lit = mode == MODE_LIT;
        const unsigned *uv = (const unsigned *)(p + 4);
        const unsigned *color = uv + (mode & MODE_TEXTURED ? corners : 0);
        words += lit;
        const u_short *index = (const u_short *)(uv + (lit ? 3 : words - 2)) + lit; /* each after its normal */
        int xy[4], far[4] = {0}, depth = 0, flag = 0, hidden = MadFloor != NULL;
        p += 4 + words * 4;

        for (int c = 0; c < corners; c++) {
            int vertex = index[c << lit];
            xy[c] = seen[vertex].xy;
            far[c] = seen[vertex].far;
            depth += seen[vertex].depth;
            flag |= seen[vertex].flag;
            hidden = hidden && below[vertex];
        }
        if (hidden)
            continue;
        depth /= corners;
        /* bit 31: off the range of the GTE, so behind the camera or far off the screen */
        if (flag < 0 || depth <= 0 || depth >= ot_length)
            continue;
        if (!double_sided && NormalClip(xy[0], xy[1], xy[2]) <= 0)
            continue;

        /* The TMD mode is the GPU command plus 1, and the GPU wants for each corner its
         * colour (the first one always), its position and its UV. */
        unsigned *out = (unsigned *)(*packets + sizeof(OT_TYPE)), *start = out;
        *out++ = MAD_DEPTH(0);
        *out++ = far[0] | (unsigned)far[1] << 16;
        *out++ = far[2] | (unsigned)far[3] << 16;
        for (int c = 0; c < corners; c++) {
            if (c == 0)
                *out++ = (color[0] & 0xFFFFFF) | (unsigned)(mode & ~1) << 24;
            else if (mode & MODE_GOURAUD)
                *out++ = color[c] & 0xFFFFFF;
            *out++ = xy[c];
            if (mode & MODE_TEXTURED)
                *out++ = uv[c];
        }
        setlen(*packets, out - start);
        AddPrim(&ot[depth], *packets);
        *packets += MAD_PACKET_BYTES;
        drawn++;
    }
    return drawn;
}

static MATRIX world[MAD_MAX_PIECES];

const MATRIX *MadWorld(int piece) { return &world[piece]; }

int MadDraw(const Mad *mad, MATRIX *view, const void *(*pose)(int piece), unsigned hidden,
            OT_TYPE *ot, int ot_length, void *packets) {
    u_char *next = packets;
    int drawn = 0;

    for (int i = 0; i < mad->pieces; i++) {
        MATRIX local = *(const MATRIX *)pose(i);
        CompMatrix(mad->parent[i] < 0 ? view : &world[mad->parent[i]], &local, &world[i]);
        if (i < 32 && (hidden >> i & 1))
            continue;
        SetRotMatrix(&world[i]);
        SetTransMatrix(&world[i]);
        drawn += DrawObject(MadObject(mad, i), &world[i], ot, ot_length, &next);
    }
    return drawn;
}

/* One block of a TIM: its size, the rectangle in VRAM and the texels */
static size_t UploadBlock(const u_char *data, size_t size, size_t at) {
    if (!Fits(size, at, 3, 4))
        return 0;
    unsigned length = *(const unsigned *)(data + at);
    RECT rect = *(const RECT *)(data + at + 4);
    if (rect.x < 0 || rect.y < 0 || rect.w <= 0 || rect.h <= 0 || rect.x + rect.w > 1024 ||
        rect.y + rect.h > 512 || length > size - at ||
        length < 12 + (size_t)rect.w * rect.h * 2)
        return 0;
    LoadImage(&rect, (u_long *)(data + at + 12));
    return at + length;
}

/* Texture pack (.TPD): id, count, offsets from the first offset, TIM files */
int TpdUpload(const void *file, size_t size) {
    const u_char *data = file;
    if (size < 8)
        return -1;
    unsigned count = *(const u_short *)(data + 4);
    if (!Fits(size, 8, count, 4))
        return -1;
    for (unsigned i = 0; i < count; i++) {
        unsigned offset = ((const unsigned *)(data + 8))[i];
        size_t at = 8 + (size_t)offset;
        if (offset > size || !Fits(size, at, 2, 4))
            return -1;
        int has_clut = *(const unsigned *)(data + at + 4) & 8;
        at += 8;
        if (has_clut && !(at = UploadBlock(data, size, at)))
            return -1;
        if (!UploadBlock(data, size, at))
            return -1;
    }
    DrawSync(0);
    return 0;
}
