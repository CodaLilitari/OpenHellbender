/*
 * test_match.c - several who fly against each other (src/engine/flight/match.h)
 * in a world made up: what a shot does to another one and to a friend, a
 * missile that goes after a pilot, who is counted for what, where and when one
 * begins again, and when a fight is over. And a mission that they fly together:
 * who goes for what, what is done for all, and how it ends. No game files; ctest
 * runs it (HELLBENDER_GEOMETRY_ONLY). That it goes the same everywhere: test_net.c.
 */
#include "match.h"
#include "world_made_up.h"
#include "../src/engine/math/way.h"

#include <stdio.h>

enum { UNIT = 0x10000 };
static int g_failed;
#define CHECK(what) ((what) ? (void)0 : (printf("line %d: %s\n", __LINE__, #what), (void)(g_failed = 1)))

static OhbWorld g_w;
static OhbScene g_s;
static OhbFlight g_f;
static OhbAsk g_ask[OHB_PILOTS];
static const OhbObjectiveFile *g_aim;                    /* of a mission, or NULL */
static int g_aims;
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
    if (g_aim) {
        free(g_w.objectives.aim), g_w.objectives.aims = g_aims;
        g_w.objectives.aim = (OhbObjectiveFile *)calloc((size_t)g_aims, sizeof *g_aim), memcpy(g_w.objectives.aim, g_aim, (size_t)g_aims * sizeof *g_aim);
    }
    CHECK(ohb_match_begin(&g_f, &g_w, &g_s, &rules));
    memset(g_ask, 0, sizeof g_ask);
    for (int i = 0; i < many; i++) g_ask[i].here = (uint8_t)(1 + i);
    fly(1);
    CHECK(!pilot(many)->here && (!many || (pilot(0)->player.safe > 0 && pilot(0)->arms.hull == UNIT)));
    fly(130);
    for (int i = 0; i < many; i++) put(i, i > 1 ? 200 * i : 0, 40, i == 1 ? 30 : 0, 0);
}
static void chooses(int i, int weapon) { g_ask[i].chosen = (uint8_t)weapon, fly(1); }

static void beginning(void) {
    begin((OhbRules){ OHB_EACH, 0, 0, 5, 0 }, 3);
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
    begin((OhbRules){ OHB_EACH, 0, 0, 6, 0 }, 2);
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
        begin((OhbRules){ k == 2 ? OHB_TOGETHER : OHB_BY_TEAMS, 0, 0, 7, 0 }, 2);
        g_ask[0].here = 1 + 16, g_ask[1].here = (uint8_t)(2 + (k == 1 ? 32 : 16)), fly(1);
        g_ask[0].does = OHB_ASKS_FIRE, fly(90);
        CHECK((pilot(1)->arms.hull < UNIT) == (k == 1));
    }
    begin((OhbRules){ OHB_BY_TEAMS, 0, 0, 8, 0 }, 3);
    g_ask[0].here = 1 + 16, g_ask[1].here = 2 + 32, g_ask[2].here = 3 + 16, fly(1);
    g_s.pilot[2].kills = 3;
    CHECK(ohb_match_score(&g_f, 0) == 6 && ohb_match_score(&g_f, 1) == 0 && ohb_match_ahead(&g_f, 2, 0) && ohb_match_ahead(&g_f, 0, 1));
}
static void missiles(void) {
    begin((OhbRules){ OHB_EACH, 0, 0, 9, 0 }, 2);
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
    begin((OhbRules){ OHB_EACH, 0, 0, 10, 0 }, 2);
    put(1, 20, 60, 200, 0), fly(1), chooses(0, OHB_ARM_VIPER);
    g_ask[0].does = OHB_ASKS_FIRE, fly(2), g_ask[0].does = 0;
    CHECK(ohb_missile_after_pilot(&g_s.battle, 1));
    g_s.pilot[1].arms.ammunition[OHB_ARM_CLOAK][0] = 1, g_ask[1].chosen = OHB_ARM_CLOAK, g_ask[1].does = OHB_ASKS_CLOAK, fly(3);
    CHECK(pilot(1)->hidden && !ohb_missile_after_pilot(&g_s.battle, 1) && pilot(0)->arms.target < 0);
}
static void fights(void) {
    begin((OhbRules){ OHB_EACH, 2, 0, 11, 0 }, 3);
    g_s.pilot[0].kills = 1;
    ohb_pilot_hurt(&g_s.battle, 1, 8 * UNIT, 0), fly(1);
    CHECK(pilot(0)->kills == 2 && g_f.several.over > 0 && !g_f.several.round);
    fly(12 * 60 + 2);
    CHECK(!g_f.several.over && g_f.several.round == 1 && !pilot(0)->kills && !pilot(1)->deaths && pilot(1)->arms.hull == UNIT);
    begin((OhbRules){ OHB_EACH, 0, 5, 12, 0 }, 2);
    CHECK(!g_f.several.over);
    fly(3 * 60);
    CHECK(g_f.several.over > 0);
    /* One goes, and is nowhere; and comes again, with nothing counted. */
    begin((OhbRules){ OHB_EACH, 0, 0, 13, 0 }, 3);
    g_s.pilot[1].kills = 4;
    g_ask[1].here = 0, g_ask[0].does = OHB_ASKS_FIRE, fly(60);
    CHECK(!pilot(1)->here && !pilot(1)->deaths && !ohb_flies(&g_s.battle, 1) && ohb_nearest(&g_s.battle, g_f.several.ship[0].at, 0) == 2);
    g_ask[0].does = 0, g_ask[1].here = 9, fly(1);
    CHECK(pilot(1)->here == 9 && !pilot(1)->kills && pilot(1)->arms.hull == UNIT);
}

