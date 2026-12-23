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
OhbFrame ohb_flight_ship(const OhbFlight *f, float part);
OhbFrame ohb_flight_eye(const OhbFlight *f, float part);

#endif
