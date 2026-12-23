/*
 * test_display.c - what one reads in flight (src/engine/ui/display.c, cockpit.c
 * and others.c), and a ship of light (hologram.c), on a canvas that only looks at
 * what it is asked for: in windows of every shape, with every reading there can
 * be. No game files, no SDL.
 */
#undef NDEBUG                                            /* a release build must not leave the tests out */
#include "cockpit.h"
#include "hologram.h"
#include "others.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static float g_w, g_h;
static int g_words, g_shapes, g_there = 1;               /* there: the program has the cockpit's pictures */
static char g_said[4096];                                /* all the words of a picture */
static float g_column[128];
static int g_columns, g_picture[8], g_pictures;

/* In the window, or not far beside it: nothing that is not a number, nothing that is lost. */
static void near(float x, float y) { assert(isfinite(x) && isfinite(y) && x > -g_w - 200 && x < 2 * g_w + 200 && y > -g_h - 200 && y < 2 * g_h + 200); }
static void quad(void *x, float a, float b, float w, float h, const OhbColor k[4]) { (void)x, (void)k, near(a, b), near(a + w, b + h), assert(w > -0.01f && h > -0.01f), g_shapes++; }
static void poly(void *x, const float *xy, int n, OhbColor k) {
    (void)x, (void)k;
    assert(n > 2 && n <= 64);
    for (int i = 0; i < n; i++) near(xy[2 * i], xy[2 * i + 1]);
    g_shapes++;
}
static void line(void *x, const float *xy, int n, int closed, float width, OhbColor k) { (void)closed; assert(n > 1 && width > 0); for (int i = 0; i < n; i++) near(xy[2 * i], xy[2 * i + 1]); (void)x, (void)k, g_shapes++; }
static void text(void *x, int font, float size, float a, float b, OhbColor k, const char *s, int n) {
    (void)x, (void)k, near(a, b);
    assert(font >= 0 && font < OHB_FONTS && size > 0 && n >= 0);
    const size_t have = strlen(g_said);
    if (have + (size_t)n + 2 < sizeof g_said) memcpy(g_said + have, s, (size_t)n), g_said[have + (size_t)n] = '|', g_said[have + (size_t)n + 1] = 0;
    g_words++;
}
static float width(void *x, int font, float size, const char *s, int n) { (void)x, (void)font, (void)s; return size * 0.5f * (float)n; }
static void clip(void *x, float a, float b, float w, float h) { (void)x, (void)a, (void)b, (void)w, (void)h; }
static int picture(void *x, int p, float a, float b, float w, float h, float k) { (void)x, (void)p, (void)a, (void)b, (void)w, (void)h, (void)k; return 0; }
static int rows(void *x, int p, const float *at, const float *u, int n, const float y[2], const float v[2], OhbColor tint) {
    (void)x, (void)tint;
    if (!g_there) return 0;
    assert(n >= 2 && n <= 128 && y[1] >= y[0] && v[0] >= 0 && v[1] <= 1 && v[1] > v[0]);
    for (int i = 0; i < n; i++) near(at[i], y[0]), assert(u[i] >= 0 && u[i] <= 1 && (!i || (at[i] >= at[i - 1] && u[i] > u[i - 1])));
    if (n > 2) memcpy(g_column, at, (size_t)n * sizeof *at), g_columns = n;
    if (g_pictures < 8) g_picture[g_pictures++] = p;
    return 1;
}
static void draw(const OhbDisplay *d, float w, float h) {
    const OhbCanvas c = { NULL, w, h, quad, poly, text, width, clip, picture, rows, line };
    g_w = w, g_h = h, g_words = g_shapes = g_columns = g_pictures = 0, g_said[0] = 0;
    ohb_display_draw(d, &c);
}
static int says(const char *s) { return strstr(g_said, s) != NULL; }

static float ANY(float least, float most) {              /* the same ones each time */
    static unsigned r = 1;
    r = r * 1103515245u + 12345u;
    return least + (float)(r >> 16 & 0x7FFF) / 32767.0f * (most - least);
}

