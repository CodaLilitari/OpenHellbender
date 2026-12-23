/*
 * emblem.h - the game's emblem for the title, cut out of the stars it stands
 * before in the player's own UI\SPLASH.BMP (STARTUP.POD), and made larger
 * with smooth edges: that picture is 640 x 480, and a screen is not.
 */
#ifndef OHB_EMBLEM_H
#define OHB_EMBLEM_H

#include <stddef.h>
#include <stdint.h>

/* A Windows bitmap of 256 colors as 0xFFRRGGBB, the top row first, for
 * free(); NULL when it is something else. */
uint32_t *ohb_bmp(const uint8_t *file, size_t size, int *w, int *h);

/* What is one large shape in it, on nothing: ARGB, for free(). Small ones
 * (stars, letters) are left out. NULL when there is no such shape. */
uint32_t *ohb_cut_out(const uint32_t *picture, int w, int h, int *cut_w, int *cut_h);

/* Twice as large, edges followed along the way they run: 2w x 2h, for free(). */
uint32_t *ohb_double(const uint32_t *picture, int w, int h);

#endif
