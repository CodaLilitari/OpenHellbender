/*
 * 0x404440, d3d_fill_view: draws a solid-colour quad over the view rectangle
 * [0x5B37EC..0x5B37FC] via 0x403EF0 (d3d_frame_build).
 * cdecl (uint32_t colour), returns 1.
 *
 * In Hor+ widescreen (--wide), [0x5B37EC] and [0x5B37F0] stay at 640x480
 * bounds for safe CPU 2D clipping, so here we temporarily widen the quad's
 * horizontal span to [320 - wide_half_w, 320 + wide_half_w] so the sky/fog
 * backdrop fills the entire widescreen target. In full-screen 3D views
 * (vT <= 1 && vB >= 479, no cockpit), also expand Y to [0, 480] so rows 0 and
 * 479 are cleared cleanly after toggling out of cockpit mode (since 0x451210's
 * 1px border is suppressed in --wide).
 */
#include "replace.h"
#include "widescreen.h"

void sub_00404440(void) {
    if (g_alias_entry || ohb_use_lifted(0x00404440u) || !ohb_wide_main_3d()) {
        sub_00404440_lifted();
        return;
    }
    int32_t old_l = (int32_t)MEM32(0x005B37ECu);
    int32_t old_r = (int32_t)MEM32(0x005B37F0u);
    int32_t old_t = (int32_t)MEM32(0x005B37F8u);
    int32_t old_b = (int32_t)MEM32(0x005B37FCu);
    if (old_l <= 1 && old_r >= 639) {
        int32_t hw = ohb_wide_half_w();
        MEM32(0x005B37ECu) = (uint32_t)(320 - hw);
        MEM32(0x005B37F0u) = (uint32_t)(320 + hw);
        if (old_t <= 1 && old_b >= 479) {
            MEM32(0x005B37F8u) = 0u;
            MEM32(0x005B37FCu) = 480u;
        }
        sub_00404440_lifted();
        MEM32(0x005B37ECu) = (uint32_t)old_l;
        MEM32(0x005B37F0u) = (uint32_t)old_r;
        MEM32(0x005B37F8u) = (uint32_t)old_t;
        MEM32(0x005B37FCu) = (uint32_t)old_b;
        return;
    }
    sub_00404440_lifted();
}
