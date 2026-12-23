/* 0x476AC0, bolts_step(): bolts, once a frame, and what they hit (src/engine/battle/shots.c). */
#include "battle_guest.h"

void sub_00476AC0(void) {
    BATTLE(0x00476AC0u, sub_00476AC0_lifted);
    ohb_shots_step(&b);
    battle_put(&b);
    RETURN_VOID();
}
