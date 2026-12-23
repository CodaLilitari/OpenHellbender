/* 0x475D70, sight_about(): the caves that one gets to from the ship's cell (src/engine/world/caves.c). */
#include "ground_guest.h"
#include "../engine/world/caves.h"

#include <string.h>

void sub_00475D70(void) {
    OR_LIFTED(0x00475D70u, sub_00475D70_lifted);
    ENTER(0x00475D70u);
    const OhbHeights h = guest_heights();
    OhbSight s = { .ground = (int32_t)MEM32(0x6BDFA4u), .caves = (int32_t)MEM32(0x753CC0u), .map = (uint8_t (*)[OHB_CELLS])ADDR(0x61D0C0u) };
    ohb_sight_about(&s, &h, (const int32_t *)ADDR(0x5B37CCu), (const int32_t *)ADDR(0x5B3830u));
    MEM32(0x6BDFA4u) = (uint32_t)s.ground, MEM32(0x753CC0u) = (uint32_t)s.caves, MEM32(0x6250D0u) = (uint32_t)s.open;
    MEM32(0x57A670u) = (uint32_t)s.x, MEM32(0x57A674u) = (uint32_t)s.z;
    memcpy((void *)ADDR(0x57A680u), s.cell, sizeof s.cell);
    RETURN_VOID();
}
