/* Host test of the loaders: the good files open, and truncated or corrupted ones never
 * read outside of the file (built with the address sanitizer).
 * Usage: test_mad <mad> <tpd> <map> <objects> <con> */
#undef NDEBUG
#include "../src/stage.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROOM 1800

/* The part of PsyZ mad.c uses, touching all the memory it is given */
static volatile unsigned sink;
static void Touch(const void *data, size_t size) {
    for (size_t i = 0; i < size; i++) sink += ((const u_char *)data)[i];
}
MATRIX *CompMatrix(MATRIX *a, MATRIX *b, MATRIX *out) { *out = *b; Touch(a, sizeof *a); return out; }
void SetRotMatrix(MATRIX *m) { Touch(m, sizeof *m); }
void SetTransMatrix(MATRIX *m) { Touch(m, sizeof *m); }
long NormalClip(long a, long b, long c) { (void)a; (void)b; (void)c; return 1; }
static int lowest; /* of the vertices, down */
long RotTransPers(SVECTOR *a, int *xy, int *p, int *flag) {
    Touch(a, sizeof *a);
    if (a->vy > lowest) lowest = a->vy;
    *xy = *p = *flag = 0;
    return 1;
}
int rcos(int a) { return a < 1024 || a > 3072 ? 4096 : -4096; }
int rsin(int a) { (void)a; return 0; }
static OT_TYPE *table; /* of the stage, and the nearest place of it that is used */
static long nearest;
static int leftovers; /* green ones without texture: only the polygon that has two corners in the same place */
void AddPrim(void *ot, void *p) {
    const u_char *color = (const u_char *)p + sizeof(OT_TYPE) + MAD_DEPTH_WORDS * 4;
    if (table && (OT_TYPE *)ot - table < nearest) nearest = (OT_TYPE *)ot - table;
    Touch(p, 8);
    leftovers += !(color[3] & MODE_TEXTURED) && color[1] > 2 * color[0];
}
int DrawSync(int mode) { return mode; }
int LoadImage(RECT *r, u_long *data) { Touch(data, r->w * r->h * 2); return 0; }

static u_char *Load(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    assert(f);
    u_char *data = malloc(1 << 20);
    *size = fread(data, 1, 1 << 20, f);
    fclose(f);
    return data;
}

static MATRIX one; /* of all the pieces */
static const void *Pose(int piece) {
    (void)piece;
    return &one;
}

static int Try(const u_char *data, size_t size, int is_mad) {
    u_char *copy = malloc(size ? size : 1); /* exact size: the sanitizer sees any overrun */
    memcpy(copy, data, size);
    int result;
    if (is_mad) {
        Mad mad;
        MATRIX view = {0};
        OT_TYPE ot[4];
        result = MadOpen(&mad, copy, size);
        if (!result) {
            void *packets = malloc(MadPacketBytes(&mad) + 1);
            MadDraw(&mad, &view, Pose, 0, ot, 4, packets);
            free(packets);
        }
    } else
        result = TpdUpload(copy, size);
    free(copy);
    return result;
}

/* Opens a stage and looks around from its middle; the most primitives sent, or -1 */
static int TryStage(u_char *const file[3], const size_t size[3]) {
    static u_char packets[ROOM * MAD_PACKET_BYTES];
    static OT_TYPE ot[4608];
    static const short turns[4][2] = {{4096, 0}, {0, 4096}, {-4096, 0}, {0, -4096}};
    const int origin[3] = {-45318, 0, -43068};
    u_char *copy[3];
    Stage stage;
    int most = -1;
    for (int i = 0; i < 3; i++) {
        copy[i] = malloc(size[i] ? size[i] : 1);
        memcpy(copy[i], file[i], size[i]);
    }
    if (StageOpen(&stage, copy[0], size[0], copy[1], size[1], copy[2], size[2]) == 0) {
        for (int i = 0; i < 4; i++) {
            short c = turns[i][0], s = turns[i][1];
            MATRIX view = {{{c, 0, s}, {0, 4096, 0}, {-s, 0, c}}, {0, 850, 3000}};
            int lost, drawn = StageDraw(&stage, &view, origin, 320, ot, 4608, packets, ROOM, &lost);
            assert(drawn <= ROOM);
            most = drawn + lost > most ? drawn + lost : most;
        }
        free(stage.pieces);
    }
    for (int i = 0; i < 3; i++) free(copy[i]);
    return most;
}

