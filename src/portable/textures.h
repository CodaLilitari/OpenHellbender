/*
 * textures.h - how the game's textures look on the graphics card, and bigger
 * pictures of the player's own in their place (textures.c, docs/textures.md).
 */
#ifndef OHB_TEXTURES_H
#define OHB_TEXTURES_H

/* folder: where the packs are, a folder for each. wait: a picture is there
 * before its texture is first drawn, as a replay needs it; or else threads
 * read them, and the game's own texture shows until they are done. */
void textures_init(const char *folder, int wait);

/* "game": texel by texel, as the software draws them. "smooth": with mipmaps
 * and the card's own filter. Any other name is a pack's, in the folder above,
 * or a path to one; what it does not have is smooth. 0: there is no such pack
 * (and "smooth" it is). It may change while the game runs. */
int textures_use(const char *name);

/* What a player gets who has not chosen: "hd", the pack that tools/upscale.py
 * makes out of the game's own textures, if there is one, else "smooth". */
const char *textures_usual(void);

void textures_frame(void);           /* between two frames: what the threads have read goes up */

/* The packs there are, sorted: how many (at most max). */
#define TEXTURES_NAME 64
int textures_packs(char (*name)[TEXTURES_NAME], int max);

#endif
