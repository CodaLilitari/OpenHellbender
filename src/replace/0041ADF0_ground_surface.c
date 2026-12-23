/* 0x41ADF0, ground_surface(z, x): the ground's height, without its boxes. */
#include "ground_guest.h"

void sub_0041ADF0(void) {
    OR_LIFTED(0x0041ADF0u, sub_0041ADF0_lifted);
    ENTER(0x0041ADF0u);
    const OhbHeights h = guest_heights();
    RETURN(ohb_ground_at(&h, (int32_t)ARG(1), (int32_t)ARG(0)));
}
