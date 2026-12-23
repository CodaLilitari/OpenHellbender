/* ui.c - see ui.h */
#include "ui.h"

#include <math.h>
#include <string.h>

static const float k_capital[OHB_FONTS] = { 0.75f, 0.70f };   /* a capital's height, of the em */

OhbColor ohb_fade(OhbColor c, float alpha) {
    alpha = alpha < 0 ? 0 : alpha > 1 ? 1 : alpha;
    return (c & 0xFFFFFFu) | (OhbColor)((float)(c >> 24) * alpha + 0.5f) << 24;
}
OhbColor ohb_mix(OhbColor a, OhbColor b, float t) {
    OhbColor r = 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    for (int s = 0; s < 32; s += 8) {
        float x = (float)(a >> s & 0xFF), y = (float)(b >> s & 0xFF);
        r |= (OhbColor)(x + (y - x) * t + 0.5f) << s;
    }
    return r;
}
int ohb_in(const OhbBox *b, float x, float y) { return b->w > 0 && x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h; }

void ohb_rect(const OhbCanvas *c, float x, float y, float w, float h, OhbColor color) {
    if (w <= 0 || h <= 0) return;                        /* a window too small for it */
    c->quad(c->ctx, x, y, w, h, (OhbColor[4]){ color, color, color, color });
}
void ohb_shade(const OhbCanvas *c, float x, float y, float w, float h, OhbColor left, OhbColor right) {
    c->quad(c->ctx, x, y, w, h, (OhbColor[4]){ left, right, right, left });
}
void ohb_text(const OhbCanvas *c, int font, float size, float x, float y, OhbColor color, const char *s) {
    if (s && *s) c->text(c->ctx, font, size, x, y, color, s, (int)strlen(s));
}
float ohb_width(const OhbCanvas *c, int font, float size, const char *s) {
    return s && *s ? c->width(c->ctx, font, size, s, (int)strlen(s)) : 0;
}
void ohb_text_right(const OhbCanvas *c, int font, float size, float right, float y, OhbColor color, const char *s) {
    ohb_text(c, font, size, right - ohb_width(c, font, size, s), y, color, s);
}
float ohb_middle(int font, float size, float top, float height) { return top + (height + size * k_capital[font]) / 2; }

int ohb_wrap(const OhbCanvas *c, int font, float size, float x, float y, float w, float line, OhbColor color,
             const char *s, int shown, int most, int draw) {
    int lines = 0, at = 0, n = s ? (int)strlen(s) : 0;
    if (shown < 0 || shown > n) shown = n;
    while (at < n && (!most || lines < most)) {
        int end = at, good = at, next;
        for (;;) {                                       /* a word more, as long as they fit */
            while (end < n && s[end] == ' ') end++;
            while (end < n && s[end] != ' ' && s[end] != '\n') end++;
            if (good > at && c->width(c->ctx, font, size, s + at, end - at) > w) break;
            good = end;
            if (end >= n || s[end] == '\n') break;
        }
        next = good;
        if (next < n && s[next] == '\n') next++;
        else while (next < n && s[next] == ' ') next++;
        if (draw && shown > at) {
            int k = shown < good ? shown : good;
            while (k > at && k < n && ((unsigned char)s[k] & 0xC0) == 0x80) k--;   /* no half letter */
            if (k > at) c->text(c->ctx, font, size, x, y + (float)lines * line, color, s + at, k - at);
        }
        at = next, lines++;
    }
    return lines;
}

/* The outline of a box with its lower right corner cut off. */
static void cut(OhbBox b, float k, float *xy) {
    const float p[10] = { b.x, b.y, b.x + b.w, b.y, b.x + b.w, b.y + b.h - k, b.x + b.w - k, b.y + b.h, b.x, b.y + b.h };
    memcpy(xy, p, sizeof p);
}
static void housing(const OhbCanvas *c, OhbBox b, float u, OhbColor frame, OhbColor inside) {
    float xy[10], edge = u > 1.5f ? 1.5f * u : u < 1 ? 1 : u, k = 18 * u;
    cut(b, k, xy);
    c->poly(c->ctx, xy, 5, frame);
    b.x += edge, b.y += edge, b.w -= 2 * edge, b.h -= 2 * edge;
    cut(b, k - edge * 0.6f, xy);
    c->poly(c->ctx, xy, 5, inside);
}
void ohb_panel(const OhbCanvas *c, OhbBox b, float u, float alpha) {
    housing(c, b, u, ohb_fade(OHB_STEEL, alpha), ohb_fade(OHB_HULL, alpha));
}
void ohb_glass(const OhbCanvas *c, OhbBox b, float u, float alpha) {
    float step = 3 * u < 3 ? 3 : 3 * u;
    housing(c, b, u, ohb_fade(OHB_STEEL, alpha), ohb_fade(OHB_GLASS, alpha));
    for (float y = b.y + 3 * u; y < b.y + b.h - 19 * u; y += step)      /* its lines, above the cut corner */
        ohb_rect(c, b.x + 2 * u, y, b.w - 4 * u, step / 3, ohb_fade(OHB_PHOSPHOR, 0.035f * alpha));
}

