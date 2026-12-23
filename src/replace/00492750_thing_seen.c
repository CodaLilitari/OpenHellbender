/* 0x492750, thing_seen(thing): whether he has it ahead of him (src/engine/battle/pilots.c). */
#include "battle_guest.h"

void sub_00492750(void) {
    BATTLE(0x00492750u, sub_00492750_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const int sees = ohb_doing_seen(&b, a);
    battle_put(&b);
    RETURN((uint32_t)sees);
}
