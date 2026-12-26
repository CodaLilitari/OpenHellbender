/*
 * test_net.c - several machines in one: a host and those who join him
 * (src/engine/net) over a line that loses packets, holds them up, doubles them
 * and turns them round. Each has its own clock, frame rate and flight; programs
 * fly for the players. It looks at whether all of them have flown the same
 * fight in the end, to the last bit, and at how much of it they had to fly
 * twice. ctest runs it with a world made up (HELLBENDER_GEOMETRY_ONLY); with the
 * player's files it takes one of the game's:
 *
 *   test_net [GAME.POD STARTUP.POD LEVEL [seconds [seed]]]
 */
#include "session.h"
#include "world_made_up.h"

#include <math.h>
#include <stdio.h>

enum { MACHINES = 8, UNDER_WAY = 8192, MILLI = 1000 };
static int g_failed;
#define CHECK(what) ((what) ? (void)0 : (printf("line %d: %s\n", __LINE__, #what), (void)(g_failed = 1)))

static uint32_t g_seed = 1;
static uint32_t rnd(uint32_t n) { g_seed = g_seed * 1664525u + 1013904223u; return (g_seed >> 8) % n; }

typedef struct { int32_t delay, jitter, lost, twice; } Wire;   /* milliseconds, one way; of 1000 packets */
typedef struct {
    OhbSession session;
    OhbWorld   world[2];
    OhbScene   scene[2];
    int        flies, worlds;                            /* it is switched on */
    int64_t    stands;                                   /* until then it does nothing, as when a window is moved about */
    OhbBot     hand;                                     /* the player's */
    int64_t    next, offset;                             /* when it looks again; and what its clock says more than the others' */
    int32_t    frame, fast;                              /* microseconds between two pictures; and how much too fast its clock goes, in a million */
    Wire       wire;
    char       why[96];
    int        lines, losses, comes, went, taunts;
    char       line[OHB_LINE];
} Machine;
static Machine g_m[MACHINES + 1];
static struct { int64_t at; int to, from, size; uint8_t bytes[OHB_PACKET]; } g_way[UNDER_WAY];
static int g_most;                                       /* none of them is beyond this one */
static int64_t g_now;
static OhbPod g_game, g_startup;
static const char *g_level;
static int g_seconds = 4;                                /* each part of it */
static double g_off[MACHINES + 1], g_worst[MACHINES + 1];   /* how far the others' ships are shown from where they are */
static int g_offs[MACHINES + 1];
static int g_other = -1;                                 /* this one's files are not the others' */
static int g_damage;                                     /* of 1000 packets, so many have a bit turned */

static int g_unnoticed;                                  /* ... and a sum that is right all the same */
static void seal(uint8_t *bytes, int size) {
    const uint32_t sum = ohb_packet_sum(bytes, size - 4);
    for (int i = 0; i < 4; i++) bytes[size - 4 + i] = (uint8_t)(sum >> 8 * i);
}

