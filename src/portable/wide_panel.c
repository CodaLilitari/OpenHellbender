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
 *  - No RNG or clock reads: the panels follow from the frames alone, so
 *    --replay captures repeat bit-for-bit.
 *  - Closes the edge of the retail cockpit bitmap at x=639, which is black, or
 *    not drawn at all and so open to the 3D view behind it, with the metal
 *    beside it, so the right panel joint has no vertical hair.
 *
 * The panels are a layer over the picture, painted again only when something
 * they are made from has changed: the size, the cockpit's steel, its edge, the
 * rows it ends at. All of it comes from the cockpit's own pixels, never from
 * the scene's. The graphics card lays the layer over what it draws
 * (wide_panel_layer); a picture drawn in software gets a copy of it, each
 * frame (wide_panel_composite).
 */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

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

/* The cockpit's pixels, by the game's own coordinates: from its picture, or
 * from the finished one, which has the cockpit scaled up (d3d.c, enh_sync). */
typedef struct {
    uint32_t (*game)(int x, int y);                  /* its picture, or NULL */
    const uint32_t *px;                              /* else the finished one */
    int w, h, x_off, mid_w;                          /* the finished one's size, and where the cockpit is in it */
    const uint8_t *mask;                             /* 1: drawn by the CPU, not by Direct3D */
    int mw, mh;                                      /* the game's picture's size */
} art_t;
static uint32_t art(const art_t *a, int x, int y) {
    if (a->game) return a->game(x, y) & 0xFFFFFFu;
    return a->px[(size_t)(y * a->h / a->mh) * (size_t)a->w + (size_t)(a->x_off + x * a->mid_w / a->mw)] & 0xFFFFFFu;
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
static void sample_steel_base(const art_t *a, int vt, int vb, int *br, int *bg, int *bb) {
    int64_t sr = 0, sg = 0, sb = 0, cnt = 0;
    for (int y = 4; y < a->mh - 12; y++) {
        if (y >= vt - 4 && y < vb + 8) continue;     /* the 3D view, and the bezel around it */
        for (int side = 0; side < 2; side++) {
            uint32_t c = art(a, side == 0 ? 1 : a->mw - 3, y);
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

/* ---- what the panels are made from ---- */
enum { ROWS = 480, HOLD = 8 };
typedef struct {
    int w, h, x_off, mid_w;
    int end[4];                                      /* the visor's last row and the console's first: left, then right */
    int br, bg, bb;                                  /* the steel */
    uint32_t edge[ROWS];                             /* the metal column x=639 is closed with, or 0 */
} plan_t;

/* The cockpit does not move, but a frame's mask can be wrong about where it
 * ends: a row of it has the colour of the scene behind, or a raindrop runs
 * down the edge. So an end stays until another has been there for HOLD
 * frames, and a row's metal is remembered while the cockpit is up. */
static struct {
    int up;
    int next[4], frames[4];
    uint32_t metal[ROWS];
    plan_t plan;
} g_seen;

static int dark(uint32_t c) { return (c >> 16 & 0xFFu) < 36 && (c >> 8 & 0xFFu) < 36 && (c & 0xFFu) < 36; }
static int metal(uint32_t c) { return (c >> 16 & 0xFFu) >= 36 && (c >> 8 & 0xFFu) >= 36 && (c & 0xFFu) >= 36; }

/* This frame's plan, or NULL: no panels. *changed: it is as the last one's
 * (0), but for the edge (1), or something else is new (2). */
static const plan_t *make_plan(const art_t *a, int *changed) {
    int up = g_seen.up, vt = 0, vb = a->mh - 1;
    g_seen.up = 0;
    if (a->w <= 0 || a->h <= 0 || a->x_off <= 0 || a->mid_w <= 0 || a->x_off + a->mid_w > a->w) return NULL;
    if (!a->mask || a->mw < 4 || a->mh <= 0 || a->mh > ROWS) return NULL;
    if (!ohb_wide_cockpit_visible()) return NULL;
    ohb_wide_view_y(&vt, &vb);
    /* Only when the 3D view rect is genuinely inset by the cockpit frame
     * (73..359 in 640x480; full-screen views are 1..479). */
    if (vt <= 8 && vb >= a->mh - 8) return NULL;
    vt = clampi(vt, 0, a->mh - 1);
    vb = clampi(vb, vt, a->mh - 1);
    g_seen.up = 1;
    if (!up) memset(&g_seen.metal, 0, sizeof g_seen.metal);

    static plan_t n;                                 /* no padding: plans are compared whole */
    n.w = a->w, n.h = a->h, n.x_off = a->x_off, n.mid_w = a->mid_w;
    sample_steel_base(a, vt, vb, &n.br, &n.bg, &n.bb);
    for (int side = 0; side < 2; side++)
        find_cockpit_bands(a->mask, a->mw, a->mh, vt, vb, side, &n.end[2 * side], &n.end[2 * side + 1]);
    for (int k = 0; k < 4; k++) {
        int now = n.end[k];
        if (!up || now == g_seen.plan.end[k]) { g_seen.frames[k] = 0; continue; }
        g_seen.frames[k] = g_seen.frames[k] && now == g_seen.next[k] ? g_seen.frames[k] + 1 : 1;
        g_seen.next[k] = now;
        if (g_seen.frames[k] < HOLD) n.end[k] = g_seen.plan.end[k];
        else g_seen.frames[k] = 0;
    }
    /* Outside the 3D view every pixel is the cockpit's; within it, the mask's. */
    for (int y = 0; y < ROWS; y++) {
        n.edge[y] = 0;
        if (y >= a->mh || (y > n.end[2] && y < n.end[3])) continue;
        const uint8_t *m = a->mask + (size_t)y * (size_t)a->mw + a->mw - 2;
        int in_view = y >= vt && y <= vb;
        if (!in_view || m[0]) g_seen.metal[y] = art(a, a->mw - 2, y);
        if (metal(g_seen.metal[y]) && ((in_view && !m[1]) || dark(art(a, a->mw - 1, y)))) n.edge[y] = 0xFF000000u | g_seen.metal[y];
    }
    *changed = !up || memcmp(&g_seen.plan, &n, offsetof(plan_t, edge)) ? 2 : memcmp(g_seen.plan.edge, n.edge, sizeof n.edge) != 0;
    if (*changed) g_seen.plan = n;
    return &g_seen.plan;
}

/* Column x=639, in the picture: closed where the plan says so. */
static int edge_x(const plan_t *n, int mw) { return n->x_off + (mw - 1) * n->mid_w / mw; }
static void paint_edge(uint32_t *px, const plan_t *n, int mw, int mh) {
    for (int gy = 0; gy < mh; gy++)
        for (int y = gy * n->h / mh; y < (gy + 1) * n->h / mh; y++)
            for (int x = edge_x(n, mw); x < n->x_off + n->mid_w; x++) px[(size_t)y * (size_t)n->w + (size_t)x] = n->edge[gy];
}

/* The panels and the edge, over a picture of 0s. */
static void paint(uint32_t *px, const plan_t *n, int mw, int mh) {
    int w = n->w, h = n->h, x0 = n->x_off, x1 = n->x_off + n->mid_w;
    memset(px, 0, (size_t)w * (size_t)h * sizeof *px);
    for (int side = 0; side < 2; side++) {
        int l = side ? x1 : 0, r = side ? w : x0;
        if (n->end[2 * side] >= 0)
            paint_steel_panel(px, w, h, l, r, 0, (n->end[2 * side] + 1) * h / mh, side, 1, n->br, n->bg, n->bb);
        if (n->end[2 * side + 1] < mh)
            paint_steel_panel(px, w, h, l, r, n->end[2 * side + 1] * h / mh, h, side, 0, n->br, n->bg, n->bb);
    }
    paint_edge(px, n, mw, mh);
}

int wide_panel_layer(uint32_t *px, int w, int h, int x_off, int mid_w, uint32_t (*game)(int x, int y),
                     const uint8_t *cpu2d_mask, int mask_w, int mask_h, int painted[4]) {
    static const uint32_t *of;                       /* the picture that has the last plan's panels */
    art_t a = { game, NULL, w, h, x_off, mid_w, cpu2d_mask, mask_w, mask_h };
    int changed;
    const plan_t *n = make_plan(&a, &changed);
    if (!n) { of = NULL; return 0; }
    if (!changed && of == px) return 1;
    if (changed == 1 && of == px) {
        paint_edge(px, n, mask_w, mask_h);
        painted[0] = edge_x(n, mask_w), painted[2] = x_off + mid_w;
        return 2;
    }
    paint(px, n, mask_w, mask_h);
    of = px;
    return 2;
}

void wide_panel_composite(uint32_t *px, int w, int h, int x_off, int mid_w,
                          const uint8_t *cpu2d_mask, int mask_w, int mask_h) {
    static uint32_t *layer;
    static size_t room;
    static int ready;                                /* it has the last plan's panels */
    art_t a = { NULL, px, w, h, x_off, mid_w, cpu2d_mask, mask_w, mask_h };
    int changed;
    const plan_t *n = make_plan(&a, &changed);
    if (!n) { ready = 0; return; }
    if (room < (size_t)w * (size_t)h) {
        free(layer);
        room = (size_t)w * (size_t)h, ready = 0;
        if (!(layer = (uint32_t *)malloc(room * sizeof *layer))) { room = 0; return; }
    }
    if (changed == 2 || !ready) paint(layer, n, mask_w, mask_h), ready = 1;
    else if (changed) paint_edge(layer, n, mask_w, mask_h);
    int right = x_off + mid_w, edge = edge_x(n, mask_w);
    for (int y = 0; y < h; y++) {
        const uint32_t *from = layer + (size_t)y * (size_t)w;
        uint32_t *to = px + (size_t)y * (size_t)w;
        if (from[0]) memcpy(to, from, (size_t)x_off * sizeof *to);      /* a wing's row is all panel, or none of it */
        if (right < w && from[right]) memcpy(to + right, from + right, (size_t)(w - right) * sizeof *to);
        if (from[edge]) memcpy(to + edge, from + edge, (size_t)(right - edge) * sizeof *to);
    }
}
