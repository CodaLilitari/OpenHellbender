/*
 * host.h - the program's side of the menus (engine/ui/menu.h), and what the
 * player has set, kept in openhellbender.ini.
 */
#ifndef OHB_HOST_H
#define OHB_HOST_H

#include "battle.h"
#include "campaign.h"
#include "draw.h"
#include "flight.h"
#include "input.h"
#include "lobby.h"
#include "menu.h"
#include "saves.h"

enum { OHB_HOST_PACKS = 14 };
enum { OHB_COCKPIT, OHB_DISPLAY, OHB_NO_INSTRUMENTS, OHB_INSTRUMENT_WAYS };   /* what is about the view from the ship */
typedef struct {
    OhbCampaign campaign;
    OhbInput   *input;
    OhbLobby    lobby;                                   /* multiplayer's screens */
    OhbDrawOptions draw;                                 /* in use: what is set, but for this run's options on the command line */
    struct { int sight /* percent */, antialias, artists_colours, picture, hd_audio, cinematics; char textures[OHB_PACK_NAME]; } set;
    int  full_screen, sync, mission;                     /* being flown, or -1 */
    const OhbBattle *battle;                             /* its */
    int  difficulty;                                     /* 0 to 3, for the next mission */
    int  changed;                                        /* the picture's settings, since the last look */
    int  hd_audio, has_pack;                            /* for this run, and whether a sound pack is open */
    int  sounds, music;                                  /* how loud, 0 to 10 */
    int  speaks, words;                                  /* whether E.V.E. is heard, and read */
    int  cinematics, film_pack;                          /* preference and pack: 2 waiting, 1 playing, -1 missing, 0 unused */
    int  films;                                          /* whether they are shown */
    int  view, instruments, crosshair, map;              /* an OhbViewFrom, one of the above, and whether these two are shown */
    int  heard;                                          /* the sound's settings have changed; 2: how loud sounds are */
    char home[1024];                                     /* the folder where this program keeps what is its own, with a / at its end; or empty: it keeps nothing */
    OhbSaves saves;                                      /* in a folder in it */
    uint8_t  pictured[OHB_SAVES];                        /* the menus have the picture of this one */
    char packs_in[OHB_PACK_PATH];                        /* the folder with the texture packs, */
    char pack[OHB_HOST_PACKS][OHB_PACK_NAME];            /* their names, */
    int  packs;
    char textures[OHB_PACK_NAME];                        /* and the one in use, or "smooth" */
} OhbHost;

void ohb_host_begin(OhbHost *h, OhbMenuHost *menu, OhbInput *input, OhbParty *party, const OhbPod *game, const char *folder, int keeps);   /* where the game was found; and whether settings and saves are read and written */
void ohb_host_look(OhbHost *h);                          /* what saves there are */
/* Another texture pack from now on: its name, or a path to one; "smooth" for the game's own, "auto" for hd if it is there. 0: there is none. */
int  ohb_host_textures(OhbHost *h, const char *name);
void ohb_host_end(OhbHost *h, int keep);                           /* writes the settings */

#endif
