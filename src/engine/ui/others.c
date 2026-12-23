/* others.c - see others.h */
#include "others.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

const char *const ohb_team_name[OHB_TEAMS] = { "Red", "Blue", "Green", "Gold" };
OhbColor ohb_team_color(int team) {
    static const OhbColor color[OHB_TEAMS] = { 0xFFFF8A70u, 0xFF8FB4FFu, 0xFF86DC9Cu, 0xFFF2CC6Bu };
    return team >= 0 && team < OHB_TEAMS ? color[team] : OHB_EMBER_HOT;
}

/* Readable over anything: the same letters in black, a little to each side. */
static void over(const OhbCanvas *c, int font, float size, float x, float y, OhbColor color, const char *s) {
    const float by = size * 0.07f < 1 ? 1 : size * 0.07f;
    const OhbColor dark = ohb_fade(0xE0000000u, (float)(color >> 24) / 255.0f);
    for (int i = 0; i < 4; i++) ohb_text(c, font, size, x + (i < 2 ? (i ? by : -by) : 0), y + (i < 2 ? 0 : i == 2 ? -by : by), dark, s);
    ohb_text(c, font, size, x, y, color, s);
}
static void tags(const OhbOthers *o, const OhbCanvas *c, float u) {
    for (int i = 0; i < o->tags; i++) {
        const OhbTag *t = &o->tag[i];
        const OhbColor color = ohb_fade(o->by_teams ? ohb_team_color(t->team) : o->together ? OHB_PHOSPHOR : OHB_EMBER_HOT, t->seen);
        const float size = 14 * u, w = ohb_width(c, OHB_FONT_TEXT, size, t->name), x = t->at[0], y = t->at[1], r = 4 * u;
        const float down[6] = { x - r, y - 2 * r, x + r, y - 2 * r, x, y - r * 0.6f };
        c->poly(c->ctx, down, 3, color);
        over(c, OHB_FONT_TEXT, size, x - w / 2, y - 2 * r - 5 * u, color, t->name);
    }
}
static float news(const OhbOthers *o, const OhbCanvas *c, float u) {
    const float x = 18 * u, line = 22 * u, size = 16 * u;
    float y = (o->cockpit ? 118 : 26) * u;
    for (int i = 0; i < o->newses; i++) {
        const OhbNews *n = &o->news[i];
        if (n->seen <= 0) continue;
        const float w = ohb_width(c, OHB_FONT_TEXT, size, n->text) + 40 * u;
        ohb_shade(c, x - 8 * u, y - 16 * u, w, line, ohb_fade(0xFF000000u, 0.5f * n->seen), ohb_fade(0xFF000000u, 0));
        ohb_text(c, OHB_FONT_TEXT, size, x, y, ohb_fade(n->kind == 0 ? OHB_PHOSPHOR : n->kind == 2 ? OHB_LIT : OHB_BONE, n->seen), n->text), y += line;
    }
    return y;
}
static void typing(const OhbOthers *o, const OhbCanvas *c, float u, float y) {
    const float size = 17 * u, w = c->w * 0.5f, x = 18 * u;
    const OhbBox b = { x - 8 * u, y - 10 * u, w, 34 * u };
    const char *s = o->typing;
    ohb_glass(c, b, u, 0.92f);
    const float say = ohb_width(c, OHB_FONT_TEXT, size, "Say  "), base = ohb_middle(OHB_FONT_TEXT, size, b.y, b.h);
    while (*s && ohb_width(c, OHB_FONT_TEXT, size, s) > w - say - 34 * u) for (s++; ((unsigned char)*s & 0xC0) == 0x80; s++) {}   /* its end is what he sees */
    ohb_text(c, OHB_FONT_TEXT, size, x + 4 * u, base, OHB_FAINT, "Say");
    ohb_text(c, OHB_FONT_TEXT, size, x + 4 * u + say, base, 0xFFB9F2C8u, s);
    if (fmod(o->now, 1.0) < 0.6) ohb_rect(c, x + 6 * u + say + ohb_width(c, OHB_FONT_TEXT, size, s), b.y + 8 * u, 2 * u, b.h - 16 * u, OHB_PHOSPHOR);
}

