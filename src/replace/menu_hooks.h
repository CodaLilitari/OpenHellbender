/*
 * What OpenHellbender's own menus ask of the game's functions
 * (docs/replacements.md, Menu hooks). The host that has them fills this in
 * (src/portable/menus.c); where it stays empty, as in the 32-bit program and
 * in every replay, the hooks below do nothing and the game asks for itself.
 *
 * Pure C99 with no POSIX or win32hle headers, as all of src/replace.
 */
#ifndef OPENHELLBENDER_MENU_HOOKS_H
#define OPENHELLBENDER_MENU_HOOKS_H
#include <stdint.h>

typedef struct {
    /* 0x454B40: a pass of the title's loop is about to take up the command
     * noted at [app + 0x128], or 0. The title's menu is open here. */
    void (*title)(uint32_t app);
    /* 0x471DF0: a frame of a flight has been shown. It returns when the game
     * may go on; 1: back to the title, without the question for it. */
    int  (*frame)(void);
    /* 0x483210: which mission (0 to 22) a new campaign begins with, or -1 for
     * the one it was called with. */
    int  (*first)(void);
    /* 0x483210 again: the campaign is over, won or left. */
    void (*over)(void);
    /* 0x49A2E0: the ship is lost. 1 to fly the mission again, 0 for the title. */
    int  (*lost)(void);
    /* 0x46F160: how long the game has stood still in frame(), in the clock's
     * units: the game's clock does not count it. */
    uint32_t still;
} ohb_menu_hooks_t;
#define OHB_CLOCK_SECOND (18u * 65536u)                  /* eighteenths of a second, 16.16 */
extern ohb_menu_hooks_t ohb_menu_hooks;

#endif
