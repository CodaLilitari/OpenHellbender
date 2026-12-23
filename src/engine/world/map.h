/*
 * map.h - a level from above, as a picture: 4 x 4 of its pixels for each cell,
 * made of the ground's textures as they lie and the light on it, or of the roof
 * of the box that stands there; or its caves.
 */
#ifndef OHB_MAP_H
#define OHB_MAP_H

#include "world.h"

enum { OHB_MAP_CELL = 4, OHB_MAP_SIDE = OHB_CELLS * OHB_MAP_CELL };
/* OHB_MAP_SIDE squared of 0xAARRGGBB, x to the right and z up, and round at its edges as the world is. 0 without memory. */
int ohb_map(uint32_t *out, const OhbWorld *w, int caves);

#endif
