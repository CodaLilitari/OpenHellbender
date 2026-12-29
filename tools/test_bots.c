/*
 * test_bots.c - programs fly the campaign's missions together (flight/bot.c):
 * how far they get, and where they stay. And with "ways" for the mission's
 * number of pilots: whether there is a way from each thing there is to do to
 * the next (world/ways.c), with the doors as they are at the beginning. It
 * needs the player's files:
 *
 *   test_bots GAME.POD STARTUP.POD [MISSION, 0 for all [PILOTS [MINUTES [SKILL [SECONDS [LEADERS [TIMES]]]]]]]
 *   test_bots GAME.POD STARTUP.POD MISSION ways
 *   test_bots GAME.POD STARTUP.POD NETLVL2 [PILOTS [MINUTES [SKILL]]]
 *
 * SECONDS: so often it says where each of them is. LEADERS: only so many go for
 * the objectives, and the others stay with them, as they would with players.
 * A zero runs all of them independently. Each mission starts fresh. TIMES: so
 * often, with other luck each time. One flight proves little: what they do
 * at one corner changes all that comes after it. The return code reports
 * errors running the test. Read the outcome per level for a win, a defeat or
 * the end of the allotted minutes, which is mostly a pilot who got stuck.
 *
 * "Got nowhere" counts the seconds in which somebody wanted to go on and
 * came less than two units in the last two: not at a door or with a target
 * before him, nor beside his leader. Below that are the places that cost
 * the most. That says more about a change than wins do, and sooner.
 */
#include "campaign.h"
#include "bot.h"
#include "../src/engine/math/way.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { UNIT = 0x10000 };
static OhbWorld    g_world;
static OhbScene    g_scene;
static OhbFlight   g_flight;
static OhbCampaign g_campaign;
static int         g_won, g_lost, g_open;
typedef struct { int level, seconds, goal, at[3], to[3]; } Place;
static Place       g_place[4096];                        /* where they got nowhere */
static int         g_places;
static long        g_flown, g_nowhere;                   /* seconds, all pilots together */

/* The nearest of the leaders who flies, or -1. */
static int leader(int pilot, int leaders) {
    int best = -1;
    int32_t least = 0;
    for (int i = 0; i < leaders; i++) {
        const int32_t far = ohb_far(g_flight.several.ship[pilot].at, g_flight.several.ship[i].at);
        if (ohb_flies(&g_scene.battle, i) && (best < 0 || far < least)) best = i, least = far;
    }
    return best;
}
static void say(int steps, int i, const OhbBot *o) {
    const OhbShip *s = &g_flight.several.ship[i];
    const OhbPilot *me = &g_scene.pilot[i];
    const OhbActors *all = &g_scene.battle.actors;
    printf("   %6.1f s: %d at %d %d %d, hull %d%%, after %d", steps / 60.0, i, s->at[0] / UNIT, s->at[1] / UNIT, s->at[2] / UNIT, me->arms.hull * 100 / UNIT, me->now);
    if (o->after >= 0 && o->after < all->actors) printf(" and %s, %d away%s", ohb_actor_type(all, &all->actor[o->after])->name, ohb_far(s->at, all->actor[o->after].at) / UNIT, o->sees ? ", in sight" : "");
    printf(", to %d %d %d%s%s%s\n", o->next[0] / UNIT, o->next[1] / UNIT, o->next[2] / UNIT, o->waits ? ", waits" : "", o->opens ? ", opens a door" : "", o->lost ? ", sees no way" : "");
}
/* In the Close Quarters arena, count the cave cells actually entered
 * and how far a pilot gets from where this ship began. A new ship never
 * counts as a crossing. */