static void number(const OhbCanvas *c, float right, float y, float size, OhbColor color, int n) {
    char text[16];
    snprintf(text, sizeof text, "%d", n), ohb_text_right(c, OHB_FONT_TEXT, size, right, y, color, text);
}
static void ranks(const OhbOthers *o, const OhbCanvas *c, float u) {
    const float w = 640 * u < c->w - 20 * u ? 640 * u : c->w - 20 * u, line = 27 * u, size = 17 * u, in = 22 * u;
    const float head = (o->title && o->title[0] ? 46 : 16) * u, sums = o->by_teams ? 30 * u : 0, h = head + sums + 24 * u + (float)o->ranks * line + (o->under && o->under[0] ? 62 : 38) * u;
    const OhbBox b = { (c->w - w) / 2, (c->h - h) * 0.42f, w, h };
    /* Where each column ends, from the right. */
    const float ping = b.x + w - in, score = ping - 70 * u, deaths = score - 80 * u, kills = deaths - 76 * u, ship = kills - 190 * u, name = b.x + in + 20 * u;
    float y = b.y + head;
    ohb_panel(c, b, u, 0.88f);
    if (o->title && o->title[0]) ohb_text(c, OHB_FONT_SIGN, 20 * u, b.x + in, b.y + 34 * u, OHB_COPPER, o->title);
    if (o->time_left >= 0) {
        char left[16];
        snprintf(left, sizeof left, "%d:%02d", o->time_left / 60, o->time_left % 60);
        ohb_text_right(c, OHB_FONT_SIGN, 17 * u, b.x + w - in, b.y + 34 * u, OHB_BONE, left);
    }
    if (o->by_teams) {
        float x = b.x + in;
        for (int t = 0; t < OHB_TEAMS; t++) {
            char text[32];
            int any = 0;
            for (int i = 0; i < o->ranks; i++) any |= o->rank[i].team == t;
            if (!any) continue;
            snprintf(text, sizeof text, "%s  %d", ohb_team_name[t], o->sum[t]);
            ohb_text(c, OHB_FONT_SIGN, 16 * u, x, y + 20 * u, ohb_team_color(t), text), x += ohb_width(c, OHB_FONT_SIGN, 16 * u, text) + 34 * u;
        }
        y += sums;
    }
    const float small = 13 * u;
    ohb_text_right(c, OHB_FONT_TEXT, small, kills, y + 14 * u, OHB_FAINT, "Destroyed"), ohb_text_right(c, OHB_FONT_TEXT, small, deaths, y + 14 * u, OHB_FAINT, "Lost");
    if (!o->together) ohb_text_right(c, OHB_FONT_TEXT, small, score, y + 14 * u, OHB_FAINT, "Score");
    ohb_text_right(c, OHB_FONT_TEXT, small, ping, y + 14 * u, OHB_FAINT, "Ping");
    y += 24 * u;
    for (int i = 0; i < o->ranks; i++, y += line) {
        const OhbRank *r = &o->rank[i];
        const OhbColor color = r->gone ? OHB_FAINT : r->me ? OHB_LIT : OHB_BONE;
        const float base = ohb_middle(OHB_FONT_TEXT, size, y, line), room = ship - name - 10 * u, wide = ohb_width(c, OHB_FONT_TEXT, size, r->name);
        char place[16];
        if (r->me) ohb_shade(c, b.x + 6 * u, y, w - 12 * u, line, ohb_fade(OHB_EMBER, 0.42f), ohb_fade(OHB_EMBER, 0.05f));
        snprintf(place, sizeof place, "%d", i + 1), ohb_text(c, OHB_FONT_TEXT, size, b.x + in, base, OHB_FAINT, place);
        if (o->by_teams) ohb_rect(c, name - 6 * u, y + 6 * u, 3 * u, line - 12 * u, ohb_team_color(r->team));
        ohb_text(c, OHB_FONT_TEXT, wide > room ? size * room / wide : size, name + 2 * u, base, color, r->name);
        ohb_text(c, OHB_FONT_TEXT, 15 * u, ship, base, ohb_mix(OHB_FAINT, OHB_BONE, 0.4f), r->ship);
        number(c, kills, base, size, color, r->kills), number(c, deaths, base, size, color, r->deaths);
        if (!o->together) number(c, score, base, size, r->me ? OHB_LIT : OHB_COPPER, r->score);
        if (r->ping > 0) number(c, ping, base, 15 * u, r->ping > 250 ? OHB_EMBER_HOT : OHB_FAINT, r->ping);
        else if (r->ping != -1) ohb_text_right(c, OHB_FONT_TEXT, 15 * u, ping, base, OHB_FAINT, r->ping ? "bot" : "host");
    }
    y += 24 * u;
    if (o->under && o->under[0]) ohb_text(c, OHB_FONT_TEXT, 17 * u, b.x + in, y, OHB_PHOSPHOR, o->under), y += 24 * u;
    if (o->rules) ohb_text(c, OHB_FONT_TEXT, 14 * u, b.x + in, y, OHB_FAINT, o->rules);
}
void ohb_others_draw(const OhbOthers *o, const OhbCanvas *c) {
    const float u = c->h / 720.0f;
    if (!o->shown) tags(o, c, u);
    if (o->shown) ranks(o, c, u);
    const float y = news(o, c, u);
    if (o->typing) typing(o, c, u, y);
    if (!o->shown && o->time_left >= 0 && o->time_left <= 60) {   /* the last minute is for everybody to see */
        char left[16];
        snprintf(left, sizeof left, "%d:%02d", o->time_left / 60, o->time_left % 60);
        const float size = 24 * u;
        over(c, OHB_FONT_SIGN, size, (c->w - ohb_width(c, OHB_FONT_SIGN, size, left)) / 2, (o->cockpit ? 156 : 84) * u, o->time_left <= 10 ? OHB_EMBER_HOT : OHB_COPPER, left);
    }
    if (o->trouble) {
        const float size = 18 * u, w = ohb_width(c, OHB_FONT_TEXT, size, o->trouble);
        const OhbBox b = { (c->w - w) / 2 - 18 * u, c->h * 0.16f, w + 36 * u, 38 * u };
        ohb_panel(c, b, u, 0.9f), ohb_text(c, OHB_FONT_TEXT, size, b.x + 18 * u, ohb_middle(OHB_FONT_TEXT, size, b.y, b.h), OHB_EMBER_HOT, o->trouble);
    }
}
