/* 0x48A448 / 0x48A45C select four scales and one default.
 * Integer division here truncates towards zero even for negative UVs. */
#include "polygon_guest.h"

void sub_0048A310(void) {
    OR_LIFTED(0x0048A310u, sub_0048A310_lifted);
    ENTER(0x0048A310u);
    uint32_t n = MEM32(OHB_POLY_COUNT);
    polygon_cmp(n, 3);
    if (ohb_signed32(n) < 3) RETURN_VOID();

    uint32_t size = MEM32(0x5D29E0u);
    g_eax = size - 16u;
    polygon_cmp(g_eax, 112u);
    if (g_eax > 112u) RETURN_VOID();
    unsigned divisor = ohb_texture_divisor(size);
    if (!divisor) {
        g_ecx = 4;
        polygon_test(0);
        RETURN_VOID();
    }

    g_ecx = MEM32(0x5B37E8u);
    uint32_t offset = MEM32(0x5B3A0Cu);
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t addr = OHB_POLY_DATA + i * OHB_VERTEX_SIZE;
        int32_t u = ohb_signed32(MEM32(addr + 12u));
        int32_t v = ohb_signed32(MEM32(addr + 16u));
        MEM32(addr + 12u) = (uint32_t)ohb_texture_coord(u, divisor, ohb_signed32(g_ecx));
        g_eax = (uint32_t)ohb_texture_coord(v, divisor, ohb_signed32(offset));
        MEM32(addr + 16u) = g_eax;
        g_edx = v >= 0 ? 0u : divisor == 2 ? UINT32_MAX : divisor - 1u;
    }
    g_flag_k = FK_DEC;
    g_flag_a = g_flag_b = 1;
    g_flag_cf = g_eax < offset;
    RETURN_VOID();
}
