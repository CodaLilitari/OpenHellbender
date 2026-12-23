/*
 * ground.h - how high the ground is, and what is above: the original's
 * 0x41ADF0, 0x41BDA0, 0x41C050, 0x41C300 and 0x41C4D0, to the last bit.
 *
 * x, y (up) and z are 16.16; x and z go on round the map. Below 0 a place is in
 * the caves, from 0 on it is above the ground.
 */
#ifndef OHB_GROUND_H
#define OHB_GROUND_H

#include "terrain.h"

enum { OHB_OPEN = 0x1000000 };                           /* nothing above: 256 units */

/* The map's layers, wherever they are: a terrain's, or the original's memory. */
typedef struct {
    const OhbGround (*ground)[OHB_CELLS];
    const OhbBlock  (*box)[OHB_CELLS];
    const OhbCave   (*cave)[OHB_CELLS];
    const OhbBlock  (*cave_box)[OHB_CELLS];
} OhbHeights;
OhbHeights ohb_heights(const OhbTerrain *t);

int32_t ohb_ground_at(const OhbHeights *h, int32_t x, int32_t z);    /* the ground itself, */
int32_t ohb_floor_at(const OhbHeights *h, int32_t x, int32_t z);     /* the caves' floor */
int32_t ohb_ceiling_at(const OhbHeights *h, int32_t x, int32_t z);   /* and ceiling, 0 where they open */

/* What is below a place, boxes too; and what is above it, or OHB_OPEN. */
int32_t ohb_below(const OhbHeights *h, int32_t x, int32_t y, int32_t z);
int32_t ohb_above(const OhbHeights *h, int32_t x, int32_t y, int32_t z);

#endif
