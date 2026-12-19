#include "polygon_guest.h"

void sub_0040F460(void) {
    OR_LIFTED(0x0040F460u, sub_0040F460_lifted);
    guest_clip_pass(OHB_LEFT, 0x0040F460u, sub_0040EF80, sub_0040F460_lifted);
}
