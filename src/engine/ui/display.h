/*
 * display.h - what the player reads while he flies, in our own hand: how his
 * ship is, his weapon and what he has for it, whom he has hit, and what he is
 * to do and where. The original's cockpit is a picture of its own.
 */
#ifndef OHB_DISPLAY_H
#define OHB_DISPLAY_H

#include "ui.h"

enum { OHB_MAP_MARKS = 24, OHB_WORLD = 1024 };           /* the world's side in units; it goes on where it began */
typedef struct {
    int   shown, caves;                                  /* which of the two pictures (OHB_PICTURE_MAP) */
    float at[2], heading;                                /* where he is, x and z in units, and which way he flies: radians, 0 is along z, then toward x */
    int   cells;                                         /* how many of 8 units it is wide */
    struct { float at[2]; int now; OhbColor color; } mark[OHB_MAP_MARKS];   /* places to go to, or who flies there; now: this one; color: or 0, as a place's */
    int   marks;
} OhbChart;
typedef struct {
    float hull, shield, energy, weapons, turbo;          /* 0 to 1 */
    const char *weapon;
    int   left;                                          /* how many shots, -1 without end */
    const char *line;                                    /* a message, or NULL */
    const char *said;                                    /* what E.V.E. has just said, or NULL */
    const char *target;                                  /* what the last shot has hit, or NULL; and how much is left of it */
    float target_left;
    float locked[3];                                     /* where in the picture his missiles' target is, and half its size, in pixels: 0 for none */
    int   lost;                                          /* he has no ship just now */
    float hit;                                           /* 1 as he is hit, 0 some time after it */
    const char *goal;                                    /* what he is to do now, in short, or NULL; */
    int   goal_far, goal_time;                           /* units to there; and seconds that he has for it, or -1 */
    float goal_way;                                      /* which way that is: radians, 0 is straight ahead, above it to the right */
    const char *goal_text;                               /* the same in full, and how much of that is seen, 0 to 1 */
    float goal_text_seen;
    float goal_text_typed;                               /* how much of it stands there already, 0 to 1 */
    float goal_at[2];                                    /* where in the picture it is, in pixels, if it is there */
    int   goal_in_view;
    int   cockpit;                                       /* the original's cockpit is about it, with its own places for most of this: cockpit.h */
    int   look;                                          /* which way he looks out of it, quarter turns to the left */
    float throttle, pitch, bank;                         /* 0 to 1; radians, its nose above the horizon, its right wing below it */
    int   weapon_number, eve;                            /* of its picture; and of E.V.E.'s */
    float flash;                                         /* lightning lights it up, 0 to 1 */
    OhbChart map;
} OhbDisplay;

void ohb_display_draw(const OhbDisplay *d, const OhbCanvas *c);

#endif
