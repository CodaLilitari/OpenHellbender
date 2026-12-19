#include "polygon_guest.h"

void sub_0040F370(void) {
    OR_LIFTED(0x0040F370u, sub_0040F370_lifted);
    guest_clip_pass(OHB_RIGHT, 0x0040F370u, sub_0040EE30, sub_0040F370_lifted);
}
