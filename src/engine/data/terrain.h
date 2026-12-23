/*
 * terrain.h - a level's ground: a map of 128 x 128 cells, 8 units a side, that
 * goes on where it began (the original's loader is 0x412C30).
 *
 * Each cell has four things: a corner of the ground, with the texture of the
 * square that starts there; a corner of the caves below, their floor and
 * ceiling, with the two textures; and two boxes that fill the cell, one on the
 * ground and one in the caves. Heights are in 1/256 of a unit, the files' steps
 * are half a unit, and 0 is where the ground ends and the caves begin.
 *
 * A place in the world is x, y (up) and z in 16.16; x goes with the column and
 * z with the row: cell[z >> 19 & 127][x >> 19 & 127].
 */
#ifndef OHB_TERRAIN_H
#define OHB_TERRAIN_H

#include "level.h"

enum { OHB_CELLS = 128, OHB_CELL = 8 << 16 };              /* cells a side; a cell's side in 16.16 */

/* A texture's number in the level's list, and how it lies: turned by quarters,
 * then mirrored. */
#define OHB_TEXTURE(t)  ((t) & 0xFFF)
#define OHB_MIRROR_Z(t) ((t) >> 12 & 1)
#define OHB_MIRROR_X(t) ((t) >> 13 & 1)
#define OHB_TURNS(t)    ((t) >> 14 & 3)

/* The light falling on a corner, 0 to 255; or, with the bit in `dark`, none but
 * what is everywhere. The layouts are the original's (0x73BCC0, 0x675FA0,
 * 0x6BDFB0 and 0x6EDFC0). */
enum { OHB_NO_CAVE_BOX = -32640 };                       /* below every floor */
typedef struct { int16_t height; uint16_t texture; uint8_t light, dark; } OhbGround;
typedef struct {
    int16_t  floor, ceiling;                             /* solid where the ceiling is not above the floor */
    uint16_t floor_texture, ceiling_texture;
    uint8_t  floor_light, ceiling_light, dark, unused;   /* dark: 1 the floor's, 2 the ceiling's */
} OhbCave;
typedef struct {
    int16_t  bottom, top;                                /* none where they are the same: 0 on the ground, OHB_NO_CAVE_BOX in the caves */
    uint16_t texture[6];                                 /* of its sides at z, z + 1, x + 1 and x, its top and its bottom */
    uint8_t  dark, unused;                               /* a bit for each corner that no light falls on, bottom then top:
                                                          * (x, z), (x + 1, z), (x + 1, z + 1), (x, z + 1) */
} OhbBlock;

typedef struct {
    OhbGround ground[OHB_CELLS][OHB_CELLS];
    OhbBlock    box[OHB_CELLS][OHB_CELLS];
    OhbCave   cave[OHB_CELLS][OHB_CELLS];
    OhbBlock    cave_box[OHB_CELLS][OHB_CELLS];
    int       has_light;                                 /* 0 without the .LTE file: the original works the light out then */
    int       textures, listed;                          /* all of them, and those of the level's .TEX file, which come first */
    char    (*texture)[16];                              /* their names, "MORBOS00.RAW" */
} OhbTerrain;

/* 0, and what is missing in `missing` (may be NULL), when a file is not there
 * or too short. For ohb_terrain_free either way. */
int  ohb_terrain_load(OhbTerrain *t, const OhbPod *game, const OhbLevelFile *level, const char **missing);
void ohb_terrain_free(OhbTerrain *t);
/* A texture's number in the list, where it goes when it is not there yet; -1 without memory. */
int  ohb_terrain_texture(OhbTerrain *t, const char *name);

#endif
