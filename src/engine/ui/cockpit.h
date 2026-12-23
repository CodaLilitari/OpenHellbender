/*
 * cockpit.h - the original's cockpit about the view ahead: its picture and
 * E.V.E.'s at the stick (STARTUP.POD, put into the canvas by the program), and
 * on its screens and gauges what display.h has to say, in our own hand.
 *
 * The picture is 640 x 480. In a wider window its middle, its screens and its
 * gauges keep their shape, and the metal between them gives (0x420A60 and what
 * it calls; docs/cockpit.md).
 */
#ifndef OHB_COCKPIT_H
#define OHB_COCKPIT_H

#include "display.h"

enum { OHB_LOOK_AT_AHEAD, OHB_LOOK_AT_LEFT, OHB_LOOK_AT_BACK, OHB_LOOK_AT_RIGHT };   /* quarter turns, as the pictures lie */
/* The picture's middle, which what is ahead goes to, is that much higher than the window's: parts of half its height. */
#define OHB_COCKPIT_RISE 0.1f

/* Which of E.V.E.'s 27 pictures it is: how the stick is held, each -1, 0 or 1 (left to right, back to forward), and what she presses. */
int  ohb_eve_holds(int across, int forward, int fires, int turbo);
/* 0 when the program has no such pictures: nothing is drawn then. */
int  ohb_cockpit_draw(const OhbDisplay *d, const OhbCanvas *c);

#endif
