/* flight.c - see flight.h */
#include "flight.h"

#include <math.h>
#include <string.h>

enum { UNIT = 0x10000 };

/* A place on the map: x and z go round at 1024 units. */
static int32_t round_map(int32_t at) { return (int32_t)((uint32_t)at << 6) >> 6; }

void ohb_flight_begin(OhbFlight *f, OhbWorld *w) {
    int32_t at[3] = { 0, 0, 0 }, angle[3] = { 0, 0, 0 };
    const OhbHeights h = ohb_heights(&w->terrain);
    memset(f, 0, sizeof *f);
    f->world = w;
    if (w->objectives.aims && w->objectives.aim[0].aim == OHB_START)
        memcpy(at, w->objectives.aim[0].at, sizeof at), memcpy(angle, w->objectives.aim[0].number, sizeof angle);
    at[1] = ohb_below(&h, at[0], at[1], at[2]) + 16 * UNIT;   /* 0x47135D */
    ohb_ship_place(&f->ship, at, angle);
    f->last = f->ship;
}

static void look(void *ctx, const int32_t from[3], const int32_t to[3], uint32_t at, OhbHit *hit) {
    ohb_trace((const OhbSolids *)ctx, from, to, at, hit);
}
/* A unit off the ground and off what is above, or off the sky's end, 256 units
 * up (0x429980). Between a floor and a ceiling that close, 1: it is crushed. */
static int squeeze(const OhbHeights *h, int32_t at[3]) {
    int pushed = 0;
    const int32_t above = ohb_above(h, at[0], at[1] - UNIT, at[2]);
    if (at[1] + UNIT > above) at[1] = above - UNIT, pushed++;
    const int32_t below = ohb_below(h, at[0], at[1] + UNIT, at[2]);
    if (at[1] - UNIT < below) at[1] = below + UNIT, pushed++;
    return pushed == 2;
}
void ohb_flight_step(OhbFlight *f, const OhbControls *c, int32_t seconds) {
    OhbSolids all = ohb_world_solids(f->world);
    f->last = f->ship;
    ohb_ship_step(&f->ship, c, seconds);
    f->touching = ohb_collide(look, &all, f->ship.at, f->last.at, &f->hit);
    ohb_world_quakes(f->world, f->ship.at, seconds);
    f->crushed = squeeze(&all.ground, f->ship.at);
    ohb_world_step(f->world, f->ship.at, seconds);
}

static int32_t between(int32_t from, int32_t to, float part) {
    return from + (int32_t)((double)round_map((int32_t)((uint32_t)to - (uint32_t)from)) * part);
}
OhbFrame ohb_flight_ship(const OhbFlight *f, float part) {
    OhbFrame s;
    float *const axis[3] = { s.right, s.up, s.ahead };
    for (int i = 0; i < 3; i++) s.at[i] = between(f->last.at[i], f->ship.at[i], part);
    for (int k = 0; k < 3; k++) {
        float length = 0;
        for (int i = 0; i < 3; i++) {
            const double was = f->last.attitude[3 * i + k], is = f->ship.attitude[3 * i + k];
            axis[k][i] = (float)(was + (is - was) * part), length += axis[k][i] * axis[k][i];
        }
        for (int i = 0; i < 3; i++) axis[k][i] /= sqrtf(length > 0 ? length : 1);
    }
    return s;
}
OhbFrame ohb_flight_eye(const OhbFlight *f, float part) {
    OhbFrame eye = ohb_flight_ship(f, part);
    if (f->view == OHB_FROM_BEHIND) {                    /* two units behind and one above (0x47FBF0) */
        for (int i = 0; i < 3; i++) eye.at[i] -= (int32_t)(eye.ahead[i] * 2.0f * UNIT);
        eye.at[1] += (int32_t)(eye.up[1] * UNIT);
    }
    return eye;
}
