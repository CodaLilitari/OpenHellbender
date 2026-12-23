/*
 * menus.h - OpenHellbender's own menus over the recompiled game (menus.c), in
 * the place of its Windows 95 menu bar and most of its dialogs.
 */
#ifndef OHB_MENUS_H
#define OHB_MENUS_H

#include <stdint.h>

/* Before the window opens: whether they are used in this run. */
void menus_use(int on);
int  menus_on(void);
void menus_start(void);                                  /* the window is open, and the game is about to begin */

int  menus_key(int sdl_scancode, int down);              /* 1: it is theirs, not the game's */
void menus_poll(void);                                   /* at each pump */
int  menus_open(void);                                   /* one is on the screen, and has the keys */
int  menus_pause(void);                                  /* a flight's pause, as soon as it can: 0 when there is none to pause */
int  menus_closing(void);                                /* the window is closed: 1 when the menus see to it */
void menus_picture(void);                                /* the game has drawn something */
void menus_begun(void);                                  /* a film begins */

#endif
