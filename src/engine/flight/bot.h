/*
 * bot.h - a pilot for a fight of several (match.h) who is a program: for
 * practice, for company in a mission, and for the tests. He asks for what a
 * player could ask for, and goes by what flies and stands about him; whoever is
 * cloaked he does not see. In caves he finds his way (../world/ways.h), round
 * the buildings there too, and shoots at what opens a door that is in it.
 */
#ifndef OHB_BOT_H
#define OHB_BOT_H

#include "match.h"
#include "../world/ways.h"

typedef struct {
    uint32_t chance;                                     /* not 0: where his begin */
    int32_t  skill;                                      /* 0 to 3 */
    int32_t  after, since;                               /* whom he is after, a pilot, or in a mission one of the things; or -1; and for how many steps */
    int32_t  sees;                                       /* nothing is between them */
    int32_t  veers, veer[2];                             /* so many steps more he flies off that way */
    float    aim[2];                                     /* how far off he aims just now */
    int32_t  next[3], waits, opens;                      /* where he flies to on his way; that he has to stop before that; and that he has to shoot there */
    int32_t  close;                                      /* there is little room about him, or on his way */
    OhbDoor  door;                                       /* what he wants open, and is about to open: */
    OhbDoor  back[4];                                    /* doors still to open after a nearer switch */
    int32_t  depth, goal;                                /* only for the current objective */
    int32_t  tries;                                      /* for so many looks */
    int32_t  was[3], stuck;                              /* where he was a while ago, and for how long he has hardly moved */
    int32_t  given_up;                                   /* ships he has asked to replace in this flight */
    int32_t  around[3], leaving;                         /* a short detour past a hull or a tight corner */
    int32_t  aside;                                      /* he leaves for a better place to shoot from, whatever he sees from here */
    int32_t  vain, left;                                 /* for how long he has stood there and shot for nothing, or held his fire; and what is left of what he shoots at */
    int32_t  jam[3], jams;                               /* where he was stuck, and how often in a row */
    int32_t  lost;                                       /* ... and has known no way */
    int32_t  been;                                       /* the room that he has been in the middle of, as long as he is in it; or -1 */
} OhbBot;

void   ohb_bot_begin(OhbBot *bot, uint32_t chance, int32_t skill);
/* With: whom he stays with in a mission flown together, a player; or -1: he goes for what there is to do himself. Without ways he flies straight for everything. */
OhbAsk ohb_bot_asks(OhbBot *bot, OhbWays *ways, const OhbFlight *f, int pilot, int with);

/* One look at a route for the local ship, without steering it. Either an
 * objective, actor or pickup (other arguments are -1). The route
 * has no memory between looks. Pass the returned gate to continue
 * toward its switch even as the detour takes us away from the door. */
typedef struct {
    int32_t actor, at[3], next[3];                       /* destination, and the next leg, or where to aim to hit the switch */
    int     found, sees, clear, waits, opens, bears;     /* bears: from here the guns get to that switch */
    OhbDoor gate;
    int     detour;
    int32_t around[3];
} OhbGuide;
int ohb_bot_guide(const OhbFlight *f, int32_t goal, int32_t actor, int32_t pickup, const OhbDoor *gate, OhbGuide *out);

/* Fraction clear along a short world-space offset from the ship, 16.16.
 * Approximate the hull at this instant. No steering or simulation. */
int32_t ohb_bot_clearance(const OhbFlight *f, const int32_t offset[3]);

#endif
