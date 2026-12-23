/* 0x4659F0, ship_energy_add(more): more or less energy, and what of it was too much (src/engine/battle/weapons.c). */
#include "battle_guest.h"

void sub_004659F0(void) {
    BATTLE(0x004659F0u, sub_004659F0_lifted);
    const int32_t over = ohb_ship_energy(&b, (int32_t)ARG(0));
    battle_put(&b);
    RETURN(over);
}
