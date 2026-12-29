/*
 * test_ways.c - a hall underground, what opens it, a flight of its own
 * and the decisions of a pilot. No game files.
 */
#include "bot.h"
#include "world_made_up.h"

#include <stdio.h>

enum { UNIT = 0x10000, TILE = 8 * UNIT, ROW = 12 };
#define HERE(x, y) { (x) * TILE + TILE / 2, (y) * UNIT, ROW * TILE + TILE / 2 }
#define CHECK(what) do { if (!(what)) { fprintf(stderr, "line %d: %s\n", __LINE__, #what); exit(1); } } while (0)

static OhbWorld w;
static OhbScene s;
static OhbFlight f;
static const int32_t from[3] = HERE(3, -25), to[3] = HERE(12, -25);
static const OhbBlock empty = { .bottom = -255 * 128, .top = -255 * 128 };
static const OhbBlock wall = { .bottom = -40 * 256, .top = -10 * 256 };

/* No way round either end. A continuous ceiling keeps out the sky. */
static void hall(void) {
    ohb_made_up(&w);
    for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) {
        w.terrain.ground[z][x].height = 256, w.terrain.box[z][x] = empty;
        w.terrain.cave[z][x].floor = wall.bottom, w.terrain.cave[z][x].ceiling = wall.top;
        w.terrain.cave_box[z][x] = z == ROW && x >= 2 && x <= 14 ? empty : wall;
    }
}
static void passage(void) {
    hall();
    const OhbHeights h = ohb_heights(&w.terrain);
    OhbWays *ways = ohb_ways_new();
    OhbWay way;
    CHECK(ways);
    ohb_ways_look(ways, &h, &w.quakes, 0);
    CHECK(ohb_ways_find(ways, &h, &w.quakes, from, to, &way));
    CHECK(way.far == 72 && way.door.cell < 0 && way.points && !memcmp(to, way.point[way.points - 1], sizeof to));
    CHECK(ohb_ways_sees(&h, from, to));
    /* The ship is two units high. A sixteenth to spare is enough. */
    OhbBlock *b = &w.terrain.cave_box[ROW][7];
    *b = wall, b->bottom += 2 * 256 + 16;
    ohb_ways_look(ways, &h, &w.quakes, 60);
    CHECK(ohb_ways_find(ways, &h, &w.quakes, from, to, &way));
    CHECK(!ohb_ways_sees(&h, from, to));
    b->bottom -= 32;
    ohb_ways_look(ways, &h, &w.quakes, 120);
    CHECK(!ohb_ways_find(ways, &h, &w.quakes, from, to, &way));

    /* The two worlds meet only where there is no ground and no ceiling. */
    const int32_t sky[3] = HERE(3, 30);
    CHECK(!ohb_ways_find(ways, &h, &w.quakes, sky, from, &way));
    for (int z = ROW; z <= ROW + 1; z++) for (int x = 3; x <= 4; x++)
        w.terrain.ground[z][x].height = w.terrain.cave[z][x].ceiling = 0;
    ohb_ways_look(ways, &h, &w.quakes, 180);
    CHECK(ohb_ways_find(ways, &h, &w.quakes, sky, from, &way));
    CHECK(ohb_ways_find(ways, &h, &w.quakes, from, sky, &way));
    ohb_ways_end(ways), ohb_world_free(&w);
}

/* The centre of the checkpoint is behind the wall. Its near edge
 * is half a unit inside a room on this side, on the lower floor. */
static void checkpoint(void) {
    hall();
    OhbWays *ways = ohb_ways_new();
    const OhbHeights h = ohb_heights(&w.terrain);
    OhbWay way;
    CHECK(ways);
    w.terrain.cave_box[ROW][8] = wall;
    w.terrain.cave_box[ROW][7] = (OhbBlock){ .bottom = -20 * 256, .top = -10 * 256 };
    ohb_ways_look(ways, &h, &w.quakes, 0);
    CHECK(!ohb_ways_find(ways, &h, &w.quakes, from, to, &way));
    CHECK(ohb_ways_checkpoint(ways, &h, &w.quakes, from, to, &way) && way.points && way.door.cell < 0);
    const int32_t *at = way.point[way.points - 1];
    CHECK(at[0] < 8 * TILE && to[0] - at[0] < 40 * UNIT && at[1] < -21 * UNIT && at[2] == to[2]);
    w.terrain.cave_box[ROW][7] = wall;
    ohb_ways_look(ways, &h, &w.quakes, 60);
    CHECK(!ohb_ways_checkpoint(ways, &h, &w.quakes, from, to, &way));
    ohb_ways_end(ways), ohb_world_free(&w);
}

/* Each table can trigger the other by number. Behind the first
 * relay the signal also comes back on itself. With no input the
 * cycle must keep the door shut. */
