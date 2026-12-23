/* 0x426CF0, gifts_step(): what one can pick up, and whether he has just got it (src/engine/battle/gifts.c). */
#include "battle_guest.h"

void sub_00426CF0(void) {
    if (MEM32(0x5125DCu)) { sub_00426CF0_lifted(); return; }   /* a camera flies, that picks up nothing */
    BATTLE(0x00426CF0u, sub_00426CF0_lifted);
    ohb_gifts_step(&b);
    battle_put(&b);
    RETURN_VOID();
}
