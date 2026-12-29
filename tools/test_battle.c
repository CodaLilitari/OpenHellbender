/*
 * test_battle.c - a flight that shoots (src/engine/battle, src/engine/flight) in a
 * world made up here: what a weapon does to a thing, a missile that goes after
 * one, mines, the energy, the turbo, the cloak, a ship that is lost, the
 * scenes that the game flies by itself, and a flight that is kept in bytes.
 * No game files; ctest runs it (HELLBENDER_GEOMETRY_ONLY).
 */
#include "cinema.h"
#include "keep.h"
#include "map.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { UNIT = 0x10000, STEP = UNIT / 60, HOUSE = 0, FLYER = 1, FRIEND = 2, MANY = 4 };
static int g_failed;
#define CHECK(what) do { if (!(what)) printf("line %d: %s\n", __LINE__, #what), g_failed = 1; } while (0)

static OhbWorld g_w;
static OhbScene g_s;
static OhbFlight g_f;
static OhbThingType g_type[3];
static OhbThing g_thing[MANY];
static OhbActor *thing(int i) { return &g_s.battle.actors.actor[i]; }

/* Level ground at 10 units; a house ahead of the ship, a flyer behind it to the right, a friend far to the left, and a house in a cave. */
static void make(void) {
    static const int32_t at[MANY][3] = { { 0, 26, 60 }, { 25, 40, 70 }, { -60, 26, 20 }, { 0, -50, 60 } };
    for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) {
        g_w.terrain.ground[z][x].height = 10 * 256;
        g_w.terrain.cave[z][x].floor = -60 * 256, g_w.terrain.cave[z][x].ceiling = -40 * 256;
        g_w.terrain.cave_box[z][x].bottom = g_w.terrain.cave_box[z][x].top = -255 * 128;
    }
    OhbShape *s = g_w.shape = calloc(1, sizeof *s);
    strcpy(s->name, "cube.bin");
    s->model.point = malloc(8 * sizeof *s->model.point), s->model.points = 8, s->model.divisor = UNIT, s->model.frames = 1;
    for (int i = 0; i < 8; i++) for (int a = 0; a < 3; a++) s->model.point[i][a] = i >> a & 1 ? 3 * UNIT : -3 * UNIT;
    g_w.shapes = 1;
    for (int i = 0; i < 3; i++) {
        OhbThingType *t = &g_type[i];
        strcpy(t->model, "cube.bin"), strcpy(t->ruin, "cube.bin"), strcpy(t->said, i == HOUSE ? "a house" : i == FLYER ? "a flyer" : "a friend");
        t->kind = i == HOUSE ? 0 : 17, t->friendly = i == FRIEND;
        t->damage[0] = t->damage[1] = t->damage[2] = UNIT;
    }
    g_type[HOUSE].damage[1] = UNIT / 2;                  /* lasers do half */
    for (int i = 0; i < MANY; i++) {
        g_thing[i] = (OhbThing){ i == 3 ? HOUSE : i, 1000 * UNIT, { at[i][0] * UNIT, at[i][1] * UNIT, at[i][2] * UNIT }, { 0, 0, 0 } };
        if (i == 0) g_thing[i].toughness = 4 * UNIT;
    }
    g_w.things = (OhbThings){ g_type, g_thing, 3, MANY };
    g_w.file.clouds = 400;
}
static void begin(void) {
    ohb_scene_end(&g_s);
    CHECK(ohb_flight_begin(&g_f, &g_w, &g_s, 1, NULL));
}
static void fly(int steps, OhbTriggers t) {
    OhbControls c;
    memset(&c, 0, sizeof c), c.boost = 1, c.level = 1;
    for (int i = 0; i < steps; i++) ohb_flight_step(&g_f, &c, &t, STEP), t.chosen = 0, t.next = t.previous = t.target = 0;
}
static void choose(int weapon) { fly(1, (OhbTriggers){ .chosen = 1u << weapon }); }
static int about(int32_t a, int32_t b, int32_t by) { return abs(a - b) <= by; }

