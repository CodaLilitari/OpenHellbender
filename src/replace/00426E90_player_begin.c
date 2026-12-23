/* 0x426E90, player_begin(all): what the player begins with, and after his ship was lost (src/engine/battle/player.c). */
#include "battle_guest.h"

void sub_00426E90(void) {
    BATTLE(0x00426E90u, sub_00426E90_lifted);
    if (ARG(0)) {
        ohb_player_begin(&b);
        MEM32(0x62D6E4u) = 0x8000;
        if (MEM32(0x62514Cu + 0x100u * MEM32(0x6283BCu)) != 14) MEM32(0x62D634u) = 0;
    } else b.hidden = 0, b.player.safe = 0;
    battle_put(&b);
    RETURN_VOID();
}
