/*
 * 0x4564B0, display list command 1 (dl_origin in the symbol map): a model's
 * origin, and the camera as seen from it. cdecl (const uint32_t *command),
 * returns the next command, 16 bytes on.
 *
 *   command: +0 the number 1, +4 x, +8 y, +12 z
 *
 * The origin goes to 0x650500..0x650508. The camera ([0x5B37CC]..) minus the
 * origin goes to [0x5B37D8].. for the back-face tests and the vertex
 * transform; world coordinates are 26 bits and wrap, so each difference is
 * sign-extended from bit 25.
 */
#include "replace.h"

static uint32_t wrap26(uint32_t v) { return (uint32_t)((int32_t)(v << 6) >> 6); }

void sub_004564B0(void) {
    ENTER(0x004564B0u);
    OR_LIFTED(0x004564B0u, sub_004564B0_lifted);
    uint32_t p = ARG(0);
    uint32_t x = MEM32(p + 4u), y = MEM32(p + 8u), z = MEM32(p + 12u);
    MEM32(0x00650500u) = x;
    MEM32(0x00650504u) = y;
    MEM32(0x00650508u) = z;
    MEM32(0x005B37D8u) = wrap26(MEM32(0x005B37CCu) - x);
    MEM32(0x005B37DCu) = wrap26(MEM32(0x005B37D0u) - y);
    MEM32(0x005B37E0u) = wrap26(MEM32(0x005B37D4u) - z);
    g_ecx = MEM32(0x005B37E0u);       /* the scratch registers as the original leaves them */
    g_edx = y;
    RETURN(p + 16u);
}
