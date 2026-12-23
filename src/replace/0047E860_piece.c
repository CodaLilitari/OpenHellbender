/* 0x47E860, piece(place, any way): something thrown by an explosion (src/engine/battle/blasts.c). */
#include "battle_guest.h"

void sub_0047E860(void) {
    BATTLE(0x0047E860u, sub_0047E860_lifted);
    ohb_piece(&b, (const int32_t *)ADDR(ARG(0)), ARG(1) != 0);
    battle_put(&b);
    RETURN_VOID();
}
