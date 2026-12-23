/*
 * test_flight.c - our own flight (src/engine/flight) through every one of the
 * game's worlds, with controls at random: the ship may never come to be in the
 * ground, in a box or in a building. It needs the player's files:
 *
 *   test_flight GAME.POD STARTUP.POD [seconds in each world] [seed]
 */
#include "campaign.h"
#include "flight.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t g_seed = 1;
static uint32_t rnd(uint32_t n) { g_seed = g_seed * 1664525u + 1013904223u; return (g_seed >> 8) % n; }

/* Inside something that is solid: 0 for no. */
static const char *inside(const OhbWorld *w, const OhbSolids *all, const int32_t at[3]) {
    const OhbHeights h = ohb_heights(&w->terrain);
    const OhbBlock *b = &(at[1] < 0 ? h.cave_box : h.box)[(uint32_t)at[2] >> 19 & (OHB_CELLS - 1)][(uint32_t)at[0] >> 19 & (OHB_CELLS - 1)];
    if (b->top != b->bottom && at[1] > b->bottom * 256 && at[1] < b->top * 256) return "a box";
    if (at[1] >= 0) {
        const int32_t ground = ohb_ground_at(&h, at[0], at[2]);
        if (ground && at[1] < ground) return "the ground";
    } else {
        const int32_t ceiling = ohb_ceiling_at(&h, at[0], at[2]);
        if (at[1] < ohb_floor_at(&h, at[0], at[2])) return "a cave's floor";
        if (ceiling && at[1] > ceiling) return "a cave's ceiling";
    }
    for (int i = 0; i < all->things; i++) {
        const OhbObstacle *o = &all->thing[i];
        double d[3], in[3];
        for (int k = 0; k < 3; k++) d[k] = (double)((int32_t)(((uint32_t)at[k] - (uint32_t)o->at[k]) << 6) >> 6);
        int within = 1;
        for (int k = 0; k < 3; k++) {
            in[k] = (d[0] * o->axis[0][k] + d[1] * o->axis[1][k] + d[2] * o->axis[2][k]) / 65536.0;
            within &= in[k] > o->low[k] + 8 && in[k] < o->high[k] - 8;   /* the axes are only so exact */
        }
        if (within) return "a building";
    }
    return NULL;
}

int main(int argc, char **argv) {
    static OhbWorld world;
    static OhbScene scene;
    static OhbCampaign campaign;
    OhbPod game, startup;
    int bad = 0;
    if (argc < 3 || !ohb_pod_open(&game, argv[1]) || !ohb_pod_open(&startup, argv[2])) { fprintf(stderr, "test_flight GAME.POD STARTUP.POD [seconds] [seed]\n"); return 2; }
    const int steps = (argc > 3 ? atoi(argv[3]) : 60) * 60;
    if (argc > 4) g_seed = (uint32_t)atoi(argv[4]);
    ohb_campaign_load(&campaign, &game);
    for (int l = 0; l < OHB_LEVELS; l++) {
        const char *name = campaign.level[l].level, *missing;
        if (!ohb_world_load(&world, &game, &startup, name, &missing)) { printf("%s: no .%s\n", name, missing); bad++; ohb_world_free(&world); continue; }
        OhbFlight f;
        OhbControls c = { { 0 }, 0, 0, 0, 0, 0, 1, 1 };
        OhbTriggers t = { 0 };
        int ends = 0, gone = 0, held = 0, touched = 0, stuck = 0, wrong = 0, through = 0, caves = 0;
        ohb_flight_begin(&f, &world, &scene, 1, NULL);
        for (int s = 0; s < steps; s++) {
            if (!(s % 30)) {
                held = (int)rnd(64) & (int)rnd(64);
                c.faster = rnd(4) != 0, c.slower = !c.faster, c.boost = rnd(8) ? 1 : 9;
                c.turn = rnd(3) ? 0 : (int32_t)rnd(2 * OHB_FULL) - OHB_FULL, c.nose_up = rnd(3) ? 0 : (int32_t)rnd(2 * OHB_FULL) - OHB_FULL;
            }
            if (!(s % 20)) t = (OhbTriggers){ .fire = rnd(3) != 0, .turbo = !rnd(8), .cloak = !rnd(12), .chosen = rnd(3) ? 0 : 1u << rnd(31), .next = !rnd(12), .previous = !rnd(12) };
            if (!rnd(400)) for (int k = 0; k < 32; k++) if (scene.battle.arms.ammunition[k][0] >= 0) scene.battle.arms.ammunition[k][0] = 10;
            for (int k = 0; k < OHB_TURN_KEYS; k++) c.held[k] = ohb_key_way(c.held[k], held >> k & 1, OHB_FULL / 60);
            ohb_flight_step(&f, &c, &t, OHB_FULL / 60);
            t.chosen = 0, t.next = t.previous = 0;
            touched += f.touching, stuck += f.touching && !memcmp(f.ship.at, f.last.at, sizeof f.ship.at), caves += f.ship.at[1] < 0;
            const OhbSolids all = ohb_scene_solids(&scene);
            const char *in = scene.battle.arms.hull > 0 ? inside(&world, &all, f.ship.at) : NULL;
            /* With the word that makes it nine times as fast it moves two units and more in a step, which the original's own test of what is in
             * the way does not always see. */
            if (in && f.ship.speed[2] > 80 << 16) through++;
            else if (in && wrong++ < 3) printf("%s: in %s at step %d, %.3f %.3f %.3f\n", name, in, s, f.ship.at[0] / 65536.0, f.ship.at[1] / 65536.0, f.ship.at[2] / 65536.0);
            if (in) { ohb_scene_end(&scene); ohb_flight_begin(&f, &world, &scene, 1, NULL); }
            if (ohb_flight_end(&f) != OHB_FLIES_ON) ends++, scene.battle.won = scene.battle.all_done = 0, ohb_flight_again(&f);
        }
        for (int i = 0; i < scene.battle.actors.actors; i++) gone += scene.battle.actors.actor[i].toughness <= 0;
        printf("%-9s %d steps, %d touching something, %d held fast, %d in the caves, %d things destroyed, %d ships lost or missions over, %d inside something, %d at nine times the speed\n", name, steps, touched, stuck, caves, gone, ends, wrong, through);
        bad += wrong != 0;
        ohb_scene_end(&scene), ohb_world_free(&world);
    }
    ohb_campaign_free(&campaign), ohb_pod_close(&game), ohb_pod_close(&startup);
    return bad != 0;
}
