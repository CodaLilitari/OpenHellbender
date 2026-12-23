/*
 * 0x410B80, quakes_shot(z, x, y, weapon): a shot has hit the ground or a box
 * there, which opens doors, by the engine's ohb_quakes_shot
 * (src/engine/world/quakes.h). The other players are told of it as they were.
 */
#include "quakes_guest.h"

/* 0x432570(which, a box's?, x, y, z) */
static void tell_others(int which, int box, const int32_t at[3]) {
    const uint32_t esp = g_esp;
    if (which < 0 || !MEM32(0x5B3340u)) return;
    quake_push((uint32_t)at[2]), quake_push((uint32_t)at[1]), quake_push((uint32_t)at[0]), quake_push((uint32_t)box), quake_push((uint32_t)which), quake_push(0);
    sub_00432570();
    g_esp = esp;
}

void sub_00410B80(void) {
    static OhbGuestQuakes g;
    OR_LIFTED(0x00410B80u, sub_00410B80_lifted);
    ENTER(0x00410B80u);
    const int32_t at[3] = { (int32_t)ARG(1), (int32_t)ARG(2), (int32_t)ARG(0) }, weapon = (int32_t)ARG(3);
    int which[2];
    quakes_take(&g);
    const OhbQuakeHost host = quake_host(&g);
    ohb_quakes_shot(&g.all, &g.earth, at, weapon, &host, which);
    quakes_put(&g);
    tell_others(which[0], 1, at), tell_others(which[1], 0, at);
    RETURN_VOID();
}
