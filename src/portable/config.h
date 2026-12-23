/*
 * config.h - the portable host's settings, kept in hellbender-recomp.ini
 * (config.c). The 32-bit Windows host keeps its own in the same file; each
 * leaves the other's alone.
 */
#ifndef OHB_CONFIG_H
#define OHB_CONFIG_H

#include "pad.h"

typedef struct {
    int  width;         /* [display] resolution */
    int  height;
    char scale[16];     /* sharp | smooth | crt | nearest | integer */
    int  bars_blur;     /* 1 = blur, 0 = black */
    int  fullscreen;    /* 0 or 1 */
    char view[16];      /* classic (in software) | direct3d | wide: the 3D of the next run. auto, till one is chosen:
                         * wide where there is a graphics card for it, else classic */
    int  lines;         /* the height Direct3D draws at; 480 is the game's own, 0 the window's */
    int  gpu;           /* it is drawn on the graphics card, when there is one for it */
    int  antialias;     /* samples a pixel there: 1, 2, 4 or 8 */
    char textures[64];  /* game | smooth | a pack's folder in textures/. auto, till one is chosen: hd if it is there,
                         * else smooth */
    int  pad_enabled;   /* [pad] pad: 1 or 0 */
    int  pad_invert;    /* [pad] invert: the stick forward is nose up */
    int8_t pad_does[PAD_BUTTONS];   /* [pad] a=fire ...: pad.h's g_pad_does */
    int  mouse;         /* [hellbender] mouse: it flies the ship (pad.c) */
    int  mouse_look, mouse_invert, mouse_speed;
    int  old_menus;     /* [hellbender] menus: new, or original for the game's own windows */
} hb_config_t;

int  hb_config_parse_res(const char *s, int *w_out, int *h_out);
int  hb_config_valid_scale(const char *s);
int  hb_config_valid_view(const char *s);
void hb_config_defaults(hb_config_t *cfg);
void hb_config_set_path(const char *path);
const char *hb_config_path(void);
int  hb_config_load(hb_config_t *cfg);
int  hb_config_save(const hb_config_t *cfg);
#endif
