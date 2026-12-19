/* 3D lines have already been clipped. Unlike the terrain and model paths
 * this entry doesn't encode clip flags and must not apply the Hor+ bias. */
#include "projection_guest.h"

void sub_0042A9A0(void) {
    OR_LIFTED(0x0042A9A0u, sub_0042A9A0_lifted);
    ENTER(0x0042A9A0u);
    uint32_t offset = OHB_VERTEX_SIZE * ARG(0);
    uint32_t vertex = OHB_POOL_BASE + offset;
    guest_project(vertex, guest_vec(vertex), 0);
    g_ecx = offset;
    guest_return(0x18u);
}
