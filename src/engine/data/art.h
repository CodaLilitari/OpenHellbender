/*
 * art.h - a level's colours and its textures: 64 x 64 numbers of colours in
 * ART\<name>.RAW (docs/textures.md, The files).
 */
#ifndef OHB_ART_H
#define OHB_ART_H

#include "level.h"

enum { OHB_TEXELS = 64 };                                /* a texture's side */

typedef enum { OHB_SKY_CLOUDS, OHB_SKY_STARS /* above */, OHB_SKY_SPACE /* and below */ } OhbSky;
typedef struct {
    uint8_t  colour[256][3];                             /* red, green and blue: the level's .ACT, with 16 of its sky's for the last */
    uint8_t *nearest;                                    /* FOG\*.MAP: the number for 5 bits each of red, green and blue, or NULL */
    int      stars;                                      /* an OhbSky: without clouds the last 16 are the level's own */
    uint32_t fog;                                        /* the fog's colour, as the texels below */
} OhbPalette;

/* 0 when the level's palette is not there. For ohb_palette_free either way. */
int  ohb_palette_load(OhbPalette *p, const OhbPod *game, const OhbLevelFile *level);
void ohb_palette_free(OhbPalette *p);

/* A texture's texels: 0xAABBGGRR, bytes in the order R, G, B, A. Number 0 has
 * an alpha of 0: a hole where a texture is drawn see-through, and else its
 * colour, as the original does. `artists`: a texture that was drawn with 256
 * colours of its own keeps them, where the original fits them into the
 * level's. 0 when there is no such texture. */
int  ohb_texture_load(uint32_t texel[OHB_TEXELS * OHB_TEXELS], const OhbPod *game, const OhbPod *more, const OhbPalette *p,
                      const char *name, int artists);

/* An .ACT by a texture's name is that texture's own palette, except for 58
 * that had been saved in the level's colours already: 0 for those. */
int  ohb_texture_has_own_colours(const char *name);

#endif