/* ---- a mission */
enum { START, FIRST, HOUSES, GATE, DOWN, UNDER, GATE_UP, UP, GATE_2, SOON, GATE_3, JUMP, GOALS_OF_IT };   /* with what the gates add */
#define NUMBERS(...) .number = { __VA_ARGS__ }, .numbers = (int)(sizeof((int[]){ __VA_ARGS__ }) / sizeof(int))
static void sets_out(int many, int difficulty) {
    static const OhbObjectiveFile aim[] = {
        { .aim = OHB_START, .at = { 0, 30 * UNIT, 0 }, .numbers = 3 }, { .aim = OHB_CHECKPOINT, .at = { 100 * UNIT, 0, 0 } }, { .aim = OHB_DESTROY, NUMBERS(1, 2) },
        { .aim = OHB_WAY_DOWN, .at = { 200 * UNIT, 0, 0 } }, { .aim = OHB_CHECKPOINT, .at = { 200 * UNIT, -50 * UNIT, 100 * UNIT } }, { .aim = OHB_WAY_UP, .at = { 200 * UNIT, 0, 200 * UNIT } },
        { .aim = OHB_CHECKPOINT, .at = { 0, 0, -200 * UNIT }, .time = 20 * UNIT }, { .aim = OHB_JUMP, .at = { 100 * UNIT, 0, -200 * UNIT } } };
    g_aim = aim, g_aims = (int)(sizeof aim / sizeof *aim);
    begin((OhbRules){ OHB_TOGETHER, 0, 0, 17, difficulty }, many);
    g_aim = NULL;
}
static int all_after(int many, int goal) {
    int n = 0;
    for (int i = 0; i < many; i++) n += pilot(i)->now == goal;
    return n == many;
}
/* Everything up to that one is done, by the first of them. */
static void done_before(int goal) {
    for (int i = 0; i < GOALS_OF_IT && pilot(0)->now < goal; i++) ohb_as(&g_s.battle, 0), ohb_goal_done(&g_s.battle), ohb_as(&g_s.battle, -1);
    for (int i = 1; i < OHB_PILOTS; i++) g_s.pilot[i].now = pilot(0)->now;
}
static void to_do(void) {
    OhbBattle *b = &g_s.battle;
    char words[48];
    sets_out(3, 1);
    CHECK(b->goals == GOALS_OF_IT + 1 && g_s.goal[JUMP].aim == OHB_JUMP && g_s.goal[SOON].time == 20 * UNIT && all_after(3, FIRST));
    CHECK(pilot(0)->arms.ammunition[OHB_ARM_DEAD_ON][0] == 20 && pilot(0)->arms.ammunition[OHB_ARM_CRUISE][0] == 2);   /* what one has in the campaign */
    /* One of them goes for something else; the others do the first, and then all are after the same. */
    g_ask[2].does = OHB_ASKS_NEXT_GOAL, fly(1);
    CHECK(pilot(2)->now == HOUSES && pilot(0)->now == FIRST && pilot(1)->now == FIRST);
    g_ask[2].does = OHB_ASKS_NEXT_GOAL, fly(1);
    CHECK(pilot(2)->now == FIRST);                       /* the gate is closed: round again */
    g_ask[2].does = OHB_ASKS_PREVIOUS_GOAL, fly(1);
    CHECK(pilot(2)->now == HOUSES);
    put(0, 100, 40, 10, 0), fly(1);
    CHECK(g_s.goal[FIRST].done && all_after(3, HOUSES) && !strcmp(g_s.shown, "Checkpoint"));
    /* Who shoots a house is counted for it, and sees what he has hit; what they destroy counts for all. */
    for (int house = 1; house <= 2; house++) {
        const int32_t *at = b->actors.actor[house].at;
        int steps = 0;
        put(house, at[0] / UNIT, at[1] / UNIT, at[2] / UNIT - 24, 0), chooses(house, OHB_ARM_DEAD_ON);
        for (; b->actors.actor[house].state != OHB_STATE_RUIN && steps < 600; steps++) g_ask[house].does = OHB_ASKS_FIRE, fly(1);
        CHECK(steps < 600 && pilot(house)->kills == 1 && pilot(house)->hit == 1 + house && !pilot(0)->kills && !pilot(0)->hit);
        put(house, -100, 40, 0, 0), g_ask[house].does = 0;
    }
    fly(2);
    CHECK(g_s.goal[HOUSES].done && g_s.goal[GATE].done && all_after(3, DOWN));
    /* One goes down. The others are after the next one too, but their arrow goes on pointing to the way down. */
    put(0, 200, -50, 0, 0), fly(1);
    CHECK(g_s.goal[DOWN].done && all_after(3, UNDER));
    fly(1);
    CHECK(pilot(0)->there[2] == 100 * UNIT && pilot(1)->there[2] == 0 && pilot(1)->there[0] == 200 * UNIT && pilot(1)->distance > 280);
    ohb_match_look(&g_f, 1);
    CHECK(ohb_goal_shown(b) == DOWN && b->now == UNDER && ohb_goal_words(b, ohb_goal_shown(b), words) && !strcmp(words, "Enter Tunnel"));
    ohb_match_look(&g_f, 0);
    CHECK(ohb_goal_shown(b) == UNDER);
    ohb_match_look(&g_f, -1);
    put(0, 200, -50, 100, 0), fly(2);
    CHECK(all_after(3, UP));
    put(1, 200, 40, 200, 0), fly(1);                     /* up again: that anybody does who is there */
    CHECK(g_s.goal[UP].done && g_s.goal[GATE_2].done && all_after(3, SOON));
    ohb_match_look(&g_f, 0);
    CHECK(ohb_goal_shown(b) == UP);                      /* and he who is still down has to go there */
    ohb_match_look(&g_f, -1);
    /* Its time runs out for all at once, and only as fast as for one; nobody can put it off. */
    const int32_t left = g_s.goal[SOON].time;
    fly(60);
    CHECK(left - g_s.goal[SOON].time == 60 * (UNIT / 60));
    g_ask[1].does = OHB_ASKS_NEXT_GOAL, fly(1);
    CHECK(all_after(3, SOON));
    put(2, 0, 40, -200, 0), fly(3);
    CHECK(g_s.goal[SOON].done && !g_s.goal[SOON].time && all_after(3, JUMP));
    /* A beacon of one's is there for the others as well. */
    put(1, 50, 60, 70, 0), g_ask[1].does = OHB_ASKS_BEACON, fly(1);
    CHECK(b->goals == GOALS_OF_IT + 2 && g_s.goal[GOALS_OF_IT + 1].aim == OHB_BEACON && ohb_within(g_s.goal[GOALS_OF_IT + 1].at, g_f.several.ship[1].at, 2 * UNIT));
    g_ask[0].does = OHB_ASKS_NEXT_GOAL, fly(1);
    CHECK(pilot(0)->now == GOALS_OF_IT + 1 && pilot(1)->now == JUMP);
    /* The first at the jump zone wins it for all. */
    CHECK(!g_f.several.over);
    put(2, 100, 6, -200, 0), fly(1);
    CHECK(b->won && g_f.several.over > 0 && !b->failed);
    ohb_pilot_hurt(b, 1, 3 * UNIT, -1), fly(20 * 60);
    CHECK(!pilot(1)->deaths && g_f.several.over > 19 * UNIT && !g_f.several.round);   /* nothing counts any more, and it stays so */
}
static void lost_ones(void) {
    OhbBattle *b = &g_s.battle;
    /* As long as one flies the others have another ship, where the mission began; and no sooner than after five seconds. */
    sets_out(2, 0);
    CHECK(pilot(0)->player.easy && !g_f.several.over);
    done_before(DOWN), ohb_pilot_hurt(b, 1, 6 * UNIT, -1), fly(1);
    CHECK(pilot(1)->arms.hull <= 0 && !g_f.several.over);
    g_ask[1].does = OHB_ASKS_FIRE, fly(240);
    CHECK(pilot(1)->arms.hull <= 0);
    g_ask[1].does = 0, fly(70);
    CHECK(pilot(1)->arms.hull == UNIT && pilot(1)->now == DOWN && pilot(1)->player.easy && ohb_within(g_f.several.ship[1].at, (const int32_t[3]){ 0, 17 * UNIT, 0 }, 10 * UNIT) && pilot(1)->deaths == 1);
    /* He gives his ship up; and with the other's it has failed. */
    fly(130), g_ask[0].does = OHB_ASKS_ANOTHER, fly(1);
    CHECK(pilot(0)->arms.hull <= 0 && pilot(0)->deaths == 1 && !b->failed);
    ohb_pilot_hurt(b, 1, 6 * UNIT, -1), fly(1);
    CHECK(b->failed && g_f.several.over > 0 && !strcmp(g_s.shown, "Your mission failed"));
    fly(600);
    CHECK(pilot(0)->arms.hull <= 0 && pilot(1)->arms.hull <= 0);
    /* Too late. */
    sets_out(2, 1);
    CHECK(!pilot(0)->player.easy);
    done_before(SOON), g_s.goal[SOON].time = UNIT / 2, fly(29);
    CHECK(!b->failed);
    fly(2);
    CHECK(b->failed && g_f.several.over > 0);
}
/* What lies there is for each of them once; but a message, and a part of the super weapon, for all at once. */
static void for_each(void) {
    OhbBattle *b = &g_s.battle;
    OhbArms with[OHB_PILOTS];
    sets_out(3, 1);
    const int32_t at[3] = { -100 * UNIT, 40 * UNIT, 0 };
    const int first = b->gifts, had = pilot(0)->arms.ammunition[OHB_ARM_VIPER][0];
    ohb_gift_left(b, at, OHB_GIFT_VIPER);
    CHECK(b->gifts == first + 1);
    #define THERE(i, n) put(i, g_s.gift[n].at[0] / UNIT, g_s.gift[n].at[1] / UNIT, g_s.gift[n].at[2] / UNIT, 0)
    THERE(0, first), fly(30);
    CHECK(pilot(0)->arms.ammunition[OHB_ARM_VIPER][0] == had + 20 && g_s.gift[first].kind == OHB_GIFT_VIPER && g_s.gift[first].taken_for == 1);
    THERE(1, first), fly(30);
    CHECK(pilot(0)->arms.ammunition[OHB_ARM_VIPER][0] == had + 20 && pilot(1)->arms.ammunition[OHB_ARM_VIPER][0] == had + 20 && g_s.gift[first].taken_for == 3 && pilot(2)->arms.ammunition[OHB_ARM_VIPER][0] == had);
    /* Another one in his seat has not had it. */
    g_ask[0].here = 0, fly(1), g_ask[0].here = 5, fly(1);
    CHECK(g_s.gift[first].taken_for == 2 && pilot(0)->now == FIRST);
    g_s.pilot[2].arms.parts = 0x7F, ohb_gift_left(b, at, OHB_GIFT_PART + 7), THERE(2, first + 1), fly(1);
    CHECK(pilot(2)->arms.parts == 0xFF && pilot(2)->arms.weapon == OHB_ARM_SUPER && pilot(0)->arms.parts == 0x80 && pilot(1)->arms.parts == 0x80 && g_s.gift[first + 1].kind < 0);
    /* Whoever comes later, or has another ship, has what the others have of it. */
    g_ask[0].here = 0, fly(1), g_ask[0].here = 5, fly(1);
    CHECK(pilot(0)->arms.parts == 0xFF && pilot(0)->arms.ammunition[OHB_ARM_SUPER][0] == -1);

    /* What each has left goes along into the next mission, for whoever still sits there. */
    done_before(JUMP), g_s.pilot[1].arms.ammunition[OHB_ARM_MIRV][0] = 3, g_s.pilot[1].arms.hull = 5;
    put(2, 100, 6, -200, 0), fly(1);
    CHECK(b->won);
    uint32_t bits = ohb_match_takes(&g_f, with);
    CHECK(bits == 7 && with[1].ammunition[OHB_ARM_MIRV][0] == 3);
    g_ask[0].here = g_ask[1].here = g_ask[2].here = 0;
    sets_out(0, 1);
    memcpy(g_f.several.brings, with, sizeof with), g_f.several.bring = bits;
    g_ask[1].here = 2, fly(1);
    CHECK(pilot(1)->arms.ammunition[OHB_ARM_MIRV][0] == 3 && pilot(1)->arms.hull == UNIT && pilot(1)->arms.target == -1);
    g_ask[1].here = 0, fly(1), g_ask[1].here = 2, fly(1);
    CHECK(!pilot(1)->arms.ammunition[OHB_ARM_MIRV][0] && pilot(1)->arms.ammunition[OHB_ARM_DEAD_ON][0] == 20);
    /* After one that has failed they begin with what everyone begins with. */
    fly(130), ohb_pilot_hurt(b, 1, 6 * UNIT, -1), fly(1);
    CHECK(b->failed && !ohb_match_takes(&g_f, with) && !with[1].ammunition[OHB_ARM_DEAD_ON][0] && !with[1].parts);
}

