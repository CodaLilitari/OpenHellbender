/*
 * 0x471DF0, objectives_update: a frame's last step, after it has been drawn
 * and shown: a beacon dropped, and whether the present objective is done.
 * void (void). The mission's loop looks at Escape right after it (0x4823D9),
 * so this is where the new menus' pause stands still (menu_hooks.h).
 *
 * Leaving a flight is Escape with the demo's flag [0x512630], which ends one
 * without asking: past 0x4824FF a flight does the same with it and without.
 * 0x483210 clears it.
 */
#include "replace.h"
#include "menu_hooks.h"

void sub_00471DF0(void) {
    if (!g_alias_entry && !ohb_use_lifted(0x00471DF0u) && ohb_menu_hooks.frame && ohb_menu_hooks.frame()) {
        MEM8(0x005B36C1u) = 1;
        MEM32(0x00512630u) = 1;
    }
    sub_00471DF0_lifted();
}
