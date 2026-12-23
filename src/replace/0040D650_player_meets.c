/* 0x40D650, player_meets(place, to it, to him): he flies into one of the things (src/engine/battle/player.c). */
#include "battle_guest.h"

void sub_0040D650(void) {
    BATTLE(0x0040D650u, sub_0040D650_lifted);
    ohb_player_meets(&b, (int32_t)ARG(1), (int32_t)ARG(2));
    battle_put(&b);
    RETURN_VOID();
}
