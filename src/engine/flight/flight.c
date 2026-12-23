/* flight.c - see flight.h */
#include "flight.h"

#include <math.h>
#include <string.h>

enum { UNIT = 0x10000 };

/* A place on the map: x and z go round at 1024 units. */
static int32_t round_map(int32_t at) { return (int32_t)((uint32_t)at << 6) >> 6; }

static void start(OhbFlight *f) {
    OhbWorld *w = f->world;
    int32_t at[3] = { 0, 0, 0 }, angle[3] = { 0, 0, 0 };
    const OhbHeights h = ohb_heights(&w->terrain);
    if (w->objectives.aims && w->objectives.aim[0].aim == OHB_START)
        memcpy(at, w->objectives.aim[0].at, sizeof at), memcpy(angle, w->objectives.aim[0].number, sizeof angle);
    at[1] = ohb_below(&h, at[0], at[1], at[2]) + 16 * UNIT;   /* 0x47135D */
    ohb_ship_place(&f->ship, at, angle);
    f->last = f->ship;
}
int ohb_flight_begin(OhbFlight *f, OhbWorld *w, OhbScene *s, int32_t difficulty, const OhbArms *arms) {
    memset(f, 0, sizeof *f);
    f->world = w, f->scene = s;
    start(f);
    return ohb_scene_begin(s, w, &f->ship, difficulty, arms);
}

void ohb_flight_looks(void *solids, const int32_t from[3], const int32_t to[3], uint32_t at, OhbHit *hit) {
    ohb_trace((const OhbSolids *)solids, from, to, at, hit);
}
/* A unit off the ground and off what is above, or off the sky's end, 256 units
 * up (0x429980). Between a floor and a ceiling that close, 1: it is crushed. */
int ohb_flight_squeeze(const OhbHeights *h, int32_t at[3]) {
    int pushed = 0;
    const int32_t above = ohb_above(h, at[0], at[1] - UNIT, at[2]);
    if (at[1] + UNIT > above) at[1] = above - UNIT, pushed++;
    const int32_t below = ohb_below(h, at[0], at[1] + UNIT, at[2]);
    if (at[1] - UNIT < below) at[1] = below + UNIT, pushed++;
    return pushed == 2;
}
void ohb_flight_again(OhbFlight *f) {
    OhbBattle *b = &f->scene->battle;
    b->player.gone = b->player.falls = 0, b->arms.hull = OHB_FULL, b->failed = 0, f->failed_for = 0;
    start(f);
}
OhbEnd ohb_flight_end(const OhbFlight *f) {
    const OhbBattle *b = &f->scene->battle;
    if (b->failed) return f->failed_for > 3 * UNIT ? OHB_HAS_FAILED : OHB_FLIES_ON;
    if (b->won || b->all_done) return OHB_HAS_WON;
    if (b->arms.hull > 0) return OHB_FLIES_ON;
    return b->goal[b->now].aim == OHB_DESTROY_ONE ? OHB_HAS_EJECTED : !b->player.falls && b->player.gone > 5 * UNIT ? OHB_HAS_LOST : OHB_FLIES_ON;
}
void ohb_flight_step(OhbFlight *f, const OhbControls *c, const OhbTriggers *t, int32_t seconds) {
    OhbSolids all = ohb_scene_solids(f->scene);
    OhbControls now = *c;
    const OhbArms *arms = &f->scene->battle.arms;
    const int flies = arms->hull > 0;
    if (now.boost < 9) now.boost = arms->weapon == OHB_ARM_TURBO ? 3 : 1;   /* 9: a word that he typed */
    f->last = f->ship;
    if (flies) {
        ohb_ship_step(&f->ship, &now, seconds);
        f->touching = ohb_collide(ohb_flight_looks, &all, f->ship.at, f->last.at, &f->hit);
        ohb_scene_player(f->scene, &f->ship, seconds, t->cloak);
    } else ohb_scene_lost(f->scene, &f->ship, seconds);   /* it falls, or is gone */
    ohb_world_quakes(f->world, (const int32_t (*)[3])&f->ship.at, 1, seconds);
    if (flies) f->crushed = ohb_flight_squeeze(&all.ground, f->ship.at);
    if (flies && f->crushed && arms->hull > 0) {
        OhbBattle *b = &f->scene->battle;
        memcpy(b->ship.at, f->ship.at, sizeof b->ship.at);
        b->host.show(f->scene, "You have been crushed", 3 * UNIT), ohb_player_hurt(b, 3 * UNIT);
    }
    ohb_world_step(f->world, f->ship.at, seconds);
    f->scene->battle.outside = f->view != OHB_FROM_SHIP;
    ohb_scene_step(f->scene, &f->ship, t, seconds);
    if (!f->scene->battle.failed) return;
    if (!f->failed_for) f->scene->battle.host.show(f->scene, "Your mission failed", 3 * UNIT);
    f->failed_for += seconds;
}

static int32_t between(int32_t from, int32_t to, float part) {
    return from + (int32_t)((double)round_map((int32_t)((uint32_t)to - (uint32_t)from)) * part);
}
OhbFrame ohb_flight_between(const OhbShip *last, const OhbShip *ship, float part) {
    OhbFrame s;
    float *const axis[3] = { s.right, s.up, s.ahead };
    for (int i = 0; i < 3; i++) s.at[i] = between(last->at[i], ship->at[i], part);
    for (int k = 0; k < 3; k++) {
        float length = 0;
        for (int i = 0; i < 3; i++) {
            const double was = last->attitude[3 * i + k], is = ship->attitude[3 * i + k];
            axis[k][i] = (float)(was + (is - was) * part), length += axis[k][i] * axis[k][i];
        }
        for (int i = 0; i < 3; i++) axis[k][i] /= sqrtf(length > 0 ? length : 1);
    }
    return s;
}
OhbFrame ohb_flight_ship(const OhbFlight *f, float part) { return ohb_flight_between(&f->last, &f->ship, part); }
OhbFrame ohb_flight_eye(const OhbFlight *f, float part) { return ohb_flight_eye_from(f, ohb_flight_ship(f, part)); }
OhbFrame ohb_flight_eye_from(const OhbFlight *f, OhbFrame eye) {
    if (f->view == OHB_FROM_SHIP && f->look & 3) {
        const OhbFrame is = eye;
        for (int i = 0; i < 3; i++) {
            eye.ahead[i] = f->look == 2 ? -is.ahead[i] : f->look == 1 ? -is.right[i] : is.right[i];
            eye.right[i] = f->look == 2 ? -is.right[i] : f->look == 1 ? is.ahead[i] : -is.ahead[i];
        }
    }
    if (f->view == OHB_FROM_BEHIND) {                    /* two units behind and one above (0x47FBF0) */
        for (int i = 0; i < 3; i++) eye.at[i] -= (int32_t)(eye.ahead[i] * 2.0f * UNIT);
        eye.at[1] += (int32_t)(eye.up[1] * UNIT);
    }
    return eye;
}
