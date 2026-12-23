/* 0x465910, weapon_energy_add(more): more or less energy for the weapons, and what of it was too much (src/engine/battle/weapons.c). */
#include "battle_guest.h"

void sub_00465910(void) {
    BATTLE(0x00465910u, sub_00465910_lifted);
    const int32_t over = ohb_weapon_energy(&b, (int32_t)ARG(0));
    battle_put(&b);
    RETURN(over);
}
