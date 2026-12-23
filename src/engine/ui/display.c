/* display.c - see display.h */
#include "display.h"

#include <math.h>
#include <stdio.h>

static float part(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static OhbColor state(float v) { return v < 0.1f ? OHB_EMBER_HOT : v < 0.3f ? OHB_COPPER : OHB_PHOSPHOR; }

static void gauge(const OhbCanvas *c, float x, float y, float u, const char *name, float v, OhbColor lit) {
    ohb_text(c, OHB_FONT_TEXT, 15 * u, x, y + 11 * u, OHB_BONE, name);
    ohb_gauge(c, (OhbBox){ x + 66 * u, y, 150 * u, 12 * u }, u, part(v), lit);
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
    if (d->lost) return;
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
    if (d->target) {
        snprintf(text, sizeof text, "%.28s", d->target);
        ohb_text(c, OHB_FONT_TEXT, 14 * u, arms.x + 12 * u, arms.y + 74 * u, OHB_BONE, text);
        ohb_gauge(c, (OhbBox){ arms.x + 11 * u, arms.y + 79 * u, 216 * u, 7 * u }, u, part(d->target_left), OHB_EMBER_HOT);
    }
}
