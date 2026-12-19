#include "polygon_guest.h"

void sub_0048A6A0(void) {
    OR_LIFTED(0x0048A6A0u, sub_0048A6A0_lifted);
    ENTER(0x0048A6A0u);
    OhbVec3 normal = guest_vec(g_esp + 4u);
    uint32_t ambient = MEM32(0x51138Cu);
    OhbLighting result = ohb_polygon_light(normal, guest_vec(0x5B36A8u), ohb_signed32(ambient));
    g_eax = result.intensity;
    g_ecx = ambient;
    int64_t product = (int64_t)ohb_signed32(65535u - ambient) * result.diffuse;
    g_edx = (uint32_t)((uint64_t)product >> 32);
    guest_return(0x20u);
}