static int g_house[MACHINES + 1] = { 0, 1, 2, 3, 4, 5, 6, 7, 8 };   /* the last number of its address */
static OhbAddress address(int n) { return (OhbAddress){ 4, { 10, 0, 0, (uint8_t)g_house[n] } }; }
static int at(const OhbAddress *a) {
    for (int i = 0; i <= MACHINES; i++) if (g_house[i] == a->is[3]) return i;
    return -1;
}
static void carry(int from, int to, const uint8_t *bytes, int size) {
    if (to < 0) return;                                  /* nobody lives there any more */
    const Wire *a = &g_m[from].wire, *b = &g_m[to].wire;
    if ((int)rnd(1000) < a->lost + b->lost) return;
    for (int copies = (int)rnd(1000) < a->twice + b->twice ? 2 : 1; copies--;) for (int i = 0; i < UNDER_WAY; i++) {
        if (g_way[i].size) continue;
        if (!g_m[to].flies) return;
        g_way[i].at = g_now + (int64_t)(a->delay + b->delay) * MILLI + (int64_t)rnd((uint32_t)(a->jitter + b->jitter) * MILLI + 1);
        g_way[i].to = to, g_way[i].from = from, g_way[i].size = size, memcpy(g_way[i].bytes, bytes, (size_t)size);
        if ((int)rnd(1000) < g_damage) {
            g_way[i].bytes[5 + rnd((uint32_t)size - 5)] ^= (uint8_t)(1u << rnd(8));
            if (g_unnoticed) seal(g_way[i].bytes, size);
        }
        if (i >= g_most) g_most = i + 1;
        break;
    }
}
static void sends(void *ctx, const OhbAddress *to, const uint8_t *bytes, int size) { carry((int)((Machine *)ctx - g_m), at(to), bytes, size); }
static void ends(Machine *m) {
    for (int i = 0; i < m->worlds; i++) ohb_scene_end(&m->scene[i]), ohb_world_free(&m->world[i]);
    m->worlds = 0;
}
static int begins(void *ctx, const char *level, const OhbRules *rules, OhbFlight *flight[2]) {
    Machine *m = (Machine *)ctx;
    ends(m);
    for (int i = 0; i < 2 && flight[i]; i++) {
        if (g_level) { if (!ohb_world_load(&m->world[i], &g_game, &g_startup, level, NULL)) return 0; } else ohb_made_up(&m->world[i]);
        if (!g_level && rules->sides == OHB_TOGETHER) ohb_made_up_mission(&m->world[i]);
        m->worlds++;
        if ((int)(m - g_m) == g_other) m->world[i].terrain.ground[64][64].height++;
        if (!ohb_match_begin(flight[i], &m->world[i], &m->scene[i], rules)) return 0;
    }
    return 1;
}
static void told(void *ctx, OhbTold what, int who, int number, const char *text) {
    Machine *m = (Machine *)ctx;
    (void)who, (void)number;
    if (what == OHB_TOLD_LINE) m->lines++, snprintf(m->line, sizeof m->line, "%s", text);
    if (what == OHB_TOLD_LOST) m->losses++;
    if (what == OHB_TOLD_COMES) m->comes++;
    if (what == OHB_TOLD_GOES) m->went++;
    if (what == OHB_TOLD_TAUNT) m->taunts++;
}
static int64_t clock_of(const Machine *m) { return g_now + m->offset + g_now / 1000000 * m->fast; }
static void switch_on(int n, const char *name) {
    Machine *m = &g_m[n];
    const OhbSessionHost h = { m, sends, begins, NULL, told };
    OhbSeat me = { .of = OHB_SEAT_PLAYER, .looks = (uint8_t)(1 + n % OHB_LOOKS), .team = (uint8_t)(n & 1), .ready = 1 };
    snprintf(me.name, sizeof me.name, "%s", name);
    const Wire wire = m->wire;
    memset(&m->lines, 0, sizeof *m - offsetof(Machine, lines));
    m->wire = wire, m->flies = 1, m->next = g_now, m->frame = 1000000 / (n % 3 == 0 ? 60 : n % 3 == 1 ? 144 : 40), m->offset = (int64_t)rnd(1000000) * 977, m->fast = (int32_t)rnd(400) - 200;
    ohb_bot_begin(&m->hand, 1000 + g_seed + (uint32_t)n, n & 3);
    if (n) { const OhbAddress to = address(0); ohb_session_join(&m->session, &h, &to, &me, g_seed + 7u * (uint32_t)n, clock_of(m)); }
    else {
        const OhbSetUp set = { "a test", { 0 }, OHB_EACH, 0, 0, 0 };
        ohb_session_host(&m->session, &h, &set, &me, g_seed, clock_of(m));
        snprintf(m->session.set.level, sizeof m->session.set.level, "%s", g_level ? g_level : "MADE UP");
    }
}
static void switch_off(int n, const char *why) { ohb_session_end(&g_m[n].session, why), ends(&g_m[n]), g_m[n].flies = 0; }
/* One of its pictures: what has come since the last one, the steps that are due, and what there is to send. */
static void looks(int n) {
    Machine *m = &g_m[n];
    OhbSession *s = &m->session;
    for (int i = 0; i < g_most; i++) if (g_way[i].size && g_way[i].to == n && g_way[i].at <= g_now) {
        const OhbAddress from = address(g_way[i].from);
        ohb_session_heard(s, &from, g_way[i].bytes, g_way[i].size, clock_of(m)), g_way[i].size = 0;
    }
    for (int i = ohb_session_due(s, clock_of(m)); i-- > 0;) {
        const OhbFlight *f = ohb_session_flight(s);
        ohb_session_fly(s, s->me >= 0 && s->phase == OHB_FIGHTS && f->scene->pilot[s->me].here ? ohb_bot_asks(&m->hand, NULL, f, s->me, -1) : (OhbAsk){ 0 });
    }
    ohb_session_tell(s, clock_of(m));
    for (int i = 0; i < OHB_PILOTS && !s->hosts && s->phase == OHB_FIGHTS; i++) {
        if (i == s->me || !s->ahead.scene->pilot[i].here) continue;
        const float *o = s->off[i].at;
        const double off = sqrt((double)(o[0] * o[0] + o[1] * o[1] + o[2] * o[2]));
        g_off[n] += off, g_offs[n]++;
        if (off > g_worst[n]) g_worst[n] = off;
    }
}
static void run(int seconds) {
    for (const int64_t end = g_now + (int64_t)seconds * 1000000; g_now < end; g_now += 250) {
        while (g_most && (!g_way[g_most - 1].size || !g_m[g_way[g_most - 1].to].flies)) g_way[--g_most].size = 0;
        for (int i = 0; i <= MACHINES; i++) if (g_m[i].flies && g_now >= g_m[i].next && g_now >= g_m[i].stands) looks(i), g_m[i].next = g_now + g_m[i].frame + (int64_t)rnd((uint32_t)g_m[i].frame / 4);
    }
}
/* The flight ahead, taken back to the truth, is the truth: with the ground and all. */
static void goes_back(OhbSession *s) {
    static uint8_t bytes[2 << 20], more[1 << 20];
    const size_t n = ohb_match_keep(&s->truth, OHB_SAME_BYTES, bytes, sizeof bytes);
    CHECK(n <= sizeof bytes && ohb_match_keep_back(&s->ahead, OHB_SAME_BYTES, bytes, n));
    CHECK(ohb_match_sum(&s->truth, more, sizeof more) == ohb_match_sum(&s->ahead, more, sizeof more));
    CHECK(!memcmp(&s->truth.world->terrain, &s->ahead.world->terrain, offsetof(OhbTerrain, has_light)));
    s->again = 1;                                        /* and ahead again with the next picture */
}
/* All who fly have the same truth: the sums that they have of the same steps, and there are some. */
static void same(int players) {
    int with = 0;
    for (int i = 1; i <= MACHINES; i++) {
        const OhbSession *a = &g_m[0].session, *b = &g_m[i].session;
        int compared = 0;
        if (!g_m[i].flies || b->phase != OHB_FIGHTS) continue;
        with++;
        for (int k = 0; k < 8; k++) if (a->sum_of[k] && a->sum_of[k] == b->sum_of[k]) CHECK(a->sum[k] == b->sum[k]), compared++;
        CHECK(compared > 2), CHECK(!b->lost_steps), goes_back(&g_m[i].session);
        CHECK(b->ahead.scene->pilot[b->me].here && b->seat[b->me].of == OHB_SEAT_PLAYER);
    }
    CHECK(with == players);
}
/* How the next seconds of it go. */
static void report(const char *what) {
    static struct { uint32_t redone, lates; uint64_t in, out; } was[MACHINES + 1];
    const OhbSession *h = &g_m[0].session;
    for (int pass = 0; pass < 2; pass++) {
        int32_t kills = 0;
        for (int i = 0; i < OHB_PILOTS; i++) kills += h->truth.scene->pilot[i].kills;
        if (pass) printf("%s: %.0f s, %d down, sum %08x\n", what, h->settled / 60.0, kills, (unsigned)h->sum[h->settled / OHB_STEPS % 8]);
        for (int i = 1; i <= MACHINES; i++) {
            const OhbSession *s = &g_m[i].session;
            if (!g_m[i].flies || s->phase != OHB_FIGHTS) continue;
            const uint32_t lates = h->line[s->me].lates;
            const double t = g_seconds;
            if (pass) printf("  %d: %3d ms there and back, %2d steps ahead, each flown %4.1f times more, %.1f%% of its asks too late, %4.1f kB/s in, %4.1f out; the others' ships %.2f units off, %.1f at the most\n", i,
                             (int)(s->line[0].ping / 1000), (int)(s->step - 1 - s->settled), (s->redone - was[i].redone) / 60.0 / t, (lates - was[i].lates) / 0.6 / t,
                             (double)(s->bytes_in - was[i].in) / 1000.0 / t, (double)(s->bytes_out - was[i].out) / 1000.0 / t, g_off[i] / (g_offs[i] ? g_offs[i] : 1), g_worst[i]);
            was[i].redone = s->redone, was[i].lates = lates, was[i].in = s->bytes_in, was[i].out = s->bytes_out, g_off[i] = g_worst[i] = 0, g_offs[i] = 0;
        }
        if (!pass) run(g_seconds);
    }
}

