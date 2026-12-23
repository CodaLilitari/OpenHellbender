/* 0x4653A0, player_hurt(damage): so much harm for the player (src/engine/battle/player.c). */
#include "battle_guest.h"

void sub_004653A0(void) {
    BATTLE(0x004653A0u, sub_004653A0_lifted);
    ohb_player_hurt(&b, (int32_t)ARG(0));
    battle_put(&b);
    RETURN_VOID();
}