/* ---- with others ---- */
static void draw_others(const OhbOthers *o, float w, float h) {
    const OhbCanvas c = { NULL, w, h, quad, poly, text, width, clip, picture, rows, line };
    g_w = w, g_h = h, g_words = g_shapes = 0, g_said[0] = 0;
    ohb_others_draw(o, &c);
}
static void others(const float shape[7][2]) {
    static const char *const name[] = { "Ada", "Boris", "Clio", "Dmitri", "Edda", "Falk", "A name that is long, wow", "Zo\xC3\xAB" };
    OhbOthers o = { .now = 0.2, .time_left = -1 };
    draw_others(&o, 1280, 720), assert(!g_words && !g_shapes);     /* nobody is there and nothing has happened */
    o.tag[o.tags++] = (OhbTag){ "Ada", 1, 1, { 300, 200 }, 1 };
    o.news[o.newses++] = (OhbNews){ "Ada: Nice shot!", 0, 1 }, o.news[o.newses++] = (OhbNews){ "Long ago", 1, 0 };
    o.typing = "I will", o.time_left = 95, o.trouble = "Nothing from the host for 3 seconds";
    draw_others(&o, 1280, 720), assert(says("Ada|") && says("Ada: Nice shot!") && !says("Long ago") && says("I will") && !says("1:35") && says("Nothing from the host"));
    o.time_left = 59, draw_others(&o, 1280, 720), assert(says("0:59"));   /* the last minute is for everybody */
    o.time_left = 95;
    o.rank[o.ranks++] = (OhbRank){ "Ada", "Nemesis", 0, 7, 2, 12, 34, 0, 0 }, o.rank[o.ranks++] = (OhbRank){ "Boris", "Sun Fire", 1, 3, 4, 2, -2, 1, 1 };
    o.title = "Killed by Ada", o.under = "Another ship in 3.", o.rules = "Box Forest: each against all, to 10";
    draw_others(&o, 1280, 720), assert(!says("Killed by Ada"));    /* he does not want to see it */
    o.shown = 1;
    draw_others(&o, 1280, 720), assert(says("Killed by Ada") && says("Nemesis") && says("12|") && says("34|") && says("bot") && says("1:35") && says("Another ship in 3.") && says("Box Forest: each against all, to 10") && !says("Red"));
    o.by_teams = 1, o.sum[0] = 12, o.sum[1] = 2;
    draw_others(&o, 1280, 720), assert(says("Red") && says("Blue") && !says("Gold") && says("Score"));
    o.by_teams = 0, o.together = 1;                      /* a mission has no score */
    draw_others(&o, 1280, 720), assert(says("Destroyed") && says("7|") && says("34|") && !says("Score") && !says("12|") && !says("Red"));
    for (int i = 0; i < 20000; i++) {
        const float *s = shape[i % 7];
        o = (OhbOthers){ .now = ANY(0, 100), .shown = i % 3 > 0, .by_teams = i % 2, .together = i % 4 == 2, .cockpit = i % 5 > 2, .time_left = (int)ANY(-1, 4000), .trouble = i % 11 ? NULL : "Nothing from the host for 9 seconds",
                         .typing = i % 4 ? NULL : "A line that goes on and on, as they do when one has all the time in the world and nobody shoots, but somebody always does",
                         .title = "Somebody's game", .under = i % 6 ? "Another ship in 1." : "", .rules = "Pariah: team against team, 20 minutes", .sum = { (int)ANY(-99, 99), 1, -2, 1000 } };
        o.tags = i % (OHB_TAGS + 1), o.newses = i % (OHB_NEWS + 1), o.ranks = i % (OHB_RANKS + 1);
        for (int k = 0; k < o.tags; k++) o.tag[k] = (OhbTag){ name[k], k & 3, k & 1, { ANY(0, 1) * s[0], ANY(0, 1) * s[1] }, ANY(0, 1) };
        for (int k = 0; k < o.newses; k++) o.news[k] = (OhbNews){ name[7 - k], k % 3, ANY(0, 1) };
        for (int k = 0; k < o.ranks; k++) o.rank[k] = (OhbRank){ name[k], "Silver Hornet", k & 3, (int)ANY(0, 200), (int)ANY(0, 200), (int)ANY(-200, 400), (int)ANY(-2, 1500), k == 2, k == 5 };
        draw_others(&o, s[0], s[1]);
    }
}

