/*
 * test_campaign.c - the whole campaign in our own program, one mission after
 * the other: whether each has an end that one gets to. Somebody who can be
 * wherever he likes and hits everything once does what there is to do, in its
 * order, and goes on with what he has left. It needs the player's files:
 *
 *   test_campaign GAME.POD STARTUP.POD [seconds a mission may take]
 */
#include "campaign.h"
#include "flight.h"
#include "../src/engine/math/way.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STEP = 0x10000 / 60, UNIT = 0x10000, MUCH = 0x10000000 };

static void to(OhbFlight *f, int32_t x, int32_t y, int32_t z) {
    ohb_ship_place(&f->ship, (const int32_t[3]){ x, y, z }, (const int32_t[3]){ 0, 0, 0 });
    f->last = f->ship;
}
/* Over the ground at a place, or in the caves there or a cell or two beside it. */
static void over(OhbFlight *f, OhbBattle *b, const int32_t at[3], int under) {
    for (int n = 0; n < (under ? 81 : 1); n++) {
        const int32_t x = at[0] + ((n + 4) % 9 - 4) * 8 * UNIT, z = at[2] + ((n / 9 + 4) % 9 - 4) * 8 * UNIT, y = under ? -1 : 1;
        const int32_t low = ohb_below(&b->ground, x, y, z), high = ohb_above(&b->ground, x, y, z);
        const int32_t room = under ? (high > 0 ? 0 : high) - low : 16 * UNIT;
        if (room >= 5 * UNIT) { to(f, x, (under || low > 0 ? low : 0) + (room < 12 * UNIT ? room / 2 : 6 * UNIT), z); return; }
    }
}
static void hit(OhbFlight *f, OhbBattle *b, int32_t one) {
    OhbActor *a = &b->actors.actor[one];
    to(f, a->at[0] + 24 * UNIT, a->at[1] + 4 * UNIT, a->at[2]);
    ohb_actor_hurt(b, a, MUCH, OHB_ARM_DEAD_ON, a->at);
}
int main(int argc, char **argv) {
    static OhbWorld world;
    static OhbScene scene;
    static OhbCampaign campaign;
    static OhbArms arms;
    OhbPod game, startup;
    int bad = 0;
    if (argc < 3 || !ohb_pod_open(&game, argv[1]) || !ohb_pod_open(&startup, argv[2])) { fprintf(stderr, "test_campaign GAME.POD STARTUP.POD [seconds]\n"); return 2; }
    const int most = (argc > 3 ? atoi(argv[3]) : 1800) * 60;
    ohb_campaign_load(&campaign, &game);
    for (int l = 0; l < OHB_LEVELS; l++) {
        const char *name = campaign.level[l].level, *missing;
        if (!ohb_world_load(&world, &game, &startup, name, &missing)) { printf("%s: no .%s\n", name, missing); bad++; ohb_world_free(&world); continue; }
        OhbFlight f;
        OhbControls c = { { 0 }, 0, 0, 0, 0, 0, 1, 1 };
        OhbEnd end = OHB_FLIES_ON;
        int s = 0, was = -1, since = 0, longest = 0, at = 0;
        ohb_flight_begin(&f, &world, &scene, 1, l ? &arms : NULL);
        OhbBattle *b = &scene.battle;
        for (; s < most && end == OHB_FLIES_ON; s++) {
            const OhbGoal *g = &b->goal[b->now];
            OhbTriggers t = { 0 };
            if (b->now != was) was = b->now, since = s;
            if (s - since > longest) longest = s - since, at = b->now;
            b->arms.hull = 0xFFFF;
            switch (g->aim) {
            case OHB_DESTROY: for (int i = 1; i <= g->number[0]; i++) if (b->actors.actor[g->number[i]].toughness > 0) { hit(&f, b, g->number[i]); break; } break;
            case OHB_GUARDIAN: case OHB_DESTROY_ONE: hit(&f, b, g->number[0]); break;
            case OHB_WAY_DOWN: over(&f, b, g->at, 1); break;
            case OHB_CHECKPOINT: over(&f, b, g->at, g->at[1] < 0); break;
            case OHB_WAY_UP: over(&f, b, g->at, 0); break;
            case OHB_JUMP: to(&f, g->at[0], g->at[1] + 5 * UNIT, g->at[2]); break;
            case OHB_BEACON_HERE: over(&f, b, g->at, g->at[1] < 0), t.beacon = 1; break;
            case OHB_MESSAGE: to(&f, b->gift[g->number[0]].at[0], b->gift[g->number[0]].at[1], b->gift[g->number[0]].at[2]); break;
            case OHB_ESCORT: {                           /* right beside it, since in the caves only what is in sight flies on, and he lets nobody do it any harm */
                OhbActor *a = &b->actors.actor[g->number[0]];
                if (a->toughness > 0) a->toughness = a->whole;
                to(&f, a->at[0], a->at[1] + 3 * UNIT, a->at[2]);
                break;
            }
            default: break;
            }
            ohb_flight_step(&f, &c, &t, STEP);
            end = ohb_flight_end(&f);
        }
        int left = 0;                                    /* of those before the one that ended it */
        for (int i = 0; i < b->now; i++) left += !b->goal[i].done && !b->goal[i].optional;
        printf("%-9s %s after %.1f s, %d of %d not done, the longest %.1f s for number %d (kind %d)\n", name, end == OHB_HAS_WON ? "won" : end == OHB_HAS_FAILED ? "FAILED" : end == OHB_HAS_LOST ? "LOST" : "NO END",
               s / 60.0, left, b->goals, longest / 60.0, at, b->goal[at].aim);
        bad += end != OHB_HAS_WON || left;
        arms = b->arms;
        ohb_scene_end(&scene), ohb_world_free(&world);
    }
    ohb_campaign_free(&campaign), ohb_pod_close(&game), ohb_pod_close(&startup);
    return bad != 0;
}
