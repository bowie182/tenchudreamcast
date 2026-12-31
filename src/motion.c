/* What ACTION.C needs from the rest of the game. */
#include "common.h"
#include "main.exe.h"
#include "action.h"
#include "model.h"
#include "vmemory.h"

#include "motion.h"

extern void abort(void);
extern void *malloc(size_t size);
extern void free(void *memory);

/* Globals of MAIN.EXE */
MotionPackType *MotionPack, *CommonMotion, *PlayerMotion, *StageMotion;
SVECTOR *SplineRow;
s16 SplineFrac, SplineFracOld = -1;
char msg_no_motion_data[] = "NO MOTION DATA";

const char *SystemOutSaid; /* for who has abort() */
void SystemOut(unsigned char *message)
{
    SystemOutSaid = (char *)message;
    printf("tenchu: SystemOut: %s\n", message);
    abort();
}

void *valloc(u32 size)
{
    void *memory = malloc(size);
    if (memory == 0)
        SystemOut((unsigned char *)"NO MEMORY");
    return memory;
}

/* KillHumanoid() writes to what it has just freed, 21 blocks earlier, and so does the rest of
 * the frame when Think3callaid() replaces a character by another: they wait their turn */
void vfree(void *memory)
{
    static void *waiting[256];
    static unsigned next;
    void **slot = &waiting[next++ % 256];

    free(*slot);
    *slot = memory;
}

/* As in 3DCTRL.C */
void UpdateCoordinate(ModelType *model)
{
    RotMatrixYXZ(&model->rotate, &model->locate.coord);
    model->locate.flg = 0;
}

/* The keys of a part: they start at 0, never go back, and the last one is at `time`. Two can be at the same time, a pose that changes at
 * once, as in the motion 365 of STAGE3.AMD, STAGE6.AMD and TRIAL9.AMD, from 57 to 57 and from 89 to 89: GetSpline() never stops between
 * them. Three, or two at the start, would divide by 0 in UpdateSplineControl() */
static int CheckKeys(const u8 *motion, u32 size, u32 header, u32 at, s16 time)
{
    const MotionElementType *key;
    s16 previous;
    int same = 1;

    if ((at & 1) || at < header || at > size)
        return -1;
    key = (const MotionElementType *)(motion + at);
    size = (size - at) / sizeof(*key);
    if (size == 0 || key->time != 0)
        return -1;
    for (previous = 0; previous < time; previous = key->time)
    {
        key++;
        if (--size == 0 || key->time < previous || (key->time == previous && same))
            return -1;
        same = key->time == previous;
    }
    return previous == time ? 0 : -1;
}

/* Every offset and key of an .AMD file is sound */
static int CheckMotions(const void *data, unsigned size)
{
    const u8 *file = data;
    const u32 *offsets = (const u32 *)(file + 4);
    u32 count, i, j, end;

    if (size < 4 || (count = *(const u32 *)file) == 0 || count > 0x7FFF ||
        count > (size - 4) / 4)
        return -1;
    /* Each motion inside of its own part of the file: LoadMotion() relocates them in place */
    for (i = 0; i < count; i++)
    {
        const MotionDataType *motion = (const MotionDataType *)(file + offsets[i]);
        const u32 *parts = (const u32 *)(file + offsets[i] + 8);
        u32 header;

        end = i + 1 < count ? offsets[i + 1] : size;
        if ((offsets[i] & 3) || offsets[i] < 4 + count * 4 || end > size || offsets[i] > end ||
            end - offsets[i] < 12)
            return -1;
        header = 8 + (motion->n + 1) * 4;
        if (motion->n == 0 || motion->time < 0 || end - offsets[i] < header)
            return -1;
        for (j = 0; j <= motion->n; j++)
            if (CheckKeys((const u8 *)motion, end - offsets[i], header, parts[j], motion->time) < 0)
                return -1;
    }
    return 0;
}

int MotionLoad(const MotionFile *common, const MotionFile *player, const MotionFile *stage)
{
    if (CheckMotions(common->data, common->size) < 0 || CheckMotions(player->data, player->size) < 0 ||
        CheckMotions(stage->data, stage->size) < 0)
        return -1;
    CommonMotion = LoadMotion(common->data);
    PlayerMotion = LoadMotion(player->data);
    StageMotion = LoadMotion(stage->data);
    return 0;
}
