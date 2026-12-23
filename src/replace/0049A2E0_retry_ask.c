/*
 * 0x49A2E0, retry_ask: "Retry Mission (Y/N)" on an empty screen, for a minute
 * at most. int (void): 1 for Y. The new menus ask in their own way
 * (menu_hooks.h).
 */
#include "replace.h"
#include "menu_hooks.h"

void sub_0049A2E0(void) {
    if (g_alias_entry || ohb_use_lifted(0x0049A2E0u) || !ohb_menu_hooks.lost) { sub_0049A2E0_lifted(); return; }
    ENTER(0x0049A2E0u);
    RETURN(ohb_menu_hooks.lost());
}
