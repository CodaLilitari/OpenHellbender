/* The game stores 36-byte vertices, with camera xyz at +0 and sx/sy
 * at +24/+28. The transform and terrain paths overlay sx with a clip code.
 * The already clipped 3D line path instead needs a signed, unbiased sx. */
#ifndef OHB_PROJECTION_GUEST_H
#define OHB_PROJECTION_GUEST_H

#include "replace.h"
#include "widescreen.h"
#include "../engine/math/projection.h"

#define OHB_POOL_BASE 0x0059D360u
#define OHB_VERTEX_SIZE 36u

static inline OhbVec3 guest_vec(uint32_t addr) {
    OhbVec3 p = { (int32_t)MEM32(addr), (int32_t)MEM32(addr + 4u), (int32_t)MEM32(addr + 8u) };
    return p;
}

static inline void guest_write_vec(uint32_t addr, OhbVec3 p) {
    MEM32(addr) = (uint32_t)p.x;
    MEM32(addr + 4u) = (uint32_t)p.y;
    MEM32(addr + 8u) = (uint32_t)p.z;
}

/* The first matrix column has a gap at 0x5B367C. Other columns are packed. */
static inline OhbVec3 guest_row(uint32_t a, uint32_t b, uint32_t c) {
    OhbVec3 row = { (int32_t)MEM32(a), (int32_t)MEM32(b), (int32_t)MEM32(c) };
    return row;
}

static inline OhbVec3 guest_transform(OhbVec3 point, OhbVec3 camera, unsigned shift) {
    OhbMatrix matrix = {
        guest_row(0x5B3678u, 0x5B3688u, 0x5B3694u),
        guest_row(0x5B3680u, 0x5B368Cu, 0x5B3698u),
        guest_row(0x5B3684u, 0x5B3690u, 0x5B369Cu)
    };
    return ohb_transform(&matrix, camera, point, shift);
}

static inline OhbViewport guest_view(void) {
    OhbViewport v = {
        (int32_t)MEM32(0x5B3650u), (int32_t)MEM32(0x5B3654u),
        (int32_t)MEM32(0x5B3658u), (int32_t)MEM32(0x5B365Cu)
    };
    return v;
}

static inline void guest_project(uint32_t vertex, OhbVec3 point, uint32_t bias) {
    OhbViewport view = guest_view();
    OhbScreen s = ohb_project(view, point);
    MEM32(vertex + 24u) = (uint32_t)s.x + bias;
    MEM32(vertex + 28u) = (uint32_t)s.y;
    g_eax = (uint32_t)s.y;
    g_edx = point.z ? (uint32_t)((int64_t)point.y * view.neg_half_height % point.z) : 0;
}

/* Only visible vertices receive the reversible Hor+ bias. Clipping writes
 * the code to sx and deliberately leaves the previous sy untouched. */
static inline unsigned guest_clip_project(uint32_t vertex, OhbVec3 point) {
    unsigned code = ohb_clip_code(point);
    if (code)
        MEM32(vertex + 24u) = 0x80000000u | code;
    else
        guest_project(vertex, point, ohb_wide_main_3d() ? OHB_WIDE_SX_BIAS : 0u);
    return code;
}

/* Preserve the flags from the last ADD ESP, locals before the cdecl RET. */
static inline void guest_return(uint32_t locals) {
    g_flag_k = FK_ADD;
    g_flag_a = g_esp - locals;
    g_flag_b = locals;
    g_flag_cf = g_esp < locals;
    g_esp += 4u;
}

#endif
