/*
 * 0x42A8C0, vertex_project_clip: tests frustum outcodes and projects an already
 * camera-space vertex in vertex_pool[idx] (0x59D360 + idx * 36). Called by
 * terrain subdivision (0x415420).
 * cdecl (uint32_t idx), void.
 *
 * Mirrors 0042A690_vertex_transform.c: adds +OHB_WIDE_SX_BIAS to in-frustum
 * sx (+0x18) while in the widened main 3D viewport so negative sx never sets
 * bit 31 (0x80000000 = outcode flag).
 */
#include "replace.h"
#include "widescreen.h"

void sub_0042A8C0(void) {
    if (g_alias_entry || ohb_use_lifted(0x0042A8C0u) || !ohb_wide_main_3d()) {
        sub_0042A8C0_lifted();
        return;
    }
    uint32_t idx = ARG(0);
    sub_0042A8C0_lifted();
    uint32_t v = 0x0059D360u + idx * 36u;
    int32_t x = (int32_t)MEM32(v + 0u);
    int32_t y = (int32_t)MEM32(v + 4u);
    int32_t z = (int32_t)MEM32(v + 8u);
    if (z > 0 && x >= -z && x <= z && y >= -z && y <= z) {
        MEM32(v + 0x18u) += OHB_WIDE_SX_BIAS;
    }
}
