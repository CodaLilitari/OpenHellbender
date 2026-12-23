/*
 * collide.h - what stops a ship or a shot: the original's 0x4279B0 (is there
 * anything between two places), 0x4277C0 (sliding along it) and 0x427280 (the
 * player's ship, a cube of two units), to the last bit where the original's
 * answer is one of its own making.
 *
 * It is not where a plane is looked at along itself, or so slowly that its
 * numbers overflow, and in a cave's cell that is shut in two opposite corners:
 * it goes on with what its stack held. There we find nothing, and say so.
 */
#ifndef OHB_COLLIDE_H
#define OHB_COLLIDE_H

#include "ground.h"

enum {                                                   /* what to look at */
    OHB_SOLID_GROUND = 1, OHB_SOLID_BOXES = 2, OHB_SOLID_CAVE_WALLS = 4, OHB_SOLID_CAVES = 16 /* floor and ceiling */,
    OHB_SOLID_CAVE_BOXES = 32, OHB_SOLID_THINGS = 64, OHB_SOLID_ALL = 0xFF
};
/* What it was. */
enum { OHB_HIT_GROUND, OHB_HIT_BOX, OHB_HIT_FLOOR, OHB_HIT_CEILING, OHB_HIT_CAVE_BOX /* or its wall */, OHB_HIT_THING = 64 };

/* What was met first: the original's record (0x66FC30), field by field. */
typedef struct {
    int32_t hit;                                         /* 0: nothing, and the rest does not count */
    int32_t normal[3];
    int32_t at[3];
    int32_t when;                                        /* how much of the way, 16.16 */
    int32_t what;                                        /* OHB_HIT_... */
    int32_t side;                                        /* a box's: 0 z low, 1 z high, 2 x high, 3 x low, 4 top, 5 bottom */
    int32_t half;                                        /* a cell's: which of its two triangles */
    int32_t cell[2];                                     /* x, z */
    int32_t thing;                                       /* always 0 */
} OhbHit;

/* Something that stands in the way: a box about it, turned as it is. */
typedef struct {
    int32_t at[3];
    int32_t axis[3][3];                                  /* axis[x][right] ..., as a ship's */
    int32_t low[3], high[3];                             /* from its place, along its axes */
    int32_t radius;                                      /* none of it is farther away, seen from above */
} OhbObstacle;

typedef struct {
    OhbHeights ground;
    const OhbObstacle *thing;
    int        things;
} OhbSolids;

/* The first thing between two places. 0 where the original's answer is chance. */
int ohb_trace(const OhbSolids *s, const int32_t from[3], const int32_t to[3], uint32_t look_at, OhbHit *hit);
/* Whether a trace comes near enough to look at the thing at all (0x4283D0). */
int ohb_trace_meets(const int32_t from[3], const int32_t to[3], const int32_t at[3], int32_t radius);
/* The cells a trace looks at, in its order, x and z of each: 1, 2 or 4 of them. No way may be longer than one. */
int ohb_trace_cells(const int32_t from[3], const int32_t to[3], int cell[4][2]);

/* The way one of a cell's two triangles looks, 65535 for 1: the ground's, the caves' floor's or their ceiling's. */
void ohb_normal(const OhbHeights *h, int layer, int cell_x, int cell_z, int half, int32_t out[3]);

/* A place behind what was hit goes back out of it, along its normal. */
void ohb_slide(int32_t to[3], const OhbHit *hit);

/* The ship's cube, corner after corner: at was free at was, and slides along
 * what it meets, or stays where it was when ten times do not do. 0 when
 * nothing was in the way. trace is ohb_trace, or the recompiled program's. */
typedef void OhbTraceFn(void *ctx, const int32_t from[3], const int32_t to[3], uint32_t look_at, OhbHit *hit);
int ohb_collide(OhbTraceFn *trace, void *ctx, int32_t at[3], const int32_t was[3], OhbHit *hit);

#endif
