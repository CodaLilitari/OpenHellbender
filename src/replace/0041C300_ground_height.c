/* 0x41C300, ground_height(z, x, y): what is below a place, boxes too. */
#include "ground_guest.h"

void sub_0041C300(void) {
    OR_LIFTED(0x0041C300u, sub_0041C300_lifted);
    ENTER(0x0041C300u);
    const OhbHeights h = guest_heights();
    RETURN(ohb_below(&h, (int32_t)ARG(1), (int32_t)ARG(2), (int32_t)ARG(0)));
}
