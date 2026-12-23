/*
 * 0x454B40, title_command: once in each pass of the title's loop (0x439720)
 * it takes up the command noted at [app + 0x128] and puts 0 there: 0x2710 the
 * demo, 0x2711 a new game and 0x2712 multiplayer without the first window
 * (as Quick Configuration's buttons, [0x512738]), 0x2713 the saved game named
 * at 0x579888, 0x8003 a new game, 0x8005 the Open window. thiscall (app),
 * void. The new menus note theirs just before (menu_hooks.h).
 */
#include "replace.h"
#include "menu_hooks.h"

void sub_00454B40(void) {
    if (!g_alias_entry && !ohb_use_lifted(0x00454B40u) && ohb_menu_hooks.title) {
        uint32_t app = g_ecx;
        ohb_menu_hooks.title(app);
        g_ecx = app;
    }
    sub_00454B40_lifted();
}