/* A mission that they fly together: what one of them does is done for all; and once it is over they go on into the next one with what they have left. */
static void together(int players) {
    OhbSession *s = &g_m[0].session;
    const OhbSetUp was = s->set;
    OhbSetUp mission = was;
    int left[OHB_PILOTS] = { 0 }, seconds = 0;
    mission.sides = OHB_TOGETHER, mission.difficulty = 1;
    if (g_level) snprintf(mission.level, sizeof mission.level, "IOWAH");
    ohb_session_set(s, &mission);
    const int wing = ohb_session_bot(s, "Wing", 5, 0, 3);
    CHECK(wing >= 0);
    if (wing < 0) return;
    run(1);
    for (int i = 0; i <= MACHINES; i++) if (g_m[i].flies) g_m[i].hand.skill = 3;
    CHECK(ohb_session_start(s));
    const uint32_t before = s->bot[wing].chance;
    run(g_seconds), same(players), report("a mission together");
    /* The arena bot is still here. The other one joined in the room. */
    int people = 0, bots = 0;
    for (int i = 0; i < OHB_PILOTS; i++) if (s->truth.scene->pilot[i].here) {
        people += s->seat[i].of == OHB_SEAT_PLAYER;
        bots += s->seat[i].of == OHB_SEAT_BOT;
    }
    printf("mission seats: %d players, %d bots\n", people, bots);
    CHECK(people == players + 1 && bots == 2);
    CHECK(s->ways && s->bot[wing].chance != before && s->bot[wing].skill == 3);
    CHECK(s->seat[wing].of == OHB_SEAT_BOT && s->truth.scene->pilot[wing].here == 5);
    CHECK(g_m[3].session.seat[wing].of == OHB_SEAT_BOT && g_m[3].session.truth.scene->pilot[wing].here == 5);
    CHECK(g_m[3].session.truth.scene->battle.goal[1].aim != OHB_START && g_m[3].session.truth.several.rules.difficulty == 1);
    for (; seconds < 1500 && !s->truth.several.over; seconds++) run(1);
    const OhbBattle *b = &s->truth.scene->battle;
    int lost = 0;
    for (int i = 0; i < OHB_PILOTS; i++) lost += b->pilot[i].deaths;
    printf("%s after %d s, %d ships lost\n", b->failed ? "it has failed" : s->truth.several.over ? "it is won" : "it is not over", seconds + g_seconds * 2, lost);
    run(3), same(players);
    CHECK(s->truth.several.over > 2 << 16 && !b->failed);
    for (int i = 1; i <= MACHINES; i++) if (g_m[i].flies) CHECK(g_m[i].session.truth.scene->battle.won == b->won && g_m[i].session.truth.several.over > 2 << 16);
    for (int i = 0; i < OHB_PILOTS; i++) if (b->pilot[i].here) left[i] = b->pilot[i].arms.ammunition[OHB_ARM_DEAD_ON][0];
    s->bot[wing].given_up = 2;                         /* a fresh allowance, even when the level repeats */
    CHECK(ohb_session_goes_on(s, g_level ? "IOWAH2" : mission.level));
    CHECK(!s->bot[wing].given_up && s->bot[wing].after == -1 && s->bot[wing].door.cell == -1);
    run(g_seconds > 5 ? g_seconds : 5), same(players);
    for (int i = 0; i <= MACHINES; i++) if (g_m[i].flies) {
        const OhbSession *his = &g_m[i].session;
        CHECK(his->truth.several.bring == s->truth.several.bring && his->truth.scene->pilot[his->me].here && !his->truth.several.over);
        for (int k = 0; k < OHB_PILOTS; k++) CHECK(his->truth.several.brings[k].ammunition[OHB_ARM_DEAD_ON][0] == left[k]);
    }
    CHECK(s->seat[wing].of == OHB_SEAT_BOT && s->truth.scene->pilot[wing].here == 5);
    ohb_session_stop(s), ohb_session_clear(s, wing), ohb_session_set(s, &was), run(1);
}

