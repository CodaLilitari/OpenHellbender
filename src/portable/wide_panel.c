/*
 * wide_panel.c - Plain dark-steel cockpit side-panel extensions for Hor+
 * widescreen Direct3D frames.
 *
 * In Hellbender's full cockpit view ([0x5125D4]==2 && [0x512568]==0), the 3D
 * viewport occupies [vT, vB] = [73, 359] of the 640x480 screen, framed by a
 * matte riveted gunmetal visor across the top (solid y=0..72, tapering to
 * y~103 on the left and y~101 on the right) and a solid gunmetal instrument
 * console across the bottom (y=357..479).
 *
 * When Hor+ widescreen is active (--direct3d --wide), the centred 640-wide
 * cockpit occupies [x_off, x_off + mid_w) on the enhanced target. This hook
 * extends the top visor and bottom console horizontally across [0, x_off) and
 * [x_off + mid_w, w) as plain, understated dark metallic panels matching the
 * cockpit chassis palette and vertical extent, while leaving the entire middle
 * 3D canopy window 100% unobstructed.
 *
 * Guardrails:
 *  - Runs only when ohb_wide_cockpit_visible() is true (latched strictly when
 *    0x420A60 draws the full cockpit on the current 3D frame) AND cpu2d_mask
 *    is non-NULL (never on pure-2D title, menu, briefing, or movie Flips) AND
 *    the 3D view rect [vT, vB] is actually inset from 0..479.
 *  - Deterministic pure function of the current frame (no RNG or clock reads),
 *    so --replay captures repeat bit-for-bit.
 *  - Closes the 1px black edge artifact at x=639 of the retail cockpit bitmap
 *    on solid cockpit rows so the right panel joint has no dark vertical hair.
 */
#include <stdint.h>
#include <stddef.h>

#include "widescreen.h"
#include "wide_panel.h"

