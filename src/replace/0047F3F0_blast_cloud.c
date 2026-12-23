/* 0x47F3F0, blast_cloud(place, size): an explosion, and ten more about it (src/engine/battle/blasts.c). */
#include "battle_guest.h"

void sub_0047F3F0(void) {
    BATTLE(0x0047F3F0u, sub_0047F3F0_lifted);
    const int32_t *at = (const int32_t *)ADDR(ARG(0));
    const int32_t there[3] = { at[0], at[1], at[2] };
    ohb_blast_cloud(&b, there, (int32_t)ARG(1), 10);
    battle_put(&b);
    RETURN_VOID();
}