static void relays(void) {
    hall();
    OhbWays *ways = ohb_ways_new();
    const OhbHeights h = ohb_heights(&w.terrain);
    OhbQuake boxes[] = {
        { .x = 5, .z = ROW, .layer = 2, .by = OHB_BY_A_SHOT, .whom = { -1 }, .number = 10 },
        { .x = 7, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_NUMBER, .whom = { 16 },
          .bottom_now = -40 * 256, .top_now = -10 * 256, .low = -70 * 256, .high = -10 * 256 }
    };
    OhbQuake chain[7];
    for (int i = 0; i < 7; i++) chain[i] = (OhbQuake){ .layer = OHB_QUAKE_FLOOR, .on = 1, .by = OHB_BY_A_NUMBER,
                                                       .whom = { 10 + i }, .number = i < 6 ? 11 + i : 11 };
    OhbQuakes q = { .box = boxes, .boxes = 2, .ground = chain, .grounds = 7 };
    OhbWay way, there;
    int32_t at[3], target[3] = HERE(5, -25);
    CHECK(ways);
    w.terrain.cave_box[ROW][5] = (OhbBlock){ .bottom = -27 * 256, .top = -23 * 256 };
    w.terrain.cave_box[ROW][7] = wall;
    ohb_ways_look(ways, &h, &q, 0);
    CHECK(!ohb_ways_find(ways, &h, &q, from, to, &way));
    boxes[0].on = 1;
    ohb_ways_look(ways, &h, &q, 60);
    CHECK(ohb_ways_find(ways, &h, &q, from, to, &way) && way.door.cell == ROW * OHB_CELLS + 7);
    CHECK(ohb_ways_open(ways, &h, &q, &way.door, from, at, &there) == 2 && !memcmp(at, target, sizeof target));
    chain[3].on = 0;
    ohb_ways_look(ways, &h, &q, 120);
    CHECK(!ohb_ways_find(ways, &h, &q, from, to, &way));
    ohb_ways_end(ways), ohb_world_free(&w);
}

static void face(void *who, OhbQuake *box, int on) { (void)who, (void)box, (void)on; }
static void gate(void) {
    const OhbQuakeHost host = { .face = face };
    hall();
    OhbWays *ways = ohb_ways_new();
    OhbWay way, there;
    const OhbHeights h = ohb_heights(&w.terrain);
    const OhbEarth e = ohb_earth(&w.terrain);
    OhbQuake boxes[] = {
        { .x = 5, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_SHOT, .whom = { -1 }, .number = 41,
          .bottom_now = -27 * 256, .top_now = -23 * 256, .is_switch = 1, .watches = -1 },
        { .x = 7, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_NUMBER, .whom = { 41 }, .often = OHB_ONCE,
          .bottom_now = -40 * 256, .top_now = -10 * 256, .low = -70 * 256, .high = -10 * 256, .down_first = 1, .down = UNIT }
    };
    /* It makes a noise in the same cell, but it does not move the floor. */
    OhbQuake sound = { .x = 7, .x1 = 7, .z = ROW, .z1 = ROW, .layer = OHB_QUAKE_FLOOR, .on = 1, .state = OHB_QUAKE_DOWN, .often = OHB_FOR_EVER };
    OhbQuakes q = { .box = boxes, .boxes = 2, .ground = &sound, .grounds = 1 };
    int32_t at[3], target[3] = HERE(5, -25);
    int hit[2];
    CHECK(ways);
    w.terrain.cave_box[ROW][5] = (OhbBlock){ .bottom = -27 * 256, .top = -23 * 256 };
    w.terrain.cave_box[ROW][7] = wall;
    ohb_ways_look(ways, &h, &q, 0);
    CHECK(ohb_ways_find(ways, &h, &q, from, to, &way));
    CHECK(way.door.cell == ROW * OHB_CELLS + 7 && ohb_ways_shut(ways, &h, &q, &way.door));
    CHECK(ohb_ways_open(ways, &h, &q, &way.door, from, at, &there) == 2 && !memcmp(at, target, sizeof target));
    ohb_quakes_shot(&q, &e, at, OHB_ARM_VALKYRIE, &host, hit);
    CHECK(hit[0] == 0 && hit[1] < 0);
    ohb_quakes_step(&q, &e, NULL, 0, UNIT / 60, &host);
    /* The button goes away before a one-use door finishes moving. */
    boxes[0].on = 0;
    ohb_ways_look(ways, &h, &q, 60);
    CHECK(ohb_ways_find(ways, &h, &q, from, to, &way) && way.door.cell == ROW * OHB_CELLS + 7);
    CHECK(ohb_ways_open(ways, &h, &q, &way.door, from, at, &there) == 0);
    for (int i = 0; i < 70; i++) ohb_quakes_step(&q, &e, NULL, 0, UNIT / 60, &host);
    CHECK(!ohb_ways_shut(ways, &h, &q, &way.door));
    ohb_ways_look(ways, &h, &q, 132);
    CHECK(ohb_ways_find(ways, &h, &q, from, to, &way) && way.door.cell < 0);
    ohb_ways_end(ways), ohb_world_free(&w);
}

