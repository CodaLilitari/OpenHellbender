/*
 * 0x485760, star_pixel_draw: projects a camera-space star (x, y, z) using
 * [0x5B3650..0x5B365C] and writes directly to picture_rows[sy][sx] without
 * bounds checking. Called by starfield routines 0x450500/0x4506E0/0x450920/0x450B00.
 * cdecl (int32_t x, int32_t y, int32_t z), void.
 *
 * In Hor+ widescreen (--wide), [0x5B3650] is widened beyond 319 << 16, so
 * stars inside |x| <= z can project outside [0, 639]. Guard against OOB writes
 * to the 640x480 back buffer while leaving --wide OFF untouched.
 */
#include "replace.h"
#include "widescreen.h"

void sub_00485760(void) {
    if (g_alias_entry || ohb_use_lifted(0x00485760u) || !ohb_wide_main_3d()) {
        sub_00485760_lifted();
        return;
    }
    int32_t x = (int32_t)ARG(0);
    int32_t y = (int32_t)ARG(1);
    int32_t z = (int32_t)ARG(2);
    if (z <= 0) {
        ENTER(0x00485760u);
        RETURN_VOID();
    }
    int32_t half_w = (int32_t)MEM32(0x005B3650u);
    int32_t neg_half_h = (int32_t)MEM32(0x005B3654u);
    int32_t cx = (int32_t)MEM32(0x005B3658u);
    int32_t cy = (int32_t)MEM32(0x005B365Cu);
    int32_t sx = ((int32_t)(((int64_t)x * (int64_t)half_w) / (int64_t)z) + cx) >> 16;
    int32_t sy = ((int32_t)(((int64_t)y * (int64_t)neg_half_h) / (int64_t)z) + cy) >> 16;
    int32_t w = (int32_t)MEM32(0x00512640u);
    int32_t h = (int32_t)MEM32(0x00512644u);
    if (sx < 0 || sx >= w || sy < 0 || sy >= h) {
        ENTER(0x00485760u);
        RETURN_VOID();
    }
    sub_00485760_lifted();
}
