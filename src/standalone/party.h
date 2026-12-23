/*
 * party.h - a fight with others in our own program: a session
 * (engine/net/session.h) with what it needs of a program, which is a socket, the
 * worlds that it is flown in, and somebody who reads what was said. And who
 * else plays in the house.
 */
#ifndef OHB_PARTY_H
#define OHB_PARTY_H

#include "udp.h"

enum { OHB_PARTY_GAMES = 16, OHB_PARTY_LINES = 6, OHB_PARTY_TEXT = OHB_LINE + OHB_NAME + 24 };
typedef struct { OhbFound is; OhbAddress at; char where[64]; Uint64 seen; int ping; } OhbGame;
typedef enum { OHB_LINE_SAID, OHB_LINE_NEWS, OHB_LINE_MINE /* it is about him */ } OhbLineOf;
typedef struct { char text[OHB_PARTY_TEXT]; OhbLineOf of; Uint64 when; } OhbPartyLine;

typedef struct {
    OhbSession session;
    int        on;                                       /* there is one, or it is still being looked for */
    int        fresh;                                    /* a fight's worlds have been made anew since somebody set this to 0 */
    int64_t    time;                                     /* microseconds, for a program that has its own clock, and no door; 0: the machine's */
    char       why[128];                                 /* why the last one is over, or could not be */
    const OhbPod *game, *startup;
    OhbUdp    *udp;
    OhbWorld   world[2];
    OhbScene   scene[2];
    int        worlds;
    OhbSeat    me;                                       /* who he wants to be */
    /* The steps' noises go there: again is for those that are flown once more. */
    void      *hears;
    void     (*flown)(void *hears, const OhbFlight *f, int again);
    OhbPartyLine line[OHB_PARTY_LINES];                  /* the newest last */
    int        lines;
    uint32_t   said;                                     /* how many there have been */
    char       killer[OHB_NAME + 16];                    /* "Killed by Eve", while he has no ship */
    char       known[OHB_PILOTS][OHB_NAME];              /* who sits there, or sat there last: his shots may still fly */
    /* Where he is going: a name may stand for more than one address. */
    struct OhbFinder *finder;
    OhbAddress to[8];
    int        tos, trying;
    Uint64     tried;
    /* Others in the house. */
    OhbUdp    *asks;
    OhbGame    found[OHB_PARTY_GAMES];
    int        founds;
    Uint64     asked;
    uint32_t   question;
} OhbParty;

void ohb_party_begin(OhbParty *p, const OhbPod *game, const OhbPod *startup);
void ohb_party_end(OhbParty *p);

int  ohb_party_host(OhbParty *p, const OhbSetUp *set, int port);   /* 0: why says why. With p->me.of OHB_SEAT_FREE he only keeps the house */
void ohb_party_join(OhbParty *p, const char *where);     /* how it goes is in the session's phase; when it is over, on is 0 and why says why */
void ohb_party_leave(OhbParty *p);

/* Each time round, one after the other: what has come; so many steps, each of them with what he asks for; and what there is to send. */
int  ohb_party_hears(OhbParty *p);
void ohb_party_flies(OhbParty *p, OhbAsk mine);
void ohb_party_tells(OhbParty *p);
int  ohb_party_fights(const OhbParty *p);                /* there is a flight to be seen */
OhbFlight *ohb_party_flight(OhbParty *p);
float ohb_party_part(const OhbParty *p);                 /* how much of the way from the last step to this one it is now */

/* Who hosts in the house: as long as somebody looks at the list, each time round. */
void ohb_party_looks(OhbParty *p);
void ohb_party_looks_away(OhbParty *p);

const char *ohb_ship_name(int looks);                    /* 1 to 9: "War Hammer" */
const char *ohb_arena_name(const char *level);           /* NETLVL1's: "Box Forest"; another level's own */
const char *ohb_difficulty_name(int difficulty);         /* 0 to 3: "Easy" */
const char *ohb_taunt(int number);                       /* 1 to 7: what is said then */

#endif
