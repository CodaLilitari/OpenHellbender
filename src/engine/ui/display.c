/* display.c - see display.h */
#include "display.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static float part(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static OhbColor state(float v) { return v < 0.1f ? OHB_EMBER_HOT : v < 0.3f ? OHB_COPPER : OHB_PHOSPHOR; }

static void gauge(const OhbCanvas *c, float x, float y, float u, const char *name, float v, OhbColor lit) {
    ohb_text(c, OHB_FONT_TEXT, 15 * u, x, y + 11 * u, OHB_BONE, name);
    ohb_gauge(c, (OhbBox){ x + 66 * u, y, 150 * u, 12 * u }, u, part(v), lit);
}
/* What there is to do, over the middle: which way, what, and how far. */
static void goal(const OhbDisplay *d, const OhbCanvas *c, float u) {
    char far[16];
    const float size = 17 * u, r = 11 * u, words = ohb_width(c, OHB_FONT_TEXT, size, d->goal);
    snprintf(far, sizeof far, "%d", d->goal_far);
    const float number = ohb_width(c, OHB_FONT_SIGN, 15 * u, far), w = 12 * u + 2 * r + 12 * u + words + 18 * u + number + 14 * u, x = (c->w - w) / 2, y = 12 * u, h = 36 * u;
    const float cx = x + 12 * u + r, cy = y + h / 2, s = sinf(d->goal_way), k = -cosf(d->goal_way);
    const float arrow[8] = { cx + s * r, cy + k * r, cx - s * r * 0.7f - k * r * 0.72f, cy - k * r * 0.7f + s * r * 0.72f, cx - s * r * 0.25f, cy - k * r * 0.25f, cx - s * r * 0.7f + k * r * 0.72f, cy - k * r * 0.7f - s * r * 0.72f };
    ohb_panel(c, (OhbBox){ x, y, w, h }, u, 0.72f);
    c->poly(c->ctx, arrow, 4, OHB_PHOSPHOR);
    ohb_text(c, OHB_FONT_TEXT, size, x + 24 * u + 2 * r, ohb_middle(OHB_FONT_TEXT, size, y, h), OHB_LIT, d->goal);
    ohb_text_right(c, OHB_FONT_SIGN, 15 * u, x + w - 14 * u, ohb_middle(OHB_FONT_SIGN, 15 * u, y, h), OHB_COPPER, far);
    float under = y + h;
    if (d->goal_time >= 0) {
        snprintf(far, sizeof far, "%d:%02d", d->goal_time / 60, d->goal_time % 60);
        const float wide = ohb_width(c, OHB_FONT_SIGN, 22 * u, far);
        ohb_text(c, OHB_FONT_SIGN, 22 * u, (c->w - wide) / 2, under + 28 * u, d->goal_time <= 10 ? OHB_EMBER_HOT : OHB_COPPER, far), under += 34 * u;
    }
    if (d->goal_text && d->goal_text_seen > 0) {
        const float wide = ohb_width(c, OHB_FONT_TEXT, 16 * u, d->goal_text), most = 560 * u;
        const int letters = d->goal_text_typed < 1 ? (int)(part(d->goal_text_typed) * (float)strlen(d->goal_text)) : -1;
        ohb_wrap(c, OHB_FONT_TEXT, 16 * u, (c->w - (wide < most ? wide : most)) / 2, under + 22 * u, most, 20 * u, ohb_fade(OHB_PHOSPHOR, part(d->goal_text_seen)), d->goal_text, letters, 3, 1);
    }
    if (d->goal_in_view) {                               /* two small corners, over it and under it */
        const float gx = d->goal_at[0], gy = d->goal_at[1], a = 9 * u, b = 4 * u, thin = 1.6f * u;
        const OhbColor lit = ohb_fade(OHB_PHOSPHOR, 0.85f);
        for (int i = -1; i < 2; i += 2) {
            const float left[8] = { gx - a, gy + (float)i * b, gx, gy + (float)i * (b + a), gx, gy + (float)i * (b + a + thin * 1.5f), gx - a - thin, gy + (float)i * b };
            const float right[8] = { gx + a, gy + (float)i * b, gx, gy + (float)i * (b + a), gx, gy + (float)i * (b + a + thin * 1.5f), gx + a + thin, gy + (float)i * b };
            c->poly(c->ctx, left, 4, lit), c->poly(c->ctx, right, 4, lit);
        }
    }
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
    if (d->line && d->line[0]) {
        const float w = ohb_width(c, OHB_FONT_TEXT, 22 * u, d->line);
        ohb_text(c, OHB_FONT_TEXT, 22 * u, (c->w - w) / 2, c->h * 0.22f, OHB_LIT, d->line);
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
    if (d->goal) goal(d, c, u);
    if (d->locked[2] > 0) {                              /* four corners about the target */
        const float r = d->locked[2] < 12 * u ? 12 * u : d->locked[2] > c->h ? c->h : d->locked[2], long_ = r * 0.4f, thin = 2 * u;
        const OhbColor lit = ohb_fade(OHB_EMBER_HOT, 0.9f);
        for (int i = 0; i < 4; i++) {
            const float sx = i & 1 ? 1.0f : -1.0f, sy = i & 2 ? 1.0f : -1.0f, x = d->locked[0] + sx * r, y = d->locked[1] + sy * r;
            ohb_rect(c, sx < 0 ? x : x - long_, y - thin / 2, long_, thin, lit);
            ohb_rect(c, x - thin / 2, sy < 0 ? y : y - long_, thin, long_, lit);
        }
    }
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
    if (d->target) {                                     /* what he has hit last, in a panel of its own above: a bunker's words say what it holds */
        const float line = 17 * u, words = arms.w - 24 * u;
        const float h = 28 * u + (float)ohb_wrap(c, OHB_FONT_TEXT, 14 * u, 0, 0, words, line, 0, d->target, -1, 3, 0) * line;
        const OhbBox hit = { arms.x, arms.y - 8 * u - h, arms.w, h };
        ohb_panel(c, hit, u, 0.82f);
        ohb_wrap(c, OHB_FONT_TEXT, 14 * u, hit.x + 12 * u, hit.y + 20 * u, words, line, OHB_BONE, d->target, -1, 3, 1);
        ohb_gauge(c, (OhbBox){ hit.x + 11 * u, hit.y + h - 16 * u, 216 * u, 7 * u }, u, part(d->target_left), OHB_EMBER_HOT);
    }
}
