/* Direct3D device gate. The lower layer still builds execute buffers. */
#include "polygon_guest.h"

void sub_004261F0(void) {
    OR_LIFTED(0x004261F0u, sub_004261F0_lifted);
    ENTER(0x004261F0u);
    uint32_t device = MEM32(0x500224u);
    polygon_test(device);
    if (!device) RETURN(0);
    g_eax = ARG(2);
    g_ecx = ARG(1);
    g_edx = ARG(0);
    polygon_push(g_eax);
    polygon_push(g_ecx);
    polygon_push(g_edx);
    polygon_call(sub_00403EF0, 12u);
    RETURN_VOID();
}
