/*
 * 0x451210, view_border_draw: draws a 1-pixel CPU-2D rectangle in palette
 * colour 4 around [0x5B37EC..0x5B37FC] (x=1..639, y=vT..vB) via 0x484F00.
 * cdecl (), void.
 *
 * In Hor+ widescreen (--wide), those two vertical lines at x=1 and x=639 would
 * be composited by the CPU-2D overlay straight down the interior of the wide
 * 3D view (at x_off+1 and x_off+mid_w-1). Suppressing the border in --wide
 * Direct3D mode keeps the 3D view completely seamless.
 */
#include "replace.h"
#include "widescreen.h"

void sub_00451210(void) {
    if (g_alias_entry || ohb_use_lifted(0x00451210u) ||
        !ohb_wide_active() || MEM32(0x00502268u) == 0u) {
        sub_00451210_lifted();
        return;
    }
    ENTER(0x00451210u);
    RETURN_VOID();
}