/* The switch is directly overhead. A level shot from the upper gallery
 * would be easier, but the pilot below has only one exit, the closed door. */
static void overhead(void) {
    hall();
    const OhbHeights h = ohb_heights(&w.terrain);
    OhbWays *ways = ohb_ways_new();
    OhbWay way, there;
    const int32_t below[3] = HERE(3, -32), outside[3] = HERE(1, -32), target[3] = HERE(3, -25), gallery[3] = HERE(4, -21);
    const int32_t approach[3] = { below[0], -38 * UNIT, below[2] + 2 * TILE };
    OhbQuake boxes[] = {
        { .x = 3, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_SHOT, .whom = { -1 }, .number = 41,
          .bottom_now = -27 * 256, .top_now = -23 * 256 },
        { .x = 2, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_NUMBER, .whom = { 41 }, .often = OHB_ONCE,
          .bottom_now = -40 * 256, .top_now = -10 * 256, .low = -70 * 256, .high = -10 * 256, .down_first = 1, .down = UNIT }
    };
    const OhbQuakes q = { .box = boxes, .boxes = 2 };
    int32_t at[3];
    CHECK(ways);
    w.terrain.cave_box[ROW][1] = empty;
    w.terrain.cave_box[ROW][2] = wall;
    w.terrain.cave_box[ROW][3] = (OhbBlock){ .bottom = -27 * 256, .top = -23 * 256 };
    w.terrain.cave_box[ROW][4] = (OhbBlock){ .bottom = wall.bottom, .top = -23 * 256 };
    w.terrain.cave_box[ROW + 1][3] = w.terrain.cave_box[ROW + 2][3] = (OhbBlock){ .bottom = -36 * 256, .top = wall.top };
    ohb_ways_look(ways, &h, &q, 0);
    CHECK(ohb_ways_sees(&h, below, target) && ohb_ways_sees(&h, gallery, target));
    CHECK(!ohb_ways_find(ways, &h, &q, below, gallery, &way) || way.door.cell == ROW * OHB_CELLS + 2);
    /* Under the ledge the shot is still blocked. First get to the
     * foot of the switch, without crossing the door it controls. */
    CHECK(!ohb_ways_sees(&h, approach, target));
    CHECK(ohb_ways_find(ways, &h, &q, approach, outside, &way));
    CHECK(ohb_ways_open(ways, &h, &q, &way.door, approach, at, &there) == 1);
    CHECK(there.door.cell < 0 && there.points && there.point[there.points - 1][2] == below[2]);
    CHECK(ohb_ways_find(ways, &h, &q, below, outside, &way));
    CHECK(way.door.cell == ROW * OHB_CELLS + 2 && ohb_ways_shut(ways, &h, &q, &way.door));
    CHECK(ohb_ways_open(ways, &h, &q, &way.door, below, at, &there) == 2 && !memcmp(at, target, sizeof target));
    ohb_ways_end(ways), ohb_world_free(&w);
}

/* The switch is behind the door it opens. From the hill right above
 * it the first thing in the way is the hill, in the very same cell. */
static void buried(void) {
    hall();
    const OhbHeights h = ohb_heights(&w.terrain);
    OhbWays *ways = ohb_ways_new();
    OhbWay way, there;
    const int32_t hill[3] = HERE(9, 20), beside[3] = HERE(11, -25), target[3] = HERE(9, -25);
    OhbQuake boxes[] = {
        { .x = 9, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_SHOT, .whom = { -1 }, .number = 41,
          .bottom_now = -27 * 256, .top_now = -23 * 256 },
        { .x = 7, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_NUMBER, .whom = { 41 }, .often = OHB_ONCE,
          .bottom_now = -40 * 256, .top_now = -10 * 256, .low = -70 * 256, .high = -10 * 256, .down_first = 1, .down = UNIT }
    };
    const OhbQuakes q = { .box = boxes, .boxes = 2 };
    int32_t at[3];
    CHECK(ways);
    for (int z = ROW; z <= ROW + 1; z++) for (int x = 3; x <= 4; x++)
        w.terrain.ground[z][x].height = w.terrain.cave[z][x].ceiling = 0;
    w.terrain.cave_box[ROW][7] = wall;
    w.terrain.cave_box[ROW][9] = (OhbBlock){ .bottom = -27 * 256, .top = -23 * 256 };
    ohb_ways_look(ways, &h, &q, 0);
    CHECK(!ohb_ways_sees(&h, hill, target) && ohb_ways_sees(&h, beside, target));
    CHECK(ohb_ways_find(ways, &h, &q, hill, to, &way) && way.door.cell == ROW * OHB_CELLS + 7);
    CHECK(ohb_ways_open(ways, &h, &q, &way.door, hill, at, &there) == -1);
    /* There is no other way in. */
    ohb_ways_look(ways, &h, &q, 60);
    CHECK(!ohb_ways_find(ways, &h, &q, hill, to, &way));
    ohb_ways_end(ways), ohb_world_free(&w);
}

