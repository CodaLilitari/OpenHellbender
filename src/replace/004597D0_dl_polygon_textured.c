/* Display-list command 37. The zero plane is unconditional. Even if the
 * gather rejects the polygon, fixup and draw see its resulting count. */
#include "polygon_guest.h"

void sub_004597D0(void) {
    OR_LIFTED(0x004597D0u, sub_004597D0_lifted);
    ENTER(0x004597D0u);
    uint32_t cmd = ARG(0), indices = cmd + 24u;
    uint32_t saved_ebp = g_ebp, saved_edi = g_edi;
    polygon_push(saved_ebp);
    g_ebp = g_esp;
    polygon_push(indices);
    polygon_push(cmd + 8u);
    ++MEM32(0x50C440u);
    polygon_push(g_ebx);
    polygon_push(g_esi);
    polygon_push(g_edi);
    g_edi = cmd;
    MEM32(g_esp - 4u) = g_esi;

    OhbFacePlane plane = {guest_vec(cmd + 8u), ohb_signed32(MEM32(cmd + 20u))};
    OhbFacing face = ohb_facing(plane, guest_vec(0x5B37D8u));
    g_ecx = (uint32_t)(face.dot >> 32);
    g_edx = (uint32_t)(((uint64_t)plane.constant - face.dot) >> 32);
    polygon_test((uint32_t)face.visible);
    if (face.visible) {
        MEM32(0x59D10Cu) = 0x4A7C18u;
        MEM32(0x667100u) = 13;
        MEM32(0x6670FCu) = 5;
        g_eax = indices;
        g_ecx = MEM32(cmd + 4u);
        polygon_push(indices);
        polygon_push(g_ecx);
        polygon_call(sub_0040F7B0, 8u);
        polygon_call(sub_0048A310, 0);
        polygon_call(sub_0040F8E0, 0);
    }
    g_esp += 24u;
    g_ebp = saved_ebp;
    g_edi = saved_edi;
    RETURN(indices + MEM32(cmd + 4u) * 4u);
}
