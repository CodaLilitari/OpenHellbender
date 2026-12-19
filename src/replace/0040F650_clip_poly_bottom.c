#include "polygon_guest.h"

void sub_0040F650(void) {
    OR_LIFTED(0x0040F650u, sub_0040F650_lifted);
    guest_clip_pass(OHB_BOTTOM, 0x0040F650u, sub_0040F220, sub_0040F650_lifted);
}
