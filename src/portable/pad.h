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
int  pad_read_lately(void);                        /* the game looked at its stick: it is in flight */
#define JOYSTICK 2u                                /* ... and flies by it so ([Control] joystickActive, see pad.c) */
void pad_init(uint32_t t0, int headless);
void pad_poll(void);
void pad_shutdown(void);

/* [hellbender] mouse, mouse_look, mouse_invert, mouse_speed (percent) */
extern int g_mouse_on, g_mouse_look, g_mouse_invert, g_mouse_speed;
int  pad_mouse_disabled(void);                     /* --no-mouse */
int  pad_mouse_taken(void);                        /* the pointer steers now */
void pad_mouse_free(void);

/* main.c's side */
void host_picture_size(int *w, int *h);            /* of what the player sees, in the game's pixels */
float host_pixel_width(void);
void host_crosshair(int w, int h, int *x, int *y); /* in a picture of that size */
#endif