/* ---- parts by themselves ------------------------------------------------ */
static void letters(void) {
    static OhbPost a, b;
    int sent = 0, got = 0;
    ohb_post_begin(&a), ohb_post_begin(&b);
    for (int64_t now = 1; got < 2000 && now < 400000000; now += 5000) {
        while (sent < 2000 && ohb_post_room(&a)) {
            uint8_t text[OHB_LETTER];
            const int size = 4 + sent * 37 % (OHB_LETTER - 4);
            for (int i = 0; i < size; i++) text[i] = (uint8_t)(sent + i);
            memcpy(text, &sent, sizeof sent), ohb_post_send(&a, text, size), sent++;
        }
        for (int way = 0; way < 2; way++) {
            uint8_t out[OHB_PACKET];
            OhbWriter w = { out, out + sizeof out, 0 };
            ohb_post_put(way ? &b : &a, &w, now);
            CHECK(!w.bad);
            if (rnd(4) == 0) continue;                   /* lost */
            for (int k = rnd(5) ? 1 : 2; k--;) { OhbReader r = { out, w.at, 0 }; ohb_post_get(way ? &a : &b, &r); CHECK(!r.bad && r.at == r.end); }
        }
        const uint8_t *text;
        int size;
        while ((text = ohb_post_next(&b, &size)) != NULL) {
            int number;
            memcpy(&number, text, sizeof number);
            int right = number == got && size == 4 + got * 37 % (OHB_LETTER - 4);
            for (int i = 4; i < size && right; i++) right = text[i] == (uint8_t)(got + i);
            CHECK(right), got++;
        }
    }
    CHECK(got == 2000);
}

