/*
 * test_world.c - the engine's world (src/engine/world) with a map made up here:
 * heights, what stops a ship and how it slides, lamps, ground and boxes that
 * move, and the ship's flight.
 * No game files; ctest runs it (HELLBENDER_GEOMETRY_ONLY).
 */
#include "collide.h"
#include "lamps.h"
#include "quakes.h"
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

/* A ship that flies into a slope comes along on it, whichever way it flies and however long its steps are. It looks from its middle to its corners. Where
 * the slope rises by a cell's side in x and z together, one of those ways goes along with it: that crosses the ground nowhere near, and was
 * once taken for something in the way at once. The ship stayed where it was then, for good. */
static void slopes(void) {
    static OhbTerrain hill;
    const OhbSolids s = { ohb_heights(&hill), NULL, 0 };
    for (int rise = 0; rise <= 16; rise++) {             /* half units a cell in x; and in z what is left of 8 units */
        const double slope[2] = { rise / 16.0, (16 - rise) / 16.0 }, out = sqrt(1 + slope[0] * slope[0] + slope[1] * slope[1]);   /* its normal is (-slope, 1, -slope) / out */
        int stays = 0, slow = 0;
        for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) {
            const int far[2] = { x < 58 ? 0 : x > 70 ? 12 : x - 58, z < 58 ? 0 : z > 70 ? 12 : z - 58 };
            hill.ground[z][x].height = (int16_t)((rise * far[0] + (16 - rise) * far[1]) * 128);
        }
        for (int turn = 0; turn < 36; turn++) for (int down = 5; down < 60; down += 18) for (int steps = 20; steps <= 120; steps += 50) {
            const double a = turn * 3.14159265358979 / 18, d = down * 3.14159265358979 / 180, way[3] = { cos(d) * sin(a), -sin(d), cos(d) * cos(a) };
            const double into = (way[0] * slope[0] - way[1] + way[2] * slope[1]) / out, along = sqrt(1 - into * into);   /* how much of its way is into the slope, and along it */
            int32_t at[3] = { 512 * UNIT, 0, 512 * UNIT };
            if (into < 0.05 || along < 0.4) continue;
            at[1] = ohb_ground_at(&s.ground, at[0], at[2]) + 2 * UNIT;
            const int32_t first[3] = { at[0], at[1], at[2] };
            int still = 0;
            for (int i = 0; i < steps; i++) {            /* a second at 16 units */
                const int32_t was[3] = { at[0], at[1], at[2] };
                OhbHit hit;
                for (int k = 0; k < 3; k++) at[k] += (int32_t)(16 * way[k] * UNIT / steps);
                ohb_collide(trace, (void *)&s, at, was, &hit);
                still = memcmp(at, was, sizeof at) ? 0 : still + 1;
                if (still == 3) stays++;
            }
            const double x = (double)(at[0] - first[0]) / UNIT, y = (double)(at[1] - first[1]) / UNIT, z = (double)(at[2] - first[2]) / UNIT;
            if (sqrt(x * x + y * y + z * z) < 14 * along) slow++;
        }
        if (stays || slow) printf("a slope of %.1f and %.1f units a cell: %d ships stay, %d are slow\n", rise / 2.0, (16 - rise) / 2.0, stays, slow);
        CHECK(!stays && !slow);
    }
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

