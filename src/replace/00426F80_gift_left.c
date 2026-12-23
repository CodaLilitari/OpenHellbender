/* 0x426F80, gift_left(place, kind): something to pick up (src/engine/battle/gifts.c). */
#include "battle_guest.h"

void sub_00426F80(void) {
    BATTLE(0x00426F80u, sub_00426F80_lifted);
    ohb_gift_left(&b, (const int32_t *)ADDR(ARG(0)), (int32_t)ARG(1));
    battle_put(&b);
    RETURN_VOID();
}
