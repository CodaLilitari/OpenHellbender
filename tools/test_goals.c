/*
 * test_goals.c - what there is to do in a mission and what one picks up on the
 * way, in a made-up world without game files: from gate to gate, targets,
 * tunnels, an escort, a message, a guardian and the way out; beacons, a time
 * that runs out, and every kind of gift.
 */
#undef NDEBUG                                            /* a release build must not leave the tests out */
#include "scene.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { UNIT = 0x10000, THINGS = 6 };
static int g_failed;
#define CHECK(ok) ((ok) ? (void)0 : (void)(g_failed = 1, printf("goals: line %d: %s\n", __LINE__, #ok)))

/* A battle with nothing but lists, a plain at 0 with caves under it, and who listens. */
static struct { OhbGround ground[OHB_CELLS][OHB_CELLS]; OhbBlock box[OHB_CELLS][OHB_CELLS], cave_box[OHB_CELLS][OHB_CELLS]; OhbCave cave[OHB_CELLS][OHB_CELLS]; } g_map;
static OhbBattle g_b;
static OhbActor g_actor[THINGS];
static OhbActorType g_type[1];
static OhbGoal g_goal[OHB_GOALS + 1];
static OhbGift g_gift[OHB_GIFTS + 1];
static OhbBlast g_blast[OHB_BLASTS];
static OhbPiece g_piece[OHB_PIECES];
static OhbFlash g_flash[OHB_FLASHES];
static OhbBurst g_burst[OHB_BURSTS];
static char g_said[256], g_shown[64], g_music[32];
static int g_began[8], g_begins, g_number;

static int32_t chance(void *who) { (void)who; return 0x4000; }
static int sound(void *who, const char *name, OhbSoundOf of, const int32_t at[3]) { (void)who, (void)of, (void)at, (void)name; return 0; }
static void say(void *who, int32_t n) { (void)who; g_number = n; }
static void say_of(void *who, const char *name) { (void)who; if (name[0]) strcat(strcat(g_said, name), " "); }
static void show(void *who, const char *text, int32_t seconds) { (void)who, (void)seconds; strcpy(g_shown, text); }
static void begins(void *who, int32_t goal) { (void)who; if (g_begins < 8) g_began[g_begins++] = goal; }
static void music(void *who, const char *name) { (void)who; strcpy(g_music, name ? name : "back"); }
static int32_t size(void *who, int32_t kind) { (void)who, (void)kind; return UNIT; }

static void begin(const OhbObjectives *file) {
    static OhbHeights h;
    h = (OhbHeights){ g_map.ground, g_map.box, g_map.cave, g_map.cave_box };
    memset(g_actor, 0, sizeof g_actor), memset(g_type, 0, sizeof g_type), memset(g_gift, 0, sizeof g_gift), memset(g_goal, 0, sizeof g_goal);
    for (int i = 0; i < THINGS; i++) g_actor[i].toughness = g_actor[i].whole = 200, g_actor[i].at[0] = (i + 1) * 100 * UNIT, g_actor[i].at[1] = 4 * UNIT;
    g_type[0].radius = UNIT;
    g_b = (OhbBattle){ .blast = g_blast, .piece = g_piece, .flash = g_flash, .burst = g_burst, .goal = g_goal, .gift = g_gift, .ground = h, .alone = 1, .clouds = 80 * UNIT, .seconds = UNIT / 50,
                       .actors = { .actor = g_actor, .type = g_type, .actors = THINGS, .types = 1 }, .eye = g_b.ship.at,
                       .host = { .chance = chance, .sound = sound, .say = say, .say_of = say_of, .show = show, .begins = begins, .music = music, .gift_size = size } };
    ohb_player_begin(&g_b), g_b.arms.hull = 0x8000;
    g_said[0] = g_shown[0] = g_music[0] = 0, g_begins = g_number = 0;
    ohb_goals_begin(&g_b, file);
}
static void go(int32_t x, int32_t y, int32_t z) { g_b.ship.at[0] = x * UNIT, g_b.ship.at[1] = y * UNIT, g_b.ship.at[2] = z * UNIT, ohb_goals_step(&g_b); }
#define AIM g_goal[g_b.now].aim
#define FILE_OF(list) (&(OhbObjectives){ list, (int)(sizeof list / sizeof *list) })
#define AT(x, y, z) { (x) * UNIT, (y) * UNIT, (z) * UNIT }