/* A wave; a door that a shot opens; a switch that opens another one, once, and shows it; a box that breaks; one for an objective. */
#define NAMES(up, down, top, shut) up "\n" down "\n" top "\n" shut "\nNULL\n"
#define NONE NAMES("NULL", "NULL", "NULL", "NULL")
static const char k_quakes[] =
    "-------- Ground Quake Count -------\r\n1\r\n"
    "------- Ground Quake Entry 1-------\n1\n5120,2560\n50,50,51,50,1\n-1,0,0,0\n0,65536,0,65536,0\n1,1,1,0\n" NONE "!--Additional quake info--\n0\n"
    "-------- Box Quake Count --------\n6\n"
    "-------- Box Quake Entry 1 --------\n1\n8960,2560\n60,61,1\n-1,0,0,0\n0,32768,65536,65536,0\n0,0,0,1,1\n" NAMES("UP.WAV", "DOWN.WAV", "OPEN.WAV", "SHUT.WAV")
    "!--Additional quake info--\n0\n@--Box quake switch info--\n0\nNULL\nNULL\n"
    "-------- Box Quake Entry 2 --------\n1\n5120,2560\n60,63,1\n-1,0,0,0\n1,65536,0,65536,0\n0,0,0,0,1\n" NONE
    "!--Additional quake info--\n44\n@--Box quake switch info--\n1\nON.RAW\nOFF.RAW\n"
    "-------- Box Quake Entry 3 --------\n1\n8960,2560\n60,65,1\n44,0,0,65536\n0,65536,0,65536,0\n2,0,0,0,4\n" NONE
    "-------- Box Quake Entry 4 --------\n1\n5120,2560\n60,67,1\n3,0,0,0\n0,65536,0,65536,0\n0,0,1,0,1\n" NONE
    "-------- Box Quake Entry 5 --------\n1\n8960,2560\n60,69,1\n9,0,0,0\n0,65536,0,65536,0\n2,0,0,0,2\n" NONE
    "-------- Box Quake Entry 6 --------\n1\n0,0\n60,71,2\n-1,0,0,0\n0,0,0,0,0\n0,0,1,0,1\n" NONE;
