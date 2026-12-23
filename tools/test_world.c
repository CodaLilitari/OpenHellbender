/*
 * test_world.c - the engine's world (src/engine/world) with a map made up here:
 * heights, what stops a ship and how it slides, lamps, and the ship's flight.
 * No game files; ctest runs it (HELLBENDER_GEOMETRY_ONLY).
 */
#include "collide.h"
#include "lamps.h"
#include "ship.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { UNIT = 0x10000 };
static int g_failed;
#define CHECK(what) do { if (!(what)) printf("line %d: %s\n", __LINE__, #what), g_failed = 1; } while (0)

static OhbTerrain g_t;
static void trace(void *ctx, const int32_t from[3], const int32_t to[3], uint32_t at, OhbHit *hit) { ohb_trace((const OhbSolids *)ctx, from, to, at, hit); }
static int near_to(int32_t a, int32_t b, int32_t by) { return abs(a - b) <= by; }

/* The ground 10 units high, with a hill of 30 at one corner; a box of 20 to 40
 * units in cell (20, 20); caves from -60 to -40, shut at one side of cell (40, 40). */
static void make(void) {
    for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) {
        g_t.ground[z][x].height = 10 * 256;
        g_t.cave[z][x].floor = -60 * 256, g_t.cave[z][x].ceiling = -40 * 256;
        g_t.cave_box[z][x].bottom = g_t.cave_box[z][x].top = -255 * 128;   /* none, as the files have it */
    }
    g_t.ground[10][10].height = 30 * 256;
    g_t.box[20][20].bottom = 5 * 256, g_t.box[20][20].top = 40 * 256;
    for (int z = 38; z < 44; z++) g_t.cave[z][40].floor = g_t.cave[z][40].ceiling = -50 * 256;
}

static void heights(void) {
    const OhbHeights h = ohb_heights(&g_t);
    CHECK(ohb_ground_at(&h, 4 * UNIT, 4 * UNIT) == 10 * UNIT);
    CHECK(ohb_ground_at(&h, 80 * UNIT, 80 * UNIT) == 30 * UNIT);
    CHECK(ohb_ground_at(&h, 84 * UNIT, 80 * UNIT) == 20 * UNIT);
    CHECK(ohb_ground_at(&h, (80 - 1024) * UNIT, (80 + 1024) * UNIT) == 30 * UNIT);   /* round the map */
    CHECK(ohb_below(&h, 164 * UNIT, 50 * UNIT, 164 * UNIT) == 40 * UNIT);
    CHECK(ohb_above(&h, 4 * UNIT, 50 * UNIT, 4 * UNIT) == OHB_OPEN);
    CHECK(ohb_floor_at(&h, 4 * UNIT, 4 * UNIT) == -60 * UNIT && ohb_ceiling_at(&h, 4 * UNIT, 4 * UNIT) == -40 * UNIT);
    CHECK(ohb_above(&h, 4 * UNIT, -50 * UNIT, 4 * UNIT) == -40 * UNIT);
}

/* From one place to another; what is hit first. */
static OhbHit shot(const OhbSolids *s, double x, double y, double z, double x1, double y1, double z1) {
    const int32_t from[3] = { (int32_t)(x * UNIT), (int32_t)(y * UNIT), (int32_t)(z * UNIT) }, to[3] = { (int32_t)(x1 * UNIT), (int32_t)(y1 * UNIT), (int32_t)(z1 * UNIT) };
    OhbHit hit;
    memset(&hit, 0, sizeof hit), hit.when = UNIT;
    ohb_trace(s, from, to, OHB_SOLID_ALL, &hit);
    return hit;
}
static void hits(void) {
    OhbObstacle house = { { 300 * UNIT, 10 * UNIT, 300 * UNIT }, { { 0 } }, { -3 * UNIT, 0, -2 * UNIT }, { 3 * UNIT, 12 * UNIT, 2 * UNIT }, 13 * UNIT };
    const OhbSolids s = { ohb_heights(&g_t), &house, 1 };
    OhbHit h = shot(&s, 4, 12, 3, 4, 8, 3);
    CHECK(h.hit && h.what == OHB_HIT_GROUND && h.when == UNIT / 2 && h.at[1] == 10 * UNIT && h.normal[1] == 65535);
    h = shot(&s, 159, 30, 164, 161, 30, 164);
    CHECK(h.hit && h.what == OHB_HIT_BOX && h.side == 3 && h.at[0] == 160 * UNIT && h.normal[0] == -65535 && h.cell[0] == 20 && h.cell[1] == 20);
    h = shot(&s, 164, 41, 164, 164, 39, 164);
    CHECK(h.hit && h.what == OHB_HIT_BOX && h.side == 4 && h.at[1] == 40 * UNIT);
    h = shot(&s, 4, -41, 3, 4, -39, 3);
    CHECK(h.hit && h.what == OHB_HIT_CEILING && h.normal[1] == -65535);
    h = shot(&s, 4, -59, 3, 4, -61, 3);
    CHECK(h.hit && h.what == OHB_HIT_FLOOR);
    h = shot(&s, 317, -50, 324, 319, -50, 324);          /* two units before the side that is shut */
    CHECK(h.hit && h.what == OHB_HIT_CAVE_BOX && near_to(h.at[0], 318 * UNIT, 2));
    CHECK(!shot(&s, 4, 30, 4, 7, 29, 6).hit);
    /* A house that is turned a quarter: its long side goes along z. */
    ohb_ship_axes(house.axis, (const int32_t[3]){ 0, 0, 0x4000 });
    h = shot(&s, 297, 15, 300, 299, 15, 300);
    CHECK(h.hit && h.what == OHB_HIT_THING && near_to(h.at[0], 298 * UNIT, 16) && h.normal[0] < -65000);
    CHECK(!shot(&s, 297, 15, 304, 299, 15, 304).hit);
}

