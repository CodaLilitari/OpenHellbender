/*
 * test_things.c - what the things of a mission do (src/engine/battle/doings.h) in a
 * world made up here: a fighter that comes, shoots and flies off, guns that turn,
 * things on paths, one that rises and one that falls, mines left in his way, a
 * swarm that finds its way through a cave, and what of all that is near enough.
 * No game files; ctest runs it (HELLBENDER_GEOMETRY_ONLY).
 */
#include "flight.h"
#include "../math/way.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { UNIT = 0x10000, STEP = UNIT / 60, MANY = 4 };
static int g_failed;
#define CHECK(what) do { if (!(what)) printf("line %d: %s\n", __LINE__, #what), g_failed = 1; } while (0)

static OhbWorld g_w;
static OhbScene g_s;
static OhbFlight g_f;
static OhbThingType g_type[MANY];
static OhbThing g_thing[MANY];
static OhbActor *thing(int i) { return &g_s.battle.actors.actor[i]; }

static void make(void) {
    OhbShape *s = g_w.shape = calloc(1, sizeof *s);
    strcpy(s->name, "cube.bin");
    s->model.point = malloc(8 * sizeof *s->model.point), s->model.points = 8, s->model.divisor = UNIT, s->model.frames = 1;
    for (int i = 0; i < 8; i++) for (int a = 0; a < 3; a++) s->model.point[i][a] = i >> a & 1 ? UNIT : -UNIT;
    g_w.shapes = 1;
}
/* Level ground at 10 units and solid rock under it; nothing on it. */
static void clear(void) {
    for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) {
        g_w.terrain.ground[z][x].height = 10 * 256;
        g_w.terrain.cave[z][x].floor = g_w.terrain.cave[z][x].ceiling = -60 * 256;
        g_w.terrain.cave_box[z][x].bottom = g_w.terrain.cave_box[z][x].top = -255 * 128;
        g_w.terrain.box[z][x].bottom = g_w.terrain.box[z][x].top = 0;
    }
    memset(g_type, 0, sizeof g_type), memset(g_thing, 0, sizeof g_thing), memset(g_w.path, 0, sizeof g_w.path);
    g_w.things = (OhbThings){ g_type, g_thing, 0, 0 };
    g_w.file.clouds = 400;                               /* 200 units */
}
/* Another one, of a kind, at a place in units, looking some way in 1/65536 of a turn. */
static OhbThingType *add(int kind, int x, int y, int z, int32_t heading) {
    const int n = g_w.things.things++;
    OhbThingType *t = &g_type[n];
    g_w.things.types = n + 1;
    strcpy(t->model, "cube.bin"), strcpy(t->ruin, "cube.bin"), strcpy(t->sound[0], "shot.wav");
    t->kind = kind, t->path = -1, t->damage[0] = t->damage[1] = t->damage[2] = UNIT, t->radius = UNIT;
    t->a[0] = 12 * UNIT, t->a[1] = UNIT / 2, t->a[2] = UNIT / 4, t->a[3] = UNIT / 32, t->a[4] = 5;   /* speed, turn, time between shots, damage, weapon */
    t->attack[0] = 40, t->attack[1] = 12, t->second_weapon[3] = 60 * UNIT;
    g_thing[n] = (OhbThing){ n, 10 * UNIT, { x * UNIT, y * UNIT, z * UNIT }, { 0, 0, heading } };
    return t;
}
static void begin(void) {
    ohb_scene_end(&g_s);
    CHECK(ohb_flight_begin(&g_f, &g_w, &g_s, 1, NULL));        /* he is 26 units up, at 0 and 0, and looks along z */
}
static void step(void) {
    OhbControls c;
    memset(&c, 0, sizeof c), c.boost = 1, c.level = 1;
    ohb_flight_step(&g_f, &c, &(OhbTriggers){ 0 }, STEP);
}
static void fly(double seconds) { for (int i = 0; i < (int)(seconds * 60); i++) step(); }
static double away(int i) { return ohb_far(thing(i)->at, g_f.ship.at) / 65536.0; }
static int theirs(void) {
    int n = 0;
    for (int i = 0; i < OHB_SHOTS; i++) n += g_s.battle.shot[i].speed && g_s.battle.shot[i].owner;
    return n;
}

