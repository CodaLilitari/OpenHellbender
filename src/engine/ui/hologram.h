/*
 * hologram.h - one of the game's models as lines of light, turning: what the
 * menus show of a ship that somebody chooses.
 */
#ifndef OHB_HOLOGRAM_H
#define OHB_HOLOGRAM_H

#include "../data/model.h"
#include "ui.h"

typedef struct {
    float   at[3][3], normal[3];                         /* units, from the model's middle: x right, y up, z ahead */
    uint8_t edges;                                       /* a bit for each side that is an edge, and not only where a flat face was cut in two */
} OhbFacet;
typedef struct {
    OhbFacet *facet;
    int       facets;
    float     radius;                                    /* from its middle to its farthest corner, */
    float     size;                                      /* and to the farthest of the box's about it, by which the game goes (ohb_model_box) */
} OhbHologram;

/* 0 when there is no such model. For ohb_hologram_free either way. size: 1 as it is in the file. */
int  ohb_hologram_load(OhbHologram *h, const OhbPod *game, const char *name, float size);
int  ohb_hologram_of(OhbHologram *h, const OhbModelCorner *corner, int corners, float size);   /* without its size */
void ohb_hologram_free(OhbHologram *h);
/* In the middle of that box, so many pixels to a unit; its nose so far round from where one looks, and one looks so far down on it, in radians. */
void ohb_hologram_draw(const OhbHologram *h, const OhbCanvas *c, OhbBox b, float scale, float turn, float down, OhbColor light);

#endif
