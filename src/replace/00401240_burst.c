/* 0x401240, burst(place, way, how many, speed, life, bright): sparks about a way (src/engine/battle/blasts.c). */
#include "battle_guest.h"

void sub_00401240(void) {
    BATTLE(0x00401240u, sub_00401240_lifted);
    ohb_burst(&b, (const int32_t *)ADDR(ARG(0)), (const int32_t *)ADDR(ARG(1)), (int32_t)ARG(2), (int32_t)ARG(3), (int32_t)ARG(4), (int32_t)ARG(5));
    battle_put(&b);
    RETURN_VOID();
}
