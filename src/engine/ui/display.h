/*
 * display.h - what the player reads while he flies, in our own hand: how his
 * ship is, his weapon and what he has for it, and whom he has hit. The original's cockpit is a picture of its own.
 */
#ifndef OHB_DISPLAY_H
#define OHB_DISPLAY_H

#include "ui.h"

typedef struct {
    float hull, shield, energy, weapons, turbo;          /* 0 to 1 */
    const char *weapon;
    int   left;                                          /* how many shots, -1 without end */
    const char *line;                                    /* a message, or NULL */
    const char *target;                                  /* what the last shot has hit, or NULL; and how much is left of it */
    float target_left;
    float locked[3];                                     /* where in the picture his missiles' target is, and half its size, in pixels: 0 for none */
    int   lost;                                          /* he has no ship just now */
    float hit;                                           /* 1 as he is hit, 0 some time after it */
} OhbDisplay;

void ohb_display_draw(const OhbDisplay *d, const OhbCanvas *c);

#endif
