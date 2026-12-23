/*
 * test_match.c - several who fly against each other (src/engine/flight/match.h)
 * in a world made up: what a shot does to another one and to a friend, a
 * missile that goes after a pilot, who is counted for what, where and when one
 * begins again, and when a fight is over. No game files; ctest runs it
 * (HELLBENDER_GEOMETRY_ONLY). That it goes the same everywhere: test_net.c.
 */
#include "match.h"
#include "world_made_up.h"

#include <stdio.h>

enum { UNIT = 0x10000 };
static int g_failed;
#define CHECK(what) ((what) ? (void)0 : (printf("line %d: %s\n", __LINE__, #what), (void)(g_failed = 1)))

static OhbWorld g_w;
static OhbScene g_s;
static OhbFlight g_f;
static OhbAsk g_ask[OHB_PILOTS];
static const OhbPilot *pilot(int i) { return &g_s.pilot[i]; }

static void fly(int steps) {
    for (int i = 0; i < steps; i++) {
        ohb_match_step(&g_f, g_ask);
        for (int k = 0; k < OHB_PILOTS; k++) g_ask[k] = ohb_ask_on(g_ask[k]);
    }
}
static void put(int i, int32_t x, int32_t y, int32_t z, int32_t heading) {
    const int32_t at[3] = { x * UNIT, y * UNIT, z * UNIT }, angle[3] = { 0, 0, heading };
    ohb_ship_place(&g_f.several.ship[i], at, angle);
}
/* Level ground, and two of them, or more: the first at the middle, 40 high, the second 30 units ahead of him, both stand still and are nobody's guests any more. */
static void begin(OhbRules rules, int many) {
    if (g_w.shapes) ohb_scene_end(&g_s), ohb_world_free(&g_w);
    ohb_made_up(&g_w);
    for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) {
        g_w.terrain.ground[z][x].height = 256;
        g_w.terrain.box[z][x].bottom = g_w.terrain.box[z][x].top = -255 * 128;
    }
    for (int i = 0; i < g_w.things.things; i++) g_w.things.thing[i].at[0] += 300 * UNIT;   /* the houses are elsewhere */
    CHECK(ohb_match_begin(&g_f, &g_w, &g_s, &rules));
    memset(g_ask, 0, sizeof g_ask);
    for (int i = 0; i < many; i++) g_ask[i].here = (uint8_t)(1 + i);
    fly(1);
    CHECK(pilot(0)->player.safe > 0 && pilot(0)->arms.hull == UNIT && !pilot(many)->here);
    fly(130);
    for (int i = 0; i < many; i++) put(i, i > 1 ? 200 * i : 0, 40, i == 1 ? 30 : 0, 0);
}
static void chooses(int i, int weapon) { g_ask[i].chosen = (uint8_t)weapon, fly(1); }

