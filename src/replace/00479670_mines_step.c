/* 0x479670, mines_step(): mines, once a frame (src/engine/battle/shots.c). */
#include "battle_guest.h"

void sub_00479670(void) {
    BATTLE(0x00479670u, sub_00479670_lifted);
    ohb_mines_step(&b);
    battle_put(&b);
    RETURN_VOID();
}