/* All around the leftover of the first stage, which showed as a bright triangle */
static void TestLeftover(char **path) {
    static u_char packets[ROOM * MAD_PACKET_BYTES];
    static OT_TYPE ot[4608];
    size_t size[3];
    Stage stage;
    int seen = 0;
    u_char *file[3];
    for (int i = 0; i < 3; i++) file[i] = Load(path[i], &size[i]);
    assert(StageOpen(&stage, file[0], size[0], file[1], size[1], file[2], size[2]) == 0);
    int bushes = 0; /* not sent behind, as whoever stands in them has some of their leaves before */
    for (int i = 0; i < stage.count; i++) bushes += stage.pieces[i].behind == 0;
    printf("stage: %d bushes\n", bushes);
    assert(bushes == 12);
    leftovers = 0;
    table = ot, nearest = 4608;
    for (int i = 0; i < 2000; i++) {
        const int origin[3] = {-52500, -1000, 24500};
        double angle = i * 0.0314159;
        short c = 4096 * cos(angle), s = 4096 * sin(angle);
        MATRIX view = {{{c, 0, s}, {0, 4096, 0}, {-s, 0, c}}, {i % 7 * 50, i % 11 * 50, 2000 + i}};
        int lost;
        seen += StageDraw(&stage, &view, origin, 320, ot, 4608, packets, ROOM, &lost);
    }
    printf("stage: the leftover is drawn %d times of 2000\n", leftovers);
    assert(seen > 2000 && leftovers == 0);
    table = NULL;
    assert(nearest >= 55 * 16 / 4); /* else the floor covers the feet, as it did */
    free(stage.pieces);
    for (int i = 0; i < 3; i++) free(file[i]);
}

static void TestStage(char **path) {
    u_char *file[3];
    size_t size[3];
    for (int i = 0; i < 3; i++) file[i] = Load(path[i], &size[i]);
    int most = TryStage(file, size), rejected = 0;
    assert(most > 0);
    for (int n = 0; n < 3000; n++) {
        int which = n % 3;
        size_t at = (size_t)rand() % (n & 1 ? 256 : size[which] - 4), whole = size[which];
        u_char old[4], *data = file[which];
        memcpy(old, data + at, 4);
        for (int i = 0; i < 4; i++) data[at + i] = rand();
        rejected += TryStage(file, size) < 0;
        memcpy(data + at, old, 4);
        size[which] = (size_t)rand() % whole;
        TryStage(file, size);
        size[which] = whole;
    }
    printf("stage: up to %d primitives in view, 3000 corrupted copies, %d rejected\n", most, rejected);
    for (int i = 0; i < 3; i++) free(file[i]);
}

/* Below a floor nothing is drawn: what crosses it ends there. As for who swims */
static void TestFloor(const u_char *data, size_t size) {
    static MATRIX view = {{{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}, {0, 0, 0}};
    static OT_TYPE ot[4];
    int all, some, none;
    Mad mad;
    assert(MadOpen(&mad, data, size) == 0);
    void *packets = malloc(MadPacketBytes(&mad));
    /* all the pieces are at the same place, for CompMatrix() above */
    one = view;
    lowest = -32768;
    all = MadDraw(&mad, &view, Pose, 0, ot, 4, packets);
    int bottom = lowest;
    int floor[4] = {0, 4096, 0, bottom / 4};
    MadFloor = floor;
    lowest = -32768;
    some = MadDraw(&mad, &view, Pose, 0, ot, 4, packets);
    printf("floor: from %d to %d primitives, the lowest at %d instead of %d\n", all, some, lowest, bottom);
    assert(bottom > 100 && some > 0 && some < all && abs(lowest - floor[3]) <= 1);
    floor[3] = -10000;
    none = MadDraw(&mad, &view, Pose, 0, ot, 4, packets);
    floor[3] = bottom;
    assert(none == 0 && MadDraw(&mad, &view, Pose, 0, ot, 4, packets) == all);
    MadFloor = NULL;
    memset(&one, 0, sizeof one);
    free(packets);
}

int main(int argc, char **argv) {
    assert(argc >= 6);
    srand(1);
    TestLeftover(argv + 3);
    TestStage(argv + 3);
    for (int is_mad = 0; is_mad < 2; is_mad++) {
        size_t size;
        u_char *data = Load(argv[is_mad ? 1 : 2], &size);
        assert(Try(data, size, is_mad) == 0);
        if (is_mad) TestFloor(data, size);
        assert(Try(data, size / 2, is_mad) < 0);
        for (size_t cut = 0; cut < size; cut += 7) Try(data, cut, is_mad);
        int rejected = 0;
        for (int n = 0; n < 20000; n++) {
            u_char old[4];
            size_t at = (size_t)rand() % (n & 1 ? 256 : size - 4);
            memcpy(old, data + at, 4);
            for (int i = 0; i < 4; i++) data[at + i] = rand();
            rejected += Try(data, size, is_mad) < 0;
            memcpy(data + at, old, 4);
        }
        printf("%s: 20000 corrupted copies, %d rejected\n", is_mad ? "mad" : "tpd", rejected);
        free(data);
    }
    for (int n = 6; n < argc; n++) { /* every other model of the disc */
        size_t size;
        u_char *data = Load(argv[n], &size);
        if (Try(data, size, 1) != 0) printf("%s\n", argv[n]);
        assert(Try(data, size, 1) == 0);
        for (int k = 0; k < 200; k++) {
            u_char old[4];
            size_t at = (size_t)rand() % (size - 4);
            memcpy(old, data + at, 4);
            for (int i = 0; i < 4; i++) data[at + i] = rand();
            Try(data, size, 1);
            memcpy(data + at, old, 4);
        }
        free(data);
    }
    printf("mad: and %d more models\n", argc - 6);
}
