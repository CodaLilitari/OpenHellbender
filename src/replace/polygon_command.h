/* Shared command 24 data. The queue stores the command pointer. Resolve
 * its local indices with the current base only when reading the pool. */
#ifndef OHB_POLYGON_COMMAND_H
#define OHB_POLYGON_COMMAND_H
#include "polygon_guest.h"

#define OHB_BASE_INDEX 0x50C438u
#define OHB_INDICES    0x654390u
#define OHB_LIGHT      0x5B36A8u
#define OHB_SHADOW     0x512664u

static inline int polygon_facing(uint32_t cmd) {
    OhbFacePlane plane = {guest_vec(cmd + 8u), ohb_signed32(MEM32(cmd + 20u))};
    OhbFacing face = ohb_facing(plane, guest_vec(0x5B37D8u));
    g_ecx = (uint32_t)(face.dot >> 32);
    g_edx = (uint32_t)(((uint64_t)plane.constant - face.dot) >> 32);
    polygon_test((uint32_t)face.visible);
    return face.visible;
}

static inline void polygon_span(uint32_t routine, uint32_t mode, uint32_t parameter) {
    MEM32(0x59D10Cu) = routine;
    MEM32(0x667100u) = mode;
    MEM32(0x6670FCu) = parameter;
}

static inline void polygon_submit(uint32_t indices, uint32_t count) {
    polygon_push(indices);
    polygon_push(count);
    polygon_call(sub_0040F7B0, 8u);
    polygon_call(sub_0048A310, 0);
    polygon_call(sub_0040F8E0, 0);
}

static inline uint32_t polygon_light(uint32_t cmd) {
    polygon_push(MEM32(cmd + 16u));
    polygon_push(MEM32(cmd + 12u));
    polygon_push(MEM32(cmd + 8u));
    polygon_call(sub_0048A6A0, 12u);
    return 256u + ((g_eax ^ 65535u) >> 4);
}

static inline void polygon_corners(uint32_t cmd) {
    uint32_t n = MEM32(cmd + 4u);
    uint32_t base = MEM32(OHB_BASE_INDEX);
    /* Each triple is a vertex number followed by U and V. Last write
     * wins for a repeated vertex. Gather only after the entire loop. */
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t triple = cmd + 24u + i * 12u;
        uint32_t idx = base + MEM32(triple);
        uint32_t vertex = OHB_POOL_BASE + idx * OHB_VERTEX_SIZE;
        MEM32(OHB_INDICES + i * 4u) = idx;
        MEM32(vertex + 12u) = MEM32(triple + 4u);
        MEM32(vertex + 16u) = MEM32(triple + 8u);
    }
    polygon_submit(OHB_INDICES, n);
}

static inline void polygon_next(uint32_t cmd) {
    g_ecx = 6u + 3u * MEM32(cmd + 4u);
    g_eax = cmd + 4u * g_ecx;
}
#endif