/* Two targets, a way down and a checkpoint there, up again, and out. */
static void mission(void) {
    static OhbObjectiveFile f[] = {
        { .aim = OHB_START, .at = AT(0, 20, 0) },
        { .aim = OHB_DESTROY, .numbers = 2, .number = { 0, 1 }, .done_sound = "both.wav", .near_sound = "near.wav", .text = "Destroy both." },
        { .aim = OHB_CHECKPOINT, .at = AT(0, 0, 200), .done_sound = "point.wav" },
        { .aim = OHB_WAY_DOWN, .at = AT(0, 0, 300), .done_sound = "down.wav" },
        { .aim = OHB_CHECKPOINT, .at = AT(0, -40, 400) },
        { .aim = OHB_WAY_UP, .at = AT(0, 0, 500), .done_sound = "up.wav" },
        { .aim = OHB_CHECKPOINT, .at = AT(50, 0, 500) },
        { .aim = OHB_JUMP, .at = AT(0, 10, -300) } };
    char words[48];
    begin(FILE_OF(f));
    /* A gate before each way down and up and before the jump zone, one after the way up, and an end. */
    static const int32_t all[] = { OHB_START, OHB_DESTROY, OHB_CHECKPOINT, OHB_SYNC, OHB_WAY_DOWN, OHB_CHECKPOINT, OHB_SYNC, OHB_WAY_UP, OHB_SYNC, OHB_CHECKPOINT, OHB_SYNC, OHB_JUMP, OHB_LAST };
    CHECK(g_b.goals == 13 && g_b.now == 1 && g_goal[0].done && g_goal[12].optional);
    for (int i = 0; i < g_b.goals; i++) CHECK(g_goal[i].aim == all[i]);
    CHECK(g_goal[1].number[0] == 2 && g_goal[1].number[2] == 1 && g_goal[1].at[0] == g_actor[0].at[0]);

    go(100, 10, -200);                                   /* the first of the two is straight north of him: heading 0 */
    CHECK(g_b.distance == 200 && g_b.bearing == 0x8000 && !g_b.close && !g_said[0] && ohb_goal_words(&g_b, 1, words) && !strcmp(words, "Destroy Target"));
    g_b.ship.angle[2] = 0x4000, go(100, 10, -70);
    CHECK(g_b.distance == 70 && g_b.bearing == 0x4000 && !strcmp(g_said, "near.wav "));          /* he looks east: to the left of him */
    g_b.ship.angle[2] = 0, go(100, 10, -70), CHECK(!strcmp(g_said, "near.wav "));                /* once */
    ohb_goal_next(&g_b), CHECK(g_b.now == 2);
    ohb_goal_next(&g_b), CHECK(g_b.now == 1);                                                    /* a gate that is closed */
    ohb_goal_previous(&g_b), CHECK(g_b.now == 2);
    g_said[0] = 0, go(10, 10, 230);
    CHECK(!strcmp(g_said, "point.wav ") && g_goal[2].done && g_b.now == 1 && !strcmp(g_shown, "Checkpoint") && g_begins == 1 && g_began[0] == 2);
    g_actor[0].toughness = 0, go(0, 10, 0), CHECK(g_b.there[0] == g_actor[1].at[0] && g_b.now == 1 && ohb_goal_left(&g_b));
    g_actor[1].state = OHB_STATE_RUIN, CHECK(!ohb_goal_left(&g_b)), go(0, 10, 0);
    CHECK(g_goal[1].done && g_goal[3].done && g_b.now == 4 && g_begins == 3 && g_began[1] == 1 && g_began[2] == 3 && ohb_goal_left(&g_b));   /* and the gate with it */
    go(0, 5, 300), CHECK(g_b.now == 4);                                                          /* he is over it */
    go(0, -5, 300), CHECK(g_b.now == 5 && !strcmp(g_shown, "Enter Tunnel"));
    go(0, -40, 400), CHECK(g_b.now == 7 && g_goal[6].done);
    go(0, -5, 500), CHECK(g_b.now == 7);
    go(0, 5, 500), CHECK(g_b.now == 9 && g_goal[8].done && !strcmp(g_shown, "Exit Tunnel"));
    go(50, 5, 500), CHECK(g_b.now == 11 && AIM == OHB_JUMP && g_number == 87 && !g_b.all_done);
    go(0, 40, -300), CHECK(!g_b.won);                                                            /* too high for it */
    go(0, 20, -290), CHECK(g_b.won && !g_b.failed);
}
/* A friend that has to get away, a message to pick up, one with a name, and its guardian's music. */
static void others(void) {
    static OhbObjectiveFile f[] = {
        { .aim = OHB_START }, { .aim = OHB_ESCORT, .numbers = 1, .number = { 2 }, .done_sound = "away.wav" }, { .aim = OHB_SYNC }, { .aim = OHB_MESSAGE, .numbers = 1, .number = { 0 } }, { .aim = OHB_SYNC },
        { .aim = OHB_GUARDIAN, .numbers = 1, .number = { 3 }, .music = "boss.mod", .done_sound = "boss.wav" }, { .aim = OHB_SYNC }, { .aim = OHB_BEACON_HERE, .at = AT(0, 0, 100) }, { .aim = OHB_SYNC },
        { .aim = OHB_DESTROY_ONE, .numbers = 1, .number = { 4 } }, { .aim = OHB_LAST, .priority = 1 } };
    char words[48];
    begin(FILE_OF(f));
    go(0, 10, 0), CHECK(g_b.there[0] == 300 * UNIT && ohb_goal_words(&g_b, 1, words) && !strcmp(words, "Escort Ship"));
    g_actor[2].toughness = 0, go(0, 10, 0), CHECK(g_b.now == 3 && !strcmp(g_said, "away.wav "));

    ohb_gift_left(&g_b, (int32_t[3])AT(20, 30, 20), OHB_GIFT_MESSAGE);
    go(0, 10, 0), CHECK(g_b.there[0] == 20 * UNIT && g_b.now == 3);
    ohb_gifts_step(&g_b), CHECK(!g_goal[3].done);
    memcpy(g_b.ship.at, g_gift[0].at, 12), ohb_gifts_step(&g_b), CHECK(g_goal[3].done && g_gift[0].kind < 0 && g_number == 85);
    ohb_goals_step(&g_b), CHECK(AIM == OHB_GUARDIAN && !strcmp(g_music, "boss.mod") && !strcmp(g_shown, "Mission Goal Ahead!"));

    g_actor[3].toughness = 99, go(0, 10, 0), CHECK(ohb_goal_words(&g_b, 5, words) && !strcmp(words, "Guardian: 49%"));
    g_actor[3].toughness = 0, go(0, 10, 0), CHECK(AIM == OHB_BEACON_HERE && !strcmp(g_music, "back") && !strcmp(g_shown, "Guardian Destroyed") && !ohb_goal_words(&g_b, 5, words));
    int burning = 0;
    for (int i = 0; i < OHB_BLASTS; i++) burning += g_blast[i].life != 0;
    CHECK(burning > 0);

    go(0, 10, 50), ohb_goal_beacon(&g_b, 1), go(0, 10, 50), CHECK(AIM == OHB_BEACON_HERE && !strcmp(g_shown, "Beacon launched"));   /* not there */
    go(3, 10, 95), ohb_goal_beacon(&g_b, 2), go(3, 10, 95), CHECK(AIM == OHB_DESTROY_ONE);
    CHECK(g_b.goals == 13 && g_goal[12].aim == OHB_BEACON);
    for (int i = 0; i < 9; i++) ohb_goal_beacon(&g_b, 3 + i);
    CHECK(g_b.goals == 21 && g_goal[11].number[0] == 11 && g_goal[12].number[0] == 2);           /* the eleventh takes the place of the first */
    go(0, 10, 0), CHECK(!g_b.won), g_actor[4].toughness = -5, go(0, 10, 0), CHECK(g_b.won);
}
/* He is told of the last twenty seconds and the last ten, and is too late then. */
/* Roid 4 lists a jump beyond Nyx. Defeating the final target early does
 * not skip the preceding objectives. Once it counts, a live pilot wins
 * without visiting that jump. The ejection outcome is in test_battle. */
