/* cockpit.c - see cockpit.h */
#include "cockpit.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum { WIDE = 640, HIGH = 480, SLICE = 8 };
typedef struct { float from, to; } Give;                 /* columns that get wider with the window, each pair half of it */
typedef struct { const OhbCanvas *c; float s, more; } Fit;   /* one of the picture's pixels in ours; and how many more of them the window has beside each other */

/* Under the windscreen's frame it is the metal beside the gauges, above it the weapon's screen and what is beside the horizon. */
static const Give k_top[2] = { { 14, 250 }, { 396, 506 } }, k_bottom[2] = { { 112, 236 }, { 404, 534 } };
static const Give k_side[3][2] = { { { 150, 330 }, { 330, 500 } }, { { 0, 150 }, { 490, 640 } }, { { 140, 310 }, { 310, 490 } } };   /* left, back, right */

static float part(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float given(const Give g[2], float x) {           /* evenly at its ends, so that no edge gets a corner */
    float sum = 0;
    for (int i = 0; i < 2; i++) { const float t = part((x - g[i].from) / (g[i].to - g[i].from)); sum += t * t * (3 - 2 * t) / 2; }
    return sum;
}
static float across(const Fit *f, const Give g[2], float x) { return (x + f->more * given(g, x)) * f->s; }
/* Rows of a picture, from y on; the window's edge is where the picture's is. */
static int rows(const Fit *f, const Give g[2], int picture, float from, float to, float y, float h, OhbColor tint) {
    float x[WIDE / SLICE + 1], u[WIDE / SLICE + 1];
    for (int i = 0; i <= WIDE / SLICE; i++) x[i] = floorf(across(f, g, (float)(i * SLICE)) + 0.5f), u[i] = (float)(i * SLICE) / WIDE;
    return f->c->rows(f->c->ctx, picture, x, u, WIDE / SLICE + 1, (const float[2]){ y, y + h }, (const float[2]){ from / HIGH, to / HIGH }, tint);
}
static int whole(const OhbCanvas *c, int picture, float x, float y, float w, float h, OhbColor tint) {
    return c->rows(c->ctx, picture, (const float[2]){ x, x + w }, (const float[2]){ 0, 1 }, 2, (const float[2]){ y, y + h }, (const float[2]){ 0, 1 }, tint);
}

/* ---- gauges: the original's colors, from the lowest up */
static const OhbColor k_throttle[] = { 0xFF07075B, 0xFF0303AD, 0xFF0000FF, 0xFF3A3AFF, 0xFF9191FF, 0xFFE8E8FF },
    k_hull[] = { 0xFF290501, 0xFF7A1305, 0xFFCB2109, 0xFFD85910, 0xFFECAC19, 0xFFFFFF23 },
    k_turbo[] = { 0xFF051805, 0xFF1A511E, 0xFF417B49, 0xFF81AC86, 0xFFC2DBC2 },
    k_guns[] = { 0xFF6C1307, 0xFFA31C09, 0xFFED270C, 0xFFF57263 },
    k_energy[] = { 0xFF511806, 0xFFBC540D, 0xFFF4992B, 0xFFF8D17B, 0xFFFFFDE8 },
    k_shield[] = { 0xFF43170B, 0xFF88511E, 0xFFBB8334, 0xFFF7C658 };
typedef struct { float x; const char *name; const OhbColor *color; int colors; } Slot;
static void slot(const Fit *f, const Slot *g, float value) {
    enum { TOP = 373, TALL = 50, W = 14 };
    const OhbCanvas *c = f->c;
    const float s = f->s, x = across(f, k_bottom, g->x + W / 2.0f) - W * s / 2, low = c->h - (HIGH - TOP - TALL) * s, full = TALL * s, v = part(value);
    /* As bright at its upper end whatever is left of it, and the darker below the more there is. */
    for (int i = 0; i < g->colors - 1; i++) {
        const float a = 1 - v * (float)(g->colors - 1 - i) / (float)(g->colors - 1), b = 1 - v * (float)(g->colors - 2 - i) / (float)(g->colors - 1);
        const float at = a * (float)(g->colors - 1), bt = b * (float)(g->colors - 1);
        const int ka = (int)at < g->colors - 2 ? (int)at : g->colors - 2, kb = (int)bt < g->colors - 2 ? (int)bt : g->colors - 2;
        const OhbColor lower = ohb_mix(g->color[ka], g->color[ka + 1], at - (float)ka), upper = ohb_mix(g->color[kb], g->color[kb + 1], bt - (float)kb);
        const float y0 = low - full * v * (float)(i + 1) / (float)(g->colors - 1), y1 = low - full * v * (float)i / (float)(g->colors - 1);
        if (v > 0) c->quad(c->ctx, x, y0, W * s, y1 - y0, (const OhbColor[4]){ upper, upper, lower, lower });
    }
    for (int i = 1; i < 10; i++) ohb_rect(c, x, low - full * (float)i / 10 - s * 0.4f, W * s, s * 0.8f, 0x90080808u);   /* a glass with marks */
    ohb_shade(c, x, low - full, W * s * 0.45f, full, 0x30FFFFFFu, 0x00FFFFFFu);
    const float size = 7.6f * s, wide = ohb_width(c, OHB_FONT_TEXT, size, g->name);
    ohb_text(c, OHB_FONT_TEXT, size, x + (W * s - wide) / 2, low - full - 3.2f * s, 0xFF151517u, g->name);
}

/* ---- the round one: the horizon, and the way to what there is to do */
enum { ROUND = 48 };
static int cut(const float *in, int n, float nx, float ny, float d, float *out) {   /* what is left of a shape on one side of a line */
    int k = 0;
    for (int i = 0; i < n; i++) {
        const float *a = in + 2 * i, *b = in + 2 * ((i + 1) % n), da = a[0] * nx + a[1] * ny - d, db = b[0] * nx + b[1] * ny - d;
        if (da >= 0) out[2 * k] = a[0], out[2 * k + 1] = a[1], k++;
        if ((da >= 0) != (db >= 0)) { const float t = da / (da - db); out[2 * k] = a[0] + t * (b[0] - a[0]), out[2 * k + 1] = a[1] + t * (b[1] - a[1]), k++; }
    }
    return k;
}
static void horizon(const Fit *f, const OhbDisplay *d) {
    const OhbCanvas *c = f->c;
    const float s = f->s, cx = across(f, k_top, 557.5f), cy = 56.5f * s, r = 49.5f * s, turn = 6.2831853f;
    float disc[2 * ROUND], half[2 * (ROUND + 2)], ring[2 * ROUND];
    for (int i = 0; i < ROUND; i++) disc[2 * i] = cx + r * cosf(turn * (float)i / ROUND), disc[2 * i + 1] = cy + r * sinf(turn * (float)i / ROUND);
    /* Which way up is, and how far below the middle the horizon: as far as the nose is above it. */
    const float ux = -sinf(d->bank), uy = -cosf(d->bank), way = d->pitch * 2 / 3.1415927f * r, at = cx * ux + cy * uy - way;
    int n = cut(disc, ROUND, ux, uy, at, half);
    if (n > 2) c->poly(c->ctx, half, n, 0xFFA9B0B4u);
    n = cut(disc, ROUND, -ux, -uy, -at, half);
    if (n > 2) c->poly(c->ctx, half, n, 0xFF45403Cu);
    const float mx = cx - ux * way, my = cy - uy * way, side = r * r - way * way;
    if (side > 0) {
        const float l = sqrtf(side), line[4] = { mx + uy * l, my - ux * l, mx - uy * l, my + ux * l };
        c->line(c->ctx, line, 2, 0, 1.4f * s, 0xFFF4F4F0u);
    }
    const OhbColor green = 0xE614C828u;
    for (int k = 0; k < 2; k++) {
        const float q = (k ? 27.5f : 44.5f) * s;
        for (int i = 0; i < ROUND; i++) ring[2 * i] = cx + q * cosf(turn * (float)i / ROUND), ring[2 * i + 1] = cy + q * sinf(turn * (float)i / ROUND);
        c->line(c->ctx, ring, ROUND, 1, 1.1f * s, green);
    }
    for (int i = 0; i < 8; i++) {
        const float a = turn * (float)i / 8, x = cosf(a), y = sinf(a), spoke[4] = { cx + 9 * s * x, cy + 9 * s * y, cx + 50 * s * x, cy + 50 * s * y };
        c->line(c->ctx, spoke, 2, 0, 1.1f * s, green);
    }
    if (!d->goal) return;
    const float k = -cosf(d->goal_way), h = sinf(d->goal_way), l = 38 * s, w = 8 * s;      /* to it, and across */
    const float left[6] = { cx + h * l, cy + k * l, cx - h * l * 0.42f - k * w, cy - k * l * 0.42f + h * w, cx - h * l * 0.22f, cy - k * l * 0.22f };
    const float right[6] = { cx + h * l, cy + k * l, cx - h * l * 0.42f + k * w, cy - k * l * 0.42f - h * w, cx - h * l * 0.22f, cy - k * l * 0.22f };
    c->poly(c->ctx, left, 3, 0xFF2F5BFFu), c->poly(c->ctx, right, 3, 0xFF1733B8u);
}

/* ---- the screens */
static void centred(const OhbCanvas *c, int font, float size, float x, float w, float y, OhbColor color, const char *s) {
    const float wide = ohb_width(c, font, size, s), k = wide > w ? w / wide : 1;
    ohb_text(c, font, size * k, x + (w - wide * k) / 2, y, color, s);
}
static void screens(const Fit *f, const OhbDisplay *d) {
    const OhbCanvas *c = f->c;
    const float s = f->s, x = across(f, k_top, 14), right = across(f, k_top, 254), w = right - x;
    char text[48];
    if (d->said && d->said[0]) {                         /* E.V.E. has the large one while she says something */
        const float size = 13 * s, line = 16 * s;
        const int lines = ohb_wrap(c, OHB_FONT_TEXT, size, 0, 0, w - 16 * s, line, 0, d->said, -1, 4, 0);
        ohb_wrap(c, OHB_FONT_TEXT, size, x + 8 * s, (30 - 8 * (float)(lines - 1)) * s + 5 * s, w - 16 * s, line, OHB_PHOSPHOR, d->said, -1, 4, 1);
    } else {
        const float picture = 56 * s, words = x + picture + 16 * s;
        whole(c, OHB_PICTURE_WEAPON + d->weapon_number, x + 2 * s, 3 * s, picture, picture, 0xFFFFFFFFu);
        ohb_text(c, OHB_FONT_TEXT, 15 * s, words, 27 * s, OHB_LIT, d->weapon);
        if (d->left >= 0) snprintf(text, sizeof text, "%d left", d->left); else snprintf(text, sizeof text, "No limit");
        ohb_text(c, OHB_FONT_TEXT, 13 * s, words, 46 * s, d->left ? OHB_PHOSPHOR : OHB_EMBER_HOT, text);
    }
    if (d->goal) {
        const float gx = across(f, k_top, 313), gw = across(f, k_top, 393) - gx;
        centred(c, OHB_FONT_TEXT, 12 * s, gx + 3 * s, gw - 6 * s, 17 * s, OHB_LIT, d->goal);
        snprintf(text, sizeof text, "%d", d->goal_far);
        centred(c, OHB_FONT_SIGN, 14 * s, gx + 3 * s, gw - 6 * s, 38 * s, OHB_COPPER, text);
    }
}

int ohb_eve_holds(int across_, int forward, int fires, int turbo) { return 3 * (forward + 1) + across_ + 1 + (turbo ? 18 : fires ? 9 : 0); }
int ohb_cockpit_draw(const OhbDisplay *d, const OhbCanvas *c) {
    const float by_height = c->h / HIGH, by_width = c->w / (WIDE - 40);
    const Fit f = { c, by_height < by_width ? by_height : by_width, c->w / (by_height < by_width ? by_height : by_width) - WIDE };
    const float lit = 0.88f + 0.12f * part(d->flash), s = f.s;
    const OhbColor grey = (OhbColor)(lit * 255.0f), tint = 0xFF000000u | grey << 16 | grey << 8 | grey;
    if (!c->rows) return 0;
    if (d->look) return rows(&f, k_side[d->look - 1], OHB_PICTURE_COCKPIT + d->look, 0, HIGH, 0, c->h, tint);
    if (!rows(&f, k_top, OHB_PICTURE_COCKPIT, 0, 160, 0, 160 * s, tint)) return 0;
    rows(&f, k_bottom, OHB_PICTURE_COCKPIT, 300, HIGH, c->h - (HIGH - 300) * s, (HIGH - 300) * s + 1, tint);   /* past the edge, which not every renderer gets to */
    whole(c, OHB_PICTURE_EVE + d->eve, c->w / 2 - 140 * s, c->h - 110 * s, 280 * s, 110 * s + 1, tint);
    const Slot slots[] = { { 21, "Hull", k_hull, 6 }, { 50, "Speed", k_throttle, 6 }, { 79, "Turbo", k_turbo, 5 },
                           { 547, "Guns", k_guns, 4 }, { 576, "Energy", k_energy, 5 }, { 605, "Shield", k_shield, 4 } };
    const float value[] = { d->hull, d->throttle, d->turbo, d->weapons, d->energy, d->shield };
    for (int i = 0; i < 6; i++) slot(&f, &slots[i], value[i]);
    screens(&f, d), horizon(&f, d);
    return 1;
}
