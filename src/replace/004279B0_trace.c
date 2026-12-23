/*
 * 0x4279B0, trace(from, to, what to look at, hit): the first thing between two
 * places, by the engine's collision (src/engine/world/collide.h). Where the
 * original goes by what its stack held, it goes on doing so.
 */
#include <string.h>
#include "ground_guest.h"
#include "../engine/world/collide.h"

/* The things that are solid and near: 0x7B3540 of them, pointers from 0x781070. */
static int things_near(const int32_t *from, const int32_t *to, OhbObstacle *out, int most) {
    const int32_t n = (int32_t)MEM32(0x7B3540u);
    const uint32_t types = MEM32(0x500748u);
    int near = 0;
    for (int32_t i = 0; i < n; i++) {
        const uint32_t t = MEM32(0x781070u + 4u * (uint32_t)i), type = types + 664u * MEM32(t + 0x18u), kind = MEM32(type + 0xCu);
        if (!MEM32(t + 0x84u) || (kind && kind != 9)) continue;   /* drawn just now; a building */
        const uint32_t box = type + (MEM32(t + 0x64u) == 301 ? 0xA8u : 0x74u);   /* a ruin has its own */
        if (!ohb_trace_meets(from, to, (const int32_t *)ADDR(t), (int32_t)MEM32(box + 0x24u))) continue;
        if (near == most) return -1;
        OhbObstacle *o = &out[near++];
        memcpy(o->at, (const void *)ADDR(t), sizeof o->at), memcpy(o->axis, (const void *)ADDR(t + 0x88u), sizeof o->axis);
        memcpy(o->low, (const void *)ADDR(box), sizeof o->low + sizeof o->high), o->radius = (int32_t)MEM32(box + 0x24u);
    }
    return near;
}

void sub_004279B0(void) {
    OR_LIFTED(0x004279B0u, sub_004279B0_lifted);
    enum { NEAR = 32 };
    const int32_t *from = (const int32_t *)ADDR(ARG(0)), *to = (const int32_t *)ADDR(ARG(1));
    const uint32_t look_at = ARG(2);
    OhbObstacle thing[NEAR];
    OhbSolids s = { guest_heights(), thing, look_at & OHB_SOLID_THINGS ? things_near(from, to, thing, NEAR) : 0 };
    OhbHit hit;
    memcpy(&hit, (const void *)ADDR(ARG(3)), sizeof hit);
    if (s.things < 0 || !ohb_trace(&s, from, to, look_at, &hit)) { sub_004279B0_lifted(); return; }
    ENTER(0x004279B0u);
    memcpy((void *)ADDR(ARG(3)), &hit, sizeof hit);
    if (look_at & OHB_SOLID_CAVE_WALLS && (from[1] < 0 || to[1] < 0)) {   /* the walls' test keeps its cell's corners here */
        int cell[4][2];
        const int last = ohb_trace_cells(from, to, cell) - 1;
        for (uint32_t i = 0; i < 4; i++) {
            const OhbCave *c = &s.ground.cave[(cell[last][1] + (int)(i & 1)) & (OHB_CELLS - 1)][(cell[last][0] + (int)(i >> 1)) & (OHB_CELLS - 1)];
            MEM32(0x53A320u + 4u * i) = (uint32_t)(c->floor * 256), MEM32(0x53A330u + 4u * i) = (uint32_t)(c->ceiling * 256);
        }
    }
    RETURN_VOID();
}
