/*
 * 0x4122A0, quakes_step(): ground, caves and boxes that move, once a frame of
 * the mission, by the engine's ohb_quakes_step (src/engine/world/quakes.h).
 */
#include "quakes_guest.h"

void sub_004122A0(void) {
    static OhbGuestQuakes g;
    OR_LIFTED(0x004122A0u, sub_004122A0_lifted);
    ENTER(0x004122A0u);
    quakes_take(&g);
    const OhbQuakeHost host = quake_host(&g);
    ohb_quakes_step(&g.all, &g.earth, (const int32_t (*)[3])ADDR(0x5B3830u), 1, (int32_t)MEM32(0x59D14Cu), &host);
    quakes_put(&g);
    RETURN_VOID();
}
