/* 0x477890, missile(place, target, damage, full speed, owner, speed, weapon, agility): a new missile (src/engine/battle/shots.c). */
#include "battle_guest.h"

void sub_00477890(void) {
    BATTLE(0x00477890u, sub_00477890_lifted);
    const int32_t *p = (const int32_t *)ADDR(ARG(0));                               /* its place and angles */
    const OhbMissile *made = ohb_missile(&b, p, p + 3, (int32_t)ARG(1), (int32_t)ARG(2), (int32_t)ARG(3), (int32_t)ARG(4), (int32_t)ARG(5), (int32_t)ARG(6), (int32_t)ARG(7));
    battle_put(&b);
    RETURN(guest_va(made));
}
