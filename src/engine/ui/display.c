/* display.c - see display.h */
#include "cockpit.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static float part(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static OhbColor state(float v) { return v < 0.1f ? OHB_EMBER_HOT : v < 0.3f ? OHB_COPPER : OHB_PHOSPHOR; }

static void gauge(const OhbCanvas *c, float x, float y, float u, const char *name, float v, OhbColor lit) {
    ohb_text(c, OHB_FONT_TEXT, 15 * u, x, y + 11 * u, OHB_BONE, name);
    ohb_gauge(c, (OhbBox){ x + 66 * u, y, 150 * u, 12 * u }, u, part(v), lit);
}
/* Darker behind words that stand in the view itself, which may be a green sky: from nothing at both sides. */
static void behind(const OhbCanvas *c, float u, float y, float w, float h, float alpha) {
    const OhbColor dark = ohb_fade(0xFF000000u, 0.5f * alpha), none = ohb_fade(0xFF000000u, 0);
    const float x = (c->w - w) / 2, soft = 60 * u;
    ohb_shade(c, x - soft, y, soft, h, none, dark), ohb_rect(c, x, y, w, h, dark), ohb_shade(c, x + w, y, soft, h, dark, none);
}
/* What there is to do, over the middle: which way, what, and how far. */
static void goal(const OhbDisplay *d, const OhbCanvas *c, float u) {
    char far[16];
    const float size = 17 * u, r = 11 * u, words = ohb_width(c, OHB_FONT_TEXT, size, d->goal);
    snprintf(far, sizeof far, "%d", d->goal_far);
    const float number = ohb_width(c, OHB_FONT_SIGN, 15 * u, far), w = 12 * u + 2 * r + 12 * u + words + 18 * u + number + 14 * u, x = (c->w - w) / 2, y = 12 * u, h = 36 * u;
    const float cx = x + 12 * u + r, cy = y + h / 2, s = sinf(d->goal_way), k = -cosf(d->goal_way);
    const float arrow[8] = { cx + s * r, cy + k * r, cx - s * r * 0.85f - k * r * 0.55f, cy - k * r * 0.85f + s * r * 0.55f, cx - s * r * 0.45f, cy - k * r * 0.45f, cx - s * r * 0.85f + k * r * 0.55f, cy - k * r * 0.85f - s * r * 0.55f };
    ohb_panel(c, (OhbBox){ x, y, w, h }, u, 0.72f);
    c->poly(c->ctx, arrow, 4, OHB_PHOSPHOR);
    ohb_text(c, OHB_FONT_TEXT, size, x + 24 * u + 2 * r, ohb_middle(OHB_FONT_TEXT, size, y, h), OHB_LIT, d->goal);
    ohb_text_right(c, OHB_FONT_SIGN, 15 * u, x + w - 14 * u, ohb_middle(OHB_FONT_SIGN, 15 * u, y, h), OHB_COPPER, far);
}
/* Below that, or below the cockpit's: how long he has for it, and all of its words. */
static void told(const OhbDisplay *d, const OhbCanvas *c, float u, float under) {
    char far[16];
    if (d->goal_time >= 0) {
        snprintf(far, sizeof far, "%d:%02d", d->goal_time / 60, d->goal_time % 60);
        const float wide = ohb_width(c, OHB_FONT_SIGN, 22 * u, far);
        behind(c, u, under + 6 * u, wide, 28 * u, 1);
        ohb_text(c, OHB_FONT_SIGN, 22 * u, (c->w - wide) / 2, under + 28 * u, d->goal_time <= 10 ? OHB_EMBER_HOT : OHB_COPPER, far), under += 34 * u;
    }
    if (d->goal_text && d->goal_text_seen > 0) {
        const float wide = ohb_width(c, OHB_FONT_TEXT, 16 * u, d->goal_text), most = 560 * u;
        const int lines = ohb_wrap(c, OHB_FONT_TEXT, 16 * u, 0, 0, most, 20 * u, 0, d->goal_text, -1, 3, 0);
        behind(c, u, under + 5 * u, wide < most ? wide : most, (float)lines * 20 * u + 5 * u, part(d->goal_text_seen));
        const int letters = d->goal_text_typed < 1 ? (int)(part(d->goal_text_typed) * (float)strlen(d->goal_text)) : -1;
        ohb_wrap(c, OHB_FONT_TEXT, 16 * u, (c->w - (wide < most ? wide : most)) / 2, under + 22 * u, most, 20 * u, ohb_fade(OHB_PHOSPHOR, part(d->goal_text_seen)), d->goal_text, letters, 3, 1);
    }
}
/* What is marked in the picture: where he is to go, with two small corners over it and under it, and whom his missiles would go for. */
static void marks(const OhbDisplay *d, const OhbCanvas *c, float u) {
    if (d->goal && d->goal_in_view) {
        const float gx = d->goal_at[0], gy = d->goal_at[1], a = 9 * u, b = 4 * u, thin = 1.6f * u;
        const OhbColor lit = ohb_fade(OHB_PHOSPHOR, 0.85f);
        for (int i = -1; i < 2; i += 2) {
            const float left[8] = { gx - a, gy + (float)i * b, gx, gy + (float)i * (b + a), gx, gy + (float)i * (b + a + thin * 1.5f), gx - a - thin, gy + (float)i * b };
            const float right[8] = { gx + a, gy + (float)i * b, gx, gy + (float)i * (b + a), gx, gy + (float)i * (b + a + thin * 1.5f), gx + a + thin, gy + (float)i * b };
            c->poly(c->ctx, left, 4, lit), c->poly(c->ctx, right, 4, lit);
        }
    }
    if (d->locked[2] > 0) {                              /* four corners about the target */
        const float most = 0.45f * (c->w < c->h ? c->w : c->h), r = d->locked[2] < 12 * u ? 12 * u : d->locked[2] > most ? most : d->locked[2], long_ = r * 0.4f, thin = 2 * u;
        const OhbColor lit = ohb_fade(OHB_EMBER_HOT, 0.9f);
        for (int i = 0; i < 4; i++) {
            const float sx = i & 1 ? 1.0f : -1.0f, sy = i & 2 ? 1.0f : -1.0f, x = d->locked[0] + sx * r, y = d->locked[1] + sy * r;
            ohb_rect(c, sx < 0 ? x : x - long_, y - thin / 2, long_, thin, lit);
            ohb_rect(c, x - thin / 2, sy < 0 ? y : y - long_, thin, long_, lit);
        }
    }
}
/* What he has hit last, in a panel that ends there: a bunker's words say what it holds. */
static void struck(const OhbDisplay *d, const OhbCanvas *c, float u, float right, float low) {
    const float line = 17 * u, w = 238 * u, words = w - 24 * u;
    const float h = 28 * u + (float)ohb_wrap(c, OHB_FONT_TEXT, 14 * u, 0, 0, words, line, 0, d->target, -1, 3, 0) * line;
    const OhbBox b = { right - w, low - h, w, h };
    ohb_panel(c, b, u, 0.82f);
    ohb_wrap(c, OHB_FONT_TEXT, 14 * u, b.x + 12 * u, b.y + 20 * u, words, line, OHB_BONE, d->target, -1, 3, 1);
    ohb_gauge(c, (OhbBox){ b.x + 11 * u, b.y + h - 16 * u, 216 * u, 7 * u }, u, part(d->target_left), OHB_EMBER_HOT);
}
/* The map in a corner, north up, with him in its middle. */
static float beside(float a, float b) { return a - b - OHB_WORLD * floorf((a - b) / OHB_WORLD + 0.5f); }   /* the shorter way round */
static void chart(const OhbChart *m, const OhbCanvas *c, float u, OhbBox b) {
    const float edge = 5 * u, x = floorf(b.x + edge), y = floorf(b.y + edge), w = floorf(b.w - 2 * edge), h = floorf(b.h - 2 * edge), cx = x + w / 2, cy = y + h / 2;
    const float s = w / (8 * (float)m->cells), all = OHB_WORLD * s;
    const OhbColor lit = 0xFFFFFFFFu;
    ohb_panel(c, b, u, 0.92f);
    c->clip(c->ctx, x, y, w, h);
    for (int j = -1; j < 2; j++) for (int i = -1; i < 2; i++) {
        const float left = cx + ((float)i * OHB_WORLD - m->at[0]) * s, top = cy - ((float)(j + 1) * OHB_WORLD - m->at[1]) * s;
        if (left < x + w && left + all > x && top < y + h && top + all > y && c->rows)
            c->rows(c->ctx, OHB_PICTURE_MAP + m->caves, (const float[2]){ left, left + all }, (const float[2]){ 0, 1 }, 2, (const float[2]){ top, top + all }, (const float[2]){ 0, 1 }, lit);
    }
    for (int i = 0; i < m->marks; i++) {
        float mx = beside(m->mark[i].at[0], m->at[0]) * s, my = -beside(m->mark[i].at[1], m->at[1]) * s;
        const float room = 7 * u, over = fmaxf(fabsf(mx) / (w / 2 - room), fabsf(my) / (h / 2 - room)), r = (m->mark[i].now ? 5.5f : 3.5f) * u;
        if (over > 1 && !m->mark[i].now && !m->mark[i].color) continue;   /* the present one is at the edge when it is farther, and so are those who fly */
        if (over > 1) mx /= over, my /= over;
        const float at[8] = { cx + mx - r, cy + my, cx + mx, cy + my - r, cx + mx + r, cy + my, cx + mx, cy + my + r };
        c->poly(c->ctx, at, 4, m->mark[i].color ? m->mark[i].color : m->mark[i].now ? OHB_EMBER_HOT : ohb_fade(OHB_LIT, 0.8f));
        if ((m->mark[i].now || m->mark[i].color) && c->line) c->line(c->ctx, at, 4, 1, 1.5f * u, 0xE0101010u);
    }
    const float sx = sinf(m->heading), sy = -cosf(m->heading), r = 9 * u;   /* he: an arrow, light with a dark edge */
    const float he[8] = { cx + sx * r, cy + sy * r, cx - sx * r * 0.85f - sy * r * 0.55f, cy - sy * r * 0.85f + sx * r * 0.55f, cx - sx * r * 0.45f, cy - sy * r * 0.45f,
                          cx - sx * r * 0.85f + sy * r * 0.55f, cy - sy * r * 0.85f - sx * r * 0.55f };
    if (c->line) c->line(c->ctx, he, 4, 1, 3 * u, 0xC0101010u);
    c->poly(c->ctx, he, 4, OHB_LIT);
    ohb_text(c, OHB_FONT_SIGN, 10 * u, cx - ohb_width(c, OHB_FONT_SIGN, 10 * u, "N") / 2, y + 12 * u, OHB_LIT, "N");
    c->clip(c->ctx, 0, 0, 0, 0);
}
void ohb_display_draw(const OhbDisplay *d, const OhbCanvas *c) {
    const float u = c->h / 720.0f, edge = 18 * u;
    char text[96];
    if (d->hit > 0) {                                    /* the picture's edges glow */
        const OhbColor full = ohb_fade(OHB_EMBER, 0.55f * part(d->hit)), none = ohb_fade(OHB_EMBER, 0);
        const float deep = c->h * 0.18f;
        c->quad(c->ctx, 0, 0, c->w, deep, (const OhbColor[4]){ full, full, none, none });
        c->quad(c->ctx, 0, c->h - deep, c->w, deep, (const OhbColor[4]){ none, none, full, full });
        c->quad(c->ctx, 0, 0, deep, c->h, (const OhbColor[4]){ full, none, none, full });
        c->quad(c->ctx, c->w - deep, 0, deep, c->h, (const OhbColor[4]){ none, full, full, none });
    }
    if (!d->lost) marks(d, c, u);
    const int cockpit = d->cockpit && !d->lost && ohb_cockpit_draw(d, c);
    if (d->line && d->line[0]) {
        const float w = ohb_width(c, OHB_FONT_TEXT, 22 * u, d->line);
        behind(c, u, c->h * (cockpit ? 0.31f : 0.22f) - 22 * u, w, 30 * u, 1);
        ohb_text(c, OHB_FONT_TEXT, 22 * u, (c->w - w) / 2, c->h * (cockpit ? 0.31f : 0.22f), OHB_LIT, d->line);
    }
    if (cockpit) {
        if (!d->look && d->goal) told(d, c, u, 126 * u);
        if (d->look) return;
        if (d->map.shown) chart(&d->map, c, u, (OhbBox){ c->w - edge - 238 * u, c->h - (192 + 178) * u, 238 * u, 178 * u });
        if (d->target) struck(d, c, u, c->w - edge - (d->map.shown ? 246 * u : 0), c->h - 192 * u);
        return;
    }
    if (d->said && d->said[0]) {                         /* at the bottom, between the panels */
        const float size = 18 * u, line = 24 * u, wide = ohb_width(c, OHB_FONT_TEXT, size, d->said), most = c->w - 2 * (edge + 238 * u) - 72 * u;
        const float w = (wide < most ? wide : most) + 1;
        const int lines = ohb_wrap(c, OHB_FONT_TEXT, size, 0, 0, w, line, 0, d->said, -1, 4, 0);
        const OhbBox b = { (c->w - w) / 2 - 16 * u, c->h - edge - (float)lines * line - 12 * u, w + 32 * u, (float)lines * line + 12 * u };
        ohb_glass(c, b, u, 0.8f);
        ohb_wrap(c, OHB_FONT_TEXT, size, b.x + 16 * u, b.y + 24 * u, w, line, OHB_PHOSPHOR, d->said, -1, 4, 1);
    }
    if (d->lost) return;
    if (d->goal) goal(d, c, u), told(d, c, u, 48 * u);
    const OhbBox ship = { edge, c->h - edge - 96 * u, 238 * u, 96 * u }, arms = { c->w - edge - 238 * u, c->h - edge - 96 * u, 238 * u, 96 * u };
    ohb_panel(c, ship, u, 0.82f), ohb_panel(c, arms, u, 0.82f);
    gauge(c, ship.x + 11 * u, ship.y + 12 * u, u, "Hull", d->hull, state(d->hull));
    gauge(c, ship.x + 11 * u, ship.y + 32 * u, u, "Shield", d->shield, state(d->shield));
    gauge(c, ship.x + 11 * u, ship.y + 52 * u, u, "Energy", d->energy, state(d->energy));
    gauge(c, ship.x + 11 * u, ship.y + 72 * u, u, "Guns", d->weapons, state(d->weapons));
    float room = arms.w - 24 * u, size = 20 * u;
    if (d->left >= 0) {
        snprintf(text, sizeof text, "%d", d->left);
        room -= ohb_width(c, OHB_FONT_SIGN, 18 * u, text) + 10 * u;
        ohb_text_right(c, OHB_FONT_SIGN, 18 * u, arms.x + arms.w - 12 * u, arms.y + 27 * u, d->left ? OHB_COPPER : OHB_EMBER_HOT, text);
    }
    const float wide = ohb_width(c, OHB_FONT_TEXT, size, d->weapon);
    ohb_text(c, OHB_FONT_TEXT, wide > room ? size * room / wide : size, arms.x + 12 * u, arms.y + 27 * u, OHB_LIT, d->weapon);
    gauge(c, arms.x + 11 * u, arms.y + 42 * u, u, "Turbo", d->turbo, state(d->turbo));
    if (d->map.shown) chart(&d->map, c, u, (OhbBox){ arms.x, arms.y - 186 * u, arms.w, 178 * u });
    if (d->target) struck(d, c, u, arms.x + arms.w, arms.y - (d->map.shown ? 194 : 8) * u);
}
