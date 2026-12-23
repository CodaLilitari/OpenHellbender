/* 0x465BA0, energy_to_weapons(): an eighth of the ship's energy goes to its weapons (src/engine/battle/weapons.c). */
#include "battle_guest.h"

void sub_00465BA0(void) {
    BATTLE(0x00465BA0u, sub_00465BA0_lifted);
    ohb_energy_moves(&b, 0);
    battle_put(&b);
    RETURN_VOID();
}