void ohb_lamp(const OhbCanvas *c, OhbBox row, float u, float lit) {
    float bar = 4 * u, near = row.w * 0.42f;             /* bright beside the lamp, then a long way out */
    if (near > 260 * u) near = 260 * u;
    ohb_shade(c, row.x, row.y, near, row.h, ohb_fade(OHB_EMBER, 0.62f * lit), ohb_fade(OHB_EMBER, 0.24f * lit));
    ohb_shade(c, row.x + near, row.y, row.w - near, row.h, ohb_fade(OHB_EMBER, 0.24f * lit), ohb_fade(OHB_EMBER, 0));
    ohb_shade(c, row.x - 14 * u, row.y, 14 * u, row.h, ohb_fade(OHB_EMBER, 0), ohb_fade(OHB_EMBER, 0.30f * lit));
    ohb_rect(c, row.x - bar / 2, row.y, bar, row.h, ohb_fade(OHB_EMBER_HOT, lit));
}

void ohb_chevron(const OhbCanvas *c, float x, float y, float size, int right, OhbColor color) {
    float w = size * 0.5f, t = size * 0.24f, d = right ? 1.0f : -1.0f, h = size / 2;
    const float up[8]   = { x, y - h, x + d * t, y - h, x + d * w + d * t, y, x + d * w, y };
    const float down[8] = { x, y + h, x + d * t, y + h, x + d * w + d * t, y, x + d * w, y };
    c->poly(c->ctx, up, 4, color);
    c->poly(c->ctx, down, 4, color);
}
void ohb_tick(const OhbCanvas *c, float x, float y, float size, OhbColor color) {
    float t = size * 0.17f, lx = x + size * 0.38f, ly = y + size * 0.32f;   /* its foot */
    const float shrt[8] = { x, y, x + t, y - t * 0.8f, lx, ly - t * 1.4f, lx, ly };
    const float lng[8]  = { lx, ly, lx, ly - t * 1.4f, x + size - t, y - size * 0.45f, x + size, y - size * 0.35f };
    c->poly(c->ctx, shrt, 4, color);
    c->poly(c->ctx, lng, 4, color);
}
void ohb_gauge(const OhbCanvas *c, OhbBox b, float u, float level, OhbColor lit) {
    enum { STEPS = 20 };
    float gap = 2 * u < 1 ? 1 : 2 * u, w = (b.w - gap * (STEPS - 1)) / STEPS;
    for (int i = 0; i < STEPS; i++) {
        float full = level * STEPS - (float)i;
        full = full < 0 ? 0 : full > 1 ? 1 : full;
        ohb_rect(c, b.x + (float)i * (w + gap), b.y, w, b.h, ohb_mix(ohb_fade(lit, 0.16f), lit, full));
    }
}
float ohb_keycap(const OhbCanvas *c, float x, float y, float u, const char *name, OhbColor color) {
    float size = 13 * u, tw = ohb_width(c, OHB_FONT_TEXT, size, name), h = 20 * u, w = tw + 12 * u, e = u < 1 ? 1 : u;
    if (w < h) w = h;
    ohb_rect(c, x, y, w, e, color), ohb_rect(c, x, y + h - e, w, e, color);
    ohb_rect(c, x, y + e, e, h - 2 * e, color), ohb_rect(c, x + w - e, y + e, e, h - 2 * e, color);
    ohb_text(c, OHB_FONT_TEXT, size, x + (w - tw) / 2, ohb_middle(OHB_FONT_TEXT, size, y, h), color, name);
    return w;
}

/* Stars that pass by, the near ones faster: the same sky each time. They are
 * dim where the menus' words stand. */
void ohb_stars(const OhbCanvas *c, float u, double seconds) {
    uint32_t r = 0x5EED1996u;
    for (int i = 0; i < 260; i++) {
        float v[4];
        for (int k = 0; k < 4; k++) r = r * 1664525u + 1013904223u, v[k] = (float)(r >> 8) / 16777216.0f;
        float near = v[2] * v[2] * v[2], size = (0.8f + 1.0f * near) * u;
        float x = v[0] - (float)fmod(seconds * (0.0008 + 0.0065 * near), 1.0), y = v[1] * c->h, bright = 0.2f + 0.6f * v[2], p[16];
        if (x < 0) x += 1;
        if (x < 0.5f) bright *= x < 0.36f ? 0.45f : 0.45f + 0.55f * (x - 0.36f) / 0.14f;
        x = x * (c->w + 8 * u) - 4 * u;
        if (size < 0.8f) size = 0.8f;
        for (int k = 0; k < 8; k++) p[2 * k] = x + size * cosf((float)k * 0.7853982f), p[2 * k + 1] = y + size * sinf((float)k * 0.7853982f);
        c->poly(c->ctx, p, 8, ohb_fade(ohb_mix(0xFFB9C4DAu, 0xFFFFE9D2u, v[3]), bright));
    }
}
