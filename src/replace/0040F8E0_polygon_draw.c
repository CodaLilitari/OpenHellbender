#include "polygon_guest.h"

void sub_0040F8E0(void) {
    OR_LIFTED(0x0040F8E0u, sub_0040F8E0_lifted);
    ENTER(0x0040F8E0u);
    g_eax = MEM32(OHB_POLY_COUNT);
    polygon_cmp(g_eax, 2);
    if (ohb_signed32(g_eax) > 2) {
        polygon_push(g_eax);
        polygon_push(OHB_POLY_DATA);
        polygon_call(sub_00437F90, 8u);
    }
    RETURN_VOID();
}
