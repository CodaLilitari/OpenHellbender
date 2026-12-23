/*
 * quakes.h - DATA\*.QKE: ground, caves and boxes that rise and fall, by
 * themselves or when something sets them off: doors, lifts, switches, bridges,
 * waves. The original's word for all of them is quakes (its loader is 0x40F970,
 * its step 0x4122A0, and this one is that to the last bit).
 *
 * A ground quake moves a rectangle of the map's corners in one layer, each on
 * its own way between two heights, and the last of them, at x1 and z1, decides
 * what comes next. A box quake moves one cell's box, which keeps its height.
 */
#ifndef OHB_QUAKES_H
#define OHB_QUAKES_H

#include "terrain.h"

typedef enum { OHB_QUAKE_STILL, OHB_QUAKE_UP, OHB_QUAKE_TOP, OHB_QUAKE_DOWN, OHB_QUAKE_BOTTOM, OHB_QUAKE_WAITS } OhbQuakeState;
typedef enum {                                           /* what sets it off */
    OHB_BY_ITSELF, OHB_BY_A_SHOT /* of that weapon, or of any: -1 */, OHB_BY_AN_OBJECTIVE /* with that number, when it is done */,
    OHB_BY_A_PLACE /* what moves at z, x in that layer */, OHB_BY_A_NUMBER /* the one with that number */
} OhbQuakeBy;
typedef enum { OHB_EACH_TIME, OHB_FOR_EVER, OHB_ONCE } OhbQuakeOften;
enum { OHB_QUAKE_GROUND = 1, OHB_QUAKE_FLOOR, OHB_QUAKE_CEILING };       /* layers; a box is on the ground (1) or in the caves (2) */
enum { OHB_SOUND_UP, OHB_SOUND_DOWN, OHB_SOUND_TOP, OHB_SOUND_BOTTOM, OHB_SOUND_OTHER, OHB_QUAKE_SOUNDS };

typedef struct {
    int32_t on;                                          /* 0 no longer, 1 all of it, 3 where the ship is */
    int16_t high, low;                                   /* between these, 1/256 of a unit */
    OhbQuakeState state;
    int32_t number;                                      /* what the ones that wait for it know it by, or 0 */
    int32_t x, z, x1, z1;                                /* cells; a box has one */
    int32_t layer;
    OhbQuakeBy by;
    int32_t whom[3];                                     /* the weapon, the objective, the number; or the place */
    int32_t wait;                                        /* and so long after that; all times are in seconds, 16.16 */
    int32_t down_first;
    int32_t up, top, down, bottom;                       /* how long it takes, stays, takes and stays */
    int32_t since;                                       /* how long it has been as it is */
    uint8_t ways;                                        /* 1 it has been up, 2 down again */
    int8_t  often;                                       /* an OhbQuakeOften */
    uint8_t at_once, both;                               /* goes as the level begins (for ever); there and back is once */
    uint8_t breaks;                                      /* a box that is gone when it is shot. In the caves the original left something there that nobody saw, a
                                                          * lid at height 0: over mission 10's only way out, and only who flew up two units in a single frame got
                                                          * past it, with the turbo at 24 frames a second, or without it at 8. We leave nothing. */
    char    sound[OHB_QUAKE_SOUNDS][16];
    /* A box alone. */
    int32_t bottom_now, top_now;                         /* where it is, 1/256 */
    int32_t is_switch, watches, lit;                     /* its sides show whether another box has moved; -1: not known yet */
    char    face[2][16];                                 /* they do so with these textures: off, on */
} OhbQuake;
typedef struct { OhbQuake *ground, *box; int grounds, boxes; } OhbQuakes;

/* What they move: a terrain's layers, or the original's memory. */
typedef struct {
    OhbGround (*ground)[OHB_CELLS];
    OhbBlock  (*box)[OHB_CELLS];
    OhbCave   (*cave)[OHB_CELLS];
    OhbBlock  (*cave_box)[OHB_CELLS];
} OhbEarth;
OhbEarth ohb_earth(OhbTerrain *t);

/* What else they do. */
typedef struct {
    void *who;
    void (*sound)(void *who, const char *name, const int32_t at[3]);
    void (*face)(void *who, OhbQuake *box, int on);      /* a switch's sides: 1 on, 0 off, -1 as they were */
    void (*burst)(void *who, const int32_t at[3]);       /* a box that a shot has destroyed */
} OhbQuakeHost;

int  ohb_quakes_read(OhbQuakes *q, const char *text);    /* a .QKE file's */
int  ohb_quakes_load(OhbQuakes *q, const OhbPod *game, const char *name);   /* a level without the file has none: 1. 0 only without memory */
void ohb_quakes_free(OhbQuakes *q);
void ohb_quakes_step(OhbQuakes *q, const OhbEarth *e, const int32_t (*ship)[3], int ships, int32_t seconds, const OhbQuakeHost *host);
/* A shot has hit the ground or a box there (0x410B80). Which quakes that set off: a box's and a ground's, or -1. */
void ohb_quakes_shot(OhbQuakes *q, const OhbEarth *e, const int32_t at[3], int32_t weapon, const OhbQuakeHost *host, int which[2]);
/* The objective with this number is done (0x410C60). */
void ohb_quakes_objective(OhbQuakes *q, int32_t number);
/* 1 when one of them is on its way at a place: ground a cell round it, too (0x412310, 0x4123F0). */
int  ohb_quakes_moving(const OhbQuakes *q, const int32_t at[3]);

#endif
