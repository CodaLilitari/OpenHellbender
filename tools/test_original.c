/*
 * test_original.c - the original's saved flights in our own program
 * (src/engine/flight/original.c), with the player's files and *.hel that the
 * original has saved. tools/test_original.py has the recompiled game make some,
 * and lets it fly on beside us.
 *
 *   test_original GAME.POD STARTUP.POD FILE.hel ...
 *     Each has to come back out of the flight to the byte. Then somebody flies on
 *     from there without looking, and from copies that are damaged on purpose:
 *     those may bring anything but a program that falls over.
 *   test_original GAME.POD STARTUP.POD on SECONDS SEED FROM.hel TO.hel
 *     Somebody flies on for so long, and that is written as the original would.
 *   test_original GAME.POD STARTUP.POD beside FROM.hel STEPS LATER.hel [STEPS LATER.hel ...]
 *     Our flight goes on from FROM with nobody at the stick, and is compared with
 *     the original's, which was as in LATER after it had. STEPS are its frames until
 *     then, 1/65536 seconds each, with commas: a ship that slides along a hill does
 *     not come to the same place with shorter ones.
 *   test_original parts
 *     What is in such a file: the original's addresses, and how many bytes each.
 */
#include "campaign.h"
#include "original.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { STEP = OHB_FULL / 60, DAMAGED = 8 };
typedef struct { OhbWorld world; OhbScene scene; OhbFlight flight; } Ours;
static OhbPod      g_game, g_startup;
static OhbCampaign g_campaign;
static Ours        g_ours, g_theirs;

static uint32_t rnd(uint32_t *seed, uint32_t n) { *seed = *seed * 1664525u + 1013904223u; return (*seed >> 8) % n; }
static uint8_t *file(const char *path) {
    uint8_t *b = (uint8_t *)malloc(OHB_HEL_SIZE + 1);
    FILE *f = b ? fopen(path, "rb") : NULL;
    const size_t n = f ? fread(b, 1, OHB_HEL_SIZE + 1, f) : 0;
    if (f) fclose(f);
    if (n == OHB_HEL_SIZE) return b;
    printf("%s: no save\n", path), free(b);
    return NULL;
}
static void end(Ours *o) { ohb_scene_end(&o->scene), ohb_world_free(&o->world); }
/* That mission, from its beginning. */
static int begin(Ours *o, const uint8_t *from, OhbOriginal *is) {
    const char *missing = "";
    if (!ohb_original_read(is, from, OHB_HEL_SIZE)) { puts("not one of the original's"); return 0; }
    const char *level = g_campaign.level[is->head.mission].level;
    if (ohb_world_load(&o->world, &g_game, &g_startup, level, &missing) && ohb_flight_begin(&o->flight, &o->world, &o->scene, is->difficulty, NULL)) return 1;
    printf("%s: no .%s\n", level, missing), end(o);
    return 0;
}
static int take(Ours *o, const uint8_t *from) {
    OhbOriginal is;
    if (!begin(o, from, &is)) return 0;
    if (ohb_original_back(&o->flight, from, OHB_HEL_SIZE)) return 1;
    puts("not taken"), end(o);
    return 0;
}
/* Somebody at the stick who does not look. */
static void fly(OhbFlight *f, uint32_t seed, int steps) {
    OhbControls c = { { 0 }, 0, 0, 0, 0, 0, 1, 1 };
    int held = 0;
    for (int s = 0; s < steps; s++) {
        OhbTriggers t = { .fire = s % 90 < 60 };
        if (!(s % 30)) held = (int)rnd(&seed, 64) & (int)rnd(&seed, 64), c.faster = rnd(&seed, 4) != 0, c.slower = !c.faster, t.next = !rnd(&seed, 6), t.next_goal = !rnd(&seed, 6), t.headlight = !rnd(&seed, 9);
        for (int k = 0; k < OHB_TURN_KEYS; k++) c.held[k] = ohb_key_way(c.held[k], held >> k & 1, STEP);
        ohb_flight_step(f, &c, &t, STEP);
        if (ohb_flight_end(f) != OHB_FLIES_ON) f->scene->battle.won = f->scene->battle.all_done = 0, ohb_flight_again(f);
    }
}

/* ---- in and out again */
static int whole(const char *path, uint32_t seed) {
    uint8_t *is = file(path), *copy = is ? (uint8_t *)malloc(OHB_HEL_SIZE) : NULL;
    OhbOriginal o;
    size_t others = 0, lost = 0, first = 0;
    int taken = 0;
    if (!copy || !begin(&g_ours, is, &o)) { free(is), free(copy); return 0; }
    memcpy(copy, is, OHB_HEL_SIZE);
    int ok = ohb_original_put(&g_ours.flight, copy, OHB_HEL_SIZE);   /* the beginning in its place, */
    for (size_t k = 0; k < OHB_HEL_SIZE; k++) others += copy[k] != is[k];
    ok = ok && ohb_original_back(&g_ours.flight, is, OHB_HEL_SIZE) && ohb_original_put(&g_ours.flight, copy, OHB_HEL_SIZE);   /* ... and it again */
    for (size_t k = 0; k < OHB_HEL_SIZE; k++) if (copy[k] != is[k] && !lost++) first = k;
    if (ok) fly(&g_ours.flight, seed, 3600);
    end(&g_ours);
    for (int i = 0; ok && i < DAMAGED; i++) {
        memcpy(copy, is, OHB_HEL_SIZE);
        for (int k = (int)rnd(&seed, 40); k >= 0; k--) copy[OHB_HEL_HEAD + (rnd(&seed, 1u << 24) << 8 | rnd(&seed, 256)) % (OHB_HEL_SIZE - OHB_HEL_HEAD)] = (uint8_t)rnd(&seed, 256);
        if (!begin(&g_ours, copy, &o)) continue;
        if (ohb_original_back(&g_ours.flight, copy, OHB_HEL_SIZE)) fly(&g_ours.flight, seed, 120), taken++;
        end(&g_ours);
    }
    printf("%s: mission %d, %s \"%s\", difficulty %d: %s, %zu bytes other than at its beginning, %zu lost", path, (int)o.head.mission + 1, o.head.pilot, o.head.callsign, (int)o.difficulty, ok ? "taken" : "NOT TAKEN", others, lost);
    if (lost) printf(", the first at 0x%zX", first);
    printf("; of %d damaged ones %d were taken\n", DAMAGED, taken);
    free(is), free(copy);
    return ok && !lost;
}

