/* 0x401590, burst_missile(place, way, speed): sparks of two colours all round it; the way and the speed it does not use (src/engine/battle/blasts.c). */
#include "battle_guest.h"

void sub_00401590(void) {
    BATTLE(0x00401590u, sub_00401590_lifted);
    ohb_burst_round(&b, (const int32_t *)ADDR(ARG(0)), 1);
    battle_put(&b);
    RETURN_VOID();
}