static void garbage(void) {
    uint8_t bytes[OHB_PACKET];
    for (int n = 0; n < 60000; n++) {
        const int to = (int)rnd(MACHINES + 1), from = to ? 0 : 1 + (int)rnd(MACHINES), size = 13 + (int)rnd(n % 8 ? 80 : OHB_PACKET - 13);
        OhbSession *s = &g_m[to].session;
        const OhbAddress a = address(from);
        uint32_t token = 0;
        if (!g_m[to].flies || s->phase == OHB_GONE) continue;
        for (int i = 0; i < OHB_PILOTS; i++) if (s->line[i].used && at(&s->line[i].at) == from) token = s->line[i].token;
        for (int i = 0; i < size; i++) bytes[i] = (uint8_t)(rnd(3) ? rnd(256) : rnd(4));
        memcpy(bytes, "OHB", 3), bytes[3] = OHB_FLIGHTS_VERSION, bytes[4] = (uint8_t)(rnd(8) ? 5 : rnd(10)), memcpy(bytes + 5, &token, sizeof token), seal(bytes, size);
        ohb_session_heard(s, &a, bytes, size, clock_of(&g_m[to]));
        if (n % 500 == 0) g_now += 1000, looks(to);
    }
}
/* A host's flight in bytes that are not one: refused, or flown without harm. */
static void states(OhbSides sides) {
    static OhbWorld w[2];
    static OhbScene s[2];
    static OhbFlight f[2];
    static uint8_t bytes[1 << 20];
    const OhbRules rules = { sides, 0, 0, 77, 1 };
    const char *level = sides == OHB_TOGETHER ? "MORBOS" : g_level;
    OhbBot bot[OHB_PILOTS];
    OhbAsk ask[OHB_PILOTS];
    int taken = 0, refused = 0;
    for (int i = 0; i < 2; i++) {
        if (g_level) { CHECK(ohb_world_load(&w[i], &g_game, &g_startup, level, NULL)); } else ohb_made_up(&w[i]);
        if (!g_level && sides == OHB_TOGETHER) ohb_made_up_mission(&w[i]);
        CHECK(ohb_match_begin(&f[i], &w[i], &s[i], &rules));
    }
    for (int i = 0; i < OHB_PILOTS; i++) ohb_bot_begin(&bot[i], 5 + (uint32_t)i, 3);
    for (int n = 0; n < 600; n++) {
        for (int i = 0; i < OHB_PILOTS; i++) ask[i] = s[0].pilot[i].here ? ohb_bot_asks(&bot[i], NULL, &f[0], i, -1) : (OhbAsk){ 0 }, ask[i].here = (uint8_t)(1 + i);
        ohb_match_step(&f[0], ask);
        if (n < 200 || n % 2) continue;
        const size_t size = ohb_match_keep(&f[0], OHB_SAME_FLIGHT, bytes, sizeof bytes);
        CHECK(size <= sizeof bytes && ohb_match_keep_back(&f[1], OHB_SAME_FLIGHT, bytes, size));
        for (int k = 1 + (int)rnd(12); k--;) bytes[rnd((uint32_t)(rnd(2) ? size : 8192 < size ? 8192 : size))] = (uint8_t)rnd(256);
        if (!ohb_match_keep_back(&f[1], OHB_SAME_FLIGHT, bytes, size - (rnd(9) ? 0 : rnd((uint32_t)size)))) { refused++; continue; }
        taken++;
        for (int k = 0; k < 40; k++) ohb_match_step(&f[1], ask);
    }
    printf("of damaged flights %d were refused, %d flown\n", refused, taken);
    for (int i = 0; i < 2; i++) ohb_scene_end(&s[i]), ohb_world_free(&w[i]);
}