static void beginning(void) {
    const OhbBattle *b = &g_s.battle;
    begin();
    CHECK(b->arms.hull == UNIT && b->arms.weapon == OHB_ARM_VALKYRIE && b->arms.target == -1);
    CHECK(b->arms.ammunition[OHB_ARM_DEAD_ON][0] == 20 && b->arms.ammunition[OHB_ARM_SERVO_KINETIC][0] == -1 && b->arms.ammunition[OHB_ARM_MIRV][0] == 0);
    CHECK(b->actors.nears == 3);                         /* not the one in the cave */
    const OhbActorType *t = ohb_actor_type(&b->actors, thing(0));
    CHECK(about(t->high[0], 3 * UNIT, 8) && about(t->low[1], -3 * UNIT, 8) && about(t->middle[2], 0, 8) && about(t->size, (int32_t)(5.196 * UNIT), 32));
    CHECK(ohb_scene_solids(&g_s).things == 1);           /* one flies against houses, and into the others */
    ohb_scene_end(&g_s);
    CHECK(ohb_flight_begin(&g_f, &g_w, &g_s, 3, NULL) && thing(0)->toughness == 8 * UNIT);   /* harder, and they take more */
}
/* Rockets fly straight ahead, two units a shot from the middle to the sides, into the house. */
static void rockets(void) {
    const OhbBattle *b = &g_s.battle;
    begin(), choose(OHB_ARM_DEAD_ON);
    CHECK(b->arms.weapon == OHB_ARM_DEAD_ON);
    const int32_t was = thing(0)->toughness;
    int steps = 0;
    while (thing(0)->toughness == was && steps < 240) fly(1, (OhbTriggers){ .fire = steps < 2 }), steps++;
    CHECK(steps < 240 && b->arms.ammunition[OHB_ARM_DEAD_ON][0] == 19 && b->hit == thing(0));
    CHECK(was - thing(0)->toughness == ohb_weapon[OHB_ARM_DEAD_ON].damage || thing(0)->toughness <= 0);
    int blasts = 0;
    for (int i = 0; i < OHB_BLASTS; i++) blasts += b->blast[i].life > 0;
    CHECK(blasts > 0 && g_s.noises > 0);
    while (thing(0)->toughness > 0 && steps < 2000) fly(1, (OhbTriggers){ .fire = 1 }), steps++;
    CHECK(thing(0)->toughness <= 0 && b->destroyed[0] == 1);
    fly(1, (OhbTriggers){ 0 });
    CHECK(!thing(0)->near && b->actors.nears == 2 && ohb_scene_solids(&g_s).things == 0);
}
/* A laser costs the weapons' energy, and the ship has more for them; a house feels half of it. */
static void lasers(void) {
    const OhbBattle *b = &g_s.battle;
    begin(), choose(OHB_ARM_SERVO_KINETIC);
    const int32_t full = b->arms.weapon_energy, was = thing(0)->toughness;
    fly(2, (OhbTriggers){ .fire = 1 });
    CHECK(b->arms.weapon_energy < full);
    int shots = 0;
    for (int i = 0; i < OHB_SHOTS; i++) shots += b->shot[i].speed != 0;
    CHECK(shots == 2 && b->shot[0].weapon == OHB_ARM_SERVO_KINETIC && b->shot[0].owner == 0);
    fly(120, (OhbTriggers){ 0 });
    const int32_t did = was - thing(0)->toughness, one = ohb_weapon[OHB_ARM_SERVO_KINETIC].damage;
    CHECK(did == one || did == one / 2 || about(did, one, 2));   /* both bolts, half each */
    const int32_t left = b->arms.weapon_energy, whole = b->arms.energy, shield = b->arms.shield;
    fly(1, (OhbTriggers){ .to_weapons = 1 });
    CHECK(b->arms.weapon_energy == left + 0x2000 && about(b->arms.energy, whole - 0x2000, 8));
    fly(1, (OhbTriggers){ .to_shield = 1 });
    CHECK(b->arms.shield == shield + 0x2000 && about(b->arms.energy, whole - 0x4000, 8));
    for (int i = 0; i < 20; i++) fly(1, (OhbTriggers){ .to_shield = 1 });
    CHECK(b->arms.energy < 256 && b->arms.shield <= UNIT && b->arms.shield + b->arms.energy > UNIT - 0x2100 + shield - 0x8000);
}
/* Vipers go after what flies, Scorchers after the rest, and nobody after a friend. */
static void missiles(void) {
    const OhbBattle *b = &g_s.battle;
    begin(), choose(OHB_ARM_VIPER);
    CHECK(b->arms.target == 1);
    choose(OHB_ARM_CRUISE);
    CHECK(b->arms.target == -1);                         /* the last one will not do */
    fly(1, (OhbTriggers){ 0 });
    CHECK(b->arms.target == 0);
    fly(1, (OhbTriggers){ .target = 1 });
    CHECK(b->arms.target == 0);                          /* the only one */
    choose(OHB_ARM_VALKYRIE);
    CHECK(b->arms.target == -1);
    choose(OHB_ARM_VIPER);
    const int32_t was = thing(1)->toughness;
    fly(2, (OhbTriggers){ .fire = 1 });
    CHECK(b->missile[0].speed && b->missile[0].target == 1);
    fly(400, (OhbTriggers){ 0 });
    CHECK(thing(1)->toughness < was && thing(2)->toughness == 1000 * UNIT);
    int smoke = 0;
    begin(), choose(OHB_ARM_VIPER), fly(2, (OhbTriggers){ .fire = 1 }), fly(20, (OhbTriggers){ 0 });
    for (int i = 0; i < OHB_PUFFS; i++) smoke += b->puff[i].life > 0;
    CHECK(smoke > 0);
}
static void chosen(void) {
    const OhbBattle *b = &g_s.battle;
    begin(), fly(1, (OhbTriggers){ .previous = 1 });
    const int32_t other = b->arms.weapon;
    CHECK(other != OHB_ARM_VALKYRIE && b->arms.ammunition[other][0]);
    fly(1, (OhbTriggers){ .next = 1 });
    CHECK(b->arms.weapon == OHB_ARM_VALKYRIE);
    choose(OHB_ARM_MIRV);
    CHECK(b->arms.weapon == OHB_ARM_VALKYRIE);           /* he has none */
    fly(30, (OhbTriggers){ .turbo = 1 });
    CHECK(b->arms.weapon == OHB_ARM_TURBO && b->arms.ammunition[OHB_ARM_TURBO][0] < 0xFFFF && g_s.turbo);
    fly(1, (OhbTriggers){ 0 });
    CHECK(b->arms.weapon == OHB_ARM_VALKYRIE && !g_s.turbo);
    const int32_t energy = b->arms.energy;
    fly(30, (OhbTriggers){ .cloak = 1 });
    CHECK(b->hidden && b->arms.energy < energy && !strcmp(g_s.shown, "Cloaking"));
    fly(2, (OhbTriggers){ 0 });
    CHECK(!b->hidden);
}
/* Without anything left the ship falls, and five seconds later the mission is over; or there is another one where it began. */
static void lost(void) {
    OhbBattle *b = &g_s.battle;
    begin();
    const int32_t shield = b->arms.shield;
    ohb_player_hurt(b, 100);
    CHECK(b->arms.shield < shield && g_s.shaken);
    for (int i = 0; i < 400 && b->arms.hull > 0; i++) b->player.struck = 0, ohb_player_hurt(b, 400);
    CHECK(b->arms.hull <= 0);
    int steps = 0;
    b->all_done = 0, b->goal[0].aim = OHB_CHECKPOINT;       /* there is something left to do */
    while (ohb_flight_end(&g_f) == OHB_FLIES_ON && steps < 2000) fly(1, (OhbTriggers){ .fire = 1 }), steps++;
    CHECK(steps > 290 && steps < 2000 && ohb_flight_end(&g_f) == OHB_HAS_LOST);
    b->goal[0].aim = OHB_DESTROY_ONE;                    /* the last fight at the asteroids: he goes on without the ship */
    CHECK(ohb_flight_end(&g_f) == OHB_HAS_EJECTED);
    b->goal[0].aim = OHB_CHECKPOINT;
    ohb_flight_again(&g_f);
    CHECK(ohb_flight_end(&g_f) == OHB_FLIES_ON && b->arms.hull == UNIT && about(g_f.ship.at[1], 26 * UNIT, UNIT) && about(g_f.ship.at[2], 0, UNIT));
    fly(60, (OhbTriggers){ .fire = 1 });
    int shots = 0;
    for (int i = 0; i < OHB_SHOTS; i++) shots += b->shot[i].speed != 0;
    CHECK(shots > 0);                                    /* and it shoots again */
}

