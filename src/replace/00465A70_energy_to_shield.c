/* 0x465A70, energy_to_shield(): an eighth of the ship's energy goes to its shield (src/engine/battle/weapons.c). */
#include "battle_guest.h"

void sub_00465A70(void) {
    BATTLE(0x00465A70u, sub_00465A70_lifted);
    ohb_energy_moves(&b, 1);
    battle_put(&b);
    RETURN_VOID();
}
