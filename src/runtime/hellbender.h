/* hellbender.h - what host.c, pad.c and sound.c share. */
#pragma once
#include <windows.h>

extern int g_classic;
extern volatile LONG g_frames;

/* pad.c: the game's joystick (WINMM joy*): the Xbox pad, the mouse and the
 * arrows on one stick, and a few keys */
extern int g_pad_on;
extern int g_mouse_on, g_mouse_invert, g_mouse_look, g_mouse_speed;   /* [hellbender] mouse ... */
int pad_arg(int argc, char** argv, int* i);   /* --no-pad, --no-mouse, --fake-pad, --fake-mouse ... */
void pad_headless(int on);                    /* no real pointer on --headless's desktop */
void pad_redirect(void);
void pad_poll(void);                          /* at the game's message pump */
void pad_message(const MSG* m);               /* each message the game takes off its queue */
void pad_bind(const char* key, UINT value);   /* the game's [Control] values, as it reads them */
int pad_active(void);                         /* the stick is the game's: the pad or the mouse */
int pad_mouse_taken(void);                    /* the mouse steers: the pointer is held */
HCURSOR pad_mouse_cursor(void);               /* ... and looks like this over the picture */
void pad_mouse_free(void);                    /* let the pointer go (F10's Mouse menu) */

/* sound.c: --wav FILE, what the game writes to waveOut */
void sound_redirect(void);
void sound_tap(const char* path);
void sound_close(void);
