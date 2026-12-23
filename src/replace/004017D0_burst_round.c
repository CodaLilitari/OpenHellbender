/* 0x4017D0, burst_round(place): sparks all round it (src/engine/battle/blasts.c). */
#include "battle_guest.h"

void sub_004017D0(void) {
    BATTLE(0x004017D0u, sub_004017D0_lifted);
    ohb_burst_round(&b, (const int32_t *)ADDR(ARG(0)), 0);
    battle_put(&b);
    RETURN_VOID();
}