/* A wall at the far end and a switch behind a second shutter. The
 * flight deck knows the outer door, so ask for that one first. */
static void shutters(void) {
    hall();
    OhbWays *ways = ohb_ways_new();
    OhbWay way;
    OhbDoor outer, next;
    const OhbHeights h = ohb_heights(&w.terrain);
    OhbQuake q[] = {
        { .x = 5, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_SHOT, .whom = { -1 }, .number = 1 },
        { .x = 7, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_NUMBER, .whom = { 1 }, .often = OHB_ONCE,
          .bottom_now = -40 * 256, .top_now = -10 * 256, .low = -70 * 256, .high = -10 * 256 },
        { .x = 9, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_SHOT, .whom = { -1 }, .number = 2 },
        { .x = 11, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_NUMBER, .whom = { 2 }, .often = OHB_ONCE,
          .bottom_now = -40 * 256, .top_now = -10 * 256, .low = -70 * 256, .high = -10 * 256 }
    };
    const OhbQuakes all = { .box = q, .boxes = 4 };
    int32_t at[3], near_switch[3] = HERE(5, -25);
    const int32_t inside[3] = HERE(8, -25);
    CHECK(ways);
    w.terrain.cave_box[ROW][5] = w.terrain.cave_box[ROW][9] = (OhbBlock){ .bottom = -27 * 256, .top = -23 * 256 };
    w.terrain.cave_box[ROW][7] = w.terrain.cave_box[ROW][11] = wall;
    ohb_ways_look(ways, &h, &all, 0);
    CHECK(ohb_ways_find(ways, &h, &all, inside, to, &way));
    outer = next = way.door;
    CHECK(outer.cell == ROW * OHB_CELLS + 11);
    CHECK(ohb_ways_open(ways, &h, &all, &next, from, at, &way) == 2);
    CHECK(next.cell == ROW * OHB_CELLS + 7 && !memcmp(at, near_switch, sizeof near_switch));

    /* A pilot who has already seen the far shutter goes back to
     * its switch as soon as the intervening shutter has lowered. */
    ohb_made_up_mission(&w);
    const OhbRules rules = { OHB_TOGETHER, 0, 0, 1996, 1 };
    OhbAsk ask[OHB_PILOTS] = { { .here = 1 } };
    OhbBot bot;
    CHECK(ohb_match_begin(&f, &w, &s, &rules));
    ohb_match_step(&f, ask);
    const OhbQuakes saved = w.quakes;
    w.quakes = all;
    ohb_ship_place(&f.several.ship[0], from, (const int32_t[3]){ 0, 0, 0 });
    s.pilot[0].now = 1;
    memcpy(s.goal[1].at, to, sizeof to);
    ohb_bot_begin(&bot, 42, 3);
    bot.goal = 1, bot.door = outer;
    f.several.steps = 8;
    ohb_bot_asks(&bot, ways, &f, 0, -1);
    CHECK(bot.opens && bot.door.cell == next.cell && bot.depth == 1);
    /* The sight clears this ledge. The lower guns hit it. Aim
     * higher only if the lower guns are the only ones firing. */
    w.terrain.cave_box[ROW][4] = (OhbBlock){ .bottom = wall.bottom, .top = -25 * 256 - 64 };
    const int32_t gun[3] = { from[0], from[1] - UNIT / 2, from[2] };
    CHECK(ohb_ways_sees(&h, from, near_switch) && !ohb_ways_sees(&h, gun, near_switch));
    ohb_ship_place(&f.several.ship[0], from, (const int32_t[3]){ 0, 0, 0x4000 });
    bot.tries = 20;
    s.pilot[0].arms.weapon = OHB_ARM_VALKYRIE;
    s.pilot[0].arms.weapon_energy = UNIT;
    CHECK(ohb_bot_asks(&bot, ways, &f, 0, -1).up == 0);
    s.pilot[0].arms.weapon_energy = 0;
    CHECK(ohb_bot_asks(&bot, ways, &f, 0, -1).up > 0);
    w.terrain.cave_box[ROW][4] = empty;
    CHECK(ohb_bot_asks(&bot, ways, &f, 0, -1).up == 0);
    w.terrain.cave_box[ROW][7] = (OhbBlock){ .bottom = -70 * 256, .top = -40 * 256 };
    q[1].on = 0;
    f.several.steps = 72;
    ohb_bot_asks(&bot, ways, &f, 0, -1);
    CHECK(bot.door.cell == outer.cell && !bot.depth);
    w.quakes = saved;
    ohb_scene_end(&s);
    q[1].on = 1;
    w.terrain.cave_box[ROW][7] = wall;

    /* When the nearer shutter is moving, the route ends there for
     * now. The switch we will still need is the far shutter's. */
    q[1].state = OHB_QUAKE_DOWN;
    ohb_ways_look(ways, &h, &all, 132);
    next = outer;
    CHECK(ohb_ways_open(ways, &h, &all, &next, from, at, &way) == 1);
    CHECK(way.door.cell == ROW * OHB_CELLS + 7 && next.cell == outer.cell);
    q[1].state = OHB_QUAKE_STILL;

    /* One switch for both shutters, on the wrong side of both approaches.
     * Do not switch the chosen door to the other half of the same gate. */
    q[1].whom[0] = 2;
    ohb_ways_look(ways, &h, &all, 60);
    CHECK(ohb_ways_open(ways, &h, &all, &outer, from, at, &way) == -1);
    CHECK(outer.cell == ROW * OHB_CELLS + 11);
    ohb_ways_end(ways), ohb_world_free(&w);
}

