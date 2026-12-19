/* Terrain subdivision supplies camera-space xyz in the vertex pool. */
#include "projection_guest.h"

void sub_0042A8C0(void) {
    OR_LIFTED(0x0042A8C0u, sub_0042A8C0_lifted);
    ENTER(0x0042A8C0u);
    uint32_t index = ARG(0);
    uint32_t vertex = OHB_POOL_BASE + index * OHB_VERTEX_SIZE;
    OhbVec3 point = guest_vec(vertex);
    unsigned code = guest_clip_project(vertex, point);
    g_ecx = vertex;
    if (code == OHB_CLIP_BEHIND) {
        g_eax = index * 4u; /* EDX unchanged */
    } else if (code) {
        g_eax = 0x80000000u | code;
        g_edx = 0u - (uint32_t)point.z;
    }
    guest_return(0x18u);
}
