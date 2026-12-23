/*
 * settings.h - what the player can set, in one table for both kinds of menus:
 * OpenHellbender's own (menus.c), and F10's popup over the game's windows of
 * 1996. The program's settings are kept in hellbender-recomp.ini (config.c);
 * the game's are in its memory, and it writes them to system\HELLBEND.INI.
 */
#ifndef OHB_SETTINGS_H
#define OHB_SETTINGS_H

#include "config.h"
#include "menu.h"

enum { PAGE_GAME, PAGE_PICTURE, PAGE_SOUND, PAGE_CONTROLS, PAGE_KEYS, PAGES };

const char *settings_page(int page);                     /* its name; NULL past the end */
int  settings_get(int page, int index, OhbSetting *out); /* 0 past the end */
void settings_set(int id, int value);
void settings_bind(int id, int key, int button);         /* a scan code or 0, a button (pad.h) or -1; neither: none any more */
int  settings_key_usable(int key);                       /* a key of the game's, not one of the program's own */
int  settings_key_used(int key);                         /* one of the controls is on it */
int  settings_difficulty(int set, const char **shown);   /* set -1: only asked */

/* The game's functions that a change needs are called here, on its thread:
 * often while the menu is open and the game stands still or is at its title,
 * and once with done when the menu closes, which also writes the file. */
void settings_work(int done);
/* The game's settings are read: the disc's music is as loud as they say. */
void settings_started(void);

void settings_popup(void);                               /* F10 without the new menus */

/* What main.c draws this run with. */
extern hb_config_t g_cfg_saved, g_cfg;                   /* the file's, and this run's */
extern int g_direct3d, g_wide_active, g_card, g_card_on, g_antialias, g_follow, g_cdda_on;
extern const char *g_textures;

#endif
