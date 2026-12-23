/* swarm.c - see doings.h: things that find their way through the caves to him, and gather about him (kind 60) */
#include "doings.h"
#include "../math/way.h"

#include <string.h>

/* ---- the way ----------------------------------------------------------- */
enum { WIDE = 21 };
static const int8_t k_x[9] = { 0, 0, 1, 1, 1, 0, -1, -1, -1 }, k_z[9] = { 0, 1, 1, 0, -1, -1, -1, 0, 1 };   /* the eight ways out of a cell */
static const int8_t k_slot[2][3] = { { 0, -1, 1 }, { 0, -1, 1 } };                    /* where about him the first three gather: aside and ahead */

/* The first step from a cell to his, 1 to 8, through cells of more than a level: from 10 cells about him, in one of four orders. 0 when there
 * is none, or he cannot be seen, or is in no cave (0x498FD0). */
static int way(OhbBattle *b, int32_t x, int32_t z, int32_t order, int32_t level) {
    static const int8_t first[4][4] = { { 0, 0, 1, 1 }, { 20, 0, -1, 1 }, { 20, 20, -1, -1 }, { 0, 20, 1, -1 } };   /* x and z, and which way */
    const uint8_t (*cell)[128] = (const uint8_t (*)[128])b->cells;
    const int8_t *from = first[order & 3];
    const int32_t him_x = ohb_cell(b->quarry->at[0]), him_z = ohb_cell(b->quarry->at[2]);
    if (b->hidden || cell[him_z][him_x] < 2 || (him_x == x && him_z == z)) return 0;
    const int32_t left = (him_x - 10) & 127, low = (him_z - 10) & 127;
    #define ROOM(i, k) (cell[(low + (k)) & 127][(left + (i)) & 127] > level)
    #define ROUTE(i, k) b->route[(k) * WIDE + (i)]
    int32_t to_x = (him_x - left) & 127, to_z = (him_z - low) & 127;
    x = (x - left) & 127, z = (z - low) & 127;
    memset(b->route, 0, WIDE * WIDE);
    ROUTE(x, z) = 1;                                     /* one from farther away than that marks something else */
    const int32_t aside = k_slot[0][b->swarm], ahead = k_slot[1][b->swarm];
    if (ROOM(to_x + aside, to_z)) to_x += aside; else if (ROOM(to_x - aside * 2, to_z)) to_x -= aside * 2;
    if (ROOM(to_x, to_z + ahead)) to_z += ahead; else if (ROOM(to_x, to_z - ahead * 2)) to_z -= ahead * 2;
    while (!ROUTE(to_x, to_z)) {
        int found = 0;
        for (int32_t k = from[1]; k >= 0 && k < WIDE; k += from[3]) for (int32_t i = from[0]; i >= 0 && i < WIDE; i += from[2]) {
            if (!ROUTE(i, k)) continue;
            if (k < WIDE - 1 && !ROUTE(i, k + 1) && ROOM(i, k + 1)) ROUTE(i, k + 1) = 1, found++;
            if (i < WIDE - 1 && !ROUTE(i + 1, k) && ROOM(i + 1, k)) ROUTE(i + 1, k) = 3, found++;
            if (k > 0 && !ROUTE(i, k - 1) && ROOM(i, k - 1)) ROUTE(i, k - 1) = 5, found++;
            if (i > 0 && !ROUTE(i - 1, k) && ROOM(i - 1, k)) ROUTE(i - 1, k) = 7, found++;
        }
        if (!found) return 0;
    }
    for (int steps = 0; steps < 256; steps++) {          /* and back */
        const int by = ROUTE(to_x, to_z);
        if (!by) return 0;
        to_x -= k_x[by], to_z -= k_z[by];
        if (to_x == x && to_z == z) return by;
        if (to_x < 0 || to_z < 0 || to_x >= WIDE || to_z >= WIDE) return 0;
    }
    return 0;
}

/* ---- one of them -------------------------------------------------------
 * Its patience is how near it comes to its place about him before it stays there and shoots; it loses some of it whenever it has not hurt him
 * for three seconds. */
enum { LOST = 2006, COMES = 2007, FULL_UP = 2013, STAYS = 2014 };
static void hangs(OhbBattle *b, OhbActor *a, const OhbActorType *t, int32_t to[3], int32_t state) {
    memset(a->velocity, 0, sizeof a->velocity);
    a->state = state;
    ohb_doing_steers(b, a, t, 0.0f, 32768.0f, 1.0f, to, OHB_FLY_AT);
}
void ohb_doing_swarms(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const int32_t *him = b->quarry->at;
    int32_t to[3] = { him[0], him[1], him[2] };
    int32_t *patience = &a->least, *until = &a->bolt, *hull = &a->onward;             /* the original keeps them where others have these */
    if (!a->state) {
        for (int i = 0; i < 3; i++) a->push[i] = a->twist[i] = 0;
        *patience = 0x400000, *until = 0x20000, *hull = b->arms.hull;
    }
    if (b->swarm >= 3) hangs(b, a, t, to, FULL_UP);
    else {
        const int32_t place[3] = { ohb_add(him[0], k_slot[0][b->swarm] * 0x80000), him[1], ohb_add(him[2], k_slot[1][b->swarm] * 0x80000) }, far = ohb_far(a->at, place);
        if (far < 0x40000) {
            for (int i = 0; i < 3; i++) to[i] = a->at[i];
            ohb_doing_bursts(b, a, to, 0x80000, 0x8000);
        }
        if (*patience > far) {
            hangs(b, a, t, to, STAYS);
            b->swarm++, *until -= b->seconds;
            if (*until < 0) {
                *until = 0x30000;
                if (*hull > b->arms.hull) *hull = b->arms.hull;
                else if ((*patience -= 0x80000) < 0) *patience = 0;
            }
        } else {
            const int32_t x = ohb_cell(a->at[0]), z = ohb_cell(a->at[2]);
            const int by = way(b, x, z, a->rank, t->kind == 61 ? 4 : 3);
            if (!by) hangs(b, a, t, to, LOST);
            else {                                       /* to the middle of the next cell */
                a->state = COMES;
                to[0] = ((k_x[by] + x) & 127) * 0x80000 + 0x40000, to[2] = ((k_z[by] + z) & 127) * 0x80000 + 0x40000;
                const int32_t low = ohb_below(&b->ground, to[0], a->at[1], to[2]), high = ohb_above(&b->ground, to[0], a->at[1], to[2]);
                to[1] = low > 0 || high > 0 ? a->at[1] : (high + low) / 2;
                const int faces = ohb_doing_faces(a, to);
                if (!faces) memset(a->velocity, 0, sizeof a->velocity);
                ohb_doing_steers(b, a, t, faces ? (float)t->speed : 0.0f, 32768.0f, 1.0f, to, OHB_FLY_AT);
            }
            b->swarm++;
        }
    }
    if (t->kind == 61) return;
    if (ohb_doing_sees(b, a) == OHB_AHEAD) ohb_doing_fires(b, a, t, 0, t->bolt);
    if (ohb_signed32((uint32_t)t->second_at << 16) > a->far) ohb_doing_leads(b, a, t), ohb_doing_fires_second(b, a, t);
}
