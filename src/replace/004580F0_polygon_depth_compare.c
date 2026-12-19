/* The sort receives pointers to the 32-bit queue entries' pointers.
 * Sort by decreasing signed minimum depth. Equal depths compare equal. */
#include "polygon_guest.h"

void sub_004580F0(void) {
    OR_LIFTED(0x004580F0u, sub_004580F0_lifted);
    ENTER(0x004580F0u);
    g_edx = MEM32(ARG(0));
    uint32_t a = MEM32(g_edx + 12u);
    uint32_t b = MEM32(MEM32(ARG(1)) + 12u);
    g_ecx = b;
    if ((int32_t)a < (int32_t)b) {
        polygon_cmp(a, b);
        RETURN(1);
    }
    g_flag_k = FK_EFLAGS;
    g_flag_a = recomp_flags_adc(0, UINT32_MAX, a == b);
    g_flag_b = 0;
    g_flag_cf = g_flag_a & 1u;
    RETURN(a == b ? 0u : UINT32_MAX);
}
