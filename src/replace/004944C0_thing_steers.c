/* 0x4944C0, thing_steers(thing, type, speed, turn, boost, to, how): it flies toward a place, or away from it, as a ship does (src/engine/battle/pilots.c). */
#include "battle_guest.h"

void sub_004944C0(void) {
#ifdef OHB_TEST_BOTH                                     /* what the original finds there is left by whoever was there before: see ohb_doing_steers */
    memset((void *)ADDR(g_esp - 0x24u), 0, 12);
#endif
    BATTLE(0x004944C0u, sub_004944C0_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const OhbActorType *t = (const OhbActorType *)ADDR(ARG(1));
    float f[3];
    for (int i = 0; i < 3; i++) memcpy(&f[i], (const void *)ADDR(g_esp + 12u + 4u * (uint32_t)i), 4);
    ohb_doing_steers(&b, a, t, f[0], f[1], f[2], (int32_t *)ADDR(ARG(5)), (OhbFly)ARG(6));
    battle_put(&b);
    RETURN_VOID();
}
