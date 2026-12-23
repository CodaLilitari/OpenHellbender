/* 0x41C050, cave_ceiling(z, x): the caves' ceiling, 0 where they open into the ground above. */
#include "ground_guest.h"

void sub_0041C050(void) {
    OR_LIFTED(0x0041C050u, sub_0041C050_lifted);
    ENTER(0x0041C050u);
    const OhbHeights h = guest_heights();
    RETURN(ohb_ceiling_at(&h, (int32_t)ARG(1), (int32_t)ARG(0)));
}
