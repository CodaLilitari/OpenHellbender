/*
 * test_display.c - what one reads in flight (src/engine/ui/display.c and
 * cockpit.c) on a canvas that only looks at what it is asked for: in windows of
 * every shape, with every reading there can be. No game files, no SDL.
 */
#undef NDEBUG                                            /* a release build must not leave the tests out */
#include "cockpit.h"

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

    /* Whatever the numbers are. */
    unsigned r = 1;
    #define ANY(least, most) ((least) + (float)((r = r * 1103515245u + 12345u) >> 16 & 0x7FFF) / 32767.0f * ((most) - (least)))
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
