/* Host test of the motions, 32-bit as LoadMotion() writes pointers over the file: every motion of
 * the good files plays, and corrupted files that pass the checks never make ACTION.C read outside
 * of them. Compiled with the headers of the game. Usage: test_motion <extracted files> <RIKIMARU or AYAME> */
#include "main.exe.h"
#include "action.h"
#include "model.h"
#include "vmemory.h"
#include "../src/motion.h"
extern void *malloc(size_t), *fopen(const char *, const char *);
extern void free(void *), abort(void);
extern size_t fread(void *, size_t, size_t, void *);
extern int fclose(void *), setvbuf(void *, char *, int, unsigned);
extern void *out_ __asm__("stdout");

#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); abort(); } } while (0)
#define PIECES 15

SVECTOR HermiteTable[N_SPLINE_BASIS_ROWS];
MotionRegistType MOTcommon[41] = {{-1}};

/* PsyZ: only touches what it is given */
static volatile unsigned sink;
MATRIX *RotMatrixYXZ(SVECTOR *angles, MATRIX *matrix) {
    sink += angles->vx + angles->vy + angles->vz;
    matrix->m[0][0] = angles->vx;
    return matrix;
}

static MotionFile Load(const char *folder, const char *name) {
    MotionFile file;
    char path[200];
    void *f;
    sprintf(path, "%s/%s", folder, name);
    f = fopen(path, "rb");
    CHECK(f);
    file.data = malloc(1 << 20);
    file.size = fread(file.data, 1, 1 << 20, f);
    fclose(f);
    return file;
}

static int Play(const MotionFile *good) {
    static ModelType pieces[PIECES];
    static ModelType *objects[PIECES];
    static ModelArchiveType model;
    MotionPackType *packs[3];
    MotionFile files[3];
    int i, m, played = 0;
    for (i = 0; i < PIECES; i++) objects[i] = &pieces[i];
    model.n = PIECES;
    model.object = objects;
    for (i = 0; i < 3; i++) {
        files[i].size = good[i].size;
        files[i].data = malloc(good[i].size); /* exact size, for the sanitizer */
        memcpy(files[i].data, good[i].data, good[i].size);
    }
    if (MotionLoad(&files[0], &files[1], &files[2]) < 0) played = -1;
    packs[0] = CommonMotion, packs[1] = PlayerMotion, packs[2] = StageMotion;
    for (i = 0; i < 3 && played >= 0; i++)
        for (m = 0; m < packs[i]->n; m++) {
            MotionRegistType row[2] = {{1}, {-1}};
            MotionManager *manager;
            int step;
            row[0].motion = packs[i]->motion[m];
            manager = SetupMotionManager(&model, row);
            UpdateMotion(manager, 1);
            for (step = 0; manager->loop >= 0 && manager->loop < 2; step++) {
                PlayMotion(manager, 1);
                CHECK(step < 70000);
            }
            vfree(manager->control);
            vfree(manager);
            played++;
        }
    for (i = 0; i < 3; i++) free(files[i].data);
    return played;
}

int main(int argc, char **argv) {
    char name[40];
    MotionFile good[3], tables;
    int n, motions, rejected = 0;
    CHECK(argc == 3);
    setvbuf(out_, 0, 2, 0);
    good[0] = Load(argv[1], "common.amd"), sprintf(name, "%s/model.amd", argv[2]), good[1] = Load(argv[1], name), good[2] = Load(argv[1], "stage.amd");
    tables = Load(argv[1], "main.dat"); /* HermiteTable is at 0x800868A4 */
    memcpy(HermiteTable, (char *)tables.data + 0x3000 + 0x8A4, sizeof(HermiteTable));
    motions = Play(good);
    CHECK(motions > 0);
    { /* with two keys at the same time, see CheckKeys(): it plays, and three of them or two at the start are rejected */
        MotionFile set[3];
        const unsigned *offsets;
        int i, seen = 0;
        set[0] = good[0], set[1] = good[1], set[2] = Load(argv[1], "stage3/stage.amd");
        CHECK(Play(set) > 0);
        offsets = (const unsigned *)((char *)set[2].data + 4);
        for (i = 0; i < *(int *)set[2].data; i++) {
            char *one = (char *)set[2].data + offsets[i];
            const unsigned *parts = (const unsigned *)(one + 8);
            int j, k;
            for (j = 0; j <= *(unsigned char *)one; j++) {
                MotionElementType *key = (MotionElementType *)(one + parts[j]);
                int old;
                for (k = 1; key[k].time < *(short *)(one + 4) && key[k].time != key[k - 1].time; k++) ;
                if (key[k].time != key[k - 1].time || key[k].time >= *(short *)(one + 4)) continue;
                seen++;
                old = key[k + 1].time;
                key[k + 1].time = key[k].time;
                CHECK(Play(set) < 0);
                key[k + 1].time = key[k].time - 1; /* and back is not good either */
                CHECK(Play(set) < 0);
                key[k + 1].time = old;
            }
        }
        printf("motions of stage 3: %d parts with two keys at once\n", seen);
        CHECK(seen >= 3 && Play(set) > 0);
    }
    srand(1);
    for (n = 0; n < 1000; n++) {
        MotionFile *file = &good[n % 3];
        unsigned at = (unsigned)rand() % (n & 1 && file->size > 1024 ? 1024 : file->size - 1);
        unsigned char *bytes = file->data, old[2];
        unsigned size = file->size;
        old[0] = bytes[at], old[1] = bytes[at + 1];
        bytes[at] = rand();
        bytes[at + 1] = rand();
        if (n % 7 == 0) file->size = (unsigned)rand() % size;
        rejected += Play(good) < 0;
        file->size = size;
        bytes[at] = old[0];
        bytes[at + 1] = old[1];
    }
    printf("motions: %d played; 1000 corrupted sets, %d rejected\n", motions, rejected);
    return 0;
}