typedef struct { int32_t began[3], far; int flying; } Trip;
static void visit(Trip *trip, int pilot, uint8_t seen[OHB_CELLS][OHB_CELLS], int *cells) {
    const int32_t *at = g_flight.several.ship[pilot].at;
    if (!ohb_flies(&g_scene.battle, pilot)) { trip->flying = 0; return; }
    if (!trip->flying) memcpy(trip->began, at, sizeof trip->began), trip->flying = 1;
    const int32_t far = ohb_far(trip->began, at);
    if (far > trip->far) trip->far = far;
    uint8_t *here = &seen[ohb_cell(at[2])][ohb_cell(at[0])];
    if (at[1] < 0 && !*here) *here = 1, (*cells)++;
}
/* Once a second. Was: where he was one and two of them ago. */
static int gets_nowhere(int level, int pilot, int with, const OhbBot *o, int32_t was[2][3]) {
    const int32_t *at = g_flight.several.ship[pilot].at;
    const int flies = ohb_flies(&g_scene.battle, pilot), still = flies && ohb_far(was[1], at) < 2 * UNIT;
    int k = 0;
    memcpy(was[1], was[0], sizeof was[1]), memcpy(was[0], at, sizeof was[0]), g_flown += flies;
    if (!still || o->waits || o->opens || o->sees || (with >= 0 && o->after < 0 && ohb_far(at, g_flight.several.ship[with].at) < 40 * UNIT)) return 0;
    for (; k < g_places; k++) {
        const Place *p = &g_place[k];
        if (p->level == level && abs(p->at[0] - at[0] / UNIT) < 6 && abs(p->at[1] - at[1] / UNIT) < 8 && abs(p->at[2] - at[2] / UNIT) < 6) break;
    }
    if (k == (int)(sizeof g_place / sizeof *g_place)) return 1;
    Place *p = &g_place[k];
    if (k == g_places) g_places++, *p = (Place){ .level = level, .at = { at[0] / UNIT, at[1] / UNIT, at[2] / UNIT } };
    for (int i = 0; i < 3; i++) p->to[i] = o->next[i] / UNIT;
    p->goal = g_scene.pilot[pilot].now, p->seconds++;
    return 1;
}
static int longest(const void *a, const void *b) { return ((const Place *)b)->seconds - ((const Place *)a)->seconds; }
static int flies(OhbWays *ways, int level, int pilots, int minutes, int skill, int seconds, int leaders, int time) {
    const int arena = level < 0;
    const OhbRules rules = { arena ? OHB_EACH : OHB_TOGETHER, 0, 0, 1996, 1 };
    Trip trip[OHB_PILOTS] = { 0 };
    uint8_t seen[OHB_CELLS][OHB_CELLS] = { { 0 } };
    int cells = 0;
    const OhbBattle *b = &g_scene.battle;
    OhbAsk ask[OHB_PILOTS] = { { 0 } };
    OhbBot bot[OHB_PILOTS];
    int32_t before[OHB_PILOTS][2][3] = { { { 0 } } };
    int steps = 0, was = -1, done = 0, all = 0, lost = 0, kills = 0, given_up = 0, nowhere = 0;
    if (!ohb_match_begin(&g_flight, &g_world, &g_scene, &rules)) return 0;
    for (int i = 0; i < pilots; i++) ohb_bot_begin(&bot[i], 77 + (uint32_t)i + 1000 * (uint32_t)time, skill);
    for (; steps < minutes * 3600 && !g_flight.several.over; steps++) {
        for (int i = 0; i < pilots; i++) {
            if (g_scene.pilot[i].here) ask[i] = ohb_bot_asks(&bot[i], ways, &g_flight, i, i < leaders || !leaders ? -1 : leader(i, leaders));
            ask[i].here = (uint8_t)(1 + i);
        }
        ohb_match_step(&g_flight, ask);
        if (arena) {
            for (int i = 0; i < pilots; i++) visit(&trip[i], i, seen, &cells);
            continue;
        }
        for (int i = 0; i < pilots && steps % 60 == 0; i++) nowhere += gets_nowhere(level, i, i < leaders || !leaders ? -1 : leader(i, leaders), &bot[i], before[i]);
        if (!seconds) continue;
        if (g_scene.pilot[0].now != was) was = g_scene.pilot[0].now, printf("   %6.1f s: number %d: %s\n", steps / 60.0, was, g_scene.goal[was].text);
        for (int i = 0; i < pilots && steps % (60 * seconds) == 0; i++) say(steps, i, &bot[i]);
    }
    for (int i = 0; i < pilots; i++) {
        lost += g_scene.pilot[i].deaths;
        kills += g_scene.pilot[i].kills;
        given_up += bot[i].given_up;
    }
    if (arena) {
        printf("NETLVL2 after %d s, %d cave cells, %d kills, %d ships lost\n", steps / 60, cells, kills, lost);
        for (int i = 0; i < pilots; i++) printf("   %d: %d units from a start, %d kills, %d deaths\n", i, trip[i].far / UNIT, g_scene.pilot[i].kills, g_scene.pilot[i].deaths);
        return 1;
    }
    for (int i = 0; i < b->goals; i++) if (!b->goal[i].optional && b->goal[i].aim != OHB_SYNC && b->goal[i].aim != OHB_START) all++, done += b->goal[i].done;
    ++*(!g_flight.several.over ? &g_open : b->failed ? &g_lost : &g_won);
    printf("%2d %-9s %s after %d s, %d of %d done, %d destroyed, %d ships lost, %d given up, got nowhere for %d s", level + 1, g_campaign.level[level].level, !g_flight.several.over ? "goes on" : b->failed ? "FAILED" : "won", steps / 60, done, all, kills, lost, given_up, nowhere);
    g_nowhere += nowhere;
    if (!g_flight.several.over || b->failed) printf(": %s", b->goal[g_scene.pilot[0].now].text);
    putchar('\n');
    return 1;
}
static int looks(OhbWays *ways, int level) {
    const OhbHeights h = ohb_heights(&g_world.terrain);
    int32_t from[3];
    if (!ohb_flight_begin(&g_flight, &g_world, &g_scene, 1, NULL)) return 0;
    ohb_ways_look(ways, &h, &g_world.quakes, 1);
    printf("%2d %s\n", level + 1, g_campaign.level[level].level);
    memcpy(from, g_flight.ship.at, sizeof from);
    for (int i = 0; i < g_scene.battle.goals; i++) {
        const OhbGoal *g = &g_scene.battle.goal[i];
        for (int k = 0; k < (g->aim == OHB_DESTROY ? g->number[0] : 1); k++) {
            OhbWay way;
            int32_t to[3];
            if (g->aim == OHB_START || g->aim == OHB_SYNC) continue;
            memcpy(to, g->aim == OHB_DESTROY ? g_scene.battle.actors.actor[g->number[k + 1]].at : ohb_goal_place(&g_scene.battle, i), sizeof to);
            const int is = ohb_ways_find(ways, &h, &g_world.quakes, from, to, &way);
            printf("   %2d at %4d %4d %4d: ", i, to[0] / UNIT, to[1] / UNIT, to[2] / UNIT);
            if (is) printf("%d units", way.far); else printf("NO WAY");
            if (is && way.door.cell >= 0) printf(", a door at cell %d %d", way.door.cell & 127, way.door.cell >> 7 & 127);
            putchar('\n'), memcpy(from, to, sizeof from);
        }
    }
    return 1;
}
static int usage(void) {
    fprintf(stderr, "test_bots GAME.POD STARTUP.POD [MISSION [PILOTS [MINUTES [SKILL [SECONDS [LEADERS [TIMES]]]]]]]\n"
                    "test_bots GAME.POD STARTUP.POD MISSION ways\n"
                    "test_bots GAME.POD STARTUP.POD NETLVL2 [PILOTS [MINUTES [SKILL]]]\n");
    return 2;
}
int main(int argc, char **argv) {
    int number[7] = { 0, 4, 15, 3, 0, 0, 1 };            /* the mission, pilots, minutes, skill, seconds, leaders, times */
    const int arena = argc > 3 && !strcmp(argv[3], "NETLVL2"), paths = argc > 4 && !strcmp(argv[4], "ways");
    const int most[] = { OHB_LEVELS, OHB_PILOTS, INT_MAX / 3600, 3, INT_MAX / 60, OHB_PILOTS, 1000 };
    OhbPod game, startup;
    if (argc < 3 || argc > (arena ? 7 : paths ? 5 : 10) || (arena && paths)) return usage();
    for (int i = arena; i < argc - 3 - paths; i++) {
        char *end;
        errno = 0;
        const long value = strtol(argv[i + 3], &end, 10);
        if (errno || end == argv[i + 3] || *end || value < 0 || value > most[i]) return usage();
        number[i] = (int)value;
    }
    if (number[1] < 1 + arena || !number[2] || number[5] > number[1] || !number[6]) return usage();
    if (!ohb_pod_open(&game, argv[1])) return fprintf(stderr, "Cannot open %s\n", argv[1]), 1;
    if (!ohb_pod_open(&startup, argv[2])) { ohb_pod_close(&game); return fprintf(stderr, "Cannot open %s\n", argv[2]), 1; }
    int ok = 1;
    if (!arena) ohb_campaign_load(&g_campaign, &game);
    for (int l = arena ? -1 : 0; ok && l < (arena ? 0 : OHB_LEVELS); l++) for (int time = 0; ok && time < number[6]; time++) {
        const char *missing = NULL;
        if (number[0] && number[0] != l + 1) continue;
        const char *name = arena ? "NETLVL2" : g_campaign.level[l].level;
        if (!ohb_world_load(&g_world, &game, &startup, name, &missing)) {
            fprintf(stderr, "%s is missing\n", missing ? missing : name);
            ohb_world_free(&g_world);
            ok = 0;
            break;
        }
        /* Each level starts at step one, including "0 ways". */
        OhbWays *ways = ohb_ways_new();
        ok = ways && (paths ? looks(ways, l) : flies(ways, l, number[1], number[2], number[3], number[4], number[5], time));
        if (!ok) fprintf(stderr, "Could not start %s\n", name);
        fflush(stdout);
        ohb_ways_end(ways), ohb_scene_end(&g_scene), ohb_world_free(&g_world);
    }
    if (g_won + g_lost + g_open > 1) printf("%d flights: %d won, %d lost, %d not over; all pilots together got nowhere for %ld of %ld s (%.2f%%)\n", g_won + g_lost + g_open, g_won, g_lost, g_open, g_nowhere, g_flown, 100.0 * (double)g_nowhere / (double)(g_flown ? g_flown : 1));
    if (!arena && !paths) qsort(g_place, (size_t)g_places, sizeof *g_place, longest);
    for (const Place *p = g_place; p < g_place + g_places && p < g_place + 12; p++)
        printf("   %4d s in mission %d at %d %d %d, after number %d, to %d %d %d\n", p->seconds, p->level + 1, p->at[0], p->at[1], p->at[2], p->goal, p->to[0], p->to[1], p->to[2]);
    ohb_campaign_free(&g_campaign), ohb_pod_close(&game), ohb_pod_close(&startup);
    return ok ? 0 : 1;
}
