/*
 * wide_panel.h - Plain metallic cockpit side-panel extensions for Hor+
 * widescreen Direct3D frames (src/portable/wide_panel.c).
 */
#ifndef OPENHELLBENDER_WIDE_PANEL_H
#define OPENHELLBENDER_WIDE_PANEL_H

#include <stdint.h>

/* Post-composite hook passed to pcrecomp's hle_d3d_composite_hook() when
 * --wide is active. Paints plain dark-steel cockpit frame extensions in
 * [0, x_off) and [x_off + mid_w, w) strictly when the full cockpit drew on
 * the current frame, leaving the 3D windshield unobstructed. */
void wide_panel_composite(uint32_t *px, int w, int h, int x_off, int mid_w,
                          const uint8_t *cpu2d_mask, int mask_w, int mask_h);

#endif
