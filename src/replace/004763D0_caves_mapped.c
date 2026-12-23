/* 0x4763D0, caves_mapped(), and what follows it, 0x498F60: which cells of the caves one can fly through (src/engine/world/caves.c). */
#include "ground_guest.h"
#include "../engine/world/caves.h"

#include <string.h>

void sub_004763D0(void) {
    OR_LIFTED(0x004763D0u, sub_004763D0_lifted);
    ENTER(0x004763D0u);
    const OhbHeights h = guest_heights();
    memset((void *)ADDR(0x61D0C0u), 0, OHB_CELLS * OHB_CELLS);
    ohb_caves((uint8_t (*)[OHB_CELLS])ADDR(0x6210D0u), &h);
    RETURN_VOID();
}
