/*
 * draw.h - a level on the graphics card, through SDL3's GPU interface: into a
 * picture of any size, for a window or a file.
 */
#ifndef OHB_DRAW_H
#define OHB_DRAW_H

#include <SDL3/SDL.h>
#include "angle.h"
#include "pack.h"
#include "world.h"

/* Where the picture is taken from. */
typedef struct {
    OhbFrame from;
    float    tall;                                       /* how far the upper edge is from the middle, 1 ahead: 1 for 90 degrees */
    float    velocity[3];                                /* its own, units a second: rain comes toward it */
    float    rise;                                       /* what is straight ahead is that much above the picture's middle: parts of half its height */
} OhbCamera;

/* What is in it besides the level's ground: models, */
typedef struct {
    int      shape;                                      /* ohb_world_shape's number, asked for before ohb_draw_level */
    OhbFrame where;
    float    radius;                                     /* none of it is farther from there */
} OhbGuest;
/* ... pictures that look to the eye, */
typedef enum { OHB_OF_BLAST = 0, OHB_OF_FIRE = 16, OHB_OF_PUFF = 32, OHB_OF_SHIELD = 36, OHB_OF_SPRITES = 40 } OhbSpriteOf;   /* and the picture's number from 0: 16, 16, 4 and 4 of them */
typedef struct {
    int32_t at[3];
    float half, low, high;                               /* half its width, its lower and its upper edge, units */
    float alpha;
    int   picture;
    float along[3];                                      /* not 0: it is a strip, from there so far */
} OhbSprite;
/* ... and what lights up its surroundings for a moment. */
typedef struct { int32_t at[3]; float bright; } OhbLight;
enum { OHB_MOST_SPRITES = 1024, OHB_MOST_SPARKS = 6000, OHB_MOST_LIGHTS = 16 };
typedef struct {
    const OhbGuest  *guest;
    const OhbSprite *sprite;
    const OhbStroke *spark;                              /* from the eye, as the weather's */
    const OhbLight  *light;                              /* the first of them count */
    int guests, sprites, sparks, lights;
    int      headlight;                                  /* the ship's is on, and the ship here */
    OhbFrame ship;
} OhbShow;

enum { OHB_PICTURE_ORIGINAL, OHB_PICTURE_CLEAR, OHB_PICTURE_LIFTED, OHB_PICTURE_MODES };

typedef struct {
    float sight;                                         /* how far one sees: 1 is the original's 64 units */
    int   antialias;                                     /* samples, 1 to 8 */
    int   artists_colours;                               /* textures drawn with their own 256 colours keep them */
    int   picture;                                       /* OHB_PICTURE_* */
    char  pack[OHB_PACK_PATH];                           /* the folder of a texture pack, or empty */
} OhbDrawOptions;

typedef struct OhbDraw OhbDraw;

/* NULL, and why in SDL_GetError(), when the card cannot. The device stays the caller's. */
OhbDraw *ohb_draw_open(SDL_GPUDevice *device, const OhbDrawOptions *options);
void     ohb_draw_close(OhbDraw *d);
/* Others from now on, for the level that was drawn last too (NULL: there is none); 0 when that needs a new OhbDraw. */
int      ohb_draw_options(OhbDraw *d, const OhbDrawOptions *options, const OhbWorld *world);
/* A level's ground and textures to the card, in place of the last one's. */
int      ohb_draw_level(OhbDraw *d, OhbWorld *world);
/* Waits until all of a pack's pictures are there; without it they come one after the other. */
void     ohb_draw_settle(OhbDraw *d);
/* One picture of it, w x h; the card has it when a later command buffer uses it. */
SDL_GPUTexture *ohb_draw_picture(OhbDraw *d, const OhbWorld *world, const OhbCamera *camera, const OhbShow *show, int w, int h);
/* The last one, for SDL_DestroySurface. */
SDL_Surface    *ohb_draw_read(OhbDraw *d);

#endif
