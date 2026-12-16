/*
 * 0x420A60, cockpit_draw: draws the cockpit bitmap (0x45C540/0x45C570) when
 * [0x5125D4] == 2 (Cockpit) and [0x512568] == 0 (first-person), plus weapon
 * panel and instruments.
 * cdecl (), void.
 *
 * Latches the per-frame cockpit-visible state for the host's plain widescreen
 * side-panel composite hook strictly when full cockpit artwork is actually
 * drawn on this frame (preventing leakage on title/briefing/cutscene/HUD-only).
 */
#include "replace.h"
#include "widescreen.h"

void sub_00420A60(void) {
    if (g_alias_entry || ohb_use_lifted(0x00420A60u)) {
        sub_00420A60_lifted();
        return;
    }
    if (ohb_wide_active() &&
        MEM32(0x00502268u) != 0u &&
        MEM32(0x005125D4u) == 2u &&
        MEM32(0x00512568u) == 0u) {
        ohb_wide_mark_cockpit_frame();
    }
    sub_00420A60_lifted();
}
