/*
 * show.h - what of a flight's battle is to be seen in a picture (draw.h): the
 * things, bolts, missiles, explosions and what flies about, between two steps.
 */
#ifndef OHB_SHOW_H
#define OHB_SHOW_H

#include "draw.h"
#include "flight.h"

enum { OHB_MOST_GUESTS = 2048 };
typedef struct {
    int bolt[OHB_WEAPONS], muzzle[3], piece[5], ship, gate;   /* their models in the world's list, or -1 */
    OhbGuest  guest[OHB_MOST_GUESTS];
    OhbSprite sprite[OHB_MOST_SPRITES];
    OhbStroke spark[OHB_MOST_SPARKS];
    OhbLight  light[OHB_MOST_LIGHTS];
    OhbShow   show;
    unsigned  pictures;                                  /* how many there have been */
} OhbShown;

/* Its models, asked for before ohb_draw_level. */
void ohb_shown_begin(OhbShown *s, OhbWorld *w);
/* A picture's, so far from the last step but one to the last: 0 to 1. */
const OhbShow *ohb_shown(OhbShown *s, const OhbFlight *f, const OhbCamera *camera, float part, float step);

#endif
