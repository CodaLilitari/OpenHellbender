/*
 * test_campaign.c - the whole campaign in our own program, one mission after
 * the other: whether each has an end that one gets to. Somebody who can be
 * wherever he likes and hits everything once does what there is to do, in its
 * order, and goes on with what he has left; or several of them together, each
 * after something else. It needs the player's files:
 *
 *   test_campaign GAME.POD STARTUP.POD [seconds a mission may take [how many fly together]]
 */
#include "campaign.h"
#include "match.h"
#include "../src/engine/math/way.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STEP = 0x10000 / 60, UNIT = 0x10000, MUCH = 0x10000000 };

static void to(OhbShip *s, int32_t x, int32_t y, int32_t z) { ohb_ship_place(s, (const int32_t[3]){ x, y, z }, (const int32_t[3]){ 0, 0, 0 }); }
/* Over the ground at a place, or in the caves there or a cell or two beside it. */
static void over(OhbShip *s, OhbBattle *b, const int32_t at[3], int under) {
    for (int n = 0; n < (under ? 81 : 1); n++) {
        const int32_t x = at[0] + ((n + 4) % 9 - 4) * 8 * UNIT, z = at[2] + ((n / 9 + 4) % 9 - 4) * 8 * UNIT, y = under ? -1 : 1;
        const int32_t low = ohb_below(&b->ground, x, y, z), high = ohb_above(&b->ground, x, y, z);
        const int32_t room = under ? (high > 0 ? 0 : high) - low : 16 * UNIT;
        if (room >= 5 * UNIT) { to(s, x, (under || low > 0 ? low : 0) + (room < 12 * UNIT ? room / 2 : 6 * UNIT), z); return; }
    }
}
static void hit(OhbShip *s, OhbBattle *b, int32_t one, int pilot) {
    OhbActor *a = &b->actors.actor[one];
    to(s, a->at[0] + 24 * UNIT, a->at[1] + 4 * UNIT, a->at[2]);
    b->by = pilot, ohb_actor_hurt(b, a, MUCH, OHB_ARM_DEAD_ON, a->at), b->by = -1;
}
/* What the ship's pilot does for that one; 1 when he drops a beacon there. */
static int does(OhbShip *s, OhbBattle *b, const OhbGoal *g, int pilot) {
    switch (g->aim) {
    case OHB_DESTROY: for (int i = 1; i <= g->number[0]; i++) if (b->actors.actor[g->number[i]].toughness > 0) { hit(s, b, g->number[i], pilot); break; } break;
    case OHB_GUARDIAN: case OHB_DESTROY_ONE: hit(s, b, g->number[0], pilot); break;
    case OHB_WAY_DOWN: over(s, b, g->at, 1); break;
    case OHB_CHECKPOINT: over(s, b, g->at, g->at[1] < 0); break;
    case OHB_WAY_UP: over(s, b, g->at, 0); break;
    case OHB_JUMP: to(s, g->at[0], g->at[1] + 5 * UNIT, g->at[2]); break;
    case OHB_BEACON_HERE: over(s, b, g->at, g->at[1] < 0); return 1;
    case OHB_MESSAGE: to(s, b->gift[g->number[0]].at[0], b->gift[g->number[0]].at[1], b->gift[g->number[0]].at[2]); break;
    case OHB_ESCORT: {                                   /* right beside it, since in the caves only what is in sight flies on, and he lets nobody do it any harm */
        OhbActor *a = &b->actors.actor[g->number[0]];
        if (a->toughness > 0) a->toughness = a->whole;
        to(s, a->at[0], a->at[1] + 3 * UNIT, a->at[2]);
        break;
    }
    default: break;
    }
    return 0;
}
static int not_done(const OhbBattle *b, int32_t before) {
    int left = 0;
    for (int i = 0; i < before; i++) left += !b->goal[i].done && !b->goal[i].optional;
    return left;
}

