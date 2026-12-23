/* 0x401ED0, bursts_step(): sparks, once a frame (src/engine/battle/blasts.c). */
#include "battle_guest.h"

void sub_00401ED0(void) {
    BATTLE(0x00401ED0u, sub_00401ED0_lifted);
    ohb_bursts_step(&b);
    battle_put(&b);
    RETURN_VOID();
}
