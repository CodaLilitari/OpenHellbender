/*
 * ui_sdl.h - the menus' canvas (src/engine/ui/ui.h) on SDL3: its renderer
 * and SDL3_ttf, with the menus' two typefaces in the program (assets/fonts).
 */
#ifndef OHB_UI_SDL_H
#define OHB_UI_SDL_H

#include <SDL3/SDL.h>
#include "ui.h"

/* For a window of w x h pixels, till ui_sdl_end; NULL when there are no
 * typefaces to write with. The renderer is given back as it was. */
const OhbCanvas *ui_sdl_begin(SDL_Renderer *r, int w, int h);
void ui_sdl_end(void);

/* A picture for the canvas (OHB_PICTURE_...): ARGB, w x h, copied. Larger ones
 * of the same picture may follow, and the one that fits is drawn. NULL: gone. */
void ui_sdl_picture(int picture, const uint32_t *argb, int w, int h);

/* When something was, as the menus say it: "yesterday, 23:41". */
void ui_sdl_when(SDL_Time when, char *out, size_t size);

/* Behind a pause: the game's picture where it is in the window, out of focus
 * and dark, as far as amount says (0 to 1). */
void ui_sdl_backdrop(SDL_Texture *picture, const SDL_FRect *where, float amount);

void ui_sdl_close(void);

#endif