static void slides(void) {
    OhbSolids s = { ohb_heights(&g_t), NULL, 0 };
    OhbHit hit;
    /* Down onto the ground, askew: it goes on along it, a unit up. */
    int32_t was[3] = { 4 * UNIT, 11 * UNIT + UNIT / 4, 3 * UNIT }, at[3] = { 4 * UNIT + UNIT / 4, 11 * UNIT - UNIT / 4, 3 * UNIT };
    CHECK(ohb_collide(trace, &s, at, was, &hit));
    CHECK(near_to(at[1], 11 * UNIT, UNIT / 50) && at[1] >= 11 * UNIT - 1 && near_to(at[0], 4 * UNIT + UNIT / 4, 4));
    /* Into the box's side: a unit from it. */
    int32_t was2[3] = { 158 * UNIT + UNIT / 2, 30 * UNIT, 164 * UNIT }, at2[3] = { 159 * UNIT + UNIT / 2, 30 * UNIT, 164 * UNIT + UNIT / 2 };
    CHECK(ohb_collide(trace, &s, at2, was2, &hit));
    CHECK(near_to(at2[0], 159 * UNIT, UNIT / 50) && near_to(at2[2], 164 * UNIT + UNIT / 2, 4));
    /* Nothing in the way: just there. */
    int32_t was3[3] = { 40 * UNIT, 60 * UNIT, 40 * UNIT }, at3[3] = { 40 * UNIT, 60 * UNIT, 41 * UNIT };
    CHECK(!ohb_collide(trace, &s, at3, was3, &hit) && at3[2] == 41 * UNIT);
}

static void lamps(void) {
    static char name[2][16] = { "GRASS.RAW", "LAMP.RAW" };
    OhbLampKind kind = { { "lamp.raw", "dark.raw", "broken.raw" }, 4 * UNIT, UNIT, 2 * UNIT, UNIT, OHB_SHINES_AHEAD | OHB_SHINES_NEAR, 1, 0, 1 };
    OhbLamp lamp = { 0, 5, 5, OHB_HIT_CEILING, 0, { 44 * UNIT, -40 * UNIT, 44 * UNIT }, { 0, -1, 0 }, 1, 0, OHB_LAMP_ON };
    OhbLamps l = { &kind, &lamp, 1, 1 };
    (void)name;
    CHECK(ohb_lamps_light(&l, (const int32_t[3]){ 44 * UNIT, -60 * UNIT, 44 * UNIT }) == 0xFFFF);       /* straight below */
    CHECK(ohb_lamps_light(&l, (const int32_t[3]){ 64 * UNIT + UNIT, -60 * UNIT, 44 * UNIT }) == 0);     /* past 45 degrees */
    CHECK(ohb_lamps_light(&l, (const int32_t[3]){ 50 * UNIT, -40 * UNIT, 44 * UNIT }) == 0xFFFF);       /* beside it */
    CHECK(ohb_lamps_light(&l, (const int32_t[3]){ 44 * UNIT, -73 * UNIT, 44 * UNIT }) == 0);            /* too far */
    const int32_t here[3] = { 44 * UNIT, -50 * UNIT, 44 * UNIT }, away[3] = { 544 * UNIT, -50 * UNIT, 44 * UNIT };
    for (int i = 0; i < 40; i++) ohb_lamps_step(&l, here, UNIT / 20);
    CHECK(lamp.state == OHB_LAMP_ON);
    ohb_lamps_step(&l, here, UNIT / 20);
    CHECK(lamp.state == OHB_LAMP_OFF && !ohb_lamps_light(&l, here));
    for (int i = 0; i < 100; i++) ohb_lamps_step(&l, away, UNIT / 20);
    CHECK(lamp.state == OHB_LAMP_OFF);
    for (int i = 0; i < 21; i++) ohb_lamps_step(&l, here, UNIT / 20);
    CHECK(lamp.state == OHB_LAMP_ON);
}

static void flight(void) {
    OhbShip s;
    OhbControls c = { { 0 }, 0, 0, 0, 1, 0, 1, 1 };
    ohb_ship_place(&s, (const int32_t[3]){ 0, 50 * UNIT, 0 }, (const int32_t[3]){ 0, 0, 0 });
    for (int i = 0; i < 120; i++) ohb_ship_step(&s, &c, UNIT / 60);
    CHECK(near_to(s.throttle, UNIT, 1) && near_to(s.speed[2], 16 * UNIT, UNIT / 8) && s.at[2] > 20 * UNIT && !s.at[0]);   /* 16 units a second at the most */
    c.turn = UNIT;
    for (int i = 0; i < 60; i++) ohb_ship_step(&s, &c, UNIT / 60);
    CHECK(s.at[0] > 0 && s.angle[1]);                    /* to the right, banked */
    c.turn = 0, c.faster = 0, c.slower = 1;
    for (int i = 0; i < 300; i++) ohb_ship_step(&s, &c, UNIT / 60);
    CHECK(!s.throttle && abs(s.speed[2]) < UNIT / 100);
    CHECK(ohb_key_way(0, 1, UNIT / 2) == UNIT && ohb_key_way(UNIT, 0, UNIT / 4) == 0);
}

int main(void) {
    make();
    heights(), hits(), slides(), lamps(), flight();
    puts(g_failed ? "world: FAILED" : "world: ok");
    return g_failed;
}
