/*
 * 0x437F90, polygon_scan: projects any newly clipped/interpolated vertices
 * (bit 31 set in +0x18) and submits the polygon to Direct3D (0x4261F0 ->
 * 0x403EF0) when [0x502268] is set, else scans into software spans.
 * cdecl (uint32_t verts, int32_t count), void.
 *
 * In Hor+ widescreen (--wide, main 3D viewport only), vertices projected by
 * 0x42A690 / 0x42A8C0 carry +OHB_WIDE_SX_BIAS in +0x18 so bit 31 stays clear
 * for x < 0. Here we project clipped vertices directly to signed 16.16 sx and
 * subtract OHB_WIDE_SX_BIAS from already-projected vertices before calling
 * 0x4261F0 -> 0x403EF0 (which reads +0x18 as signed 32-bit via fild).
 */
#include "projection_guest.h"

void sub_00437F90(void) {
    if (g_alias_entry || ohb_use_lifted(0x00437F90u) || !ohb_wide_main_3d()) {
        sub_00437F90_lifted();
        return;
    }
    ENTER(0x00437F90u);
    uint32_t verts = ARG(0);
    int32_t count = (int32_t)ARG(1);
    MEM32(0x006670F4u) += 1u;

    OhbViewport view = guest_view();
    uint32_t v = verts;
    for (int32_t i = 0; i < count; i++, v += OHB_VERTEX_SIZE) {
        uint32_t sx_raw = MEM32(v + 0x18u);
        if ((sx_raw & 0x80000000u) != 0u) {
            OhbScreen projected = ohb_project(view, guest_vec(v));
            MEM32(v + 0x18u) = (uint32_t)projected.x;
            MEM32(v + 0x1Cu) = (uint32_t)projected.y;
        } else {
            MEM32(v + 0x18u) = sx_raw - OHB_WIDE_SX_BIAS;
        }
    }

    /* Direct3D is guaranteed active by ohb_wide_main_3d(): call 0x4261F0(verts, count, [0x667100]). */
    g_esp -= 16u;
    MEM32(g_esp + 0u) = 0u;
    MEM32(g_esp + 4u) = verts;
    MEM32(g_esp + 8u) = (uint32_t)count;
    MEM32(g_esp + 12u) = MEM32(0x00667100u);
    sub_004261F0();
    g_esp += 12u;
    RETURN_VOID();
}
