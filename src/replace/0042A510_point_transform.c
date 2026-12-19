/* Transform a point without projecting. Read before writing for in-place
 * calls. The original returns the destination and leaves x and z in ECX/EDX. */
#include "projection_guest.h"

void sub_0042A510(void) {
    OR_LIFTED(0x0042A510u, sub_0042A510_lifted);
    ENTER(0x0042A510u);
    uint32_t dest = ARG(0);
    OhbVec3 p = guest_transform(guest_vec(ARG(1)), guest_vec(0x5B37D8u), MEM8(0x5125E8u));
    guest_write_vec(dest, p);
    g_eax = dest;
    g_ecx = (uint32_t)p.x;
    g_edx = (uint32_t)p.z;
    guest_return(0x54u);
}
