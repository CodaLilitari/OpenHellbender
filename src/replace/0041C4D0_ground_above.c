/* 0x41C4D0, ground_above(z, x, y): what is above a place, or 0x1000000 for nothing. */
#include "ground_guest.h"

void sub_0041C4D0(void) {
    OR_LIFTED(0x0041C4D0u, sub_0041C4D0_lifted);
    ENTER(0x0041C4D0u);
    const OhbHeights h = guest_heights();
    RETURN(ohb_above(&h, (int32_t)ARG(1), (int32_t)ARG(2), (int32_t)ARG(0)));
}
