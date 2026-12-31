#ifndef DC_TRIGGER_H
#define DC_TRIGGER_H
// Tenchu: when a trigger, 0 to 255, counts as pressed. Not by a fixed point of
// its travel, which comes late both ways: it is pressed as soon as it goes in
// by TRIGGER_MOVE, and released as soon as it comes back by as much from the
// farthest that it got. Less than that is a finger that trembles.
enum { TRIGGER_MOVE = 40, TRIGGER_REST = 24 };
typedef struct {
    int down, edge; // edge: the farthest in while pressed, the farthest out while not
} Trigger;

static inline int TriggerDown(Trigger* t, int at) {
    if (t->down ? at > t->edge : at < t->edge)
        t->edge = at;
    if (t->down ? at < TRIGGER_REST || t->edge - at >= TRIGGER_MOVE : at - t->edge >= TRIGGER_MOVE) {
        t->down = !t->down;
        t->edge = at;
    }
    return t->down;
}
#endif
