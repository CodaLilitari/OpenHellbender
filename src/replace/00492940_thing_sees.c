/* 0x492940, thing_sees(thing): whether it has him ahead of it (src/engine/battle/pilots.c). */
#include "battle_guest.h"

void sub_00492940(void) {
    BATTLE(0x00492940u, sub_00492940_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const int sees = ohb_doing_sees(&b, a);
    battle_put(&b);
    RETURN((uint32_t)sees);
}
