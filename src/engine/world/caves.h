/*
 * caves.h - which cells of the caves are open, where one can fly through them,
 * and what of them and of the ground is in sight from where one is.
 */
#ifndef OHB_CAVES_H
#define OHB_CAVES_H

#include "ground.h"

/* 0 where there is no cave, or a box fills it; 1, or 2 where it opens to the sky at three of its corners (0x475B20). */
int ohb_cave_at(const OhbHeights *h, int x, int z);
/* All of them, when a level is loaded (0x4763D0, 0x498F60): 5 where a cave is high enough to fly through, 4 where it is so only above a box
 * in it, 3 where it is open, 1 for rock beside a cave, else 0. They have to be 0 before; the original forgets that, and clears another map
 * twice, so that a level's own are mixed with those of the levels before it. */
void ohb_caves(uint8_t cell[OHB_CELLS][OHB_CELLS], const OhbHeights *h);

enum { OHB_ABOUT = 21 };                                 /* cells, with whoever it is about in the middle */
typedef struct {
    int32_t ground, caves;                               /* there is an opening ahead, from the caves and into them */
    int32_t x, z;                                        /* the first of these cells: 1 rock, 2 a cave that one gets to from the ship, 3 an open one */
    uint8_t cell[OHB_ABOUT][OHB_ABOUT];
    int32_t open;                                        /* one of them is */
    uint8_t (*map)[OHB_CELLS];                           /* the caves that he has been near while he was in them, for his map: a colour. May be NULL */
} OhbSight;
/* Once a frame, one after the other; ahead is the eye's axis (0x41A8C0, 0x475D70). */
void ohb_sight_ahead(OhbSight *s, const OhbHeights *h, const int32_t eye[3], const int32_t ahead[3]);
void ohb_sight_about(OhbSight *s, const OhbHeights *h, const int32_t eye[3], const int32_t ship[3]);
/* Whether something at that place is near enough to do anything: within 80 units, and not in caves that one does not see into (in 0x42F710). */
int  ohb_sight_near(const OhbSight *s, const int32_t eye[3], const int32_t at[3]);

#endif
