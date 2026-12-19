#include "polygon_guest.h"

void sub_0040F750(void) {
    OR_LIFTED(0x0040F750u, sub_0040F750_lifted);
    ENTER(0x0040F750u);
    g_edx = MEM32(OHB_POLY_COUNT);
    if ((int32_t)g_edx <= 0) {
        polygon_test(g_edx);
        RETURN_VOID();
    }
    uint32_t addr = OHB_POLY_DATA;
    for (; g_edx; --g_edx, addr += OHB_VERTEX_SIZE) {
        OhbVec3 p = guest_vec(addr);
        OhbVec3 q = ohb_clamp_point(p);
        g_ecx = (uint32_t)p.z;
        if (p.z) g_eax = (uint32_t)(p.x != q.x ? p.x : p.y);
        guest_write_vec(addr, q);
    }
    g_flag_k = FK_DEC;
    g_flag_a = g_flag_b = 1;
    g_flag_cf = 0;
    RETURN_VOID();
}
