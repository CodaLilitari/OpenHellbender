/* 0x47D520, fire(): one shot of the player's weapon (src/engine/battle/weapons.c). */
#include "battle_guest.h"

void sub_0047D520(void) {
    BATTLE(0x0047D520u, sub_0047D520_lifted);
    ohb_fire(&b);
    battle_put(&b);
    RETURN_VOID();
}
