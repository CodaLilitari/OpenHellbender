#include "polygon_guest.h"

void sub_0040F560(void) {
    OR_LIFTED(0x0040F560u, sub_0040F560_lifted);
    guest_clip_pass(OHB_TOP, 0x0040F560u, sub_0040F0D0, sub_0040F560_lifted);
}