static inline int clampi(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static inline uint32_t pack_rgb(int r, int g, int b) {
    return 0xFF000000u
         | ((uint32_t)clampi(r, 0, 255) << 16)
         | ((uint32_t)clampi(g, 0, 255) << 8)
         | (uint32_t)clampi(b, 0, 255);
}

/* Deterministic subtle brushed-steel grain (-2..+2) so plain metallic panels
 * blend naturally with the 1996 dithered gunmetal cockpit rather than reading
 * as flat plastic bars. */
static inline int steel_grain(int x, int y) {
    uint32_t h = (uint32_t)(x * 374761393u) ^ (uint32_t)(y * 668265263u);
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= (h >> 16);
    int g = (int)(h & 3u) - 1;       /* -1..+2 */
    /* Slight horizontal brushing bias across neighbouring x pixels. */
    uint32_t h2 = (uint32_t)((x >> 2) * 2246822519u) ^ (uint32_t)(y * 3266489917u);
    h2 ^= (h2 >> 15);
    int b = (int)(h2 & 3u) - 1;
    return (g + b) / 2;              /* -1..+1, smooth horizontal grain */
}

/* True if the CPU drew cockpit pixels at the outer edge of row gy on `side`
 * (side 0 = left x=0..3, side 1 = right x=mask_w-4..mask_w-2; excludes x=639
 * because the retail cockpit leaves x=639 black). */
static int edge_row_masked(const uint8_t *mask, int mw, int mh, int gy, int side) {
    if (gy < 0 || gy >= mh) return 0;
    const uint8_t *row = mask + (size_t)gy * (size_t)mw;
    int x0 = side == 0 ? 0 : (mw >= 4 ? mw - 4 : 0);
    int x1 = side == 0 ? (mw >= 4 ? 4 : mw) : (mw >= 2 ? mw - 1 : mw);
    int hits = 0;
    for (int x = x0; x < x1; x++) {
        if (row[x]) hits++;
    }
    return hits >= 2;
}

/* Find the exact inclusive game-row extent of the top visor [0..top_end] and
 * bottom console [bot_start..mh-1] at the left (side=0) or right (side=1) edge
 * of the 640-wide cockpit, anchored on the 3D view rect [vt, vb]. */
static void find_cockpit_bands(const uint8_t *mask, int mw, int mh, int vt, int vb, int side,
                               int *top_end_out, int *bot_start_out) {
    int top_end = vt > 0 ? vt - 1 : -1;
    if (top_end >= 0) {
        int lim = vt + 48;
        if (lim >= vb - 32) lim = vb - 32;
        int misses = 0;
        for (int gy = vt; gy <= lim; gy++) {
            if (edge_row_masked(mask, mw, mh, gy, side)) {
                top_end = gy;
                misses = 0;
            } else {
                if (++misses > 1) break;   /* tolerate a 1-row colour-match hole */
            }
        }
    }

    int bot_start = vb + 1 < mh ? vb + 1 : mh;
    if (bot_start < mh) {
        int lim = vb - 24;
        if (lim <= top_end + 32) lim = top_end + 32;
        int misses = 0;
        for (int gy = vb; gy >= lim; gy--) {
            if (edge_row_masked(mask, mw, mh, gy, side)) {
                bot_start = gy;
                misses = 0;
            } else {
                if (++misses > 1) break;
            }
        }
    }

    *top_end_out = top_end;
    *bot_start_out = bot_start;
}

/* Sample a quiet, clamped dark-steel base RGB from the solid cockpit chassis
 * edges so the side panels harmonize with the mission's palette without ever
 * flashing on HUD alerts or bright text. */
static void sample_steel_base(const uint32_t *px, int w, int h, int x_off, int mid_w,
                              int vt, int vb, int mh, int *br, int *bg, int *bb) {
    int64_t sr = 0, sg = 0, sb = 0, cnt = 0;
    int lx = x_off + 2;
    int rx = x_off + mid_w - 4;
    if (lx >= w) lx = w - 1;
    if (rx < 0) rx = 0;

    int y_top_lo = (4 * h) / mh;
    int y_top_hi = ((vt > 8 ? vt - 4 : vt) * h) / mh;
    int y_bot_lo = ((vb + 8 < mh ? vb + 8 : vb) * h) / mh;
    int y_bot_hi = ((mh > 16 ? mh - 12 : mh) * h) / mh;

    for (int band = 0; band < 2; band++) {
        int y0 = band == 0 ? y_top_lo : y_bot_lo;
        int y1 = band == 0 ? y_top_hi : y_bot_hi;
        for (int y = y0; y < y1; y += 2) {
            for (int side = 0; side < 2; side++) {
                uint32_t c = px[(size_t)y * (size_t)w + (size_t)(side == 0 ? lx : rx)];
                int r = (int)((c >> 16) & 0xFFu);
                int g = (int)((c >> 8) & 0xFFu);
                int b = (int)(c & 0xFFu);
                int hi = r > g ? (r > b ? r : b) : (g > b ? g : b);
                int lo = r < g ? (r < b ? r : b) : (g < b ? g : b);
                /* Keep only neutral matte chassis tones (ignore black seams / bright accents). */
                if (lo >= 44 && hi <= 112 && (hi - lo) <= 18) {
                    sr += r;
                    sg += g;
                    sb += b;
                    cnt++;
                }
            }
        }
    }

    if (cnt >= 16) {
        *br = clampi((int)(sr / cnt), 56, 86);
        *bg = clampi((int)(sg / cnt), 55, 85);
        *bb = clampi((int)(sb / cnt), 56, 86);
    } else {
        /* Retail Hellbender neutral gunmetal fallback (~RGB 78,77,78). */
        *br = 78;
        *bg = 77;
        *bb = 78;
    }
}

/* Paint one plain dark-steel side panel in [x0, x1) x [y0, y1).
 *   side:  0 = left wing (seam along x1-1), 1 = right wing (seam along x0).
 *   is_top: 1 = top visor extension (bevelled lower lip at y1-1),
 *           0 = bottom console extension (bevelled upper lip at y0).
 */
static void paint_steel_panel(uint32_t *px, int w, int h, int x0, int x1, int y0, int y1,
                              int side, int is_top, int br, int bg, int bb) {
    if (x0 < 0) x0 = 0;
    if (x1 > w) x1 = w;
    if (y0 < 0) y0 = 0;
    if (y1 > h) y1 = h;
    int pw = x1 - x0;
    int ph = y1 - y0;
    if (pw <= 0 || ph <= 0) return;

    /* Scale bevel thicknesses cleanly with vertical resolution (1px at 480p, 2px at 720p/1080p). */
    int bev = h >= 700 ? 2 : 1;
    int seam_w = h >= 900 ? 2 : 1;

    for (int y = y0; y < y1; y++) {
        int dy_top = y - y0;
        int dy_bot = (y1 - 1) - y;

        /* Subtle vertical shading matching Hellbender's angled cockpit bulkheads. */
        int v_delta = 0;
        if (is_top) {
            /* Slightly brighter along the upper flat plate, shading gently into the underside lip. */
            v_delta = 3 - (dy_top * 10) / (ph > 1 ? ph : 1);
            if (dy_bot < bev) {
                v_delta = -34;              /* crisp dark lower overhang edge against 3D sky */
            } else if (dy_bot < bev * 2) {
                v_delta = -18;              /* underside chamfer */
            } else if (dy_bot < bev * 3) {
                v_delta = +10;              /* subtle bevel catch-light above chamfer */
            } else if (dy_top < bev) {
                v_delta = -10;              /* subtle top screen-edge frame shadow */
            }
        } else {
            /* Bottom console: clean lit upper bevel lip, gentle recessed deck shading downward. */
            v_delta = 2 - (dy_top * 14) / (ph > 1 ? ph : 1);
            if (dy_top < bev) {
                v_delta = -30;              /* crisp dark top seam separating console from 3D world */
            } else if (dy_top < bev * 2) {
                v_delta = +12;              /* metallic top-lip highlight */
            } else if (dy_top < bev * 3) {
                v_delta = +4;               /* bevel falloff */
            } else if (dy_top >= (ph * 58) / 100 && dy_top < (ph * 58) / 100 + bev) {
                v_delta = -8;               /* understated horizontal bulkhead groove aligned with console ledge */
            } else if (dy_top >= (ph * 58) / 100 + bev && dy_top < (ph * 58) / 100 + bev * 2) {
                v_delta = +5;               /* lower catch-light of bulkhead groove */
            } else if (dy_bot < bev) {
                v_delta = -14;              /* bottom edge shadow */
            }
        }

        uint32_t *row = px + (size_t)y * (size_t)w;
        for (int x = x0; x < x1; x++) {
            /* Distance from the inner joint next to the 640-wide cockpit (0 at joint). */
            int dist = side == 0 ? (x1 - 1 - x) : (x - x0);

            /* Gentle lateral depth falloff toward the outer screen edge (-14 max). */
            int h_delta = -(dist * 14) / (pw > 1 ? pw : 1);

            /* Subtle recessed panel seam where the extension bolts onto the 640 cockpit. */
            int seam_delta = 0;
            if (dist < seam_w) {
                seam_delta = -16;
            } else if (dist < seam_w * 2) {
                seam_delta = +6;
            } else if (dist >= pw - bev) {
                seam_delta = -10;           /* quiet outer frame border */
            }

            int d = v_delta + h_delta + seam_delta + steel_grain(x, y);
            row[x] = pack_rgb(br + d, bg + d, bb + d);
        }
    }
}

/* Cover the retail 640-wide cockpit's 1px black right-edge column (x=639) on
 * solid cockpit rows so there is no black vertical hair at x_off + mid_w. */
static void heal_right_cockpit_edge(uint32_t *px, int w, int h, int x_off, int mid_w,
                                    int y0, int y1, int mask_w) {
    if (mask_w <= 2) return;
    int heal_x0 = x_off + ((mask_w - 1) * mid_w) / mask_w;
    int heal_x1 = x_off + mid_w;
    int src_x = heal_x0 - 1;
    if (src_x < x_off || heal_x1 > w) return;
    if (y0 < 0) y0 = 0;
    if (y1 > h) y1 = h;

    for (int y = y0; y < y1; y++) {
        uint32_t *row = px + (size_t)y * (size_t)w;
        uint32_t ref = row[src_x];
        int rr = (int)((ref >> 16) & 0xFFu);
        int rg = (int)((ref >> 8) & 0xFFu);
        int rb = (int)(ref & 0xFFu);
        /* Only heal when x=638 is actual cockpit metal and x=639 is black or dark 3D bleed-through. */
        if (rr < 36 || rg < 36 || rb < 36) continue;
        for (int x = heal_x0; x < heal_x1; x++) {
            uint32_t c = row[x];
            int cr = (int)((c >> 16) & 0xFFu);
            int cg = (int)((c >> 8) & 0xFFu);
            int cb = (int)(c & 0xFFu);
            if (cr < 36 && cg < 36 && cb < 36) row[x] = ref;
        }
    }
}

void wide_panel_composite(uint32_t *px, int w, int h, int x_off, int mid_w,
                          const uint8_t *cpu2d_mask, int mask_w, int mask_h) {
    if (!px || w <= 0 || h <= 0 || x_off <= 0 || mid_w <= 0 || x_off + mid_w > w) return;
    if (!cpu2d_mask || mask_w <= 0 || mask_h <= 0) return;
    if (!ohb_wide_cockpit_visible()) return;

    int vt = 0, vb = mask_h - 1;
    ohb_wide_view_y(&vt, &vb);
    /* Only paint when the 3D view rect is genuinely inset by the cockpit frame
     * (73..359 in 640x480; full-screen views are 1..479). */
    if (vt <= 8 && vb >= mask_h - 8) return;
    vt = clampi(vt, 0, mask_h - 1);
    vb = clampi(vb, vt, mask_h - 1);

    int br, bg, bb;
    sample_steel_base(px, w, h, x_off, mid_w, vt, vb, mask_h, &br, &bg, &bb);

    int top_end_l, bot_start_l;
    int top_end_r, bot_start_r;
    find_cockpit_bands(cpu2d_mask, mask_w, mask_h, vt, vb, 0, &top_end_l, &bot_start_l);
    find_cockpit_bands(cpu2d_mask, mask_w, mask_h, vt, vb, 1, &top_end_r, &bot_start_r);

    int rx0 = x_off + mid_w;

    /* Left wing: top visor and bottom console extensions. */
    if (top_end_l >= 0) {
        int ey1 = ((top_end_l + 1) * h) / mask_h;
        paint_steel_panel(px, w, h, 0, x_off, 0, ey1, 0, 1, br, bg, bb);
    }
    if (bot_start_l < mask_h) {
        int ey0 = (bot_start_l * h) / mask_h;
        paint_steel_panel(px, w, h, 0, x_off, ey0, h, 0, 0, br, bg, bb);
    }

    /* Right wing: top visor and bottom console extensions + x=639 black seam heal. */
    if (top_end_r >= 0) {
        int ey1 = ((top_end_r + 1) * h) / mask_h;
        heal_right_cockpit_edge(px, w, h, x_off, mid_w, 0, ey1, mask_w);
        paint_steel_panel(px, w, h, rx0, w, 0, ey1, 1, 1, br, bg, bb);
    }
    if (bot_start_r < mask_h) {
        int ey0 = (bot_start_r * h) / mask_h;
        heal_right_cockpit_edge(px, w, h, x_off, mid_w, ey0, h, mask_w);
        paint_steel_panel(px, w, h, rx0, w, ey0, h, 1, 0, br, bg, bb);
    }
}
