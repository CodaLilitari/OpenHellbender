/*
 * 0x42A690, vertex_transform: transforms a world vertex into vertex_pool[idx]
 * (0x59D360 + idx * 36), sets outcodes (bit 31 = off-screen) or projects to
 * 16.16 screen coordinates (+0x18 sx, +0x1C sy).
 * cdecl (uint32_t idx, const int32_t *pos), void.
 *
 * In Hor+ widescreen (--wide), valid projected sx values left of x = 0 are
 * negative and would collide with bit 31 (0x80000000 = clipped outcode) tested
 * by 0x40F7B0 (polygon_gather) and terrain/sky visibility checks. We add
 * +OHB_WIDE_SX_BIAS to in-frustum sx here (main 3D viewport only) and strip it
 * in 0x437F90 (polygon_scan) right before 0x403EF0 (d3d_frame_build).
 */
#include "replace.h"
#include "widescreen.h"

void sub_0042A690(void) {
    if (g_alias_entry || ohb_use_lifted(0x0042A690u) || !ohb_wide_main_3d()) {
        sub_0042A690_lifted();
        return;
    }
    uint32_t idx = ARG(0);
    sub_0042A690_lifted();
    uint32_t v = 0x0059D360u + idx * 36u;
    int32_t x = (int32_t)MEM32(v + 0u);
    int32_t y = (int32_t)MEM32(v + 4u);
    int32_t z = (int32_t)MEM32(v + 8u);
    if (z > 0 && x >= -z && x <= z && y >= -z && y <= z) {
        MEM32(v + 0x18u) += OHB_WIDE_SX_BIAS;
    }
}
