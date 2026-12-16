/*
 * 0x485910, view_rect_set: sets the 3D projection scales ([0x5B3650..0x5B365C])
 * and screen view rectangle ([0x5B37EC..0x5B37FC]) from (x1, y1, x2, y2).
 * cdecl (int32_t x1, int32_t y1, int32_t x2, int32_t y2), void.
 *
 * In Hor+ widescreen (--wide), full-width 640x480 viewports widen only
 * [0x5B3650] (proj_half_w) to wide_half_w << 16 while keeping [0x5B3654]
 * (-half_h), [0x5B3658] (cx = 320), [0x5B365C] (cy), and [0x5B37EC..0x5B37FC]
 * at their exact 640x480 bounds. 0x429F00 (camera_matrix_build) automatically
 * derives aspect_x = (+half_h << 16) / ([0x5B3650] >> 16), preserving exact
 * 1:1 horizontal & vertical pixel scale while widening the frustum |x| <= z.
 */
#include "replace.h"
#include "widescreen.h"

void sub_00485910(void) {
    if (g_alias_entry || ohb_use_lifted(0x00485910u) || !ohb_wide_active()) {
        sub_00485910_lifted();
        return;
    }
    int32_t x1 = (int32_t)ARG(0);
    int32_t x2 = (int32_t)ARG(2);
    sub_00485910_lifted();
    if (MEM32(0x00512640u) == 640u && MEM32(0x00512644u) == 480u &&
        x1 <= 0 && x2 >= 639) {
        MEM32(0x005B3650u) = (uint32_t)(ohb_wide_half_w() << 16);
    }
}
