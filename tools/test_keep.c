/*
 * test_keep.c - a flight that is kept in bytes (src/engine/flight/keep.c) and
 * one that goes on from them, in every one of the game's worlds: from then on
 * the two have to be the same, step for step. And bytes that are damaged may
 * bring anything but a program that falls over. It needs the player's files:
 *
 *   test_keep GAME.POD STARTUP.POD [seconds before and after] [seed] [damaged ones in each world]
 */
#include "campaign.h"
#include "keep.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint32_t seed; OhbControls c; OhbTriggers t; int held; } Hands;
static uint32_t rnd(uint32_t *seed, uint32_t n) { *seed = *seed * 1664525u + 1013904223u; return (*seed >> 8) % n; }
/* Somebody at the stick who does not look. */
static void step(OhbFlight *f, Hands *h, int s) {
    #define RND(n) rnd(&h->seed, n)
    if (!(s % 30)) {
        h->held = (int)RND(64) & (int)RND(64);
        h->c.faster = RND(4) != 0, h->c.slower = !h->c.faster;
        h->c.turn = RND(3) ? 0 : (int32_t)RND(2 * OHB_FULL) - OHB_FULL, h->c.nose_up = RND(3) ? 0 : (int32_t)RND(2 * OHB_FULL) - OHB_FULL;
    }
    if (!(s % 20)) h->t = (OhbTriggers){ .fire = RND(3) != 0, .turbo = !RND(8), .cloak = !RND(12), .chosen = RND(3) ? 0 : 1u << RND(31), .next = !RND(12), .next_goal = !RND(9), .beacon = !RND(20), .headlight = !RND(6) };
    int32_t (*left)[2] = f->scene->battle.arms.ammunition;
    if (!RND(400)) for (int k = 0; k < 32; k++) if (left[k][0] >= 0) left[k][0] = 10;
    for (int k = 0; k < OHB_TURN_KEYS; k++) h->c.held[k] = ohb_key_way(h->c.held[k], h->held >> k & 1, OHB_FULL / 60);
    ohb_flight_step(f, &h->c, &h->t, OHB_FULL / 60);
    h->t.chosen = 0, h->t.next = h->t.next_goal = h->t.beacon = h->t.headlight = 0;
    if (ohb_flight_end(f) != OHB_FLIES_ON) f->scene->battle.won = f->scene->battle.all_done = 0, ohb_flight_again(f);
}
static uint8_t *kept(const OhbFlight *f, size_t *size) {
    uint8_t *b = (uint8_t *)malloc(*size = ohb_keep(f, NULL, 0));
    if (b) ohb_keep(f, b, *size);
    return b;
}
static int same(const OhbFlight *a, const OhbFlight *b, const char *name, int s) {
    size_t n, m;
    uint8_t *x = kept(a, &n), *y = kept(b, &m);
    const int is = x && y && n == m && !memcmp(x, y, n);
    if (!is) {
        size_t at = 0;
        while (at < n && at < m && x[at] == y[at]) at++;
        const char *part = "";                           /* the last name before it */
        for (size_t p = 0; p + 16 <= at;) { uint32_t size; memcpy(&size, x + p + 12, 4); part = (const char *)x + p; p += 16 + size; }
        printf("%s: not the same at step %d: %zu and %zu bytes, the first at %zu, in \"%.12s\"\n", name, s, n, m, at, part);
    }
    free(x), free(y);
    return is;
}

int main(int argc, char **argv) {
    static OhbWorld world[2];
    static OhbScene scene[2];
    static OhbCampaign campaign;
    OhbPod game, startup;
    int bad = 0;
    if (argc < 3 || !ohb_pod_open(&game, argv[1]) || !ohb_pod_open(&startup, argv[2])) { fprintf(stderr, "test_keep GAME.POD STARTUP.POD [seconds] [seed] [damaged]\n"); return 2; }
    const int steps = (argc > 3 ? atoi(argv[3]) : 20) * 60, damaged = argc > 5 ? atoi(argv[5]) : 3;
    uint32_t seed = argc > 4 ? (uint32_t)atoi(argv[4]) : 1;
    ohb_campaign_load(&campaign, &game);
    for (int l = 0; l < OHB_LEVELS; l++) {
        const char *name = campaign.level[l].level, *missing;
        OhbFlight f[2];
        Hands h = { seed + (uint32_t)l, { { 0 }, 0, 0, 0, 0, 0, 1, 1 }, { 0 }, 0 };
        size_t size;
        for (int i = 0; i < 2; i++) if (!ohb_world_load(&world[i], &game, &startup, name, &missing) || !ohb_flight_begin(&f[i], &world[i], &scene[i], 1, NULL)) { printf("%s: no .%s\n", name, missing); return 1; }
        int s = 0;
        for (; s < steps; s++) step(&f[0], &h, s);
        uint8_t *b = kept(&f[0], &size);
        int ok = b && ohb_keep_back(&f[1], b, size) && same(&f[0], &f[1], name, s);
        for (Hands two = h; ok && s < 2 * steps; s++) {
            step(&f[0], &h, s), step(&f[1], &two, s);
            if (!(s % 60)) ok = same(&f[0], &f[1], name, s);
        }
        int taken = 0;
        for (int i = 0; b && i < damaged; i++) {         /* a few numbers are others, or it is cut short */
            ohb_scene_end(&scene[1]), ohb_world_free(&world[1]);
            ohb_world_load(&world[1], &game, &startup, name, &missing), ohb_flight_begin(&f[1], &world[1], &scene[1], 1, NULL);
            uint8_t *c = (uint8_t *)malloc(size);
            memcpy(c, b, size);
            for (int k = (int)rnd(&seed, 40); k >= 0; k--) c[(rnd(&seed, 1u << 24) << 8 | rnd(&seed, 256)) % size] = (uint8_t)rnd(&seed, 256);
            if (ohb_keep_back(&f[1], c, i % 8 == 7 ? rnd(&seed, (uint32_t)size) : size)) {
                Hands other = h;
                taken++;
                for (int k = 0; k < 120; k++) step(&f[1], &other, k);
            }
            free(c);
        }
        printf("%-9s %7zu bytes, %s; of %d that were damaged %d were taken\n", name, size, ok ? "the same from then on" : "NOT THE SAME", damaged, taken);
        bad += !ok, free(b);
        for (int i = 0; i < 2; i++) ohb_scene_end(&scene[i]), ohb_world_free(&world[i]);
    }
    ohb_campaign_free(&campaign), ohb_pod_close(&game), ohb_pod_close(&startup);
    return bad != 0;
}
