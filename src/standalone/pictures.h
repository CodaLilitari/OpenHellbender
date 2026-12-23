/*
 * pictures.h - a level's textures on the graphics card: one array of pictures. The
 * game's own, 64 x 64, are there at once; a texture pack's bigger ones take
 * their places as threads have read them (docs/textures.md).
 */
#ifndef OHB_PICTURES_H
#define OHB_PICTURES_H

#include <SDL3/SDL.h>
#include "pack.h"

typedef struct OhbPictures OhbPictures;

OhbPictures *ohb_pictures_open(SDL_GPUDevice *device);
void ohb_pictures_close(OhbPictures *a);
/* From this folder, for the levels from now on; NULL or an empty one: only the game's own. 0: there is no such folder. */
int  ohb_pictures_pack(OhbPictures *a, const char *folder);
/* n layers, each 64 x 64 texels, 0xAABBGGRR, one layer after the other; each layer's
 * texture by its name, or "" for one that has none; the level's name and its
 * palette's, for the pack. Names may have an ending. 0 when the card has no room. */
int  ohb_pictures_level(OhbPictures *a, const uint32_t *texels, const char *(*name)(void *ctx, int layer), void *ctx, int n, const char *level, const char *world);
/* Before a picture is drawn: a few of those that have been read go up with it. With `all`: waits for every one. */
void ohb_pictures_step(OhbPictures *a, SDL_GPUCommandBuffer *c, int all);
SDL_GPUTexture *ohb_pictures_array(const OhbPictures *a);

#endif