/* Several: 0 when something is not as it should be. */
static int together(OhbWorld *world, OhbScene *scene, const char *name, int most, int many, OhbArms with[OHB_PILOTS], uint32_t *bits) {
    static OhbFlight f;
    const OhbRules rules = { OHB_TOGETHER, 0, 0, 1996, 1 };
    OhbAsk ask[OHB_PILOTS] = { { 0 } };
    int s = 0, apart = 0, wrong = 0;
    ohb_match_begin(&f, world, scene, &rules);
    memcpy(f.several.brings, with, sizeof *with * OHB_PILOTS), f.several.bring = *bits;
    OhbBattle *b = &scene->battle;
    for (int i = 0; i < many; i++) ask[i].here = (uint8_t)(1 + i);
    ohb_match_step(&f, ask);
    for (int i = 0; i < many; i++) {                     /* the first begins where the mission does. Nobody else does in the ground, or where the others do not see him */
        const int32_t *at = f.several.ship[i].at;
        wrong += b->pilot[i].player.struck != 0 || (i && at[1] - ohb_below(&b->ground, at[0], at[1], at[2]) < 7 * UNIT) || !ohb_within(at, f.several.ship[0].at, 40 * UNIT);
        wrong += *bits >> i & 1 && b->pilot[i].arms.ammunition[OHB_ARM_DEAD_ON][0] != with[i].ammunition[OHB_ARM_DEAD_ON][0];
    }
    for (int turn = 1; turn < many; turn++) {            /* each goes for something else, as far as there is so much to do at the beginning */
        for (int i = 0; i < many; i++) ask[i].does = i >= turn ? OHB_ASKS_NEXT_GOAL : 0;
        ohb_match_step(&f, ask);
    }
    for (int i = 0; i < many; i++) for (int k = 0; k < i; k++) apart += b->pilot[i].now != b->pilot[k].now;
    for (; s < most && !f.several.over; s++) {
        ohb_match_look(&f, s / 7 % many);                /* whose cockpit it is makes no difference */
        for (int i = 0; i < many; i++) {
            const int32_t now = i == b->me ? b->now : b->pilot[i].now;
            (i == b->me ? &b->arms : &b->pilot[i].arms)->hull = 0xFFFF;
            ohb_as(b, -1);
            ask[i].does = does(&f.several.ship[i], b, &b->goal[now], i) && !(s % 2) ? OHB_ASKS_BEACON : 0;
        }
        ohb_match_step(&f, ask);
    }
    ohb_match_look(&f, -1);
    int kills = 0, last = 0;
    for (int i = 0; i < many; i++) kills += b->pilot[i].kills > 0, last = b->pilot[i].now > last ? b->pilot[i].now : last;
    const int left = not_done(b, last), won = f.several.over && !b->failed;
    printf("%-9s %s by %d after %.1f s, %d of %d not done, %d have destroyed something, %d pairs were not after the same%s\n", name, won ? "won" : f.several.over ? "FAILED" : "NO END", many, s / 60.0, left, b->goals, kills, apart, wrong ? ", BEGAN WRONG" : "");
    *bits = ohb_match_takes(&f, with);
    return won && !left && !wrong;
}

static int alone(OhbWorld *world, OhbScene *scene, const char *name, int most, OhbArms *arms, int first) {
    static OhbFlight f;
    OhbControls c = { { 0 }, 0, 0, 0, 0, 0, 1, 1 };
    OhbEnd end = OHB_FLIES_ON;
    int s = 0, was = -1, since = 0, longest = 0, at = 0;
    ohb_flight_begin(&f, world, scene, 1, first ? NULL : arms);
    OhbBattle *b = &scene->battle;
    for (; s < most && end == OHB_FLIES_ON; s++) {
        OhbTriggers t = { 0 };
        if (b->now != was) was = b->now, since = s;
        if (s - since > longest) longest = s - since, at = b->now;
        b->arms.hull = 0xFFFF;
        t.beacon = does(&f.ship, b, &b->goal[b->now], 0), f.last = f.ship;
        ohb_flight_step(&f, &c, &t, STEP);
        end = ohb_flight_end(&f);
    }
    const int left = not_done(b, b->now);                /* of those before the one that ended it */
    printf("%-9s %s after %.1f s, %d of %d not done, the longest %.1f s for number %d (kind %d)\n", name, end == OHB_HAS_WON ? "won" : end == OHB_HAS_FAILED ? "FAILED" : end == OHB_HAS_LOST ? "LOST" : "NO END",
           s / 60.0, left, b->goals, longest / 60.0, at, b->goal[at].aim);
    *arms = b->arms;
    return end == OHB_HAS_WON && !left;
}
int main(int argc, char **argv) {
    static OhbWorld world;
    static OhbScene scene;
    static OhbCampaign campaign;
    static OhbArms arms[OHB_PILOTS];
    OhbPod game, startup;
    uint32_t bits = 0;
    int bad = 0;
    if (argc < 3 || !ohb_pod_open(&game, argv[1]) || !ohb_pod_open(&startup, argv[2])) { fprintf(stderr, "test_campaign GAME.POD STARTUP.POD [seconds [pilots]]\n"); return 2; }
    const int most = (argc > 3 ? atoi(argv[3]) : 1800) * 60, many = argc > 4 ? atoi(argv[4]) : 0;
    ohb_campaign_load(&campaign, &game);
    for (int l = 0; l < OHB_LEVELS; l++) {
        const char *name = campaign.level[l].level, *missing;
        if (!ohb_world_load(&world, &game, &startup, name, &missing)) { printf("%s: no .%s\n", name, missing); bad++; ohb_world_free(&world); continue; }
        bad += many ? !together(&world, &scene, name, most, many > OHB_PILOTS ? OHB_PILOTS : many, arms, &bits) : !alone(&world, &scene, name, most, arms, !l);
        ohb_scene_end(&scene), ohb_world_free(&world);
    }
    ohb_campaign_free(&campaign), ohb_pod_close(&game), ohb_pod_close(&startup);
    return bad != 0;
}
