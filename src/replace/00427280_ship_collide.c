/*
 * 0x427280, ship_collide(at, was): the player's ship goes where nothing is in
 * its way, by the engine's ohb_collide (src/engine/world/collide.h). What was
 * hit stays at 0x66FC30. Its traces go through 0x4279B0, as they did.
 */
#include <string.h>
#include "replace.h"
#include "../engine/world/collide.h"

static void trace(void *ctx, const int32_t from[3], const int32_t to[3], uint32_t look_at, OhbHit *hit) {
    const uint32_t entry = g_esp, places = entry - 24u;
    (void)ctx, (void)hit;                                /* the one at 0x66FC30 */
    memcpy((void *)ADDR(places), from, 12), memcpy((void *)ADDR(places + 12u), to, 12);
    g_esp = places - 20u;
    MEM32(g_esp) = 0, MEM32(g_esp + 4u) = places, MEM32(g_esp + 8u) = places + 12u, MEM32(g_esp + 12u) = look_at, MEM32(g_esp + 16u) = 0x66FC30u;
    sub_004279B0();
    g_esp = entry;
}

void sub_00427280(void) {
    OR_LIFTED(0x00427280u, sub_00427280_lifted);
    ENTER(0x00427280u);
    const uint32_t entry = g_esp;
    int32_t was[3];
    memcpy(was, (const void *)ADDR(ARG(1)), sizeof was);
    OhbHit *hit = (OhbHit *)ADDR(0x66FC30u);
    ohb_collide(trace, NULL, (int32_t *)ADDR(ARG(0)), was, hit);
    g_esp = entry;
    RETURN(hit->hit);
}
