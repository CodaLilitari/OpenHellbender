/*
 * lobby.h - multiplayer in the menus (engine/ui/menu.h's screens of the
 * program's own): who one is, a game of one's own, others' games, and the room
 * where everybody waits for the fight. It is what the party (party.h) is told to do.
 */
#ifndef OHB_LOBBY_H
#define OHB_LOBBY_H

#include <SDL3/SDL.h>
#include "hologram.h"
#include "menu.h"
#include "party.h"
#include "router.h"

typedef enum { OHB_LOBBY_HOME = OHB_OWN, OHB_LOBBY_HOST, OHB_LOBBY_JOIN, OHB_LOBBY_KNOCKS, OHB_LOBBY_ROOM, OHB_LOBBY_FLIGHT /* over the fight itself */ } OhbLobbyPage;
typedef struct {
    OhbParty *party;
    /* What he has set, kept in the settings. */
    char name[OHB_NAME], game[OHB_NAME], address[96], level[16];
    int  looks, by_teams, kills, minutes, bots, skill, port, internet;   /* internet: the router is asked to let others in */
    int  watches;                                        /* he only keeps the house, and does not fly */
    int  where;                                          /* the menus go there next */
    char mine[6][64];                                    /* this machine's addresses, */
    int  mines;
    Uint64 looked;                                       /* ... as they were then */
    OhbRouter *router;                                   /* while his house is open to the internet */
    OhbRouterSays router_says;
    char way_in[64], copied[64];                         /* the address that it is known by there; and the one that he has copied */
    OhbHologram ship[OHB_LOOKS + 1];                     /* those that he has looked at, by their looks */
} OhbLobby;

void ohb_lobby_begin(OhbLobby *l, OhbParty *p);
void ohb_lobby_end(OhbLobby *l);
void ohb_lobby_check(OhbLobby *l);                       /* what was read from the settings may be anything */
void ohb_lobby_opens(OhbLobby *l);                       /* a game of his own, with all that is set; the party says whether it is there */
void ohb_lobby_goes(OhbLobby *l, const char *where);     /* to somebody else's */
void ohb_lobby_tends(OhbLobby *l);                       /* each time round, of his own: the bots that he wants are there, as far as there is room */

/* The menus' side. */
int  ohb_lobby_row(OhbLobby *l, int page, int i, OhbSetting *out);
int  ohb_lobby_beside(OhbLobby *l, int page, int on, int i, OhbBeside *out);
void ohb_lobby_draws(OhbLobby *l, const OhbCanvas *c, OhbBox b, double seconds);
const char *ohb_lobby_title(OhbLobby *l, int page, const char **under, int *alarm);
void ohb_lobby_set(OhbLobby *l, int id, int value);      /* ids from OHB_LOBBY_IDS on, and OHB_OWN_BACK */
void ohb_lobby_typed(OhbLobby *l, int id, const char *text);
enum { OHB_LOBBY_IDS = 1000 };

#endif
