/* 0x47BBD0, target_fits(weapon): whether a weapon can go after what is chosen as its target (src/engine/battle/weapons.c). */
#include "battle_guest.h"

void sub_0047BBD0(void) {
    BATTLE(0x0047BBD0u, sub_0047BBD0_lifted);
    RETURN((uint32_t)ohb_target_fits(&b, (int32_t)ARG(0)));
}