/* ---- a box of light ---- */
static int g_lines;
static void counts(void *x, const float *xy, int n, int closed, float width, OhbColor k) { line(x, xy, n, closed, width, k), g_lines++; }
static void hologram(void) {
    static const int side[6][4] = { { 0, 1, 3, 2 }, { 5, 4, 6, 7 }, { 4, 0, 2, 6 }, { 1, 5, 7, 3 }, { 2, 3, 7, 6 }, { 4, 5, 1, 0 } }, cut[6] = { 0, 1, 2, 0, 2, 3 };
    static const int16_t normal[6][3] = { { 0, 0, -32767 }, { 0, 0, 32767 }, { -32767, 0, 0 }, { 32767, 0, 0 }, { 0, 32767, 0 }, { 0, -32767, 0 } };
    OhbModelCorner corner[39] = { { { 0 }, 0, 0, { 0 }, 0 } };
    OhbHologram h;
    const OhbCanvas c = { NULL, 1280, 720, quad, poly, text, width, clip, picture, rows, counts };
    for (int s = 0; s < 6; s++) for (int k = 0; k < 6; k++) {
        const int at = side[s][cut[k]];
        OhbModelCorner *o = &corner[s * 6 + k];
        for (int a = 0; a < 3; a++) o->at[a] = at >> a & 1 ? 1.0f : -1.0f, o->normal[a] = normal[s][a];
    }
    assert(ohb_hologram_of(&h, corner, 39, 2) && h.facets == 12 && fabsf(h.radius - 2 * sqrtf(3)) < 1e-3f);   /* the thirteenth is no larger than a point */
    int edges = 0;
    for (int i = 0; i < h.facets; i++) for (int k = 0; k < 3; k++) edges += h.facet[i].edges >> k & 1;
    assert(edges == 24);                                 /* each of the box's twelve from both of its sides, and no diagonal */
    g_w = 1280, g_h = 720;
    for (int i = 0; i < 5000; i++) {
        g_shapes = g_lines = 0;
        ohb_hologram_draw(&h, &c, (OhbBox){ 700, 100, 400, 230 }, 30, ANY(-7, 7), ANY(-1.5f, 1.5f), OHB_PHOSPHOR);
        assert(g_lines >= 4 && g_lines <= 12 && (g_shapes - g_lines) % 2 == 0 && g_shapes - g_lines <= 6);   /* one to three of its sides */
    }
    g_lines = 0, ohb_hologram_draw(&h, &c, (OhbBox){ 700, 100, 400, 230 }, 30, 0, 0, OHB_PHOSPHOR), assert(g_lines == 4);
    ohb_hologram_free(&h), g_lines = 0, ohb_hologram_draw(&h, &c, (OhbBox){ 0, 0, 10, 10 }, 30, 0, 0, OHB_PHOSPHOR), assert(!g_lines);
    assert(!ohb_hologram_of(&h, corner, 2, 1));
}