/* The made-up world from above: no textures, so it is dark; a box and a cave are where they are, the first row is the highest z. */
static void from_above(void) {
    static uint32_t map[OHB_MAP_SIDE * OHB_MAP_SIDE];
    OhbTerrain *t = &g_w.terrain;
    const OhbCave was = t->cave[5][7];
    CHECK(ohb_map(map, &g_w, 0));
    int all = 1;
    for (int i = 0; i < OHB_MAP_SIDE * OHB_MAP_SIDE; i++) all &= map[i] >> 24 == 255;
    CHECK(all);
    for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) t->cave[z][x].ceiling = t->cave[z][x].floor;
    t->cave[5][7] = (OhbCave){ .floor = -1000, .ceiling = -10 };
    CHECK(ohb_map(map, &g_w, 1));
    int open = 0;
    for (int i = 0; i < OHB_MAP_SIDE * OHB_MAP_SIDE; i++) open += map[i] == 0xFF000000u;
    CHECK(open == OHB_MAP_CELL * OHB_MAP_CELL && map[(OHB_MAP_SIDE - 1 - 5 * OHB_MAP_CELL) * OHB_MAP_SIDE + 7 * OHB_MAP_CELL] == 0xFF000000u);
    t->cave[5][7] = was;
}

/* The eye comes down on a ship that waits, then goes round one that leaves for the stars. */
static void by_itself(void) {
    static OhbCinema c;
    const OhbBattle *b = &g_s.battle;
    int steps = 0, off = 0, bangs = 0, shields = 0;
    begin();
    CHECK(ohb_cinema_begin(&c, &g_f, OHB_ARRIVES) && about(ohb_cinema_eye(&c, 1).at[1], 110 * UNIT, 256) && ohb_cinema_eye(&c, 1).ahead[1] < -0.999f);
    while (ohb_cinema_step(&c, &g_f, STEP)) steps++;
    CHECK(about(steps, 82 * 60 / 16, 2) && about(ohb_cinema_eye(&c, 1).at[1], 28 * UNIT, UNIT / 2) && about(g_f.ship.at[1], 26 * UNIT, 256));
    begin();
    const int32_t shield = b->arms.shield;
    CHECK(ohb_cinema_begin(&c, &g_f, OHB_LEAVES));
    for (steps = 0; ohb_cinema_step(&c, &g_f, STEP); steps++) {
        const OhbFrame eye = ohb_cinema_eye(&c, 1);
        double far = 0;
        for (int i = 0; i < 3; i++) { const double way = (eye.at[i] - g_f.ship.at[i]) / 65536.0; far += way * way; }
        if (steps < 475) off += far < 3.9 || far > 4.1;  /* two units away, till he leaves the eye behind */
        for (int i = 0; i < g_s.noises; i++) bangs += !strcmp(g_s.noise[i].name, "blast4.wav");
        shields += g_s.shield != 0;
    }
    CHECK(about(steps, 11 * 60, 3) && !off && bangs == 1 && about(shields, 15, 2) && b->hidden);
    CHECK(g_f.ship.at[1] > 150 * UNIT && b->arms.hull == UNIT && about(b->arms.shield, shield, 0x1000));
    begin(), g_f.ship.at[1] = -50 * UNIT;
    CHECK(!ohb_cinema_begin(&c, &g_f, OHB_ARRIVES) && !ohb_cinema_begin(&c, &g_f, OHB_LEAVES));   /* not in a cave */
}

