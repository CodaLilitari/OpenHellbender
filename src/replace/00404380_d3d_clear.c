/*
 * 0x404380, d3d_clear: clears the Direct3D back buffer (either via a black
 * 4-vertex quad through 0x403EF0 when [0x5002A0] is set, or IDirectDrawSurface::Blt).
 * cdecl (), returns 1.
 *
 * In Hor+ widescreen (--wide), widen the quad-clear path's X bounds from
 * [0, 640] to [320 - wide_half_w, 320 + wide_half_w] so the enhanced widescreen
 * target is cleared edge-to-edge.
 */
#include <string.h>
#include "replace.h"
#include "widescreen.h"

void sub_00404380(void) {
    if (g_alias_entry || ohb_use_lifted(0x00404380u) ||
        !ohb_wide_active() || MEM32(0x00502268u) == 0u || MEM32(0x005002A0u) == 0u) {
        sub_00404380_lifted();
        return;
    }
    ENTER(0x00404380u);
    int32_t hw = ohb_wide_half_w();
    /* The left edge is negative. Shift the unsigned guest bit pattern. */
    uint32_t x_l = (uint32_t)(320 - hw) << 16;
    uint32_t x_r = (uint32_t)(320 + hw) << 16;
    uint32_t y_t = 0u;
    uint32_t y_b = 0x01E00000u; /* 480 << 16: covers row 479 cleanly under top-left fill */

    g_esp -= 0x90u;
    uint32_t quad = g_esp;
    memset((void *)ADDR(quad), 0, 0x90u);
    MEM32(quad + 0u * 36u + 0x18u) = x_l;
    MEM32(quad + 0u * 36u + 0x1Cu) = y_t;
    MEM32(quad + 1u * 36u + 0x18u) = x_r;
    MEM32(quad + 1u * 36u + 0x1Cu) = y_t;
    MEM32(quad + 2u * 36u + 0x18u) = x_r;
    MEM32(quad + 2u * 36u + 0x1Cu) = y_b;
    MEM32(quad + 3u * 36u + 0x18u) = x_l;
    MEM32(quad + 3u * 36u + 0x1Cu) = y_b;

    MEM32(0x0059D100u) = 0u;
    g_esp -= 16u;
    MEM32(g_esp + 0u) = 0u;
    MEM32(g_esp + 4u) = quad;
    MEM32(g_esp + 8u) = 4u;
    MEM32(g_esp + 12u) = 0x10u;
    sub_00403EF0();
    g_esp += 12u + 0x90u;
    RETURN(1u);
}
