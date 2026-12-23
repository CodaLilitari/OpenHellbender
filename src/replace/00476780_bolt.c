/* 0x476780, bolt(place, damage, speed, owner, weapon): a new bolt (src/engine/battle/shots.c). */
#include "battle_guest.h"

void sub_00476780(void) {
    BATTLE(0x00476780u, sub_00476780_lifted);
    const int32_t *p = (const int32_t *)ADDR(ARG(0));                               /* its place, angles, a dword without meaning, axes */
    int32_t axis[3][3];
    memcpy(axis, p + 7, sizeof axis);
    const OhbShot *made = ohb_shot(&b, p, p + 3, axis, (int32_t)ARG(1), (int32_t)ARG(2), (int32_t)ARG(3), (int32_t)ARG(4));
    battle_put(&b);
    RETURN(guest_va(made));
}
