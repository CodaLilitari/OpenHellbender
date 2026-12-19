/* Layout and calling convention of the 32-bit polygon pipeline.
 * Keep the native geometry module independent of the guest memory map. */
#ifndef OHB_POLYGON_GUEST_H
#define OHB_POLYGON_GUEST_H
#include <string.h>
#include "projection_guest.h"
#include "../engine/renderer/polygon.h"
#include "../engine/math/fixed.h"

typedef char OhbCheckVertexSize[sizeof(OhbVertex) == OHB_VERTEX_SIZE ? 1 : -1];

#define OHB_POLY_COUNT 0x76F148u
#define OHB_POLY_DATA  0x770360u

/* Gather, right, left, top, bottom. The first buffer holds 64 vertices.
 * The other four are 32 slots each, bounded by the adjacent globals. */
enum { OHB_GATHER_SLOTS = 64, OHB_CLIP_SLOTS = 32 };
typedef struct { uint32_t count, data; } GuestBuffer;
static const GuestBuffer polygon_buffers[] = {
    {0x76F144u, 0x76F150u}, {0x7707E0u, 0x76FA50u},
    {0x770C70u, 0x76FEE0u}, {0x76FED4u, 0x7707F0u},
    {OHB_POLY_COUNT, OHB_POLY_DATA}
};

static inline void polygon_push(uint32_t word) {
    g_esp -= 4u;
    MEM32(g_esp) = word;
}

/* Use the normal entry so individual callees retain tracing and fallback. */
static inline void polygon_call(void (*callee)(void), uint32_t args_size) {
    uint32_t caller = g_cur_func;
    polygon_push(RECOMP_RETADDR);
    callee();
    g_cur_func = caller;
    if (args_size) {
        g_flag_k = FK_ADD;
        g_flag_a = g_esp;
        g_flag_b = args_size;
        g_esp += args_size;
        g_flag_cf = g_esp < args_size;
    }
}

static inline void polygon_save(void) {
    polygon_push(g_ebx);
    polygon_push(g_esi);
    polygon_push(g_edi);
    polygon_push(g_ebp);
}

static inline void polygon_cmp(uint32_t a, uint32_t b) {
    g_flag_k = FK_CMP;
    g_flag_a = a;
    g_flag_b = b;
    g_flag_cf = a < b;
}

static inline void polygon_test(uint32_t a) {
    g_flag_k = FK_TEST;
    g_flag_a = g_flag_b = a;
    g_flag_cf = 0;
}

/* All four edges write eight of the nine fields. Projection owns sy.
 * The original leaves the last interpolated attribute and its increment
 * in EAX/EDX, using +32 on the right plane and +16 on the other three. */
static inline void guest_intersection(OhbPlane plane) {
    OhbVertex a, b;
    uint32_t dst = ARG(2);
    memcpy(&a, (const void *)ADDR(ARG(0)), sizeof a);
    memcpy(&b, (const void *)ADDR(ARG(1)), sizeof b);
    OhbVertex v = ohb_intersect(plane, &a, &b, MEM32(dst + 28u));
    memcpy((void *)ADDR(dst), &v, sizeof v);
    g_ecx = dst;
    g_eax = (uint32_t)(plane == OHB_RIGHT ? v.extra : v.attribute[1]);
    g_edx = g_eax - (uint32_t)(plane == OHB_RIGHT ? a.extra : a.attribute[1]);
    guest_return(0x38u);
}

/* Preflight before touching the guest. Unusual counts or an overlapping
 * output belong to the reference path, never to a truncated polygon. */
static inline void guest_clip_pass(OhbPlane plane, uint32_t va,
                                   void (*crossing)(void), void (*lifted)(void)) {
    GuestBuffer src = polygon_buffers[plane], dst = polygon_buffers[plane + 1];
    uint32_t n = MEM32(src.count);
    if (ohb_signed32(n) <= 0) {
        ENTER(va);
        polygon_save();
        g_esp += 16u;
        polygon_cmp(n, 0);
        RETURN(n);
    }
    OhbVec3 points[OHB_GATHER_SLOTS];
    OhbClipStep steps[OHB_CLIP_SLOTS];
    uint32_t out = MEM32(dst.count);
    if (n > (plane == OHB_RIGHT ? OHB_GATHER_SLOTS : OHB_CLIP_SLOTS) ||
        out > OHB_CLIP_SLOTS) {
        lifted();
        return;
    }
    for (uint32_t i = 0; i < n; ++i)
        points[i] = guest_vec(src.data + i * OHB_VERTEX_SIZE);
    int count = ohb_clip_steps(plane, points, n, steps, OHB_CLIP_SLOTS - out);
    if (count < 0) {
        lifted();
        return;
    }

    ENTER(va);
    polygon_save();
    /* When the closing edge contributes nothing ECX still holds the
     * comparison operand for vertex zero. Copies and crossings replace it. */
    g_ecx = plane == OHB_RIGHT ? (uint32_t)points[0].x :
            plane == OHB_TOP ? (uint32_t)points[0].z : 0u - (uint32_t)points[0].z;
    for (int i = 0; i < count; ++i, ++out) {
        uint32_t a = steps[i].inside, b = steps[i].outside;
        uint32_t from = src.data + a * OHB_VERTEX_SIZE;
        uint32_t to = dst.data + out * OHB_VERTEX_SIZE;
        uint32_t closing = a == n - 1u || b == n - 1u;
        if (a == b) {
            memcpy((void *)ADDR(to), (const void *)ADDR(from), OHB_VERTEX_SIZE);
            if (closing) g_ecx = 0;
        } else {
            uint32_t comparison = g_ecx;
            MEM32(dst.count) = out;
            polygon_push(to);
            polygon_push(src.data + b * OHB_VERTEX_SIZE);
            polygon_push(from);
            polygon_call(crossing, 12u);
            if (!(closing && (a == 0 || b == 0))) g_ecx = comparison;
        }
    }
    MEM32(dst.count) = g_edx = out;
    g_esp += 16u;
    polygon_cmp(n, n);
    RETURN(n);
}

#endif
