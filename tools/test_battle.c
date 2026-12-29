/*
 * test_battle.c - a flight that shoots (src/engine/battle, src/engine/flight) in a
 * world made up here: what a weapon does to a thing, a missile that goes after
 * one, mines, the energy, the turbo, the cloak, a ship that is lost, the
 * scenes that the game flies by itself, a flight that is kept in bytes, and
 * one that goes on from a file of the original's.
 * No game files; ctest runs it (HELLBENDER_GEOMETRY_ONLY).
 */
#include "cinema.h"
#include "keep.h"
#include "map.h"
#include "original.h"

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

/* A flight written into a file of the original's, and another that goes on from there. The file is made up, too: it has what the original
 * would have written of the same level, and what we do not know of it stays as it was. */
static uint8_t *g_file;
static void number(uint32_t address, int32_t is) {
    const size_t at = ohb_hel_at(address, sizeof is);
    CHECK(at);
    memcpy(g_file + at, &is, sizeof is);
}
static OhbQuake g_boxes[2], g_wave;
static OhbLamp g_lamp;
/* In a world of its own, as its files have it. */
static int goes_on(OhbFlight *f, OhbScene *scene, OhbWorld *world, size_t size) {
    static OhbQuake box[2], ground;
    static OhbLamp lamp;
    memcpy(box, g_boxes, sizeof box), ground = g_wave, lamp = g_lamp;
    *world = g_w, world->quakes = (OhbQuakes){ &ground, box, 1, 2 }, world->lamps.lamp = &lamp;
    world->terrain.ground[3][40].height = 10 * 256;
    world->shape = malloc((size_t)g_w.shapes * sizeof *world->shape), memcpy(world->shape, g_w.shape, (size_t)g_w.shapes * sizeof *world->shape);
    CHECK(ohb_flight_begin(f, world, scene, 1, NULL));
    memset(world->changes, 0, sizeof world->changes);
    return ohb_original_back(f, g_file, size);
}
static void over(OhbScene *scene, OhbWorld *world) { ohb_scene_end(scene), free(world->shape); }
static int refused(void) {
    static OhbWorld world;
    static OhbScene scene;
    OhbFlight f;
    const int is = !goes_on(&f, &scene, &world, OHB_HEL_SIZE);
    over(&scene, &world);
    return is;
}
static void theirs(void) {
    static OhbWorld world;
    static OhbScene scene;
    static OhbPatch first[2];
    static OhbLampKind kind = { .shines = OHB_SHINES_AHEAD | OHB_SHINES_NEAR, .toughness = 3 };
    const OhbControls c = { { 0, UNIT / 3, 0, 0, 0, 0 }, 0, 0, 0, 1, 0, 1, 1 };
    OhbFlight f;
    OhbOriginal is;
    /* A box that has gone up, the switch that watches it, a wave, and a lamp that shines two ways. */
    g_boxes[0] = (OhbQuake){ .layer = 1, .x = 18, .z = 3, .x1 = 18, .z1 = 3, .lit = -1, .watches = -1, .on = 1, .high = 20 * 256, .bottom_now = 0, .top_now = 5 * 256 };
    g_boxes[1] = (OhbQuake){ .layer = 1, .x = 19, .z = 3, .x1 = 19, .z1 = 3, .on = 1, .is_switch = 1, .lit = -1, .watches = -1 };
    g_wave = (OhbQuake){ .layer = 0, .x = 40, .z = 3, .x1 = 40, .z1 = 3, .on = 1, .high = 5 * 256 };
    g_lamp = (OhbLamp){ .x = 7, .z = 9, .layer = OHB_HIT_BOX, .side = 2, .left = 3 };
    begin();
    strcpy(g_w.file.heights, "MADEUP.RAW"), strcpy(g_w.file.music, "MADEUP.HMI");
    g_w.terrain.ground[3][20].height = 10 * 256;
    ohb_world_patch(&g_w, 1, 0, &first[0]), ohb_world_patch(&g_w, 2, 0, &first[1]), g_w.first = first, g_w.firsts = 2;
    OhbQuake box[2], wave = g_wave;
    OhbLamp lamp = g_lamp;
    memcpy(box, g_boxes, sizeof box);
    g_w.quakes = (OhbQuakes){ &wave, box, 1, 2 }, g_w.lamps = (OhbLamps){ &kind, &lamp, 1, 1 };
    choose(OHB_ARM_VIPER);
    for (int i = 0; i < 200; i++) ohb_flight_step(&g_f, &c, &(OhbTriggers){ .fire = 1 }, STEP);
    g_w.terrain.ground[3][40].height = 5 * 256, wave.state = OHB_QUAKE_TOP, wave.since = 4242, wave.ways = 1;
    box[0].bottom_now = 15 * 256, box[0].top_now = 20 * 256, box[0].state = OHB_QUAKE_TOP, box[0].ways = 1, box[1].watches = 0, box[1].lit = 1;
    g_w.terrain.box[3][18] = (OhbBlock){ .bottom = 15 * 256, .top = 20 * 256 };
    lamp.blinks = 1, lamp.state = OHB_LAMP_OFF, lamp.since = 777, lamp.left = 1;
    strcpy(g_s.music, "GUARD.HMI"), g_s.headlight = 1;

    CHECK(ohb_hel_at(0x782030u, 202000) == OHB_HEL_HEAD && ohb_hel_at(0x5B3830u, 64) == 243904 && ohb_hel_at(0x505394u, 4) == OHB_HEL_HEIGHTS - 4 && !ohb_hel_at(0x505394u, 8) && !ohb_hel_at(0x50C8D8u, 4));
    g_file = calloc(1, OHB_HEL_SIZE);
    CHECK(!ohb_original_read(&is, g_file, OHB_HEL_SIZE));
    strcpy((char *)g_file, "Somebody"), strcpy((char *)g_file + 20, "Nobody"), strcpy((char *)g_file + 40, "hellbender"), g_file[100] = 4, g_file[104] = 2, g_file[108] = 1;
    memset(g_file + ohb_hel_at(0x5B3664u, 4), 0xAB, 4);   /* no part of our flight */
    strcpy((char *)g_file + ohb_hel_at(0x666CDCu, 40), "madeup.raw"), strcpy((char *)g_file + ohb_hel_at(0x666E1Cu, 40), "madeup.hmi");
    number(0x611C18u, 4), number(0x512628u, 1), number(0x781848u, MANY);
    number(0x75B0E0u + 0xC, 40), number(0x75B0E0u + 0x10, 3), number(0x75B0E0u + 0x14, 40), number(0x75B0E0u + 0x18, 3);
    for (int i = 0; i < 2; i++) number(0x763D90u + 184u * (uint32_t)i + 0xC, 18 + i), number(0x763D90u + 184u * (uint32_t)i + 0x10, 3);
    for (uint32_t i = 0; i < 2; i++) number(0x5C13A0u + 80u * i + 0x3C, 9), number(0x5C13A0u + 80u * i + 0x40, 7), number(0x5C13A0u + 80u * i + 0x44, 1), number(0x5C13A0u + 80u * i + 0x48, 2);
    for (int x = 0; x < OHB_CELLS; x++) for (int z = 0; z < OHB_CELLS; z++) {
        const int16_t high[3] = { 10 * 256, g_w.terrain.cave[z][x].floor, g_w.terrain.cave[z][x].ceiling };
        for (int k = 0; k < 3; k++) memcpy(g_file + OHB_HEL_HEIGHTS + (size_t)((k * OHB_CELLS + x) * OHB_CELLS + z) * 2, &high[k], 2);
    }
    CHECK(ohb_original_put(&g_f, g_file, OHB_HEL_SIZE));
    /* Where the original looks for it. A byte of the quakes' state and of the switch's sides stands beside others. */
    static const struct { uint32_t at; int32_t is; } there[] = {
        { 0x763D90u, 1 }, { 0x763D90u + 4, OHB_QUAKE_TOP << 16 }, { 0x763D90u + 0x40, 1 }, { 0x763D90u + 0x44, 20 * 256 }, { 0x763D90u + 0x48, 15 * 256 }, { 0x763D90u + 0xB0, -1 }, { 0x763D90u + 184 + 0x8C, 1 << 16 },
        { 0x763D90u + 184 + 0xB0, 0 }, { 0x75B0E0u + 4, OHB_QUAKE_TOP << 16 }, { 0x75B0E0u + 0x44, 4242 }, { 0x75B0E0u + 0x48, 1 }, { 0x5C13A0u + 0x2C, 2 }, { 0x5C13A0u + 80 + 0x30, 0 }, { 0x5C13A0u + 80 + 0x34, 777 }, { 0x5C13A0u + 0x4C, 1 },
        { 0x612220u, OHB_ARM_VIPER }, { 0x512624u, 1 }, { 0x5B3664u, (int32_t)0xABABABABu } };
    for (size_t i = 0; i < sizeof there / sizeof *there; i++) {
        int32_t it;
        memcpy(&it, g_file + ohb_hel_at(there[i].at, 4), 4);
        if (it != there[i].is) printf("0x%X is %d, not %d\n", (unsigned)there[i].at, (int)it, (int)there[i].is), g_failed = 1;
    }
    CHECK(!strcmp((const char *)g_file + ohb_hel_at(0x666E1Cu, 40), "GUARD.HMI") && !strcmp((const char *)g_file + ohb_hel_at(0x628390u, 20), "MADEUP.HMI"));
    CHECK(ohb_original_read(&is, g_file, OHB_HEL_SIZE) && is.head.mission == 4 && is.head.place == 2 && !strcmp(is.head.callsign, "Nobody") && is.difficulty == 1);
    CHECK(is.arms.weapon == OHB_ARM_VIPER && is.arms.hull == g_s.battle.arms.hull && !memcmp(is.arms.ammunition, g_s.battle.arms.ammunition, sizeof is.arms.ammunition));

    CHECK(goes_on(&f, &scene, &world, OHB_HEL_SIZE));
    CHECK(!memcmp(f.ship.at, g_f.ship.at, sizeof f.ship.at) && !memcmp(f.ship.angle, g_f.ship.angle, sizeof f.ship.angle) && g_f.ship.velocity[2] && !f.ship.velocity[2]);   /* there, and at rest */
    for (int i = 0; i < MANY; i++) CHECK(!memcmp(&scene.battle.actors.actor[i], thing(i), sizeof(OhbActor)));
    CHECK(!memcmp(&scene.battle.arms.ammunition, &g_s.battle.arms.ammunition, sizeof scene.battle.arms.ammunition) && scene.battle.arms.weapon == OHB_ARM_VIPER && scene.headlight && !strcmp(scene.music, "GUARD.HMI"));
    CHECK(world.terrain.ground[3][40].height == 5 * 256 && world.changes[0][2] == 1 && world.changes[0][1] && world.terrain.box[3][18].bottom == 15 * 256 && world.terrain.box[3][18].top == 20 * 256);
    CHECK(world.quakes.ground[0].state == OHB_QUAKE_TOP && world.quakes.ground[0].since == 4242 && world.quakes.ground[0].ways == 1);
    CHECK(world.quakes.box[0].state == OHB_QUAKE_TOP && world.quakes.box[0].top_now == 20 * 256 && world.quakes.box[1].watches == 0 && world.quakes.box[1].lit == 1);
    CHECK(world.lamps.lamp[0].blinks && world.lamps.lamp[0].state == OHB_LAMP_OFF && world.lamps.lamp[0].since == 777 && world.lamps.lamp[0].left == 1);
    uint8_t *again = malloc(OHB_HEL_SIZE);
    memcpy(again, g_file, OHB_HEL_SIZE);
    CHECK(ohb_original_put(&f, again, OHB_HEL_SIZE) && !memcmp(again, g_file, OHB_HEL_SIZE));
    over(&scene, &world);
    /* Another mission's, or one in which something points at nothing. */
    CHECK(!goes_on(&f, &scene, &world, OHB_HEL_SIZE - 1));
    over(&scene, &world);
    static const struct { uint32_t at; int32_t is; } wrong[] = {
        { 0x666CDCu, 'x' }, { 0x781848u, MANY + 1 }, { 0x75B0E0u + 0xC, 41 }, { 0x75B0E0u + 0x18, 4 }, { 0x763D90u + 184 + 0x10, 4 }, { 0x763D90u + 184 + 0xB0, 2 }, { 0x6283ACu, OHB_GOALS + 1 }, { 0x6283ACu, -1 }, { 0x671980u, OHB_GIFTS + 1 },
        { 0x6283BCu, 77 }, { 0x612220u, OHB_WEAPONS }, { 0x50E6FCu, MANY }, { 0x512628u, 9 } };
    for (size_t i = 0; i < sizeof wrong / sizeof *wrong; i++) {
        number(wrong[i].at, wrong[i].is);
        if (!refused()) printf("0x%X = %d is taken\n", (unsigned)wrong[i].at, (int)wrong[i].is), g_failed = 1;
        memcpy(g_file, again, OHB_HEL_SIZE);
    }
    CHECK(!refused());
    g_file[OHB_HEL_HEIGHTS + (100 * OHB_CELLS + 100) * 2 + 1]++;   /* ground that nothing moves */
    CHECK(refused());
    memcpy(g_file, again, OHB_HEL_SIZE), number(0x512628u, 4);
    CHECK(!ohb_original_read(&is, g_file, OHB_HEL_SIZE));
    memcpy(g_file, again, OHB_HEL_SIZE), number(0x611C18u, 23), g_file[100] = 23;   /* there are no more than 23 missions */
    CHECK(!ohb_original_read(&is, g_file, OHB_HEL_SIZE));
    /* A switch that has not looked yet. */
    memcpy(g_file, again, OHB_HEL_SIZE), box[1].watches = box[1].lit = -1;
    CHECK(ohb_original_put(&g_f, g_file, OHB_HEL_SIZE) && g_file[ohb_hel_at(0x763D90u + 184 + 0x8E, 1)] == 255);
    CHECK(goes_on(&f, &scene, &world, OHB_HEL_SIZE) && world.quakes.box[1].lit == -1 && world.quakes.box[1].watches == -1);
    over(&scene, &world);
    g_w.quakes = (OhbQuakes){ 0 }, g_w.lamps = (OhbLamps){ 0 }, g_w.terrain.ground[3][40].height = 10 * 256, g_w.terrain.box[3][18] = (OhbBlock){ 0 };
    free(again), free(g_file);
}

int main(void) {
    make();
    beginning(), rockets(), lasers(), missiles(), chosen(), lost(), from_above(), by_itself(), headlight(), kept(), theirs();
    ohb_scene_end(&g_s), free(g_w.shape->model.point), free(g_w.shape);
    puts(g_failed ? "battle: FAILED" : "battle: ok");
    return g_failed;
}
