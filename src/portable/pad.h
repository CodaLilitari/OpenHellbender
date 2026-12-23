/*
 * pad.h - the game's joystick, made of a gamepad and the mouse (pad.c).
 */
#ifndef OHB_PAD_H
#define OHB_PAD_H
#include <stdint.h>

int  pad_arg(int argc, char **argv, int *i);       /* 1 when it took the option */
int  pad_cli_disabled(void);                       /* --no-pad */
int  pad_enabled(void);
void pad_set_enabled(int on);
int  pad_active(void);                             /* the game has a joystick */
void pad_ask_again(void);                          /* ... decided anew: the mouse has been turned on or off */
int  pad_read_lately(void);                        /* the game looked at its stick: it is in flight */
#define JOYSTICK 2u                                /* ... and flies by it so ([Control] joystickActive, see pad.c) */
void pad_init(uint32_t t0, int headless);
void pad_poll(void);
void pad_shutdown(void);

/* What the controller's buttons do in flight: one of the game's controls each
 * (src/engine/data/controls.h), or -1. Start is the pause. By place, in Xbox's
 * names: PAD_A is the lower one of the four. */
enum { PAD_A, PAD_B, PAD_X, PAD_Y, PAD_LB, PAD_RB, PAD_LT, PAD_RT, PAD_LS, PAD_RS, PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT, PAD_BACK,
       PAD_BUTTONS, PAD_START = PAD_BUTTONS };
extern int8_t g_pad_does[PAD_BUTTONS];
extern const int8_t k_pad_usual[PAD_BUTTONS];      /* config.c */
extern int g_pad_invert;                           /* the stick forward is nose up, not down */
enum { PAD_XBOX, PAD_PLAYSTATION, PAD_SWITCH };
int  pad_kind(void);                               /* whose names are on it */
const char *pad_button_name(int button);
/* For a menu: the buttons held, 1 << PAD_..., and the left stick (x right, y
 * up). 0 without a controller. */
int  pad_look(uint32_t *buttons, float *x, float *y);

/* [hellbender] mouse, mouse_look, mouse_invert, mouse_speed (percent) */
extern int g_mouse_on, g_mouse_look, g_mouse_invert, g_mouse_speed;
int  pad_mouse_disabled(void);                     /* --no-mouse */
int  pad_mouse_taken(void);                        /* the pointer steers now */
void pad_mouse_free(void);

/* main.c's side */
void host_picture_size(int *w, int *h);            /* of what the player sees, in the game's pixels */
float host_pixel_width(void);
void host_crosshair(int w, int h, int *x, int *y); /* in a picture of that size */
int  host_menu_open(void);                         /* the controller is a menu's now, and Start does nothing in the game */
int  host_pause(void);                             /* Start in flight: 0 when there is no menu for it, and it is Esc */
#endif
