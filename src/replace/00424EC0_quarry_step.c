/* 0x424EC0, quarry_step(): whom the others are after (src/engine/battle/actors.c). */
#include "battle_guest.h"

void sub_00424EC0(void) {
    BATTLE(0x00424EC0u, sub_00424EC0_lifted);
    ohb_quarry(&b);
    battle_put(&b);
    RETURN_VOID();
}
