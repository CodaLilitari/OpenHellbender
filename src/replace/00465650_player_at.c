/* 0x465650, player_at(place, damage): whether that was close enough to hurt him (src/engine/battle/player.c). */
#include "battle_guest.h"

void sub_00465650(void) {
    BATTLE(0x00465650u, sub_00465650_lifted);
    const int32_t *at = (const int32_t *)ADDR(ARG(0));
    const int32_t there[3] = { at[0], at[1], at[2] };
    const int hurt = ohb_player_at(&b, there, (int32_t)ARG(1));
    battle_put(&b);
    RETURN(hurt);
}
