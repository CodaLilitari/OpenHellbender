/*
 * draw.h - a level on the graphics card, through SDL3's GPU interface: into a
 * picture of any size, for a window or a file.
 */
#ifndef OHB_DRAW_H
#define OHB_DRAW_H

#include <SDL3/SDL.h>
#include "angle.h"
#include "world.h"

/* Where the picture is taken from. */
typedef struct {
    OhbFrame from;
    float    tall;                                       /* how far the upper edge is from the middle, 1 ahead: 1 for 90 degrees */
    float    velocity[3];                                /* its own, units a second: rain comes toward it */
} OhbCamera;

/* Something in it besides the level's own things: the player's ship. */
typedef struct {
    int      shape;                                      /* ohb_world_shape's number, asked for before ohb_draw_level */
    OhbFrame where;
} OhbGuest;

typedef struct {
    float sight;                                         /* how far one sees: 1 is the original's 64 units */
    int   antialias;                                     /* samples, 1 to 8 */
    int   artists_colours;                               /* textures drawn with their own 256 colours keep them */
} OhbDrawOptions;

typedef struct OhbDraw OhbDraw;

/* NULL, and why in SDL_GetError(), when the card cannot. The device stays the caller's. */
OhbDraw *ohb_draw_open(SDL_GPUDevice *device, const OhbDrawOptions *options);
void     ohb_draw_close(OhbDraw *d);
/* Others from now on; 0 when that needs a new OhbDraw. */
int      ohb_draw_options(OhbDraw *d, const OhbDrawOptions *options);
/* A level's ground and textures to the card, in place of the last one's. */
int      ohb_draw_level(OhbDraw *d, OhbWorld *world);
/* One picture of it, w x h; the card has it when a later command buffer uses it. */
SDL_GPUTexture *ohb_draw_picture(OhbDraw *d, const OhbWorld *world, const OhbCamera *camera, const OhbGuest *guest, int guests, int w, int h);
/* The last one, for SDL_DestroySurface. */
SDL_Surface    *ohb_draw_read(OhbDraw *d);

#endif
