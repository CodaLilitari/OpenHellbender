/* film_scale.h - optional presentation of a decoded 320 by 240 film.
 * RGB buffers use 0xffRRGGBB. The caller owns the work space. */
#ifndef OHB_FILM_SCALE_H
#define OHB_FILM_SCALE_H

#include "film.h"

enum {
    FILM_W = 320, FILM_H = 240, FILM_PIXELS = FILM_W * FILM_H,
    FILM_HD_W = FILM_W * 4, FILM_HD_H = FILM_H * 4, FILM_HD_PIXELS = FILM_HD_W * FILM_HD_H
};
void ohb_film_rgb(uint32_t *rgb, const OhbFilmFrame *frame);
void ohb_film_clean(uint32_t *clean, const uint32_t *rgb, int briefing);
/* Draw the whole frame, or put just protected lettering/panels over an
 * already decoded movie pack. A partial pass uses unsmoothed source RGB.
 * LABELS needs the corresponding indexed frame. Other passes accept NULL. */
typedef enum { OHB_FILM_ALL, OHB_FILM_PANEL, OHB_FILM_NAMES, OHB_FILM_LABELS } OhbFilmArea;
void ohb_film_scale(uint32_t *wide, const uint32_t *rgb, OhbFilmArea area, const OhbFilmFrame *frame);

#endif
