/*
 * test_bots.c - programs fly the campaign's missions together (flight/bot.c):
 * how far they get, and where they stay. And with "ways" for the mission's
 * number of pilots: whether there is a way from each thing there is to do to
 * the next (world/ways.c), with the doors as they are at the beginning. It
 * needs the player's files:
 *
 *   test_bots GAME.POD STARTUP.POD [MISSION, 0 for all [PILOTS [MINUTES [SKILL [SECONDS [LEADERS]]]]]]
 *   test_bots GAME.POD STARTUP.POD MISSION ways
 *
 * SECONDS: so often it says where each of them is. LEADERS: only so many go for
 * the objectives, and the others stay with them, as they would with players.
 */
#include "campaign.h"
#include "bot.h"
#include "../src/engine/math/way.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { UNIT = 0x10000 };
static OhbWorld    g_world;
static OhbScene    g_scene;
static OhbFlight   g_flight;
static OhbCampaign g_campaign;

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
    if (o->after >= 0) printf(" and %s, %d away%s", ohb_actor_type(all, &all->actor[o->after])->name, ohb_far(s->at, all->actor[o->after].at) / UNIT, o->sees ? ", in sight" : "");
    printf(", to %d %d %d%s%s%s\n", o->next[0] / UNIT, o->next[1] / UNIT, o->next[2] / UNIT, o->waits ? ", waits" : "", o->opens ? ", opens a door" : "", o->lost ? ", sees no way" : "");
}
static void flies(OhbWays *ways, int level, int pilots, int minutes, int skill, int seconds, int leaders) {
    const OhbRules rules = { OHB_TOGETHER, 0, 0, 1996, 1 };
    const OhbBattle *b = &g_scene.battle;
    OhbAsk ask[OHB_PILOTS] = { { 0 } };
    OhbBot bot[OHB_PILOTS];
    int steps = 0, was = -1, done = 0, all = 0, lost = 0, kills = 0;
    ohb_match_begin(&g_flight, &g_world, &g_scene, &rules);
    for (int i = 0; i < pilots; i++) ohb_bot_begin(&bot[i], 77 + (uint32_t)i, skill);
    for (; steps < minutes * 3600 && !g_flight.several.over; steps++) {
        for (int i = 0; i < pilots; i++) {
            if (g_scene.pilot[i].here) ask[i] = ohb_bot_asks(&bot[i], ways, &g_flight, i, i < leaders || !leaders ? -1 : leader(i, leaders));
            ask[i].here = (uint8_t)(1 + i);
        }
        ohb_match_step(&g_flight, ask);
        if (!seconds) continue;
        if (g_scene.pilot[0].now != was) was = g_scene.pilot[0].now, printf("   %6.1f s: number %d: %s\n", steps / 60.0, was, g_scene.goal[was].text);
        for (int i = 0; i < pilots && steps % (60 * seconds) == 0; i++) say(steps, i, &bot[i]);
    }
    for (int i = 0; i < pilots; i++) lost += g_scene.pilot[i].deaths, kills += g_scene.pilot[i].kills;
    for (int i = 0; i < b->goals; i++) if (!b->goal[i].optional && b->goal[i].aim != OHB_SYNC && b->goal[i].aim != OHB_START) all++, done += b->goal[i].done;
    printf("%2d %-9s %s after %d s, %d of %d done, %d destroyed, %d ships lost", level + 1, g_campaign.level[level].level, !g_flight.several.over ? "goes on" : b->failed ? "FAILED" : "won", steps / 60, done, all, kills, lost);
    printf(g_flight.several.over && !b->failed ? "\n" : ": %s\n", b->goal[g_scene.pilot[0].now].text);
}
static void looks(OhbWays *ways, int level) {
    const OhbHeights h = ohb_heights(&g_world.terrain);
    int32_t from[3];
    ohb_flight_begin(&g_flight, &g_world, &g_scene, 1, NULL);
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
}
int main(int argc, char **argv) {
    int number[6] = { 0, 4, 15, 3, 0, 0 };               /* the mission, pilots, minutes, skill, seconds, leaders */
    OhbWays *ways = ohb_ways_new();
    OhbPod game, startup;
    if (argc < 3 || !ways || !ohb_pod_open(&game, argv[1]) || !ohb_pod_open(&startup, argv[2])) return fprintf(stderr, "test_bots GAME.POD STARTUP.POD [MISSION [PILOTS or ways ...]]\n"), 2;
    ohb_campaign_load(&g_campaign, &game);
    for (int i = 0; i < 6 && i + 3 < argc; i++) number[i] = atoi(argv[i + 3]);
    if (number[1] > OHB_PILOTS) number[1] = OHB_PILOTS;
    for (int l = 0; l < OHB_LEVELS; l++) {
        const char *missing;
        if (number[0] && number[0] != l + 1) continue;
        if (!ohb_world_load(&g_world, &game, &startup, g_campaign.level[l].level, &missing)) return fprintf(stderr, "%s is missing\n", missing), 1;
        if (argc > 4 && !strcmp(argv[4], "ways")) looks(ways, l); else flies(ways, l, number[1], number[2], number[3], number[4], number[5]);
        fflush(stdout);
        ohb_scene_end(&g_scene), ohb_world_free(&g_world);
    }
    ohb_ways_end(ways), ohb_pod_close(&game), ohb_pod_close(&startup);
    return 0;
}
