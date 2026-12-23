/*
 * 0x463AA0, ship_step: one step of the player's ship, by the engine's flight
 * model (src/engine/flight/ship.h). The controls are the original's: the six
 * turn keys' ramps, which 0x4649F0 keeps, the stick, the throttle's keys and
 * the turbo. What it does with the pointer, a twist grip, a throttle lever or
 * the autopilot stays the lifted body's, and so does Ctrl, which cuts the
 * throttle while one of two flags is set.
 */
#include <string.h>
#include "replace.h"
#include "../engine/flight/ship.h"

static int32_t word(uint32_t va) { return (int32_t)MEM32(va); }
static int key(uint32_t function) { return MEM8(0x5B36C0u + MEM32(function)) != 0; }
static void call(void (*sub)(void)) { g_esp -= 4u, MEM32(g_esp) = 0, sub(); }

/* How far the stick is from its middle, past the dead zone: 0x10000 at the end of its way. */
static int32_t way(int32_t at, int32_t middle, int32_t least, int32_t most, int32_t dead) {
    if (middle - dead > at) return (int32_t)((int64_t)(at - middle) * 0x10000 / (middle - least));
    if (middle + dead < at) return (int32_t)((int64_t)(at - middle) * 0x10000 / (most - middle));
    return 0;
}

void sub_00463AA0(void) {
    const int stick = word(0x512578u);
    if (g_alias_entry || ohb_use_lifted(0x00463AA0u) || word(0x5126C4u) || word(0x512660u) || word(0x5B39E8u) || stick >= 3 ||
        (MEM8(0x5B36DDu) && (word(0x512570u) || word(0x5126A4u)))) {
        sub_00463AA0_lifted();
        return;
    }
    OR_BOTH(0x00463AA0u, sub_00463AA0_lifted);
    ENTER(0x00463AA0u);
    const int32_t seconds = word(0x59D14Cu);
    if (!seconds) RETURN_VOID();
    /* What it calls works as deep in the stack as below the original's own
     * 0x2C4 bytes, for what that leaves there. */
    const uint32_t entry = g_esp, frame = g_esp - 0x2C4u;
    g_esp = frame;
    static const uint32_t held[OHB_TURN_KEYS] = { 0x62D6D0u, 0x62D670u, 0x62D668u, 0x62D638u, 0x62D674u, 0x62D66Cu };
    OhbControls c = { 0 };
    OhbShip s;
    for (int i = 0; i < OHB_TURN_KEYS; i++) c.held[i] = word(held[i]);
    if (stick > 1) {
        call(sub_0045BF90);                              /* joystick_poll */
        const int32_t dead = word(0x512748u) ? (int32_t)((int64_t)word(0x51274Cu) * word(0x51257Cu) >> 16) : 0;
        c.turn = way(word(0x5B3660u), word(0x5B36A0u), word(0x5B3674u), word(0x59D350u), dead);
        c.nose_up = way(word(0x5B366Cu), word(0x5B388Cu), word(0x5B3800u), word(0x59D1FCu), dead);
    }
    c.level = word(0x5126C0u) != 0;
    if (!word(0x503BC8u)) {                              /* a demo has its throttle from the file */
        c.slower = key(0x51277Cu) || word(0x59D13Cu) == 1;
        c.faster = key(0x512778u) || word(0x59D138u) == 1;
    }
    c.boost = word(0x612220u) == 22 ? word(0x5126B4u) ? 9 : 3 : 1;

    memcpy(s.at, (const void *)ADDR(0x5B3830u), sizeof s.at + sizeof s.angle);
    memcpy(s.speed, (const void *)ADDR(0x50CC48u), sizeof s.speed + sizeof s.rate);
    memcpy(s.attitude, (const void *)ADDR(0x62D5E8u), sizeof s.attitude);
    s.throttle = word(0x512588u);
    /* The hand on the stick in the cockpit (0x41FDE0) goes with the controls. */
    int32_t turn, down, roll;
    ohb_controls_ask(&c, &turn, &down, &roll);
    g_esp -= 8u, MEM32(g_esp) = (uint32_t)(turn * 0x100 / 9362), MEM32(g_esp + 4u) = (uint32_t)(down * 0x100 / 9362);
    call(sub_0041FDE0);
    g_esp = entry;

    ohb_ship_step(&s, &c, seconds);
    memcpy((void *)ADDR(0x5B3830u), s.at, sizeof s.at + sizeof s.angle);
    memcpy((void *)ADDR(0x5B384Cu), s.axis, sizeof s.axis);
    memcpy((void *)ADDR(0x50CC48u), s.speed, sizeof s.speed + sizeof s.rate);
    memcpy((void *)ADDR(0x5B3810u), s.rate, sizeof s.rate);
    memcpy((void *)ADDR(0x5B3A00u), s.velocity, sizeof s.velocity);
    memcpy((void *)ADDR(0x62D5E8u), s.attitude, sizeof s.attitude);
    /* The matrix begins with two numbers that mean nothing. The second is
     * whatever the stack had where the product was made (0x4632F0). */
    MEM32(0x62D5E4u) = MEM32(frame - 244u);
    MEM32(0x512588u) = (uint32_t)s.throttle;
    MEM32(0x5B3A14u) = 0;
    RETURN_VOID();
}
