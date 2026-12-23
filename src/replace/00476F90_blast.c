/* 0x476F90, blast(place, size, kind, how): an explosion (src/engine/battle/blasts.c). */
#include "battle_guest.h"

void sub_00476F90(void) {
    BATTLE(0x00476F90u, sub_00476F90_lifted);
    const OhbBlast *made = ohb_blast(&b, (const int32_t *)ADDR(ARG(0)), (int32_t)ARG(1), (OhbBlastKind)ARG(2), (int)ARG(3));
    battle_put(&b);
    RETURN(guest_va(made));
}
