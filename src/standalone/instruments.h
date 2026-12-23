/*
 * instruments.h - the pictures of the original's cockpit for the display
 * (engine/ui/cockpit.h), out of the player's STARTUP.POD: the cockpit ahead and
 * to the sides, what each weapon looks like, and E.V.E. at the stick.
 */
#ifndef OHB_INSTRUMENTS_H
#define OHB_INSTRUMENTS_H

#include "art.h"
#include "pod.h"
#include "world.h"

/* Any level's palette: what these pictures use is the same in all of them. */
void ohb_instruments(const OhbPod *startup, const OhbPalette *palette);
/* The level's map (engine/world/map.h), for the display: made when it is wanted. */
void ohb_map_picture(const OhbWorld *w, int caves);

#endif
