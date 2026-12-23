/* 0x47EED0, flash(place, size): a flash (src/engine/battle/blasts.c). */
#include "battle_guest.h"

void sub_0047EED0(void) {
    BATTLE(0x0047EED0u, sub_0047EED0_lifted);
    ohb_flash(&b, (const int32_t *)ADDR(ARG(0)), (int32_t)ARG(1));
    battle_put(&b);
    RETURN_VOID();
}