/* ---- on from there, and out */
static int on(int seconds, uint32_t seed, const char *from, const char *to) {
    uint8_t *is = file(from);
    FILE *f = NULL;
    int ok = is && take(&g_ours, is);
    if (ok) {
        fly(&g_ours.flight, seed, seconds * 60);
        ok = ohb_original_put(&g_ours.flight, is, OHB_HEL_SIZE) && (f = fopen(to, "wb")) && fwrite(is, 1, OHB_HEL_SIZE, f) == OHB_HEL_SIZE;
        if (f) ok = !fclose(f) && ok;
        end(&g_ours);
    }
    free(is);
    return ok;
}

/* ---- the two beside each other */
static double far(const int32_t a[3], const int32_t b[3]) {
    double sum = 0;
    for (int i = 0; i < 3; i++) {                        /* the map goes round */
        const int32_t d = (int32_t)((uint32_t)a[i] - (uint32_t)b[i]);
        const double way = (double)(i == 1 ? d : (int32_t)((uint32_t)d << 6) >> 6) / 65536.0;
        sum += way * way;
    }
    return sqrt(sum);
}
static int flying(const OhbScene *s) { int n = 0; for (int i = 0; i < OHB_SHOTS; i++) n += s->shot[i].speed != 0; return n; }
static int beside(int argc, char **argv) {
    const OhbControls c = { { 0 }, 0, 0, 0, 0, 0, 1, 1 };
    const OhbTriggers t = { 0 };
    uint8_t *from = file(argv[0]), *later;
    double seconds = 0;
    int hits = 0;                                        /* each jolts the ship, some way or other */
    if (!from || !take(&g_ours, from)) { free(from); return 0; }
    for (int i = 1; i + 1 < argc; i += 2) {
        if (!(later = file(argv[i + 1])) || !take(&g_theirs, later)) { free(later); return 0; }
        for (char *at = argv[i], *next; *at; at = *next ? next + 1 : next) {
            const long step = strtol(at, &next, 10);
            if (next == at || step < 0 || step > 0x4000) { printf("no steps: %s\n", at); return 0; }
            const int32_t hull = g_ours.scene.battle.arms.hull;
            ohb_flight_step(&g_ours.flight, &c, &t, (int32_t)step), seconds += (double)step / 65536.0;
            hits += g_ours.scene.battle.arms.hull < hull && !g_ours.flight.touching;
        }
        const OhbBattle *a = &g_ours.scene.battle, *b = &g_theirs.scene.battle;
        int alive[2] = { 0, 0 }, hurt = 0, moved = 0;
        for (int k = 0; k < a->actors.actors; k++) {
            const OhbActor *p = &a->actors.actor[k], *q = &b->actors.actor[k];
            /* What has parts is hit by where these are, and they move by a clock that is not in the file. */
            if (a->host.has_parts(a->host.who, ohb_actor_type(&a->actors, p))) continue;
            alive[0] += p->toughness > 0, alive[1] += q->toughness > 0, hurt += p->toughness != q->toughness;
            moved += p->toughness > 0 && q->toughness > 0 && far(p->at, q->at) > 0.25;
        }
        printf("after %.2f s ship %.3f hits %d hull %d %d alive %d %d hurt %d moved %d of %d goal %d %d shots %d %d\n", seconds, far(g_ours.flight.ship.at, g_theirs.flight.ship.at), hits, (int)a->arms.hull, (int)b->arms.hull, alive[0], alive[1], hurt, moved,
               (int)a->actors.actors, (int)a->now, (int)b->now, flying(&g_ours.scene), flying(&g_theirs.scene));
        end(&g_theirs), free(later);
    }
    end(&g_ours), free(from);
    return 1;
}

static int parts(void) {
    uint32_t address = 0;
    size_t at = OHB_HEL_HEAD, size;
    for (int i = 0; (size = ohb_hel_part(i, &address)); at += size) printf("%06X %zu\n", (unsigned)address, size), i++;
    return at == OHB_HEL_HEIGHTS;
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "parts")) return !parts();
    if (argc < 4 || !ohb_pod_open(&g_game, argv[1]) || !ohb_pod_open(&g_startup, argv[2])) { fprintf(stderr, "test_original GAME.POD STARTUP.POD FILE.hel ...\n"); return 2; }
    ohb_campaign_load(&g_campaign, &g_game);
    int ok = 1;
    if (!strcmp(argv[3], "on") && argc == 8) ok = on(atoi(argv[4]), (uint32_t)atoi(argv[5]), argv[6], argv[7]);
    else if (!strcmp(argv[3], "beside") && argc > 6) ok = beside(argc - 4, argv + 4);
    else for (int i = 3; i < argc; i++) ok &= whole(argv[i], (uint32_t)i);
    ohb_campaign_free(&g_campaign), ohb_pod_close(&g_game), ohb_pod_close(&g_startup);
    return !ok;
}
