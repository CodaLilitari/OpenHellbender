/*
 * world.h - one of the game's worlds as it is flown through: a level's files,
 * and what moves.
 */
#ifndef OHB_WORLD_H
#define OHB_WORLD_H

#include "animations.h"
#include "art.h"
#include "collide.h"
#include "lamps.h"
#include "model.h"
#include "objectives.h"
#include "paths.h"
#include "pickups.h"
#include "quakes.h"
#include "things.h"
#include "weather.h"

typedef struct { char name[32]; OhbModel model; } OhbShape;
typedef struct { char name[16]; int32_t at[3]; } OhbHeard;
enum { OHB_HEARD = 32 };
enum { OHB_PATCH = 16, OHB_PATCHES = OHB_CELLS / OHB_PATCH };   /* cells a side; and how many of them the map has */
typedef struct {
    int x, z;                                            /* which one it is */
    OhbGround ground[OHB_PATCH][OHB_PATCH];
    OhbCave   cave[OHB_PATCH][OHB_PATCH];
    OhbBlock  box[OHB_PATCH][OHB_PATCH], cave_box[OHB_PATCH][OHB_PATCH];
} OhbPatch;

typedef struct {
    const OhbPod *game, *startup;                        /* GAME.POD and STARTUP.POD, the caller's */
    OhbLevelFile file;
    OhbTerrain   terrain;
    OhbPalette   palette;
    OhbThings    things;                                 /* each one standing on the ground, not in it */
    OhbObjectives objectives;
    OhbPath      path[OHB_PATHS];
    OhbPickups   pickups;
    OhbLamps     lamps;
    OhbAnimations animations;
    OhbQuakes    quakes;
    uint32_t     changes[OHB_PATCHES][OHB_PATCHES];      /* how often the ground, a box or a cave in this patch has changed */
    OhbPatch    *first;                                  /* the patches where something can move, as they were when the level began */
    int          firsts;
    OhbShape    *shape;                                  /* the models of all of them, each once */
    int          shapes;
    double       seconds;                                /* since the flight began */
    double       drift[2];                               /* the clouds', in pictures of them */
    OhbWeather   weather;
    OhbHeard     heard[OHB_HEARD];                       /* sounds of doors, lifts and the weather since somebody has set hears to 0 */
    int          hears;
} OhbWorld;

/* 0, and what is missing (may be NULL), when a file is not there. For ohb_world_free either way. */
int  ohb_world_load(OhbWorld *w, const OhbPod *game, const OhbPod *startup, const char *level, const char **missing);
void ohb_world_free(OhbWorld *w);
/* A model by its name; loaded when it is not there yet. -1 when there is none. */
int  ohb_world_shape(OhbWorld *w, const char *name);
/* Ground, caves and boxes that move, for a step of so long (16.16); what flies gives way to them after it. */
void ohb_world_quakes(OhbWorld *w, const int32_t (*ship)[3], int ships, int32_t seconds);
/* Everything else, seen from there: lamps far from the eye do not blink. With eye NULL all of them do, and there is no weather. */
void ohb_world_step(OhbWorld *w, const int32_t eye[3], int32_t seconds);
void ohb_world_weather(OhbWorld *w, const int32_t eye[3], int32_t seconds);           /* ... which is a part of it */
/* A weapon has hit the ground or a box there: what waits for that begins (0x410B80). */
void ohb_world_shot(OhbWorld *w, const int32_t at[3], int32_t weapon);
/* One of the things to do is done, by its number: what waits for that begins (0x410C60). */
void ohb_world_objective(OhbWorld *w, int32_t number);
/* A box that moves is put where its quake says it is, and a switch's sides show whether what it watches has moved: 1, 0, or -1 as they are (0x4125C0). */
void ohb_world_box(OhbWorld *w, OhbQuake *box, int lit);
int  ohb_world_firsts(OhbWorld *w);                      /* once its quakes are there (ohb_world_load does it): 0 without memory */
/* A patch as it is now, or as it was: put back, it has changed when it was another one. */
void ohb_world_patch(const OhbWorld *w, int x, int z, OhbPatch *out);
void ohb_world_patch_back(OhbWorld *w, const OhbPatch *p);
/* 1 when a shot that came from one place to another broke a lamp there (0x48C800). */
int  ohb_world_lamp_shot(OhbWorld *w, const int32_t at[3], const int32_t was[3]);

#endif
