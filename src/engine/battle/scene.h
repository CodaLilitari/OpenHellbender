/*
 * scene.h - a mission's battle with everything in it, for the program that has
 * no original to ask: the memory for its lists (battle.h), the level's things as
 * they are now, and what becomes heard, seen and lit in a step.
 */
#ifndef OHB_SCENE_H
#define OHB_SCENE_H

#include "battle.h"
#include "../flight/ship.h"
#include "../world/caves.h"
#include "../world/world.h"

enum { OHB_NOISES = 64, OHB_GLOWS = 256, OHB_SAYS = 8, OHB_LOSSES = 8, OHB_ALL_SHOTS = 640, OHB_ALL_MISSILES = 96 };   /* as many shots when several fly */
typedef struct { char name[24]; OhbSoundOf of; int32_t at[3]; int here; } OhbNoise;   /* here: in the cockpit, and at does not count */
typedef struct { int32_t number; char file[20]; } OhbSaid;                           /* one of E.V.E.'s sentences, by its number or, where that is -1, by its file */
typedef struct { int32_t at[3], reach, bright; } OhbGlow;                            /* what shines for this step alone */
typedef struct { int32_t at[3], angle[3]; } OhbStand;
typedef struct { int32_t who, by; } OhbLoss;                                         /* of several who fly: one has lost his ship, by another or by nobody (-1) */

typedef struct {
    OhbBattle battle;
    OhbWorld *world;
    uint32_t steps;
    int32_t  difficulty;                                 /* 0 to 3 */
    uint32_t chance;                                     /* where its chances have got to */
    int     *shape[2];                                   /* each type's models in the world's list, whole and ruined; -1 for none */
    OhbObstacle *solid;                                  /* the buildings that stand near by, for the ship's way */
    int      solids;
    OhbNoise noise[OHB_NOISES];                          /* the last step's */
    int      noises;
    OhbSaid  said[OHB_SAYS];                             /* what she wants to say since then */
    int      says;
    OhbGlow  glow[OHB_GLOWS];
    int      glows;
    char     shown[64];                                  /* a line for the display, and for how long */
    int32_t  shown_for;
    int      turbo;                                      /* it burns */
    int      headlight;                                  /* it is on */
    int      hunted;                                     /* a missile is after him */
    int32_t  shaken, shield;                             /* how long the picture shows that he was hit, and from outside his shield */
    int      local;                                      /* of several who fly: whose cockpit this is. What only he hears and reads is his; none of the flight goes by it */
    uint32_t flicker;                                    /* where the chances of what is only seen have got to, then */
    OhbLoss  loss[OHB_LOSSES];                           /* the last step's */
    int      losses;

    OhbShot    shot[OHB_ALL_SHOTS];
    OhbMissile missile[OHB_ALL_MISSILES];
    OhbPilot   pilot[OHB_PILOTS];
    OhbSight   sights[OHB_PILOTS];
    OhbBlast   blast[OHB_BLASTS];
    OhbPiece   piece[OHB_PIECES];
    OhbPuff    puff[OHB_PUFFS];
    OhbMine    mine[OHB_MINES], laid[OHB_MINES];
    OhbFlash   flash[OHB_FLASHES];
    OhbBurst   burst[OHB_BURSTS];
    OhbBody    quarry;
    OhbGift    gift[OHB_GIFTS];
    int        gift_shape[OHB_GIFT_KINDS];               /* their models in the world's list, or -1 */
    OhbGoal    goal[OHB_GOALS];
    char       music[16];                                /* a guardian's; empty for the level's own */
    uint32_t  *near;
    OhbStand  *was;                                      /* where each of the things was a step ago */
    OhbSight   sight;
    uint8_t    cells[OHB_CELLS][OHB_CELLS], route[OHB_ROUTE];
    uint8_t    map[OHB_CELLS][OHB_CELLS];                /* the caves that he has been in */
} OhbScene;

/* 0 without memory; ohb_scene_end either way. The ship is where the mission begins, with the arms that he has from the one before, or NULL. */
int  ohb_scene_begin(OhbScene *s, OhbWorld *w, OhbShip *ship, int32_t difficulty, const OhbArms *arms);
void ohb_scene_end(OhbScene *s);
void ohb_scene_again(OhbScene *s);                       /* its things have come from somewhere else: who is near is found out from them */
/* What the ship meets in its way (ohb_trace). */
OhbSolids ohb_scene_solids(const OhbScene *s);
/* A step, in two halves: right after the ship has moved, with what the ground does after it; and the rest once it is out of the ground again. */
void ohb_scene_player(OhbScene *s, OhbShip *ship, int32_t seconds, int cloak);
void ohb_scene_lost(OhbScene *s, OhbShip *ship, int32_t seconds);   /* in place of the first when he has no hull left */
void ohb_scene_step(OhbScene *s, OhbShip *ship, const OhbTriggers *t, int32_t seconds);

/* Several who fly (../flight/match.h): from here on they do, and nobody is there yet. */
void ohb_scene_several(OhbScene *s, OhbSides sides, uint32_t chance);
/* The same step in parts: it begins; then for each of them who has a ship ohb_scene_moved, after his ship has moved, and later ohb_scene_asks, what he asks
 * for; for all at once; and once more for each what goes by all that. Before the ones for each he is made the player with ohb_as. */
void ohb_scene_begins(OhbScene *s, int32_t seconds);
void ohb_scene_moved(OhbScene *s, OhbShip *ship, int32_t seconds, int cloak);
void ohb_scene_asks(OhbScene *s, OhbShip *ship, const OhbTriggers *t, int32_t seconds);
void ohb_scene_all(OhbScene *s, int32_t seconds);
void ohb_scene_sees(OhbScene *s, const OhbTriggers *t);

#endif
