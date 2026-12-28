/*
 * input.h - the keyboard, the mouse and a controller, as the ship's controls.
 * The keys are the game's (engine/data/controls.h).
 */
#ifndef OHB_INPUT_H
#define OHB_INPUT_H

#include <SDL3/SDL.h>
#include "controls.h"
#include "ship.h"

typedef enum { OHB_MOUSE_OFF, OHB_MOUSE_TOWARD, OHB_MOUSE_AS_IT_MOVES, OHB_MOUSE_WAYS } OhbMouseWay;

typedef struct {
    /* What the player has set. */
    uint8_t key[OHB_CONTROLS];                           /* a PC keyboard's scan code each */
    int     mouse, mouse_speed, mouse_invert;            /* an OhbMouseWay; percent */
    int     pad_invert, level;
    /* What there is now. */
    SDL_Window  *window;
    SDL_Gamepad *pad;
    int     flying;                                      /* the mouse is the ship's */
    float   mx, my;                                      /* the mouse's part of the stick: right, down */
    float   moved_x, moved_y;                            /* since the last look, in pixels */
    float   wheel;                                       /* seconds of throttle still to come, below 0 for slower */
    int32_t way[OHB_TURN_KEYS];
    uint64_t was, pressed;
    /* What went down since the last look, and may be up again by now. */
    uint8_t  tapped[128];
    uint32_t mouse_tapped, pad_tapped;                   /* 1 << their number */
} OhbInput;

void ohb_input_begin(OhbInput *in, SDL_Window *window);  /* the game's keys, the mouse toward the pointer */
void ohb_input_end(OhbInput *in);
int  ohb_input_event(OhbInput *in, const SDL_Event *e);   /* zero for buttons from another pad */
/* The mouse steers from here on, from the middle of the window; or it is the pointer again. */
void ohb_input_fly(OhbInput *in, int on);
/* Add the mouse to the stick (right and down), including its dead zone. h is the picture height. */
void ohb_input_mouse(OhbInput *in, int h, int32_t seconds, int center, float *x, float *y);
/* The ship's controls for a step of so long (16.16). */
void ohb_input_step(OhbInput *in, int32_t seconds, OhbControls *out);
/* 1 once for each time this control went down (not for the turning ones). */
int  ohb_input_pressed(OhbInput *in, int control);
int  ohb_input_held(const OhbInput *in, int control);    /* ... and as long as it is down */

int  ohb_scan_code(SDL_Scancode key);                    /* a PC keyboard's, or 0 */

#endif