static void beginning(void) {
    begin((OhbRules){ OHB_EACH, 0, 0, 5 }, 3);
    CHECK(pilot(0)->arms.ammunition[OHB_ARM_DEAD_ON][0] == 15 && pilot(2)->arms.ammunition[OHB_ARM_DEAD_ON][0] == 15 && pilot(1)->arms.ammunition[OHB_ARM_VIPER][0] == 3);
    CHECK(pilot(0)->size == 4 * pilot(1)->size && pilot(1)->size == g_f.several.size[2]);   /* 0x431158 */
    /* What one asks for moves his own ship and no other's. */
    const OhbShip was = g_f.several.ship[1];
    g_ask[0].turn = 32767, g_ask[0].does = OHB_ASKS_FASTER, fly(30);
    CHECK(g_f.several.ship[0].angle[2] != 0 && g_f.several.ship[0].speed[2] > 0 && !memcmp(was.at, g_f.several.ship[1].at, sizeof was.at));
    /* The flight that one sees is his whose cockpit it is. */
    ohb_match_look(&g_f, 1);
    CHECK(!memcmp(&g_f.ship, &g_f.several.ship[1], sizeof g_f.ship) && g_s.battle.me == 1);
    fly(1), ohb_match_look(&g_f, 0);
    CHECK(!memcmp(&g_f.ship, &g_f.several.ship[0], sizeof g_f.ship) && g_s.battle.arms.weapon == pilot(0)->arms.weapon);
}
static void shots(void) {
    begin((OhbRules){ OHB_EACH, 0, 0, 6 }, 2);
    chooses(0, OHB_ARM_SERVO_KINETIC);
    g_ask[0].does = OHB_ASKS_FIRE;
    int steps = 0;
    while (pilot(1)->arms.hull == UNIT && steps < 200) fly(1), steps++;
    CHECK(steps < 60 && pilot(1)->shield > 0 && pilot(1)->player.struck > 0);
    int32_t lost = -1;
    for (; !pilot(1)->deaths && steps < 6000; steps++) {
        fly(1);
        if (g_s.losses) lost = g_s.loss[0].who * 10 + g_s.loss[0].by;
        put(1, 0, 40, 30, 0), put(0, 0, 40, 0, 0);
    }
    CHECK(steps < 6000 && pilot(0)->kills == 1 && pilot(1)->deaths == 1 && !pilot(0)->deaths && !pilot(1)->kills);
    CHECK(ohb_match_score(&g_f, 0) == 2 && ohb_match_score(&g_f, 1) == -1 && ohb_match_ahead(&g_f, 0, 1) && !ohb_match_ahead(&g_f, 1, 0));
    /* He has nothing for five seconds, or less when he shoots, and then a whole ship. */
    g_ask[0].does = 0, fly(4 * 60);
    CHECK(pilot(1)->arms.hull <= 0);
    fly(62);
    CHECK(pilot(1)->arms.hull == UNIT && pilot(1)->player.safe > 0 && pilot(1)->deaths == 1);
    CHECK(lost == 10);
    /* Nobody hurts him yet; until he shoots himself. */
    put(0, 0, 40, 0, 0), put(1, 0, 40, 30, 0), g_ask[0].does = OHB_ASKS_FIRE, fly(50);
    CHECK(pilot(1)->arms.hull == UNIT && !pilot(1)->player.struck);
    g_ask[1].does = OHB_ASKS_FIRE, fly(1);
    CHECK(!pilot(1)->player.safe);
}
static void sides(void) {
    for (int k = 0; k < 3; k++) {                        /* two of a team, two of two teams, and all together */
        begin((OhbRules){ k == 2 ? OHB_TOGETHER : OHB_BY_TEAMS, 0, 0, 7 }, 2);
        g_ask[0].here = 1 + 16, g_ask[1].here = (uint8_t)(2 + (k == 1 ? 32 : 16)), fly(1);
        g_ask[0].does = OHB_ASKS_FIRE, fly(90);
        CHECK((pilot(1)->arms.hull < UNIT) == (k == 1));
    }
    begin((OhbRules){ OHB_BY_TEAMS, 0, 0, 8 }, 3);
    g_ask[0].here = 1 + 16, g_ask[1].here = 2 + 32, g_ask[2].here = 3 + 16, fly(1);
    g_s.pilot[2].kills = 3;
    CHECK(ohb_match_score(&g_f, 0) == 6 && ohb_match_score(&g_f, 1) == 0 && ohb_match_ahead(&g_f, 2, 0) && ohb_match_ahead(&g_f, 0, 1));
}
static void missiles(void) {
    begin((OhbRules){ OHB_EACH, 0, 0, 9 }, 2);
    put(1, 20, 60, 90, 0), fly(1);
    chooses(0, OHB_ARM_VIPER);
    CHECK(pilot(0)->arms.target == OHB_RIVAL + 1);
    const int32_t had = pilot(0)->arms.ammunition[OHB_ARM_VIPER][0];
    g_ask[0].does = OHB_ASKS_FIRE, fly(2), g_ask[0].does = 0;
    CHECK(pilot(0)->arms.ammunition[OHB_ARM_VIPER][0] == had - 1 && ohb_missile_after_pilot(&g_s.battle, 1) && !ohb_missile_after_pilot(&g_s.battle, 0));
    int steps = 0;
    while (pilot(1)->arms.hull == UNIT && !pilot(1)->deaths && steps < 900) fly(1), steps++;
    CHECK(steps < 900);
    /* Who is cloaked is not found, neither by the sight nor by what is on its way. */
    begin((OhbRules){ OHB_EACH, 0, 0, 10 }, 2);
    put(1, 20, 60, 200, 0), fly(1), chooses(0, OHB_ARM_VIPER);
    g_ask[0].does = OHB_ASKS_FIRE, fly(2), g_ask[0].does = 0;
    CHECK(ohb_missile_after_pilot(&g_s.battle, 1));
    g_s.pilot[1].arms.ammunition[OHB_ARM_CLOAK][0] = 1, g_ask[1].chosen = OHB_ARM_CLOAK, g_ask[1].does = OHB_ASKS_CLOAK, fly(3);
    CHECK(pilot(1)->hidden && !ohb_missile_after_pilot(&g_s.battle, 1) && pilot(0)->arms.target < 0);
}
static void fights(void) {
    begin((OhbRules){ OHB_EACH, 2, 0, 11 }, 3);
    g_s.pilot[0].kills = 1;
    ohb_pilot_hurt(&g_s.battle, 1, 8 * UNIT, 0), fly(1);
    CHECK(pilot(0)->kills == 2 && g_f.several.over > 0 && !g_f.several.round);
    fly(12 * 60 + 2);
    CHECK(!g_f.several.over && g_f.several.round == 1 && !pilot(0)->kills && !pilot(1)->deaths && pilot(1)->arms.hull == UNIT);
    begin((OhbRules){ OHB_EACH, 0, 5, 12 }, 2);
    CHECK(!g_f.several.over);
    fly(3 * 60);
    CHECK(g_f.several.over > 0);
    /* One goes, and is nowhere; and comes again, with nothing counted. */
    begin((OhbRules){ OHB_EACH, 0, 0, 13 }, 3);
    g_s.pilot[1].kills = 4;
    g_ask[1].here = 0, g_ask[0].does = OHB_ASKS_FIRE, fly(60);
    CHECK(!pilot(1)->here && !pilot(1)->deaths && !ohb_flies(&g_s.battle, 1) && ohb_nearest(&g_s.battle, g_f.several.ship[0].at, 0) == 2);
    g_ask[0].does = 0, g_ask[1].here = 9, fly(1);
    CHECK(pilot(1)->here == 9 && !pilot(1)->kills && pilot(1)->arms.hull == UNIT);
}
/* Between a floor and a ceiling with no room for a ship: it is his own fault. */
static void crushed(void) {
    begin((OhbRules){ OHB_EACH, 0, 0, 14 }, 2);
    for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) g_w.terrain.cave[z][x].floor = -51 * 256, g_w.terrain.cave[z][x].ceiling = -49 * 256 - 128;
    put(1, 0, -50, 30, 0), fly(3);
    CHECK(pilot(1)->deaths == 1 && !pilot(0)->kills && !pilot(1)->kills);
}

