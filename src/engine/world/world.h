/*
 * world.h - one of the game's worlds as it is flown through: a level's files,
 * and what moves.
 */
#ifndef OHB_WORLD_H
#define OHB_WORLD_H

#include "art.h"
#include "terrain.h"

typedef struct {
    const OhbPod *game, *startup;                        /* GAME.POD and STARTUP.POD, the caller's */
    OhbLevelFile file;
    OhbTerrain   terrain;
    OhbPalette   palette;
    double       seconds;                                /* since the flight began */
    double       drift[2];                               /* the clouds', in pictures of them */
    int          lightning;                              /* it lights everything now */
} OhbWorld;

/* 0, and what is missing (may be NULL), when a file is not there. For ohb_world_free either way. */
int  ohb_world_load(OhbWorld *w, const OhbPod *game, const OhbPod *startup, const char *level, const char **missing);
void ohb_world_free(OhbWorld *w);
void ohb_world_step(OhbWorld *w, double seconds);

#endif
