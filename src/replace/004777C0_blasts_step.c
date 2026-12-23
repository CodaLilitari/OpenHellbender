/* 0x4777C0, blasts_step(): explosions, once a frame (src/engine/battle/blasts.c). */
#include "battle_guest.h"

void sub_004777C0(void) {
    BATTLE(0x004777C0u, sub_004777C0_lifted);
    ohb_blasts_step(&b);
    battle_put(&b);
    RETURN_VOID();
}
