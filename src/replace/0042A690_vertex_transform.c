/* Transform a model vertex into the pool, then clip or project it.
 * Only the main Hor+ view biases sx. polygon_scan removes the bias before
 * Direct3D submission, keeping negative screen x distinct from clip flags. */
#include "projection_guest.h"

void sub_0042A690(void) {
    OR_LIFTED(0x0042A690u, sub_0042A690_lifted);
    ENTER(0x0042A690u);
    uint32_t vertex = OHB_POOL_BASE + ARG(0) * OHB_VERTEX_SIZE;
    OhbVec3 point = guest_vec(ARG(1));
    OhbVec3 camera = guest_vec(0x5B37D8u);
    unsigned shift = MEM8(0x5125E8u);
    /* This one spill outlives the call. 0x456520 calls us (two args),
     * then 0x458280 (one arg), whose [ebp-12] can be read before command
     * 10 sets it. 0x458367 copies that word into the queued polygon.
     * Match 0x42A6E5 at entry ESP - 0x80 + 0x74, outside the math API. */
    MEM32(g_esp - 12u) = (uint32_t)point.y - (uint32_t)camera.y;
    OhbVec3 p = guest_transform(point, camera, shift);
    unsigned code = guest_clip_project(vertex, p);
    guest_write_vec(vertex, p);
    MEM32(vertex + 20u) = 0xffffu;
    MEM32(vertex + 32u) = 0;

    g_eax = (uint32_t)p.x;
    if (code == OHB_CLIP_BEHIND) {
        uint32_t dx = (uint32_t)point.x - (uint32_t)camera.x;
        g_ecx = (dx & 0xffffff00u) | shift;
    } else {
        g_ecx = code ? 0x80000000u | code : (uint32_t)p.x;
    }
    if (code) g_edx = (uint32_t)p.x;
    guest_return(0x70u);
}
