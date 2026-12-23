/*
 * 0x483210, campaign_fly: flies the campaign from mission [0x611C18] on, one
 * after another (0x4813E0), until one is left or lost, or the last is done.
 * void (void). A new game calls it with mission 0 (0x4834C0), a saved one with
 * its own (0x483670); the new menus can begin at any (menu_hooks.h).
 */
#include "replace.h"
#include "menu_hooks.h"

void sub_00483210(void) {
    if (g_alias_entry || ohb_use_lifted(0x00483210u) || !ohb_menu_hooks.first) { sub_00483210_lifted(); return; }
    int first = ohb_menu_hooks.first();
    if (first >= 0) MEM32(0x00611C18u) = (uint32_t)first;
    sub_00483210_lifted();
    MEM32(0x00512630u) = 0;                              /* 0x471DF0's, for a flight that was left */
    ohb_menu_hooks.over();
}
