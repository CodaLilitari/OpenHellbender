/* 0x47D3B0, things_about(place, reach, damage, weapon): all things within so much of a place are hit (src/engine/battle/actors.c). */
#include "battle_guest.h"

void sub_0047D3B0(void) {
    BATTLE(0x0047D3B0u, sub_0047D3B0_lifted);
    const int32_t *at = (const int32_t *)ADDR(ARG(0));
    const int32_t there[3] = { at[0], at[1], at[2] };
    ohb_actors_about(&b, there, (int32_t)ARG(1), (int32_t)ARG(2), (int32_t)ARG(3));
    battle_put(&b);
    RETURN_VOID();
}