static void final_target(void) {
    static OhbObjectiveFile f[] = {
        { .aim = OHB_START }, { .aim = OHB_CHECKPOINT, .at = AT(0, 0, 100) }, { .aim = OHB_SYNC },
        { .aim = OHB_DESTROY_ONE, .numbers = 1, .number = { 4 } }, { .aim = OHB_JUMP, .at = AT(0, 10, -300) } };
    for (int alive = 0; alive <= 1; alive++) {
        begin(FILE_OF(f));
        g_actor[4].toughness = 0;
        go(0, 10, 0), CHECK(AIM == OHB_CHECKPOINT && !g_b.won);
        go(0, 10, 100), CHECK(AIM == OHB_DESTROY_ONE && !g_b.won);
        if (!alive) g_b.arms.hull = 0;
        go(0, 10, 100), CHECK(g_b.won == alive && !g_b.all_done && !g_b.failed);
    }
}

static void late(void) {
    static OhbObjectiveFile f[] = { { .aim = OHB_START }, { .aim = OHB_CHECKPOINT, .at = AT(0, 0, 400), .time = 21 * UNIT }, { .aim = OHB_CHECKPOINT, .at = AT(0, 0, 450) } };
    begin(FILE_OF(f));
    ohb_goal_next(&g_b), CHECK(g_b.now == 1);                                                    /* that one first */
    int said = 0, last = 0;
    for (int i = 0; i < 21 * 50 - 2; i++) { go(0, 10, 0); if (g_number != last) said++, last = g_number; }
    CHECK(!g_b.failed && !strcmp(g_said, "20-sec.wav ") && said == 10 && last == 170);
    for (int i = 0; i < 4; i++) go(0, 10, 0);
    CHECK(g_b.failed && !g_b.won);
    g_goal[1].time = 0, go(0, 10, 400), go(0, 10, 450), go(0, 10, 0), CHECK(g_b.all_done);       /* no jump zone: all of it is done */
}
static int32_t gift(int kind) {                          /* its sentence, or its line when it says nothing */
    OhbGift g = { { 0, 0, 0 }, kind, UNIT, 0 };
    g_number = 0;
    const int got = ohb_gift_taken(&g_b, &g);
    CHECK(got == (g.kind < 0));
    return got ? g_number : -g_number;
}
static void gifts(void) {
    static OhbObjectiveFile f[] = { { .aim = OHB_START }, { .aim = OHB_CHECKPOINT } };
    begin(FILE_OF(f));
    OhbArms *a = &g_b.arms;
    a->hull = 0x4000, a->energy = 0x2000;
    CHECK(gift(OHB_GIFT_RAPID_FIRE) == 16 && a->ammunition[OHB_ARM_RAPID_FIRE][0] == 100 && gift(OHB_GIFT_DEAD_ON) == 17 && a->ammunition[OHB_ARM_DEAD_ON][0] == 40);
    CHECK(gift(OHB_GIFT_VIPER) == 19 && a->ammunition[OHB_ARM_VIPER][0] == 25 && gift(OHB_GIFT_MINES) == 23 && a->ammunition[OHB_ARM_MINE][0] == 5);
    CHECK(gift(OHB_GIFT_HULL) == 74 && a->hull == 0x8000 && gift(OHB_GIFT_HULL_HALF) == 75 && a->hull == 0xFFFF && gift(OHB_GIFT_HULL_WHOLE) == -78);
    CHECK(gift(OHB_GIFT_ENERGY) == 72 && a->energy == 0x6000 && gift(OHB_GIFT_ENERGY_HALF) == 72 && gift(OHB_GIFT_ENERGY_FULL) == 39 && a->energy == 0xFFFF && gift(OHB_GIFT_ENERGY) == -77);
    a->ammunition[OHB_ARM_TURBO][0] = 5, CHECK(gift(OHB_GIFT_TURBO) == 0 && a->ammunition[OHB_ARM_TURBO][0] == 0xFFFF && gift(1) == 0 && gift(31) == 0);
    for (int i = 0; i < 7; i++) CHECK(gift(OHB_GIFT_PART + i) == 67 && a->weapon != OHB_ARM_SUPER);
    CHECK(gift(OHB_GIFT_PART + 7) == 68 && a->weapon == OHB_ARM_SUPER && a->ammunition[OHB_ARM_SUPER][0] == -1);

    ohb_gift_left(&g_b, (int32_t[3])AT(5, 1, 5), 0), CHECK(g_b.gifts == 1 && g_gift[0].at[1] == 2 * UNIT);          /* two of its sizes over the ground, */
    ohb_gift_left(&g_b, (int32_t[3])AT(5, 200, 5), 0), CHECK(g_gift[1].at[1] == 160 * UNIT);                       /* and not over the clouds */
    for (int i = 0; i < 400; i++) ohb_gift_left(&g_b, (int32_t[3])AT(5, 9, 5), 0);
    CHECK(g_b.gifts == OHB_GIFTS && !g_gift[OHB_GIFTS].size);
}

int main(void) {
    mission(), others(), final_target(), late(), gifts();
    puts(g_failed ? "goals: FAILED" : "goals: ok");
    return g_failed;
}
