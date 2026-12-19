#include "polygon_guest.h"

void sub_0048A6A0(void) {
    OR_LIFTED(0x0048A6A0u, sub_0048A6A0_lifted);
    ENTER(0x0048A6A0u);
    OhbVec3 normal = guest_vec(g_esp + 4u);
    uint32_t ambient = MEM32(0x51138Cu);
    OhbVec3 light = guest_vec(0x5B36A8u);
    OhbLighting result = ohb_polygon_light(normal, light, ohb_signed32(ambient));
    /* A later camera multiply copies stale stack data to padding at
     * 0x62D5E4. Preserve the eight operands stored at 0x48A6AE..0x48A734.
     * In particular light.z survives at entry ESP - 20 on level changes. */
    uint32_t operands[] = {
        result.diffuse, 65535u - ambient, (uint32_t)normal.z, (uint32_t)light.z,
        (uint32_t)normal.y, (uint32_t)light.y, (uint32_t)normal.x, (uint32_t)light.x
    };
    memcpy((void *)ADDR(g_esp - 32u), operands, sizeof operands);
    g_eax = result.intensity;
    g_ecx = ambient;
    int64_t product = (int64_t)ohb_signed32(65535u - ambient) * result.diffuse;
    g_edx = (uint32_t)((uint64_t)product >> 32);
    guest_return(0x20u);
}
