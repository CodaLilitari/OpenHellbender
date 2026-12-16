/*
 * 0x484F00, line_draw_unclipped: draws a 2D line (x1, y1)-(x2, y2) directly
 * into picture_rows without bounds checking.
 * cdecl (int32_t x1, int32_t y1, int32_t x2, int32_t y2), void.
 *
 * 0x459A40 (3D line drawer, e.g. rain streaks 0x49D070 and display-list lines
 * 0x457F80) projects endpoints with [0x5B3650] and calls 0x484F00 directly.
 * In Hor+ widescreen (--wide), endpoints in the widened margins can fall
 * outside [0, 639]; redirect out-of-bounds calls through 0x4871C0
 * (line_draw_clipped, same cdecl signature), which clips to [0x5B37EC..0x5B37FC]
 * before calling back into 0x484F00 in-bounds.
 */
#include "replace.h"
#include "widescreen.h"

void sub_00484F00(void) {
    if (g_alias_entry || ohb_use_lifted(0x00484F00u) ||
        !ohb_wide_active() || MEM32(0x00502268u) == 0u) {
        sub_00484F00_lifted();
        return;
    }
    int32_t x1 = (int32_t)ARG(0);
    int32_t y1 = (int32_t)ARG(1);
    int32_t x2 = (int32_t)ARG(2);
    int32_t y2 = (int32_t)ARG(3);
    int32_t w = (int32_t)MEM32(0x00512640u);
    int32_t h = (int32_t)MEM32(0x00512644u);
    if (x1 >= 0 && x1 < w && x2 >= 0 && x2 < w &&
        y1 >= 0 && y1 < h && y2 >= 0 && y2 < h) {
        sub_00484F00_lifted();
        return;
    }
    static int in_clip;
    if (in_clip) {
        ENTER(0x00484F00u);
        RETURN_VOID();
    }
    in_clip = 1;
    sub_004871C0();
    in_clip = 0;
}
