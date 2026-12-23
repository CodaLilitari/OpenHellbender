/* 0x479480, puffs_step(): missiles' smoke, once a frame (src/engine/battle/blasts.c). */
#include "battle_guest.h"

void sub_00479480(void) {
    BATTLE(0x00479480u, sub_00479480_lifted);
    ohb_puffs_step(&b);
    battle_put(&b);
    RETURN_VOID();
}