int main(int argc, char **argv) {
    if (argc > 4) g_seconds = atoi(argv[4]);
    if (argc > 5) g_seed = (uint32_t)atoi(argv[5]);
    if (argc > 3) {
        g_level = argv[3];
        if (!ohb_pod_open(&g_game, argv[1]) || !ohb_pod_open(&g_startup, argv[2])) { fprintf(stderr, "test_net [GAME.POD STARTUP.POD LEVEL [seconds [seed]]]\n"); return 2; }
    }
    letters(), states(OHB_EACH), states(OHB_TOGETHER);

    /* In the house: the lobby, two who join, a line of talk, and the fight. */
    for (int i = 0; i <= MACHINES; i++) g_m[i].wire = (Wire){ 1, 1, 0, 0 };
    switch_on(0, "Host"), run(1), switch_on(1, "Eve"), switch_on(2, "Eve");
    run(1);
    CHECK(g_m[1].session.phase == OHB_LOBBY && g_m[2].session.phase == OHB_LOBBY && g_m[0].comes == 2);
    CHECK(!strcmp(g_m[1].session.seat[0].name, "Host") && strcmp(g_m[0].session.seat[1].name, g_m[0].session.seat[2].name));
    ohb_session_says(&g_m[1].session, "hello"), ohb_session_taunts(&g_m[0].session, 3);
    run(1);
    CHECK(g_m[0].lines == 1 && g_m[1].lines == 1 && g_m[2].lines == 1 && !strcmp(g_m[2].line, "hello") && g_m[2].taunts == 1);
    CHECK(ohb_session_start(&g_m[0].session));
    run(g_seconds), same(2), report("in the house");

    /* Another one comes in the middle of it, over a long and bad line; and one more, over a worse one. */
    g_m[3].wire = (Wire){ 45, 10, 20, 10 }, switch_on(3, "Far"), g_m[4].wire = (Wire){ 90, 40, 50, 20 }, switch_on(4, "Farther");
    /* A mid-flight join first needs a full snapshot. On a long line
     * it can take over a second. Allow the measurement interval
     * before checking for at least three common one-second sums. */
    run(g_seconds), report("two more, from far away"), same(4);
    CHECK(ohb_session_bot(&g_m[0].session, "Bot", 5, 0, 2) >= 0);
    run(2);
    /* One goes, and comes again; one falls silent. */
    switch_off(1, ""), g_m[2].flies = 0;
    run(9);
    CHECK(g_m[0].went == 2 && g_m[3].went == 2);
    ends(&g_m[2]), g_m[1].wire = (Wire){ 20, 5, 10, 0 }, switch_on(1, "Eve");
    run(g_seconds), same(3), report("some went, one came back");
    CHECK(g_m[0].losses == g_m[3].losses || abs(g_m[0].losses - g_m[3].losses) < 40);

    /* Back to the lobby, and a full house. */
    ohb_session_stop(&g_m[0].session), run(1);
    CHECK(g_m[3].session.phase == OHB_LOBBY);
    /* In teams: two of them as large as each other, and who comes goes to the smaller one; he may change over. */
    {
        OhbSetUp by_teams = g_m[0].session.set, each = by_teams;
        const OhbSeat *a = g_m[0].session.seat;
        int in[4] = { 0 };
        by_teams.sides = OHB_BY_TEAMS, ohb_session_set(&g_m[0].session, &by_teams);
        for (int i = 0; i < OHB_PILOTS; i++) if (a[i].of != OHB_SEAT_FREE) in[a[i].team]++;
        CHECK(abs(in[0] - in[1]) <= 1 && !in[2] && !in[3]);
        const int bot = ohb_session_bot(&g_m[0].session, "Bot", 5, -1, 2);
        CHECK(bot >= 0 && a[bot].team == (in[1] < in[0]));
        run(1);
        const int me = g_m[3].session.me;
        for (int i = 0; i < OHB_PILOTS; i++) CHECK(g_m[3].session.seat[i].team == a[i].team && g_m[3].session.set.sides == OHB_BY_TEAMS);
        OhbSeat green = g_m[3].session.seat[me];
        green.team = 2, ohb_session_me(&g_m[3].session, &green);
        CHECK(g_m[3].session.seat[me].team == 2 && a[me].team != 2);
        run(1);
        CHECK(a[me].team == 2 && g_m[4].session.seat[me].team == 2);
        ohb_session_clear(&g_m[0].session, bot), ohb_session_set(&g_m[0].session, &each), run(1);
    }
    together(3);
    ohb_session_clear(&g_m[0].session, 1);               /* whoever sits there */
    for (int i = 5; i <= 7; i++) g_m[i].wire = (Wire){ 10 * i, 8, 10, 5 }, switch_on(i, "More");
    CHECK(ohb_session_start(&g_m[0].session));
    run(g_seconds), report("a full house");
    /* One comes from another address from now on, as behind a router that has begun anew: he flies on. */
    g_house[6] = 66, run(5), same(5);
    /* One has other files: he may not fly with them, and hears why. */
    g_other = 8, g_m[8].wire = (Wire){ 5, 0, 0, 0 }, switch_on(8, "Other"), run(3);
    CHECK(g_m[8].session.phase == OHB_GONE && strstr(g_m[8].session.why, "game files"));
    switch_off(8, ""), g_other = -1;
    /* The host's machine stands still for a while, and then one of theirs. */
    g_m[0].stands = g_now + 1500000, run(6), g_m[5].stands = g_now + 3000000, run(8);
    int flying = 0;
    for (int i = 1; i <= MACHINES; i++) flying += g_m[i].flies && g_m[i].session.phase == OHB_FIGHTS;
    same(flying);
    CHECK(flying >= 5);
    /* When eight players are there nobody else gets in, and one hears why; but a program makes room for him. */
    OhbSeat *seat = g_m[0].session.seat;
    g_m[8].wire = (Wire){ 5, 0, 0, 0 };
    while (ohb_session_bot(&g_m[0].session, "Bot", 7, 1, 3) >= 0) { }
    for (int i = 0; i < OHB_PILOTS; i++) if (seat[i].of == OHB_SEAT_BOT) seat[i].of = OHB_SEAT_PLAYER;
    switch_on(8, "Late"), run(1);
    CHECK(g_m[8].session.phase == OHB_GONE && strstr(g_m[8].session.why, "taken"));
    for (int i = 1; i < OHB_PILOTS; i++) if (!g_m[0].session.line[i].used) seat[i].of = OHB_SEAT_BOT;
    switch_off(8, ""), switch_on(8, "Later"), run(4);
    CHECK(g_m[8].session.phase == OHB_FIGHTS && g_m[8].session.truth.scene->pilot[g_m[8].session.me].here && g_m[8].session.me == OHB_PILOTS - 1);
    switch_off(8, ""), run(1);
    run(g_seconds), same(flying);
    /* Packets that were damaged count as lost. */
    g_damage = 50, run(g_seconds), g_damage = 0, run(3), same(flying);
    /* If one of them does not fly the same any more, it is told how the host's flight is. */
    g_m[5].session.truth.scene->pilot[0].deaths ^= 1;    /* what does not go away again by itself */
    run(4);
    {
        const OhbSession *a = &g_m[0].session, *b = &g_m[5].session;
        const uint32_t k = b->settled / OHB_STEPS % 8;
        CHECK(b->lost_steps == 1 && a->sum_of[k] == b->sum_of[k] && a->sum[k] == b->sum[k]);
    }
    /* Packets with anything in them, by somebody who is in: nothing breaks. */
    g_damage = 50, g_unnoticed = 1, run(g_seconds), garbage();
    switch_off(0, "Good night."), run(1);
    for (int i = 1; i <= MACHINES; i++) CHECK(!g_m[i].flies || g_m[i].session.phase == OHB_GONE);
    for (int i = 0; i <= MACHINES; i++) if (g_m[i].flies || g_m[i].worlds) switch_off(i, "");
    puts(g_failed ? "net: FAILED" : "net: ok");
    return g_failed;
}