int main(void) {
    static const float shape[][2] = { { 1280, 720 }, { 640, 480 }, { 3440, 1440 }, { 1024, 1280 }, { 320, 200 }, { 3840, 2160 }, { 800, 300 } };
    OhbDisplay d = { .hull = 1, .shield = 0.5f, .energy = 0.5f, .weapons = 0.5f, .turbo = 1, .weapon = "Viper missile", .left = 12, .goal = "Destroy Target", .goal_far = 315,
                     .goal_time = -1, .goal_text = "Locate and destroy the relay.", .goal_text_seen = 1, .goal_text_typed = 1 };
    draw(&d, 1280, 720), assert(says("Viper missile") && says("Hull") && says("Destroy Target") && says("315") && !g_columns);
    d.said = "Warning! Weapon energy low!", d.line = "Enemy Missile Lock", d.goal_time = 75, d.target = "Bunker", d.target_left = 0.4f;
    draw(&d, 1280, 720), assert(says("Warning!") && says("Enemy Missile Lock") && says("1:15") && says("Bunker"));

    /* The cockpit: its picture, the weapon's and E.V.E.'s; her words take the weapon's place for as long as she speaks. */
    d.cockpit = 1, d.weapon_number = 19, d.eve = ohb_eve_holds(-1, 1, 1, 0);
    assert(d.eve == 9 + 6 && ohb_eve_holds(0, 0, 0, 0) == 4 && ohb_eve_holds(1, 1, 1, 1) == 26 && ohb_eve_holds(-1, -1, 0, 0) == 0);
    draw(&d, 1280, 720), assert(says("Warning!") && !says("Viper missile") && says("Speed") && says("1:15") && g_picture[0] == OHB_PICTURE_COCKPIT);
    assert(g_pictures == 3 && g_picture[2] == OHB_PICTURE_EVE + d.eve);
    d.said = NULL;
    draw(&d, 1280, 720), assert(says("Viper missile") && says("12 left") && g_pictures == 4 && g_picture[3] == OHB_PICTURE_WEAPON + 19);
    d.left = -1, draw(&d, 1280, 720), assert(says("No limit"));
    for (int i = 0; i < 7; i++) {                        /* from edge to edge, whatever the shape; in a window like the picture nothing gives */
        draw(&d, shape[i][0], shape[i][1]);
        assert(g_columns == 81 && fabsf(g_column[0]) < 1 && fabsf(g_column[80] - shape[i][0]) < 1);
        if (i == 1) for (int k = 0; k <= 80; k++) assert(fabsf(g_column[k] - (float)k * 8) < 1);
    }
    for (int look = 1; look < 4; look++) d.look = look, draw(&d, 1280, 720), assert(g_pictures == 1 && g_picture[0] == OHB_PICTURE_COCKPIT + look && !says("Viper missile"));
    d.look = 0, d.lost = 1, draw(&d, 1280, 720), assert(!g_pictures && !says("Viper missile"));
    d.lost = 0, g_there = 0, draw(&d, 1280, 720), assert(says("Shield") && says("Viper missile"));   /* no pictures: the display in its place */
    g_there = 1;

    others(shape), hologram();

    /* Whatever the numbers are. */
    for (int i = 0; i < 20000; i++) {
        d = (OhbDisplay){ .hull = ANY(-0.2f, 1.2f), .shield = ANY(0, 1), .energy = ANY(0, 1), .weapons = ANY(0, 1), .turbo = ANY(0, 1), .weapon = "Mine", .left = (int)ANY(-1, 200),
                          .goal = i % 5 ? "Fly to Beacon" : NULL, .goal_far = (int)ANY(0, 900), .goal_way = ANY(-3.2f, 3.2f), .goal_time = (int)ANY(-1, 300), .goal_text = "Go.",
                          .goal_text_seen = ANY(-1, 2), .goal_text_typed = ANY(0, 2), .goal_in_view = i % 2, .cockpit = i % 3 != 0, .look = i % 7 ? 0 : i / 7 % 4, .throttle = ANY(0, 1),
                          .pitch = ANY(-1.6f, 1.6f), .bank = ANY(-3.2f, 3.2f), .eve = (int)ANY(0, 26.9f), .weapon_number = (int)ANY(0, 31), .flash = ANY(0, 1), .hit = ANY(-1, 1),
                          .locked = { ANY(0, 1) * shape[i % 7][0], ANY(0, 1) * shape[i % 7][1], ANY(-10, 3000) }, .goal_at = { ANY(0, 1) * shape[i % 7][0], ANY(0, 1) * shape[i % 7][1] } };
        draw(&d, shape[i % 7][0], shape[i % 7][1]);
    }
    printf("display: OK\n");
    return 0;
}