/* A sealed switch controls the shortcut, but a side hall goes round it.
 * The single-player route query has only this one look to find the hall. */
static void bypass(void) {
    hall();
    ohb_made_up_mission(&w);
    for (int z = ROW + 1; z <= ROW + 6; z++) w.terrain.cave_box[z][4] = w.terrain.cave_box[z][10] = empty;
    for (int x = 5; x < 10; x++) w.terrain.cave_box[ROW + 6][x] = empty;
    w.terrain.cave_box[ROW][7] = wall;
    OhbQuake q[] = {
        { .x = 7, .z = ROW - 8, .layer = 2, .on = 1, .by = OHB_BY_A_SHOT, .whom = { -1 }, .number = 1 },
        { .x = 7, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_NUMBER, .whom = { 1 }, .often = OHB_ONCE,
          .bottom_now = -40 * 256, .top_now = -10 * 256, .low = -70 * 256, .high = -10 * 256 }
    };
    w.terrain.cave_box[ROW - 8][7] = (OhbBlock){ .bottom = -27 * 256, .top = -23 * 256 };
    CHECK(ohb_flight_begin(&f, &w, &s, 1, NULL));
    const OhbQuakes saved = w.quakes;
    w.quakes = (OhbQuakes){ .box = q, .boxes = 2 };
    ohb_ship_place(&f.ship, from, (const int32_t[3]){ 0, 0, 0 });
    memcpy(s.battle.goal[1].at, to, sizeof to);
    OhbWays *ways = ohb_ways_new();
    OhbWay route;
    CHECK(ways);
    ohb_ways_look(ways, &s.battle.ground, &w.quakes, 0);
    CHECK(ohb_ways_find(ways, &s.battle.ground, &w.quakes, from, to, &route));
    CHECK(route.door.cell == ROW * OHB_CELLS + 7);
    OhbGuide guide;
    CHECK(ohb_bot_guide(&f, 1, -1, -1, NULL, &guide));
    CHECK(guide.found && guide.clear && guide.gate.cell < 0 && !guide.opens && !guide.waits);
    CHECK(guide.next[0] < 7 * TILE);
    /* A short move fits, a longer one along the same line reaches
     * the wall. Neither measurement opens the door or moves the ship. */
    CHECK(ohb_bot_clearance(&f, (const int32_t[3]){ TILE, 0, 0 }) == UNIT);
    const int32_t part = ohb_bot_clearance(&f, (const int32_t[3]){ 8 * TILE, 0, 0 });
    CHECK(part > UNIT / 3 && part < UNIT / 2 && !memcmp(f.ship.at, from, sizeof from));
    w.terrain.cave_box[ROW + 6][7] = wall;
    CHECK(ohb_bot_guide(&f, 1, -1, -1, NULL, &guide) && !guide.found);
    w.quakes = saved;
    ohb_ways_end(ways), ohb_scene_end(&s), ohb_world_free(&w);
}

/* A wreck occupies the first point of the route, with room above
 * and below. Repeating the same sidestep cannot get us into it. */
static void wreck(void) {
    hall();
    ohb_made_up_mission(&w);
    const OhbRules rules = { OHB_TOGETHER, 0, 0, 1996, 1 };
    OhbAsk ask[OHB_PILOTS] = { { .here = 1 } };
    OhbBot bot;
    OhbWays *ways = ohb_ways_new();
    CHECK(ways && ohb_match_begin(&f, &w, &s, &rules));
    ohb_match_step(&f, ask);
    ohb_bot_begin(&bot, 777, 3);
    ohb_ship_place(&f.several.ship[0], from, (const int32_t[3]){ 0, 0, 0x4000 });
    s.pilot[0].now = 1, s.battle.actors.nears = 0;
    memcpy(s.goal[1].at, to, sizeof to);
    s.solid[0] = (OhbObstacle){
        .at = { 4 * TILE, -25 * UNIT, ROW * TILE + TILE / 2 },
        .axis = { { UNIT, 0, 0 }, { 0, UNIT, 0 }, { 0, 0, UNIT } },
        .low = { -2 * UNIT, -7 * UNIT, -4 * UNIT }, .high = { 3 * UNIT, 7 * UNIT, 4 * UNIT }, .radius = 6 * UNIT
    };
    s.solids = 1;
    for (int i = 0; i < 8 * 60; i++, f.several.steps++) {
        ohb_bot_asks(&bot, ways, &f, 0, -1);
        if (bot.leaving && abs(bot.around[1] - from[1]) >= 8 * UNIT) break;
    }
    CHECK(bot.leaving && abs(bot.around[1] - from[1]) >= 8 * UNIT);
    CHECK(!bot.given_up);
    ohb_ways_end(ways), ohb_scene_end(&s), ohb_world_free(&w);
}

