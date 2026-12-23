/*
 * flight.h - a flight through a world: the player's ship in it, step by step,
 * and the eye that looks on.
 */
#ifndef OHB_FLIGHT_H
#define OHB_FLIGHT_H

#include "angle.h"
#include "ship.h"
#include "../battle/scene.h"

typedef enum { OHB_FROM_SHIP, OHB_FROM_BEHIND, OHB_VIEWS } OhbViewFrom;
typedef enum { OHB_FLIES_ON, OHB_HAS_WON, OHB_HAS_EJECTED /* his ship is lost in ROID4's last fight, and he goes on without it */, OHB_HAS_FAILED, OHB_HAS_LOST } OhbEnd;

/* Several who fly (match.h). */
typedef struct {
    OhbSides sides;
    int32_t  kills, seconds;                             /* the fight is over after so many of somebody's, or after so long; 0: never */
    uint32_t chance;                                     /* where its chances begin */
    int32_t  difficulty;                                 /* 0 to 3, of a mission flown together */
} OhbRules;
typedef struct {
    OhbRules rules;
    OhbShip  ship[OHB_PILOTS], last[OHB_PILOTS];
    uint32_t steps;                                      /* since it began */
    int32_t  round, time;                                /* which fight this is, and how long it has been, 16.16 */
    int32_t  over;                                       /* since when it has been, or 0; together: since the mission is won (the battle's won or all_done) or has failed */
    int32_t  places;                                     /* where one can begin */
    int32_t  size[16];                                   /* of the ships' looks */
    OhbArms  brings[OHB_PILOTS];                         /* what each has left from the mission before: */
    uint32_t bring;                                      /* a bit for each who has; of the others' no more than the super weapon's parts count */
} OhbSeveral;

typedef struct {
    OhbWorld *world;
    OhbScene *scene;                                     /* what is shot at in it, the caller's */
    OhbShip   ship, last;                                /* now, and a step ago */
    int       touching;                                  /* something was in the way in the last step */
    OhbHit    hit;                                       /* ... and what, when it still is */
    int       crushed;                                   /* between what is below and what is above */
    OhbViewFrom view;
    int       look;                                      /* from the ship: quarter turns to the left, 2 is back */
    int32_t   failed_for;                                /* since the mission has failed */
    OhbSeveral several;                                  /* and the ship above is his whose cockpit this is */
} OhbFlight;

/* At the mission's start, with what he has from the one before, or NULL. 0 without memory. The scene is made anew: ohb_scene_end on it afterwards. */
int  ohb_flight_begin(OhbFlight *f, OhbWorld *w, OhbScene *s, int32_t difficulty, const OhbArms *arms);
/* A step of at most a quarter of a second, 16.16. */
void ohb_flight_step(OhbFlight *f, const OhbControls *c, const OhbTriggers *t, int32_t seconds);

/* Whether the mission is over: when he has got to the jump zone or done everything, three seconds after it has failed, and five after he has lost his ship. */
OhbEnd ohb_flight_end(const OhbFlight *f);
void ohb_flight_again(OhbFlight *f);                     /* another ship, where the mission began, and all else as it is */

/* Where the ship is so much of the way from the last step to this one (0 to 1),
 * for pictures that come more often than steps; and the eye. */
OhbFrame ohb_flight_between(const OhbShip *was, const OhbShip *is, float part);        /* any ship */
OhbFrame ohb_flight_ship(const OhbFlight *f, float part);
OhbFrame ohb_flight_eye(const OhbFlight *f, float part);
OhbFrame ohb_flight_eye_from(const OhbFlight *f, OhbFrame ship);                      /* ... when the ship is seen there */

/* What a step is made of, for match.c: what is in a ship's way (ctx: OhbSolids; for ohb_collide), and the pushing out of the ground. */
void ohb_flight_looks(void *solids, const int32_t from[3], const int32_t to[3], uint32_t at, OhbHit *hit);
int  ohb_flight_squeeze(const OhbHeights *h, int32_t at[3]);

#endif
