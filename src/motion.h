#ifndef MOTION_H
#define MOTION_H

/* Animations, played by the game's own ACTION.C (compiled from tenchu-decomp, unmodified).
 * Only plain types here: motion.c sees the headers of the decompilation, and the rest of
 * the port those of PsyZ. */

typedef struct {
    void *data;
    unsigned size;
} MotionFile;

/* The three .AMD files of a stage, which are changed and in use from then on. Returns 0, or -1
 * when one is malformed. */
int MotionLoad(const MotionFile *common, const MotionFile *player, const MotionFile *stage);

#endif