/* His sight clears the ledge and his guns do not. Then a friend stands
 * in the line of fire. Shooting on, or waiting, would never end. */
static void in_vain(void) {
    hall();
    ohb_made_up_mission(&w);
    const OhbHeights h = ohb_heights(&w.terrain);
    const OhbRules rules = { OHB_TOGETHER, 0, 0, 1996, 1 };
    OhbAsk ask[OHB_PILOTS] = { { .here = 1 } };
    OhbWays *ways = ohb_ways_new();
    OhbActors *all = &s.battle.actors;
    const int32_t turret[3] = HERE(5, -25);
    w.terrain.cave_box[ROW][4] = (OhbBlock){ .bottom = wall.bottom, .top = -25 * 256 - 64 };
    CHECK(ways && ohb_match_begin(&f, &w, &s, &rules));
    ohb_match_step(&f, ask);
    OhbActorType *t = (OhbActorType *)&all->type[0], *friendly = (OhbActorType *)&all->type[1];
    t->kind = 1, t->reload = UNIT, t->speed = 0, t->middle[1] = 0;
    *friendly = (OhbActorType){ .friendly = 1, .radius = 2 * UNIT };
    all->actor[0] = (OhbActor){ .type = 0, .toughness = UNIT, .at = { turret[0], turret[1], turret[2] } };
    all->actor[1] = (OhbActor){ .type = 1, .toughness = UNIT, .at = { from[0] + 12 * UNIT, from[1], from[2] } };
    s.near[0] = 0, s.near[1] = 1, s.pilot[0].now = 1;
    s.goal[1].aim = OHB_DESTROY_ONE, s.goal[1].number[0] = 0;
    for (int friends = 0; friends < 2; friends++) {
        OhbBot bot;
        int fired = 0, steps = 0;
        all->nears = 1 + friends;
        ohb_bot_begin(&bot, 777, 3);
        ohb_ship_place(&f.several.ship[0], from, (const int32_t[3]){ 0, 0, 0x4000 });
        for (; steps < 700 && !bot.aside; steps++, f.several.steps++) fired += !!(ohb_bot_asks(&bot, ways, &f, 0, -1).does & OHB_ASKS_FIRE);
        CHECK(bot.aside && bot.leaving && (friends ? !fired && steps < 300 : fired > 300));
        /* Higher up the ledge is not in the way. */
        const int32_t gun[3] = { bot.around[0], bot.around[1] - UNIT / 2, bot.around[2] }, lands[3] = { turret[0], turret[1] - UNIT / 2, turret[2] };
        CHECK(ohb_ways_sees(&h, gun, lands));
        CHECK(!(ohb_bot_asks(&bot, ways, &f, 0, -1).does & OHB_ASKS_FIRE));
        ohb_ship_place(&f.several.ship[0], bot.around, (const int32_t[3]){ 0, 0, 0x4000 });
        ohb_bot_asks(&bot, ways, &f, 0, -1), ohb_bot_asks(&bot, ways, &f, 0, -1);
        CHECK(!bot.aside && !bot.leaving && bot.sees);
        /* What does harm is not in vain. */
        for (steps = 0; steps < 2000 && !friends; steps++, f.several.steps++) {
            if (!(steps % 100)) all->actor[0].toughness--;
            ohb_bot_asks(&bot, ways, &f, 0, -1);
            CHECK(!bot.aside);
        }
    }
    ohb_ways_end(ways), ohb_scene_end(&s), ohb_world_free(&w);
}

/* Right behind the turret is a switch that brings floor and roof
 * together on him. He holds his fire, and looks for another angle. */