/* The headlight costs a little, and goes out with the last of the energy. */
static void headlight(void) {
    OhbBattle *b = &g_s.battle;
    begin();
    const int32_t energy = b->arms.energy;
    fly(1, (OhbTriggers){ .headlight = 1 });
    CHECK(g_s.headlight);
    for (int i = 0; i < 600; i++) fly(1, (OhbTriggers){ 0 });
    CHECK(g_s.headlight && b->arms.energy < energy && b->arms.energy > energy - 0x600);
    fly(1, (OhbTriggers){ .headlight = 1 });
    CHECK(!g_s.headlight);
    b->arms.energy = 7, fly(1, (OhbTriggers){ .headlight = 1 });
    CHECK(!g_s.headlight);
}
/* One that goes on from what was kept of another is the same from then on. */
static void kept(void) {
    static OhbWorld world;
    static OhbScene scene;
    static OhbPatch first;                               /* where something can move */
    OhbFlight f;
    const OhbControls c = { { 0, UNIT / 3, 0, 0, 0, 0 }, 0, 0, 0, 1, 0, 1, 1 };
    begin();
    ohb_world_patch(&g_w, 1, 0, &first), g_w.first = &first, g_w.firsts = 1;
    choose(OHB_ARM_VIPER), fly(200, (OhbTriggers){ .fire = 1 }), g_w.terrain.ground[3][20].height = 5 * 256, g_w.changes[0][1]++;
    /* A switch already triggered in this flight follows box zero the next
     * time it moves. Loading the level starts with that link unknown. */
    OhbQuake boxes[] = {
        { .layer = 1, .x = 18, .z = 3, .lit = -1, .watches = -1 },
        { .layer = 1, .x = 19, .z = 3, .on = 1, .is_switch = 1, .lit = 0, .watches = 0, .ways = 2 }
    };
    OhbQuake loaded[] = { boxes[0], boxes[1] };
    loaded[1].watches = -1;
    g_w.quakes.box = boxes, g_w.quakes.boxes = 2;
    const size_t n = ohb_keep(&g_f, NULL, 0);
    uint8_t *a = malloc(n), *b = malloc(n);
    int past = 0;
    memset(b, 0xA5, n);
    CHECK(ohb_keep(&g_f, a, n) == n && ohb_keep(&g_f, b, n / 2) == n);
    for (size_t i = n / 2; i < n; i++) past += b[i] != 0xA5;
    CHECK(!past);                                        /* no more than there is room for */
    world = g_w, world.quakes.box = loaded, world.terrain.ground[3][20].height = 10 * 256, memset(world.changes, 0, sizeof world.changes);
    world.shape = malloc((size_t)g_w.shapes * sizeof *world.shape), memcpy(world.shape, g_w.shape, (size_t)g_w.shapes * sizeof *world.shape);   /* a list of its own: it grows, and may move then */
    CHECK(ohb_flight_begin(&f, &world, &scene, 1, NULL) && ohb_keep_back(&f, a, n) && world.changes[0][1] == 1 && world.terrain.ground[3][20].height == 5 * 256);
    CHECK(loaded[1].watches == 0 && loaded[1].ways == 2 && loaded[1].lit == 0);
    world.terrain.box[3][18].bottom = g_w.terrain.box[3][18].bottom = 1;
    for (int i = 0; i < 300; i++) ohb_flight_step(&g_f, &c, &(OhbTriggers){ .fire = i % 100 < 50 }, STEP), ohb_flight_step(&f, &c, &(OhbTriggers){ .fire = i % 100 < 50 }, STEP);
    CHECK(boxes[1].lit == 1 && loaded[1].lit == 1);
    const size_t m = ohb_keep(&g_f, NULL, 0);
    a = realloc(a, m), b = realloc(b, m);
    CHECK(ohb_keep(&g_f, a, m) == m && ohb_keep(&f, b, m) == m && !memcmp(a, b, m));
    /* Older saves have only the ways byte here. Never infer a link to
     * the first box, or accept a saved index past the last one. */
    boxes[1].watches = -1;
    CHECK(ohb_keep(&g_f, a, m) == m && ohb_keep_back(&f, a, m) && loaded[1].watches == -1 && loaded[1].ways == 2);
    boxes[1].watches = 2;
    CHECK(ohb_keep(&g_f, a, m) == m && !ohb_keep_back(&f, a, m));
    boxes[1].watches = 0;
    CHECK(ohb_keep(&g_f, a, m) == m);
    CHECK(!ohb_keep_back(&f, a, m - 1));
    a[0] ^= 1;
    CHECK(!ohb_keep_back(&f, a, m));
    ohb_scene_end(&scene), free(a), free(b), free(world.shape);
    g_w.quakes = world.quakes = (OhbQuakes){ 0 };
}

int main(void) {
    make();
    beginning(), rockets(), lasers(), missiles(), chosen(), lost(), from_above(), by_itself(), headlight(), kept();
    ohb_scene_end(&g_s), free(g_w.shape->model.point), free(g_w.shape);
    puts(g_failed ? "battle: FAILED" : "battle: ok");
    return g_failed;
}
