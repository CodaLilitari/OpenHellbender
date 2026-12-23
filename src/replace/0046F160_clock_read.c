/*
 * 0x46F160, clock_read: the game's clock in eighteenths of a second, 16.16
 * fixed point, from timeGetTime or, with [0x50D700] at 0, from the performance
 * counter. uint32_t (void). A flight's step (0x481CC3) is a difference of it
 * divided by 18, so in seconds, and at most a quarter of one. What passes
 * while the new menus hold a flight still is not counted, so that the flight
 * goes on from where it stood (menu_hooks.h).
 */
#include "replace.h"
#include "menu_hooks.h"

void sub_0046F160(void) {
    int lifted = g_alias_entry || ohb_use_lifted(0x0046F160u);
    sub_0046F160_lifted();
    if (!lifted) g_eax -= ohb_menu_hooks.still;
}
