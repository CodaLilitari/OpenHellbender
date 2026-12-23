/*
 * 0x410C60, quakes_objective(number): what waits for an objective begins, by
 * the engine's ohb_quakes_objective (src/engine/world/quakes.h).
 */
#include "quakes_guest.h"

void sub_00410C60(void) {
    static OhbGuestQuakes g;
    OR_LIFTED(0x00410C60u, sub_00410C60_lifted);
    ENTER(0x00410C60u);
    quakes_take(&g);
    ohb_quakes_objective(&g.all, (int32_t)ARG(0));
    quakes_put(&g);
    RETURN_VOID();
}
