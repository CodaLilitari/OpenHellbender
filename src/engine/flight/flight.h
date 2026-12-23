/*
 * flight.h - a flight through a world: the player's ship in it, step by step,
 * and the eye that looks on.
 */
#ifndef OHB_FLIGHT_H
#define OHB_FLIGHT_H

#include "angle.h"
#include "ship.h"
#include "../world/world.h"

typedef enum { OHB_FROM_SHIP, OHB_FROM_BEHIND, OHB_VIEWS } OhbViewFrom;

typedef struct {
    OhbWorld *world;
    OhbShip   ship, last;                                /* now, and a step ago */
    int       touching;                                  /* something was in the way in the last step */
    OhbHit    hit;                                       /* ... and what, when it still is */
    int       crushed;                                   /* between what is below and what is above */
    OhbViewFrom view;
} OhbFlight;

/* At the mission's start. */
void ohb_flight_begin(OhbFlight *f, OhbWorld *w);
/* A step of at most a quarter of a second, 16.16. */
void ohb_flight_step(OhbFlight *f, const OhbControls *c, int32_t seconds);

/* Where the ship is so much of the way from the last step to this one (0 to 1),
 * for pictures that come more often than steps; and the eye. */
OhbFrame ohb_flight_ship(const OhbFlight *f, float part);
OhbFrame ohb_flight_eye(const OhbFlight *f, float part);

#endif
