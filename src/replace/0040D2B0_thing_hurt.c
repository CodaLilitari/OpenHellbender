/* 0x40D2B0, thing_hurt(thing, type, damage, weapon, x, y, z): so much of a weapon hits it there (src/engine/battle/actors.c). */
#include "battle_guest.h"

void sub_0040D2B0(void) {
    BATTLE(0x0040D2B0u, sub_0040D2B0_lifted);
    OhbActor *a = (OhbActor *)ADDR(ARG(0));
    const int32_t at[3] = { (int32_t)ARG(4), (int32_t)ARG(5), (int32_t)ARG(6) };
    ohb_actor_hurt(&b, a, (int32_t)ARG(2), (int32_t)ARG(3), at);
    battle_put(&b);
    RETURN_VOID();
}
