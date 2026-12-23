/*
 * test_trace_live.c - the engine's collision against the original's, in the
 * running game (HELLBENDER_TEST_TRACES, tools/test_traces.py). Each of the
 * first 40 calls of 0x4279B0 in a level throws 5,000 random ways at both, by
 * the ground, the boxes, the caves and what stands about, and compares all 14
 * numbers of what they hit. The flight itself is not the same afterwards:
 * things far away are made solid, as if they had just been drawn.
 */
#include <stdio.h>
#include <string.h>
#include "../src/replace/ground_guest.h"
#include "../src/engine/world/collide.h"

enum { CALLS = 40, WAYS = 5000, NEAR = 32 };
static struct { unsigned ways, unsure, hits, what[OHB_HIT_THING + 1], bad; } g_n;

void __real_sub_004279B0(void);

static uint32_t rnd(void) {
    static uint64_t s = 88172645463325252ull;
    s ^= s << 13, s ^= s >> 7, s ^= s << 17;
    return (uint32_t)(s >> 16);
}
static int32_t about(int32_t most) { return (int32_t)(rnd() % (2u * (uint32_t)most + 1u)) - most; }

/* The things that are solid and near, as the adapter collects them. */
static int things_near(const int32_t *from, const int32_t *to, OhbObstacle *out) {
    const uint32_t types = MEM32(0x500748u);
    int n = 0;
    for (uint32_t i = 0; i < MEM32(0x7B3540u); i++) {
        const uint32_t t = MEM32(0x781070u + 4u * i), type = types + 664u * MEM32(t + 0x18u), kind = MEM32(type + 0xCu);
        const uint32_t box = type + (MEM32(t + 0x64u) == 301 ? 0xA8u : 0x74u);
        if (!MEM32(t + 0x84u) || (kind && kind != 9) || !ohb_trace_meets(from, to, (const int32_t *)ADDR(t), (int32_t)MEM32(box + 0x24u))) continue;
        if (n == NEAR) return -1;
        OhbObstacle *o = &out[n++];
        memcpy(o->at, (const void *)ADDR(t), sizeof o->at), memcpy(o->axis, (const void *)ADDR(t + 0x88u), sizeof o->axis);
        memcpy(o->low, (const void *)ADDR(box), sizeof o->low + sizeof o->high), o->radius = (int32_t)MEM32(box + 0x24u);
    }
    return n;
}

/* Two places that have something between them more often than not. */
static void way(const OhbHeights *g, int32_t from[3], int32_t to[3]) {
    const uint32_t things = MEM32(0x7B3540u);
    for (int i = 0; i < 3; i += 2) from[i] = (int32_t)rnd() >> 6;
    if (things && rnd() % 3 == 0) {                      /* by something that stands there */
        const uint32_t t = MEM32(0x781070u + 4u * (rnd() % things));
        for (uint32_t i = 0; i < 3; i++) from[i] = (int32_t)MEM32(t + 4u * i) + about(0x60000);
        if (rnd() & 1) MEM32(t + 0x84u) = 1;
    } else {
        if (rnd() & 1) from[0] = (int32_t)((uint32_t)from[0] & ~0x7FFFFu) + about(0x18000);   /* by a cell's edge */
        const int x = (int)((uint32_t)from[0] >> 19 & 127), z = (int)((uint32_t)from[2] >> 19 & 127);
        const int32_t floor = ohb_floor_at(g, from[0], from[2]), ceiling = ohb_ceiling_at(g, from[0], from[2]);
        const int32_t by[6] = { ohb_ground_at(g, from[0], from[2]), floor, ceiling, g->box[z][x].top * 256, g->cave_box[z][x].bottom * 256, (floor + ceiling) / 2 };
        from[1] = by[rnd() % 6] + about(0x30000);
    }
    const int32_t far = rnd() % 4 ? 0x20000 : rnd() & 1 ? 0x78000 : 0x40;
    for (int i = 0; i < 3; i++) to[i] = from[i] + (rnd() % 8 ? about(far) : 0);
}

static void compare(const OhbHeights *g) {
    static const uint32_t looks[] = { 0xFF, 0xFF, 0xFB, 0x3F, 1, 2, 4, 16, 32, 64, 0xBF };
    const uint32_t entry = g_esp, frame = entry - 4096u, places = frame + 64u, record = frame + 96u;
    const uint32_t look_at = looks[rnd() % (sizeof looks / sizeof *looks)];
    int32_t from[3], to[3];
    OhbObstacle thing[NEAR];
    OhbHit ours, theirs;
    way(g, from, to);
    memset(&ours, 0, sizeof ours), ours.when = 0x10000;
    memcpy((void *)ADDR(places), from, 12), memcpy((void *)ADDR(places + 12u), to, 12), memcpy((void *)ADDR(record), &ours, sizeof ours);
    const OhbSolids s = { *g, thing, look_at & OHB_SOLID_THINGS ? things_near(from, to, thing) : 0 };
    const int sure = ohb_trace(&s, from, to, look_at, &ours);
    MEM32(frame) = 0, MEM32(frame + 4u) = places, MEM32(frame + 8u) = places + 12u, MEM32(frame + 12u) = look_at, MEM32(frame + 16u) = record;
    g_esp = frame, sub_004279B0_lifted(), g_esp = entry;
    memcpy(&theirs, (const void *)ADDR(record), sizeof theirs);
    g_n.ways++, g_n.unsure += !sure;
    if (!sure) return;
    if (theirs.hit) g_n.hits++, g_n.what[theirs.what]++;
    if (!memcmp(&ours, &theirs, sizeof ours) || g_n.bad++ >= 12) return;
    fprintf(stderr, "[probe] from %d %d %d to %d %d %d, look at %X\n", from[0], from[1], from[2], to[0], to[1], to[2], look_at);
    for (int k = 0; k < 14; k++) fprintf(stderr, "    %11d, the original %11d\n", ((const int32_t *)&ours)[k], ((const int32_t *)&theirs)[k]);
}

void __wrap_sub_004279B0(void) {
    static uint32_t level;
    static int busy, calls;
    const uint32_t is = MEM32(0x666CDCu) ^ MEM32(0x666CE0u) * 3u ^ MEM32(0x666CE4u) * 7u;   /* its heights' file */
    if (is != level) level = is, calls = 0;
    if (!busy && calls < CALLS && MEM32(0x7B3540u)) {
        const OhbHeights g = guest_heights();
        busy = 1;
        for (int i = 0; i < WAYS; i++) compare(&g);
        busy = 0;
        if (++calls == CALLS)
            fprintf(stderr, "[probe] %u traces, %u unsure, %u hits (ground %u, box %u, floor %u, ceiling %u, cave box or wall %u, thing %u), %u BAD\n", g_n.ways, g_n.unsure,
                    g_n.hits, g_n.what[0], g_n.what[1], g_n.what[2], g_n.what[3], g_n.what[4], g_n.what[OHB_HIT_THING], g_n.bad);
    }
    __real_sub_004279B0();
}
