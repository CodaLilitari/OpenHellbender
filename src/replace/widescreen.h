/*
 * Hor+ widescreen state and guest/host contract (src/replace/widescreen.c).
 *
 * Pure C99 with no POSIX or win32hle headers so both Linux and Windows builds
 * compile src/replace/ cleanly.
 */
#ifndef OPENHELLBENDER_WIDESCREEN_H
#define OPENHELLBENDER_WIDESCREEN_H

/* Check before enabling Hor+. All eleven widescreen hooks must be available
 * together, even when OHB_LIFTED selects other functions for comparison. */
int ohb_wide_compatible(void);

/* Configure Hor+ widescreen projection for the 640x480 Direct3D path.
 *   active: 0 = classic 4:3 (all replacements behave identically to lifted C),
 *           1 = Hor+ widescreen enabled.
 *   wide_w: virtual width at height 480 (480.0 * W / H, e.g. 853.333 for 16:9).
 *   x_min, x_max: symmetric virtual X bounds around 320.0 (e.g. -106.67..746.67).
 * Between two frames it may be called again with another width (the window's
 * shape has changed): the next scene has it.
 */
void ohb_wide_set(int active, double wide_w, double x_min, double x_max);

/* Non-zero when Hor+ widescreen mode is enabled. */
int ohb_wide_active(void);

/* 1 strictly when the game actually rendered the full cockpit artwork on the
 * current Direct3D frame (0x420A60 with [0x5125D4]==2 && [0x512568]==0);
 * 0 on title, menus, movies, briefings, fly-in/outro cutscenes, chase/external
 * views, HUD-only (instruments), and HUD-off. */
int ohb_wide_cockpit_visible(void);

/* Reset the per-frame cockpit-drawn latch after Flip (call from host after
 * the enhanced composite hook and any --hires-shot capture finish). */
void ohb_wide_on_flip(void);

/* Read the game's current 3D view rectangle vertical bounds [0x5B37F8] (top)
 * and [0x5B37FC] (bottom): e.g. 73..359 in cockpit mode, 1..479 in full-screen. */
void ohb_wide_view_y(int *top, int *bottom);

/* ---- Internal helpers shared among src/replace/ files -------------------- */

/* Positive screen-X bias (1024.0 in 16.16 fixed point) added to projected
 * in-frustum vertex_pool[i].sx (+0x18) while in the widened main 3D viewport
 * so negative x < 0 never sets bit 31 (0x80000000 = outcode clip flag). */
#define OHB_WIDE_SX_BIAS 0x04000000u

int  ohb_wide_half_w(void);
int  ohb_wide_main_3d(void);
/* A scene starts (0x429F00): give the full-width main view the half width of
 * whoever draws it, the wide one for Direct3D and the game's own 319 for its
 * software renderer, which has 640 pixels a row and no more. The game can
 * switch between them in flight (F1's help and F4), and it sets its view
 * before the switch, not after. */
void ohb_wide_scene(void);
void ohb_wide_mark_cockpit_frame(void);

#endif