static void press(void) {
    hall();
    ohb_made_up_mission(&w);
    const OhbRules rules = { OHB_TOGETHER, 0, 0, 1996, 1 };
    OhbAsk ask[OHB_PILOTS] = { { .here = 1 } };
    OhbWays *ways = ohb_ways_new();
    OhbActors *all = &s.battle.actors;
    OhbQuake button = { .x = 7, .z = ROW, .layer = 2, .on = 1, .by = OHB_BY_A_SHOT, .whom = { -1 }, .number = 5, .bottom_now = -27 * 256, .top_now = -23 * 256 };
    OhbQuake moves = { .x = 2, .x1 = 6, .z = ROW, .z1 = ROW + 1, .on = 1, .by = OHB_BY_A_NUMBER, .whom = { 5 }, .high = -10 * 256, .low = -40 * 256 };
    CHECK(ways && ohb_match_begin(&f, &w, &s, &rules));
    ohb_match_step(&f, ask);
    const OhbQuakes saved = w.quakes;
    w.quakes = (OhbQuakes){ .box = &button, .boxes = 1, .ground = &moves, .grounds = 1 };
    w.terrain.cave_box[ROW][7] = (OhbBlock){ .bottom = -27 * 256, .top = -23 * 256 };
    OhbActorType *t = (OhbActorType *)&all->type[0];
    t->kind = 1, t->reload = UNIT, t->speed = 0, t->middle[1] = 0;
    all->actor[0] = (OhbActor){ .type = 0, .toughness = UNIT, .at = HERE(5, -25) };
    s.near[0] = 0, all->nears = 1, s.pilot[0].now = 1;
    s.goal[1].aim = OHB_DESTROY_ONE, s.goal[1].number[0] = 0;
    /* A floor that rises, a roof that falls, and what is no danger: a
     * door behind him that sinks, and nothing at all. */
    for (int k = 0; k < 4; k++) {
        OhbBot bot;
        int fired = 0;
        moves.layer = k == 1 ? OHB_QUAKE_CEILING : OHB_QUAKE_FLOOR, moves.on = k < 3;
        if (k == 2) {
            moves.x = 1, moves.x1 = 2;
            for (int z = ROW; z <= ROW + 1; z++) for (int x = 1; x <= 2; x++) w.terrain.cave[z][x].floor = moves.high;
        }
        f.several.steps = 8;
        ohb_bot_begin(&bot, 777, 3);
        ohb_ship_place(&f.several.ship[0], from, (const int32_t[3]){ 0, 0, 0x4000 });
        for (int i = 0; i < 300 && !bot.aside; i++, f.several.steps++) fired += !!(ohb_bot_asks(&bot, ways, &f, 0, -1).does & OHB_ASKS_FIRE);
        CHECK(k < 2 ? !fired && bot.aside : fired > 0);
    }
    w.quakes = saved;
    ohb_ways_end(ways), ohb_scene_end(&s), ohb_world_free(&w);
}

/* Pressed on a building's wall he gets nowhere, neither on nor along
 * it. The way out is straight off it, and at last another ship. */
static void pressed(void) {
    hall();
    ohb_made_up_mission(&w);
    const OhbRules rules = { OHB_TOGETHER, 0, 0, 1996, 1 };
    OhbAsk ask[OHB_PILOTS] = { { .here = 1 }, { .here = 2 } };
    OhbWays *ways = ohb_ways_new();
    OhbBot bot;
    CHECK(ways && ohb_match_begin(&f, &w, &s, &rules));
    ohb_match_step(&f, ask);
    ohb_bot_begin(&bot, 777, 3);
    ohb_ship_place(&f.several.ship[0], from, (const int32_t[3]){ 0, 0, 0x4000 });
    s.pilot[0].now = 1, s.battle.actors.nears = 0;
    memcpy(s.goal[1].at, to, sizeof to);
    s.solid[0] = (OhbObstacle){
        .at = { from[0] + 5 * UNIT, -40 * UNIT, from[2] }, .axis = { { UNIT, 0, 0 }, { 0, UNIT, 0 }, { 0, 0, UNIT } },
        .low = { -4 * UNIT - UNIT / 32, 0, -4 * UNIT }, .high = { 4 * UNIT, 30 * UNIT, 4 * UNIT }, .radius = 6 * UNIT
    };
    s.solids = 1;
    int off = 0, asks = 0;
    for (int i = 0; i < 60 * 60 && !asks; i++, f.several.steps++) {
        asks = !!(ohb_bot_asks(&bot, ways, &f, 0, -1).does & OHB_ASKS_ANOTHER);
        off += bot.leaving && bot.around[0] <= from[0] - 4 * UNIT;
    }
    CHECK(off && asks);
    ohb_ways_end(ways), ohb_scene_end(&s), ohb_world_free(&w);
}

/* A flight with a second pilot. Walking the bot's clock while leaving the
 * ships in place makes a permanently unreachable objective reproducible. */
