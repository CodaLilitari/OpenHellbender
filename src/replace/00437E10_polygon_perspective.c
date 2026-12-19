/* Normalize software U, V and Z against the smallest signed depth. */
#include "scan_guest.h"

void sub_00437E10(void) {
    OR_LIFTED(0x00437E10u, sub_00437E10_lifted);
    int32_t count = ohb_signed32(ARG(1));
    if (count > OHB_CLIP_SLOTS) {
        sub_00437E10_lifted();
        return;
    }
    ENTER(0x00437E10u);
    g_ecx = ARG(0);
    if (count > 0) {
        OhbVertex vertices[OHB_CLIP_SLOTS];
        unsigned n = (unsigned)count;
        memcpy(vertices, (const void *)ADDR(g_ecx), n * sizeof *vertices);
        g_edx = g_ecx + 8u + n * OHB_VERTEX_SIZE;
        ohb_perspective(vertices, n, &g_edx);
        memcpy((void *)ADDR(g_ecx), vertices, n * sizeof *vertices);
        g_ecx += 8u + n * OHB_VERTEX_SIZE;
        g_eax = (uint32_t)vertices[n - 1u].position.z;
    }
    guest_return(0x24u);
}