/* Ground that has moved in one flight and not in the other is where it was after that one's bytes. */
static void put_back(void) {
    static uint8_t bytes[2 << 20];
    begin((OhbRules){ OHB_EACH, 0, 0, 15 }, 2);
    g_w.quakes.ground = (OhbQuake *)calloc(1, sizeof(OhbQuake)), g_w.quakes.grounds = 1;
    OhbQuake *q = &g_w.quakes.ground[0];
    *q = (OhbQuake){ .on = 1, .high = 20 * 256, .low = 256, .state = OHB_QUAKE_STILL, .x = 30, .z = 47, .x1 = 33, .z1 = 50, .layer = OHB_QUAKE_GROUND, .up = 2 * UNIT, .top = 9 * UNIT, .down = UNIT, .bottom = UNIT };
    CHECK(ohb_world_firsts(&g_w) && g_w.firsts == 4);
    const size_t size = ohb_match_keep(&g_f, OHB_SAME_BYTES, bytes, sizeof bytes);
    const uint32_t sum = ohb_match_sum(&g_f, bytes + size, sizeof bytes - size), changes = g_w.changes[2][1];
    q->state = OHB_QUAKE_UP, fly(60);
    CHECK(g_w.terrain.ground[48][31].height > 5 * 256 && ohb_match_sum(&g_f, bytes + size, sizeof bytes - size) != sum && g_w.changes[2][1] > changes);
    const uint32_t moved = g_w.changes[2][1], still = g_w.changes[7][7];
    CHECK(size < sizeof bytes && ohb_match_keep_back(&g_f, OHB_SAME_BYTES, bytes, size));
    CHECK(g_w.terrain.ground[48][31].height == 256 && q->state == OHB_QUAKE_STILL && ohb_match_sum(&g_f, bytes + size, sizeof bytes - size) == sum);
    CHECK(g_w.changes[2][1] == moved + 1 && g_w.changes[7][7] == still);
}

/* Whatever somebody asks for, and however often he comes and goes, nothing breaks. */
static void anything(void) {
    uint32_t seed = 1996;
    #define RND(n) ((seed = seed * 1664525u + 1013904223u) >> 8) % (n)
    begin((OhbRules){ OHB_EACH, 5, 60, 16 }, 8);
    for (int i = 0; i < 6000; i++) {
        for (int k = 0; k < OHB_PILOTS; k++) {
            OhbAsk *a = &g_ask[k];
            if (!(i % 20)) a->turn = (int16_t)(RND(65536) - 32768), a->up = (int16_t)(RND(65536) - 32768), a->roll = (int16_t)(RND(65536) - 32768);
            a->does = (uint16_t)(RND(65536)), a->chosen = (uint8_t)(RND(256));
            if (!(RND(400))) a->here = (uint8_t)(RND(256));
        }
        fly(1);
    }
    CHECK(g_f.several.round > 0);
}

int main(void) {
    beginning(), shots(), sides(), missiles(), fights(), crushed(), put_back(), anything();
    ohb_scene_end(&g_s), ohb_world_free(&g_w);
    puts(g_failed ? "match: FAILED" : "match: ok");
    return g_failed;
}
