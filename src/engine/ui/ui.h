/*
 * ui.h - what OpenHellbender's menus are drawn with: a canvas that each
 * program fills in, their colors, and the pieces every screen is made of.
 * Nothing here knows SDL, Windows or the original's memory, so the recompiled
 * game and the engine to come draw the same menus (menu.h).
 *
 * The look is the ship's own console. What is lit in ember red is where you
 * are, as the cockpit's keys are lit; what is green is a reading or E.V.E.
 * speaking, as on the cockpit's screens; names are set in a wide face.
 */
#ifndef OHB_UI_H
#define OHB_UI_H

#include <stddef.h>
#include <stdint.h>

typedef uint32_t OhbColor;                               /* 0xAARRGGBB */

#define OHB_BONE      0xFFDAD2C8u                        /* what is read */
#define OHB_LIT       0xFFFFF4EAu                        /* ... where you are */
#define OHB_FAINT     0xFF7E7872u                        /* ... that cannot be chosen now */
#define OHB_COPPER    0xFFC39A86u                        /* names of screens, as the game's emblem */
#define OHB_EMBER     0xFFE0441Cu
#define OHB_EMBER_HOT 0xFFFF9A6Cu
#define OHB_PHOSPHOR  0xFF6FD18Cu
#define OHB_PHOSPHOR_DIM 0xFF2A6B40u
#define OHB_GLASS     0xFF040A07u                        /* a screen's, unlit */
#define OHB_STEEL     0xFF5A5A5Cu                        /* its frame */
#define OHB_HULL      0xFF131416u                        /* what a panel is made of */

OhbColor ohb_fade(OhbColor c, float alpha);              /* that much of its own alpha */
OhbColor ohb_mix(OhbColor a, OhbColor b, float t);

enum { OHB_FONT_SIGN, OHB_FONT_TEXT, OHB_FONTS };        /* the wide face for names, the one for reading */
enum { OHB_PICTURE_EMBLEM, OHB_PICTURE_SAVE = 16 /* a save's own: its place in the list more */,
       OHB_PICTURE_COCKPIT = 64 /* ahead, left, back and right */, OHB_PICTURE_MAP = 68 /* the ground, and the caves */, OHB_PICTURE_WEAPON = 72 /* by its number in the ship */, OHB_PICTURE_EVE = 128 /* 27 ways to hold the stick */ };

typedef struct OhbCanvas {
    void *ctx;
    float w, h;                                          /* pixels */
    /* A rectangle, its corners' colors from the top left round to the bottom left. */
    void  (*quad)(void *ctx, float x, float y, float w, float h, const OhbColor corner[4]);
    /* A convex shape of n points (x, y), with smooth edges. */
    void  (*poly)(void *ctx, const float *xy, int n, OhbColor color);
    /* Text (UTF-8, n bytes of it) on the baseline y; size is the em's. */
    void  (*text)(void *ctx, int font, float size, float x, float y, OhbColor color, const char *s, int n);
    float (*width)(void *ctx, int font, float size, const char *s, int n);
    /* Nothing is drawn outside this until it is called with a width of 0. */
    void  (*clip)(void *ctx, float x, float y, float w, float h);
    /* A picture of the program's, inside that rectangle with its shape kept: 0 when there is none. */
    int   (*picture)(void *ctx, int picture, float x, float y, float w, float h, float alpha);
    /* Rows of one, from v[0] to v[1] of its height, in the rows y[0] to y[1]; and its columns u, n of them, 0 to 1, in the columns x, with
     * what is between them evenly between those. tint: 0xFFFFFFFF as it is. */
    int   (*rows)(void *ctx, int picture, const float *x, const float *u, int n, const float y[2], const float v[2], OhbColor tint);
    /* A line through n points, so many pixels wide, with smooth edges; closed: and back to the first. */
    void  (*line)(void *ctx, const float *xy, int n, int closed, float width, OhbColor color);
} OhbCanvas;

typedef struct { float x, y, w, h; } OhbBox;
int ohb_in(const OhbBox *b, float x, float y);

void  ohb_rect(const OhbCanvas *c, float x, float y, float w, float h, OhbColor color);
void  ohb_shade(const OhbCanvas *c, float x, float y, float w, float h, OhbColor left, OhbColor right);
void  ohb_text(const OhbCanvas *c, int font, float size, float x, float y, OhbColor color, const char *s);
void  ohb_text_right(const OhbCanvas *c, int font, float size, float right, float y, OhbColor color, const char *s);
float ohb_width(const OhbCanvas *c, int font, float size, const char *s);
float ohb_middle(int font, float size, float top, float height);     /* the baseline that puts capitals in the middle */
/* s in as many lines as it needs, cut at spaces and at its own line ends;
 * shown: how many bytes of it so far, or -1. Returns how many lines. NULL for
 * c->text only counts them. draw 0: the same. */
int   ohb_wrap(const OhbCanvas *c, int font, float size, float x, float y, float w, float line, OhbColor color,
               const char *s, int shown, int most, int draw);
/* A glass screen in a steel frame, its lower right corner cut off as the
 * cockpit's is; u is one of the menus' units in pixels. */
void  ohb_glass(const OhbCanvas *c, OhbBox b, float u, float alpha);
void  ohb_panel(const OhbCanvas *c, OhbBox b, float u, float alpha);  /* the same in the hull's metal */
void  ohb_lamp(const OhbCanvas *c, OhbBox row, float u, float lit);   /* the row you are on */
void  ohb_chevron(const OhbCanvas *c, float x, float y, float size, int right, OhbColor color);
void  ohb_tick(const OhbCanvas *c, float x, float y, float size, OhbColor color);
void  ohb_gauge(const OhbCanvas *c, OhbBox b, float u, float level, OhbColor lit);   /* level 0 to 1, in the cockpit's steps */
float ohb_keycap(const OhbCanvas *c, float x, float y, float u, const char *name, OhbColor color);   /* its width */
void  ohb_stars(const OhbCanvas *c, float u, double seconds);

#endif
