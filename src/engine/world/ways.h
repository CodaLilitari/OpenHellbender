/*
 * ways.h - how a ship gets from one place of a level to another: through its
 * caves, cell by cell, past their doors, and out at one of their openings and
 * in at another. For pilots who are programs (../flight/bot.h); the original
 * has nothing like it but for what comes for one there (../battle/swarm.c).
 *
 * In the middle of each cell there is room to fly, below its box and above it,
 * or there is none: in the caves, and on the ground, where there is always room
 * above. From there one gets to the cells on its four sides, where the middle
 * of that side is high enough. Where the ground is open one gets from the one
 * to the other. Where a building stands on the way, there is still one, but it
 * counts for longer: he may get past the building, or it may fall.
 */
#ifndef OHB_WAYS_H
#define OHB_WAYS_H

#include "collide.h"
#include "quakes.h"
#include "ground.h"

typedef struct OhbWays OhbWays;
OhbWays *ohb_ways_new(void);                             /* NULL without memory */
void     ohb_ways_end(OhbWays *w);
/* How the level is, with every door open that a shot opens, or that opens by itself. Now: a count of steps; it looks once in a second of them, and no more
 * often. Doors that open when something is done are ways from then on. 1 when it has looked. */
int      ohb_ways_look(OhbWays *w, const OhbHeights *h, const OhbQuakes *q, uint32_t now);
/* What stands about, all over the level: buildings, and what is left of them. To be told after each look that was one. The ways lead round that, or over it. */
enum { OHB_STANDING = 512 };                             /* as many as it can take in; the game's levels have up to 255 */
void     ohb_ways_about(OhbWays *w, const OhbObstacle *thing, int things);

typedef struct {
    int32_t cell;                                        /* z * 128 + x, and 16384 more when it is on the ground; or -1: none */
    int32_t before, by;                                  /* the room before it, and which way it is from there: ways.c's own */
} OhbDoor;
typedef struct {
    int32_t far;                                         /* so many units, about */
    int32_t points, point[24][3];                        /* where to fly to, one after the other: as many as there is room for, or up to a door that is shut now; else the last is the place asked for */
    int32_t room, middle[3];                             /* the one that it begins in, and its middle: from there one gets to the first point, if from anywhere. -1 when he is in none */
    OhbDoor door;
} OhbWay;
/* From a place to another, with the doors as they are now. 0 when there is no way. */
int ohb_ways_find(OhbWays *w, const OhbHeights *h, const OhbQuakes *q, const int32_t from[3], const int32_t to[3], OhbWay *way);
/* After ohb_ways_look, seek a reachable point in the horizontal
 * checkpoint circle underground. 0 lets the pilot try the centre. */
int ohb_ways_checkpoint(OhbWays *w, const OhbHeights *h, const OhbQuakes *q, const int32_t from[3], const int32_t to[3], OhbWay *way);
int ohb_ways_shut(const OhbWays *w, const OhbHeights *h, const OhbQuakes *q, const OhbDoor *door);   /* it still is, or closes */
/* What there is to do for it to open: 2 to shoot there, at the door or at a switch in sight; 1 to fly there first, by this way, perhaps past another door;
 * If a door on that trip needs a switch of its own, *door becomes that door. 0 to wait. -1: it cannot be opened from this side, and till it moves there is no way through it from here. */
int ohb_ways_open(OhbWays *w, const OhbHeights *h, const OhbQuakes *q, OhbDoor *door, const int32_t from[3], int32_t at[3], OhbWay *way);
/* Nothing of the level is between two places, but for the box that the other one is in. */
int ohb_ways_sees(const OhbHeights *h, const int32_t from[3], const int32_t to[3]);

#endif
