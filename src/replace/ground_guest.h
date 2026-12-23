/* The original's map, where its loader (0x412C30) puts it, for the engine's
 * height functions (src/engine/world/ground.h). cdecl, z before x. */
#ifndef OHB_GROUND_GUEST_H
#define OHB_GROUND_GUEST_H

#include "replace.h"
#include "../engine/world/ground.h"

static inline OhbHeights guest_heights(void) {
    OhbHeights h = {
        (const OhbGround (*)[OHB_CELLS])ADDR(0x73BCC0u), (const OhbBlock (*)[OHB_CELLS])ADDR(0x675FA0u),
        (const OhbCave (*)[OHB_CELLS])ADDR(0x6BDFB0u), (const OhbBlock (*)[OHB_CELLS])ADDR(0x6EDFC0u)
    };
    return h;
}

#endif
