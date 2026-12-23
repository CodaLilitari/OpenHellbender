/* 0x41BDA0, cave_floor(z, x): the caves' floor, without their boxes. */
#include "ground_guest.h"

void sub_0041BDA0(void) {
    OR_LIFTED(0x0041BDA0u, sub_0041BDA0_lifted);
    ENTER(0x0041BDA0u);
    const OhbHeights h = guest_heights();
    RETURN(ohb_floor_at(&h, (int32_t)ARG(1), (int32_t)ARG(0)));
}