/* It comes, shoots, hits him, flies past and comes back; far away it stands still. */
static void fighter(void) {
    int shots = 0, came = 0, left = 0, back = 0;
    clear(), add(53, 5, 30, 70, 0x8000), add(53, 0, 30, 200, 0x8000), begin();
    CHECK(thing(0)->near && !thing(1)->near);
    for (int i = 0; i < 60 * 60; i++) {
        step(), shots += theirs() > 0, g_s.battle.arms.hull = UNIT;
        if (away(0) < 14) came = 1;
        if (came && away(0) > 30) left = 1;
        if (left && away(0) < 14) back = 1;
        CHECK(thing(0)->at[1] > 11 * UNIT);              /* not into the ground */
    }
    CHECK(shots > 60 && came && left && back);
    CHECK(thing(1)->at[2] == 200 * UNIT);
    CHECK(g_s.battle.arms.shield < UNIT / 2);            /* it has hit him */
    thing(0)->state = OHB_STATE_FALLS;
    for (int i = 0; i < 60 * 60 && thing(0)->toughness > 0; i++) step();
    CHECK(thing(0)->toughness <= 0 && thing(0)->at[1] < 12 * UNIT);
}
/* A gun turns round to him; one that only nods stays as it was turned; one on top of something turns alone. */
static void guns(void) {
    clear(), add(10, 0, 20, 40, 0), add(11, 0, 12, -40, 0), add(14, 40, 12, 0, 0), add(1, -30, 12, 0, 0);
    for (int i = 0; i < MANY; i++) g_type[i].a[1] = 2 * UNIT, g_type[i].a[0] = 0;
    begin(), fly(8);
    CHECK(abs(((thing(0)->angle[2] - 0x8000) & 0xFFFF) - 0) < 0x400 || abs(((thing(0)->angle[2] - 0x8000) & 0xFFFF) - 0x10000) < 0x400);
    CHECK(thing(1)->angle[2] == 0 && thing(1)->angle[0] < -0x600);
    CHECK(thing(2)->angle[2] == 0 && abs(thing(2)->lead[2] - 0xC000) < 0x400);
    CHECK(abs(thing(3)->angle[2] - 0x4000) < 0x400 && thing(3)->angle[0] < -0x600);
    CHECK(theirs() > 0 && g_s.battle.arms.shield < UNIT / 2);
}
static void path(int n, int round, const int16_t at[][3], int points) {
    g_w.path[n].points = points, g_w.path[n].round = round;
    for (int i = 0; i < points; i++) for (int a = 0; a < 3; a++) g_w.path[n].point[i][a] = at[i][a] * UNIT;
}
/* On the ground from corner to corner; through the air, and then it is gone; up, over, down, up, and gone too. */
static void paths(void) {
    static const int16_t square[4][3] = { { 20, 10, 20 }, { 50, 10, 20 }, { 50, 10, 50 }, { 20, 10, 50 } }, line[3][3] = { { -40, 40, 0 }, { -40, 40, 40 }, { -10, 40, 60 } };
    clear(), path(0, 1, square, 4), path(1, 0, line, 3);
    add(47, 22, 10, 22, 0)->path = 0, add(62, -22, 10, 22, 0)->path = 0, add(50, -40, 38, -10, 0)->path = 1, add(52, -40, 12, -10, 0)->path = 1;
    g_type[0].origin[1] = UNIT, g_type[2].a[1] = g_type[3].a[1] = UNIT, g_type[0].a[1] = g_type[1].a[1] = 3 * UNIT;
    begin();
    int corners = 0, was = -1, off = 0, said = 0, rose = 0, landed = 0;
    for (int i = 0; i < 60 * 60; i++) {
        step();
        if (thing(0)->state == 3 && thing(0)->point != was) corners++, was = thing(0)->point;
        off += thing(0)->state == 3 && thing(0)->at[1] != 11 * UNIT;
        rose |= thing(3)->at[1] > 25 * UNIT, landed |= rose && thing(3)->state == 2000;
        said |= thing(2)->toughness <= 0;
    }
    CHECK(corners >= 6 && off <= 1 && said);             /* it begins on a point of the path */
    CHECK(thing(1)->state == 3 && abs(thing(1)->angle[0]) < 64 && abs(thing(1)->angle[1]) < 64);   /* a tank on level ground */
    CHECK(rose && landed && thing(3)->toughness <= 0 && g_s.battle.failed);
}
static void up_and_down(void) {
    clear(), add(17, 0, 12, 30, 0), add(18, 30, 12, 0, 0), add(26, -30, 30, 0, 0), begin();
    int blasts = 0, high = 0, low = 1000 * UNIT, most = 0;
    for (int i = 0; i < 60 * 100; i++) {
        step(), blasts += thing(1)->state == 0;
        if (thing(1)->at[1] > high) high = thing(1)->at[1];
        if (thing(2)->at[1] < low) low = thing(2)->at[1];
        if (thing(2)->at[1] > most) most = thing(2)->at[1];
    }
    CHECK(thing(0)->toughness <= 0 && thing(0)->at[1] > 399 * UNIT);
    CHECK(blasts > 10 && high > 100 * UNIT && thing(1)->toughness == 10 * UNIT);
    CHECK(low > 29 * UNIT && low < 30 * UNIT && most > 30 * UNIT && most < 31 * UNIT);
}
/* A mine in his way; one that is after him from the side; and one that hides from a missile. */
static void others(void) {
    int laid = 0, hid = 0, shown = 0;
    clear(), add(55, 6, 30, 40, 0x8000), begin();
    for (int i = 0; i < 60 * 90; i++) {
        step(), g_s.battle.arms.hull = UNIT;
        for (int k = 0; k < OHB_MINES; k++) laid += g_s.laid[k].on;
    }
    CHECK(laid > 60);
    clear(), add(56, 6, 60, 70, 0x8000), add(54, -20, 40, 50, 0x8000), begin();
    int shots = 0;
    for (int i = 0; i < 60 * 60; i++) step(), shots += theirs() > 0, g_s.battle.arms.hull = UNIT;
    CHECK(shots > 30);
    clear(), add(0, 0, 12, 90, 0), add(64, 0, 40, 60, 0), begin(), step();
    const int32_t at[3] = { 0, 40 * UNIT, -60 * UNIT }, angle[3] = { 0, 0, 0 };
    ohb_missile(&g_s.battle, at, angle, 0, 0, UNIT, 1, UNIT, OHB_ARM_VIPER, 0);   /* one of theirs is no reason */
    fly(3);
    CHECK(!thing(1)->hidden);
    ohb_missile(&g_s.battle, at, angle, 1, 0, UNIT, 0, UNIT, OHB_ARM_VIPER, 0)->life = 100 * UNIT;
    for (int i = 0; i < 60 * 9; i++) step(), hid += thing(1)->hidden, shown += hid && !thing(1)->hidden;
    CHECK(hid >= 178 && hid <= 182 && shown);            /* the missile has lost it, and three seconds later it is there again */
    CHECK(g_s.missile[1].target == -1);
}
/* Caves round a corner: a way from one end to the other; with what is above ground out of it all. */
static void swarm(void) {
    clear();
    for (int z = 0; z <= 9; z++) for (int x = 0; x <= 9; x++) if ((x >= 2 && x <= 4) || (z >= 7 && z <= 9 && x >= 2)) {
        g_w.terrain.cave[z][x].floor = -50 * 256, g_w.terrain.cave[z][x].ceiling = -20 * 256;
    }
    add(60, 24, -35, 8, 0), add(53, 60, 40, 60, 0), begin();
    g_type[0].a[1] = UNIT;
    const int32_t here[3] = { 68 * UNIT, -35 * UNIT, 66 * UNIT }, ahead[3] = { 0, 0, 0x4000 };
    ohb_ship_place(&g_f.ship, here, ahead), g_f.last = g_f.ship;
    step(), step();
    CHECK(thing(0)->near && !thing(1)->near && !g_s.sight.ground);
    CHECK(g_s.cells[8][8] == 5 && g_s.cells[4][3] == 5 && g_s.cells[4][8] <= 1 && g_s.cells[40][40] == 0);
    /* At first it stays when it is within 64 units, and comes eight nearer whenever it has not hurt him for three seconds. */
    const double far = away(0);
    double last = far;
    int states = 0, round = 0;
    for (int i = 0; i < 60 * 90 && last > 20; i++) {
        step(), g_s.battle.arms.hull = UNIT, last = away(0);
        states |= thing(0)->state == 2007 ? 1 : thing(0)->state == 2014 ? 2 : 0, round |= thing(0)->at[0] < 44 * UNIT && thing(0)->at[2] > 46 * UNIT;
        ohb_ship_place(&g_f.ship, here, ahead), g_f.last = g_f.ship;
    }
    CHECK(far > 60 && last <= 20 && states == 3 && round);
    /* It does not find one whom it cannot see. */
    begin(), ohb_ship_place(&g_f.ship, here, ahead), g_f.last = g_f.ship, step();
    for (int i = 0; i < 300; i++) {
        OhbControls c;
        memset(&c, 0, sizeof c), c.boost = 1;
        g_s.battle.arms.energy = UNIT, ohb_flight_step(&g_f, &c, &(OhbTriggers){ .cloak = 1 }, STEP);
        ohb_ship_place(&g_f.ship, here, ahead), g_f.last = g_f.ship;
    }
    CHECK(thing(0)->state == 2006);
}

int main(void) {
    make();
    fighter(), guns(), paths(), up_and_down(), others(), swarm();
    ohb_scene_end(&g_s), free(g_w.shape->model.point), free(g_w.shape);
    puts(g_failed ? "things: FAILED" : "things: ok");
    return g_failed;
}
