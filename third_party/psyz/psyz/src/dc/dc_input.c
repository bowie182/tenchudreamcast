// Dreamcast input backend: the maple controller in port A is PS1 pad 0, port 1
// stays disconnected. Port 0 always reports a pad (idle when nothing is
// plugged) so the game never waits on a missing controller.
// shortcut: Dreamcast pads have no Select/L2/R2/R3; map them when a menu needs one.
#include <arch/irq.h>
#include <dc/maple.h>
#include <dc/maple/controller.h>
#include <psyz.h>
#include <libetc.h>
#include <string.h>
#include "dc_trigger.h"

void MyPadInit(int mode) { (void)mode; }

// Bit 0: L, bit 1: R. dc_gpu.c asks too, at each vblank, for its chords.
unsigned Psyz_DcTriggers(const cont_state_t* st) {
    static Trigger triggers[2];
    int old = irq_disable();
    unsigned down = TriggerDown(&triggers[0], st->ltrig) | TriggerDown(&triggers[1], st->rtrig) << 1;
    irq_restore(old);
    return down;
}

static u_long ReadButtons(const cont_state_t* st) {
    static const struct { uint32_t dc; u_long ps; } map[] = {
        {CONT_Y, PADRup},       {CONT_A, PADRdown},     {CONT_X, PADRleft},
        {CONT_B, PADRright},    {CONT_DPAD_UP, PADLup}, {CONT_DPAD_DOWN, PADLdown},
        {CONT_DPAD_LEFT, PADLleft}, {CONT_DPAD_RIGHT, PADLright}, {CONT_START, PADstart},
    };
    u_long pressed = 0;
    unsigned triggers = Psyz_DcTriggers(st);
    for (unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++)
        if (st->buttons & map[i].dc)
            pressed |= map[i].ps;
    if (triggers & 1)
        pressed |= PADL1;
    if (triggers & 2)
        pressed |= PADR1;
    return pressed;
}

void Psyz_PadsPoll(void) {
    char frame[PSYZ_PAD_BUF_LEN];
    maple_device_t* dev = maple_enum_dev(0, 0);
    cont_state_t* st = dev && (dev->info.functions & MAPLE_FUNC_CONTROLLER)
                           ? (cont_state_t*)maple_dev_status(dev)
                           : NULL;
    u_long pressed = st ? ReadButtons(st) : 0;
    PsyzControllerKind kind = Psyz_PadsSetKind(0, 0, PSYZ_CTRL_QUERY_KIND);
    int analog = kind == PSYZ_CTRL_ANALOG_PAD || kind == PSYZ_CTRL_ANALOG_STICK;

    // same wire layout as psp_input.c: high byte (d-pad, Start) in byte 2,
    // low byte (face buttons, L1/R1) in byte 3, both active-low
    memset(frame, 0, sizeof(frame));
    frame[1] = (char)(analog ? kind : PSYZ_CTRL_DIGITAL_PAD);
    frame[2] = (char)(~(pressed >> 8) & 0xFF);
    frame[3] = (char)(~pressed & 0xFF);
    if (analog) {
        frame[4] = (char)0x80; // right stick centred
        frame[5] = (char)0x80;
        frame[6] = (char)(st ? st->joyx + 128 : 0x80);
        frame[7] = (char)(st ? st->joyy + 128 : 0x80);
    }
    Psyz_PadsSet(0, frame, sizeof(frame));

    memset(frame, 0xFF, sizeof(frame));
    Psyz_PadsSet(1, frame, sizeof(frame));
}