static void pilot(void) {
    hall();
    ohb_made_up_mission(&w);
    const OhbRules rules = { OHB_TOGETHER, 0, 0, 1996, 1 };
    OhbAsk ask[OHB_PILOTS] = { { .here = 1 }, { .here = 2 } };
    OhbWays *ways = ohb_ways_new();
    OhbBot bot;
    CHECK(ways && ohb_match_begin(&f, &w, &s, &rules));
    ohb_match_step(&f, ask);
    ohb_bot_begin(&bot, 777, 3);
    OhbShip *ship = &f.several.ship[0];
    ohb_ship_place(ship, from, (const int32_t[3]){ 0, 0, 0 });
    s.battle.actors.nears = 0;
    /* Turning back on a rising gate stops the ship on the moving
     * floor. Finish crossing while the way ahead is clear. */
    const OhbQuakes saved = w.quakes;
    OhbQuake lift = { .on = 1, .layer = 2, .x = 10, .z = ROW, .low = -40 * 256, .high = -10 * 256 };
    const int32_t crossing[3] = HERE(10, -25);
    w.quakes = (OhbQuakes){ .box = &lift, .boxes = 1 };
    s.pilot[0].now = 1;
    memcpy(s.goal[1].at, from, sizeof from);
    ohb_ship_place(ship, crossing, (const int32_t[3]){ 0, 0, 0x4000 });
    ship->throttle = UNIT / 4;
    OhbAsk back = ohb_bot_asks(&bot, ways, &f, 0, -1);
    CHECK(back.turn && (back.does & OHB_ASKS_SLOWER));
    lift.state = OHB_QUAKE_UP;
    OhbAsk across = ohb_bot_asks(&bot, ways, &f, 0, -1);
    CHECK(!across.turn && (across.does & OHB_ASKS_FASTER));
    w.quakes = saved;
    /* A second chamber across ten cells of rock. The near edge of
     * the checkpoint circle cannot be reached from the hall, either. */
    w.terrain.cave_box[ROW + 10][3] = empty;
    s.goal[1].at[2] += 10 * TILE;
    ohb_ship_place(ship, from, (const int32_t[3]){ 0, 0, 0 });
    ohb_bot_begin(&bot, 777, 3);
    int requests = 0;
    f.several.steps = 0;
    for (int i = 0; i < 400; i++) {
        f.several.steps += 8;
        OhbAsk a = ohb_bot_asks(&bot, ways, &f, 0, -1);
        if (a.does & OHB_ASKS_ANOTHER) {
            requests++;
            s.pilot[0].arms.hull = 0;
            ohb_bot_asks(&bot, ways, &f, 0, -1);
            s.pilot[0].arms.hull = UNIT;
        }
    }
    CHECK(requests == 2);
    ohb_bot_begin(&bot, 777, 3);
    s.pilot[1].arms.hull = 0;
    for (int i = 0; i < 150; i++, f.several.steps += 8) CHECK(!(ohb_bot_asks(&bot, ways, &f, 0, -1).does & OHB_ASKS_ANOTHER));
    /* Eleven nearer foes behind a wall and a twelfth in the open. */
    OhbActors *all = &s.battle.actors;
    CHECK(all->actors == 12);
    OhbActorType *t = (OhbActorType *)&all->type[0];
    t->kind = 1, t->reload = UNIT, t->speed = 0;
    w.terrain.box[0][1] = (OhbBlock){ .bottom = 0, .top = 60 * 256 };
    ohb_ship_place(ship, (const int32_t[3]){ 4 * UNIT, 30 * UNIT, 4 * UNIT }, (const int32_t[3]){ 0, 0, 0 });
    for (int i = 0; i < 12; i++) {
        s.near[i] = (uint32_t)i;
        all->actor[i] = (OhbActor){ .type = 0, .toughness = UNIT, .at = { 20 * UNIT, 30 * UNIT, 4 * UNIT } };
    }
    all->actor[11].at[0] = 4 * UNIT, all->actor[11].at[2] = 28 * UNIT;
    all->nears = 12;
    s.pilot[1].arms.hull = UNIT;
    f.several.ship[1] = *ship;
    ohb_bot_begin(&bot, 999, 3);
    ohb_bot_asks(&bot, ways, &f, 0, 1);
    CHECK(bot.after == 11 && bot.sees);
    /* The bow of the shuttle can be in the way even when its centre
     * is behind us. The very same shot is good once it has passed. */
    OhbActorType *friendly = (OhbActorType *)&all->type[1];
    *friendly = (OhbActorType){ .friendly = 1, .radius = 3 * UNIT, .kind = 50 };
    all->actor[0] = (OhbActor){ .type = 1, .toughness = UNIT, .at = { 4 * UNIT, 30 * UNIT, 3 * UNIT } };
    s.pilot[0].arms.weapon = OHB_ARM_VALKYRIE;
    f.several.steps += 8;
    CHECK(!(ohb_bot_asks(&bot, ways, &f, 0, 1).does & OHB_ASKS_FIRE));
    all->actor[0].at[2] = -25 * UNIT;
    CHECK(ohb_bot_asks(&bot, ways, &f, 0, 1).does & OHB_ASKS_FIRE);
    /* Changing from a rocket to guns takes effect after this step. */
    s.goal[s.pilot[0].now].aim = OHB_ESCORT;
    s.goal[s.pilot[0].now].number[0] = 0;
    s.pilot[0].arms.weapon = OHB_ARM_DEAD_ON;
    bot.since = 19;
    const OhbAsk change = ohb_bot_asks(&bot, ways, &f, 0, 1);
    CHECK(!(change.does & OHB_ASKS_FIRE) && change.chosen == OHB_ARM_VALKYRIE);
    ohb_ways_end(ways), ohb_scene_end(&s), ohb_world_free(&w);
}
int main(void) {
    passage(), checkpoint(), gate(), relays(), overhead(), buried(), shutters(), bypass(), wreck(), in_vain(), press(), pressed(), pilot();
    puts("ways, doors and pilots passed");
    return 0;
}
