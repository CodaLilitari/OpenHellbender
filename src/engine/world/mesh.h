/*
 * mesh.h - the faces of a level's ground, boxes and caves, for a graphics card:
 * what the original draws of a cell (0x414BF0 and 0x415420 above, 0x418D70,
 * 0x419230 and 0x415420 below), without what it cuts away for want of a depth
 * buffer.
 */
#ifndef OHB_MESH_H
#define OHB_MESH_H

#include "terrain.h"

typedef enum { OHB_NORTH, OHB_SOUTH, OHB_EAST, OHB_WEST, OHB_UP, OHB_DOWN,   /* a box's sides: at z, z + 1, x + 1, x, its top and bottom */
               OHB_GROUND, OHB_CEILING } OhbSide;
enum { OHB_INSIDE = 1 };                                 /* flags: in the caves */

/* A corner of a face, laid out as the graphics card takes it. */
typedef struct {
    uint8_t  cell_x, cell_z;                             /* its cell on the map */
    uint8_t  corner;                                     /* 1: at x + 1, 2: at z + 1 */
    uint8_t  side;                                       /* an OhbSide */
    int16_t  height;                                     /* 1/256 of a unit */
    uint16_t texture;                                    /* its number in the terrain's list */
    uint8_t  u, v;                                       /* 0 or 255: the texture's left or right, top or bottom */
    uint8_t  light;                                      /* the sun's and what is everywhere, 255 for all of it */
    uint8_t  flags;
} OhbCorner;

/* A cell's faces, each of four corners that go round against the clock for who
 * looks at its front; a triangle's last corner is there twice. The diagonal of
 * a face that is not flat goes from its first corner to its third. */
enum { OHB_CELL_FACES = 18 };
typedef struct { OhbCorner corner[4]; } OhbFace;
int ohb_cell_faces(const OhbTerrain *t, const OhbLevelFile *level, int x, int z, OhbFace out[OHB_CELL_FACES]);

/* What light falls on a face that looks this way (16.16; the original's 0x48A6A0), 0 to 0xFFFF. */
int32_t ohb_sunlight(const OhbSun *sun, int32_t nx, int32_t ny, int32_t nz);

#endif