typedef struct { char said[64]; int lit[8], bursts; const OhbQuake *first; } Heard;
static void heard(void *who, const char *name, const int32_t at[3]) { (void)at, strncat(((Heard *)who)->said, name, 1); }
static void faces(void *who, OhbQuake *q, int on) { if (on >= 0) ((Heard *)who)->lit[q - ((Heard *)who)->first] = on + 1; }
static void burst(void *who, const int32_t at[3]) { (void)at, ((Heard *)who)->bursts++; }
static void quakes(void) {
    OhbQuakes q;
    Heard h = { "", { 0 }, 0, NULL };
    int which[2];
    const OhbQuakeHost host = { &h, heard, faces, burst };
    const OhbEarth e = ohb_earth(&g_t);
    const int32_t away[3] = { 0, 50 * UNIT, 0 };
    CHECK(ohb_quakes_read(&q, k_quakes) && q.grounds == 1 && q.boxes == 6);
    if (q.grounds != 1 || q.boxes != 6) return;
    h.first = q.box;
    CHECK(q.box[0].x == 61 && q.box[0].z == 60 && q.box[0].both && q.box[1].is_switch && !strcmp(q.box[1].face[1], "ON.RAW") && q.box[3].breaks);
    for (int i = 0; i < 5; i++) g_t.box[60][61 + 2 * i].bottom = 10 * 256, g_t.box[60][61 + 2 * i].top = 20 * 256;
    #define STEPS(n) for (int i = 0; i < (n); i++) ohb_quakes_step(&q, &e, (const int32_t (*)[3])away, 1, UNIT / 64, &host)
    #define TOP(x) g_t.box[60][x].top
    STEPS(1 + 32);                                       /* half way up, both corners, and nothing beside them */
    CHECK(near_to(g_t.ground[50][50].height, 15 * 256, 80) && g_t.ground[50][51].height == g_t.ground[50][50].height && g_t.ground[50][52].height == 10 * 256);
    STEPS(33);
    CHECK(near_to(g_t.ground[50][50].height, 20 * 256, 80));
    STEPS(64);
    CHECK(near_to(g_t.ground[50][50].height, 10 * 256, 80));
    CHECK(TOP(61) == 20 * 256 && !h.said[0]);
    /* The door: up in half a second, a second open, down in one, shut. */
    ohb_quakes_shot(&q, &e, (const int32_t[3]){ 490 * UNIT, 30 * UNIT, 481 * UNIT }, 0, &host, which);
    CHECK(which[0] == -1 && which[1] == -1);             /* above it */
    ohb_quakes_shot(&q, &e, (const int32_t[3]){ 490 * UNIT, 15 * UNIT, 481 * UNIT }, 0, &host, which);
    CHECK(which[0] == 0 && which[1] == -1 && q.box[0].state == OHB_QUAKE_WAITS);
    STEPS(1 + 16);                                       /* 15 units in 32 steps, of which the last does what is left */
    CHECK(near_to(TOP(61), 27 * 256 + 128, 130) && g_t.box[60][61].bottom == TOP(61) - 10 * 256 && !strcmp(h.said, "U"));
    STEPS(20);
    CHECK(TOP(61) == 35 * 256 && q.box[0].state == OHB_QUAKE_TOP && !strcmp(h.said, "UO"));
    STEPS(64 + 64 + 8);
    CHECK(TOP(61) == 20 * 256 && q.box[0].state == OHB_QUAKE_STILL && q.box[0].on && !strcmp(h.said, "UODS"));
    /* The switch stays where it is, and a second later the one with its number goes up for good. */
    ohb_quakes_shot(&q, &e, (const int32_t[3]){ 505 * UNIT, 15 * UNIT, 481 * UNIT }, 5, &host, which);
    CHECK(which[0] == 1);
    STEPS(4);
    CHECK(TOP(63) == 20 * 256 && q.box[2].state == OHB_QUAKE_WAITS && q.box[1].watches == 2 && h.lit[1] == 1);
    STEPS(64 + 70);
    CHECK(TOP(65) == 35 * 256 && !q.box[2].on && h.lit[1] == 2 && h.lit[2] == 2);
    /* Only the third weapon breaks the box. */
    ohb_quakes_shot(&q, &e, (const int32_t[3]){ 540 * UNIT, 15 * UNIT, 481 * UNIT }, 2, &host, which);
    CHECK(which[0] == -1 && !h.bursts);
    ohb_quakes_shot(&q, &e, (const int32_t[3]){ 540 * UNIT, 15 * UNIT, 481 * UNIT }, 3, &host, which);
    CHECK(which[0] == 3 && h.bursts == 1 && !TOP(67) && !g_t.box[60][67].bottom && !q.box[3].on);
    ohb_quakes_objective(&q, 8);
    CHECK(q.box[4].state == OHB_QUAKE_STILL);
    ohb_quakes_objective(&q, 9);
    STEPS(70);
    CHECK(TOP(69) == 35 * 256);
    /* A floor over a cave that breaks, where neither ground nor ceiling is: nothing is above then. */
    for (int k = 0; k < 4; k++) g_t.ground[60 + (k >> 1)][71 + (k & 1)].height = g_t.cave[60 + (k >> 1)][71 + (k & 1)].ceiling = 0, g_t.cave[60 + (k >> 1)][71 + (k & 1)].floor = -40 * 256;
    g_t.cave_box[60][71].bottom = -5 * 256, g_t.cave_box[60][71].top = 0;
    const OhbHeights heights = ohb_heights(&g_t);
    CHECK(ohb_above(&heights, 572 * UNIT, -10 * UNIT, 484 * UNIT) == -5 * UNIT);
    STEPS(1);
    ohb_quakes_shot(&q, &e, (const int32_t[3]){ 572 * UNIT, -5 * UNIT, 484 * UNIT }, 23, &host, which);
    CHECK(which[0] == 5 && h.bursts == 2 && g_t.cave_box[60][71].bottom == g_t.cave_box[60][71].top);
    CHECK(ohb_above(&heights, 572 * UNIT, -UNIT, 484 * UNIT) == OHB_OPEN);
    ohb_quakes_free(&q);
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
    heights(), hits(), slides(), slopes(), lamps(), quakes(), flight();
    puts(g_failed ? "world: FAILED" : "world: ok");
    return g_failed;
}