/* Between a floor and a ceiling with no room for a ship: it is his own fault. */
static void crushed(void) {
    begin((OhbRules){ OHB_EACH, 0, 0, 14, 0 }, 2);
    for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) g_w.terrain.cave[z][x].floor = -51 * 256, g_w.terrain.cave[z][x].ceiling = -49 * 256 - 128;
    put(1, 0, -50, 30, 0), fly(3);
    CHECK(pilot(1)->deaths == 1 && !pilot(0)->kills && !pilot(1)->kills);
}

/* Ground that has moved in one flight and not in the other is where it was after that one's bytes. */
static void put_back(void) {
    static uint8_t bytes[2 << 20];
    begin((OhbRules){ OHB_EACH, 0, 0, 15, 0 }, 2);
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
static void anything(int together) {
    uint32_t seed = 1996;
    #define RND(n) ((seed = seed * 1664525u + 1013904223u) >> 8) % (n)
    if (together) sets_out(8, 3); else begin((OhbRules){ OHB_EACH, 5, 60, 16, 0 }, 8);
    for (int i = 0; i < 6000; i++) {
        for (int k = 0; k < OHB_PILOTS; k++) {
            OhbAsk *a = &g_ask[k];
            if (!(i % 20)) a->turn = (int16_t)(RND(65536) - 32768), a->up = (int16_t)(RND(65536) - 32768), a->roll = (int16_t)(RND(65536) - 32768);
            a->does = (uint16_t)(RND(65536)), a->chosen = (uint8_t)(RND(256));
            if (RND(500)) a->does &= (uint16_t)~OHB_ASKS_ANOTHER;
            if (!(RND(400))) a->here = (uint8_t)(RND(256));
        }
        fly(1);
    }
    CHECK(together ? g_s.battle.goals > GOALS_OF_IT + 5 : g_f.several.round > 0);
}

int main(void) {
    beginning(), shots(), sides(), missiles(), fights(), crushed(), put_back(), to_do(), lost_ones(), for_each(), anything(0), anything(1);
    ohb_scene_end(&g_s), ohb_world_free(&g_w);
    puts(g_failed ? "match: FAILED" : "match: ok");
    return g_failed;
}
