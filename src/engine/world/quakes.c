/* quakes.c - see quakes.h */
#include "quakes.h"
#include "../data/lines.h"
#include "../math/way.h"

#include <stdlib.h>
#include <string.h>

enum { M = OHB_CELLS - 1, MOST = 2048 };

OhbEarth ohb_earth(OhbTerrain *t) { return (OhbEarth){ t->ground, t->box, t->cave, t->cave_box }; }

/* ---- the file */
static void word(OhbLines *l, char out[16]) {
    ohb_line(l, out, 16);
    if (!strcmp(out, "NULL")) out[0] = 0;
}
static void one(OhbLines *l, OhbQuake *q, int box) {
    int32_t v[5] = { 0 };
    ohb_line(l, NULL, 0);                                /* "------- Ground Quake Entry 1-------" */
    ohb_numbers(l, &q->on, 1);
    ohb_numbers(l, v, 2), q->high = (int16_t)v[0], q->low = (int16_t)v[1];
    if (box) {
        ohb_numbers(l, v, 3), q->z = q->z1 = v[0], q->x = q->x1 = v[1], q->layer = v[2];
    } else {
        ohb_numbers(l, v, 5), q->x = v[0], q->z = v[1], q->x1 = v[2], q->z1 = v[3], q->layer = v[4];
    }
    memset(v, 0, sizeof v), ohb_numbers(l, v, 4), memcpy(q->whom, v, sizeof q->whom), q->wait = v[3];
    memset(v, 0, sizeof v), ohb_numbers(l, v, 5), q->down_first = v[0], q->up = v[1], q->top = v[2], q->down = v[3], q->bottom = v[4];
    memset(v, 0, sizeof v), ohb_numbers(l, v, box ? 5 : 4), q->often = (int8_t)v[0], q->at_once = v[1] != 0;
    if (box) q->breaks = v[2] != 0, q->both = v[3] != 0, q->by = (OhbQuakeBy)(v[4] & 15);
    else q->both = v[2] != 0, q->by = (OhbQuakeBy)(v[3] & 15);
    for (int i = 0; i < OHB_QUAKE_SOUNDS; i++) word(l, q->sound[i]);
    if (ohb_heading(l, '!')) ohb_numbers(l, &q->number, 1);
    q->watches = q->lit = -1;
    if (box && ohb_heading(l, '@')) ohb_numbers(l, &q->is_switch, 1), word(l, q->face[1]), word(l, q->face[0]);
}
static int all(OhbLines *l, OhbQuake **out, int *many, int box) {
    int32_t n = 0;
    ohb_line(l, NULL, 0);                                /* "-------- Box Quake Count --------" */
    ohb_numbers(l, &n, 1);
    if (n < 1 || n > MOST) return 1;
    if (!(*out = (OhbQuake *)calloc((size_t)n, sizeof **out))) return 0;
    for (; *many < n && *l->at; ++*many) one(l, &(*out)[*many], box);
    return 1;
}
int ohb_quakes_read(OhbQuakes *q, const char *text) {
    OhbLines l = { text };
    memset(q, 0, sizeof *q);
    return all(&l, &q->ground, &q->grounds, 0) && all(&l, &q->box, &q->boxes, 1);
}
int ohb_quakes_load(OhbQuakes *q, const OhbPod *game, const char *name) {
    char path[64] = "DATA\\";
    memset(q, 0, sizeof *q);
    strncat(path, name, 40);
    char *text = (char *)ohb_pod_read(game, path, NULL);
    if (!text) return 1;
    const int ok = ohb_quakes_read(q, text);
    free(text);
    return ok;
}
void ohb_quakes_free(OhbQuakes *q) { free(q->ground), free(q->box), memset(q, 0, sizeof *q); }

/* ---- setting them off */
static void set_off(OhbQuake *q) { q->state = OHB_QUAKE_WAITS, q->since = 0, q->ways = 0; }

/* Those that wait for what moves at a place, or for one with this number (0x410D00, 0x410DA0); the last of them, or -1. */
static int follow(OhbQuake *q, int n, int32_t z, int32_t x, int32_t layer, int32_t number) {
    int last = -1;
    for (int i = 0; i < n; i++, q++) {
        if (q->state != OHB_QUAKE_STILL) continue;
        if (q->by == OHB_BY_A_PLACE) { if (q->whom[0] != z || q->whom[1] != x || (q->whom[2] & 255) != layer) continue; }
        else if (q->by != OHB_BY_A_NUMBER || q->whom[0] != number || !number) continue;
        set_off(q), last = i;
    }
    return last;
}
void ohb_quakes_objective(OhbQuakes *q, int32_t number) {
    for (int i = 0; i < q->boxes + q->grounds; i++) {
        OhbQuake *o = i < q->boxes ? &q->box[i] : &q->ground[i - q->boxes];
        if (o->state == OHB_QUAKE_STILL && o->by == OHB_BY_AN_OBJECTIVE && o->whom[0] == number) set_off(o);
    }
}
static OhbBlock *block(const OhbEarth *e, const OhbQuake *q) { return &(q->layer == 1 ? e->box : e->cave_box)[q->z & M][q->x & M]; }
static int between(int32_t at, int32_t from, int32_t to) { return from <= to ? at >= from && at <= to : at >= from || at <= to; }

void ohb_quakes_shot(OhbQuakes *q, const OhbEarth *e, const int32_t at[3], int32_t weapon, const OhbQuakeHost *host, int which[2]) {
    const int32_t x = at[0] >> 19 & M, z = at[2] >> 19 & M, y = at[1] / 256;
    which[0] = which[1] = -1;
    for (int i = 0; i < q->boxes; i++) {                 /* 0x4107A0 */
        OhbQuake *o = &q->box[i];
        if (o->x != x || o->z != z || (o->layer & 255) != (y < 0) + 1 || o->top_now < y || o->bottom_now > y || !o->on) continue;
        if (!(o->by == OHB_BY_A_SHOT && o->state == OHB_QUAKE_STILL) && !o->breaks) continue;
        if (o->whom[0] >= 0 && o->whom[0] != weapon) continue;
        which[0] = i;
        if (o->breaks) {                                 /* 0x410AD0. It leaves 0 in the caves, too, and what is above there is a lid at 0 then: see OhbQuake's breaks */
            host->burst(host->who, at);
            OhbBlock *b = block(e, o);
            b->bottom = b->top = o->layer == 1 ? 0 : OHB_NO_CAVE_BOX;
            o->on = 0, o->state = OHB_QUAKE_STILL, o->bottom_now = o->top_now = 0;
        } else set_off(o);
        break;
    }
    const int32_t layer = y >= 0 ? OHB_QUAKE_GROUND : e->cave[z][x].ceiling <= y ? OHB_QUAKE_CEILING : OHB_QUAKE_FLOOR;
    for (int i = 0; i < q->grounds; i++) {               /* 0x4108A0 */
        OhbQuake *o = &q->ground[i];
        if (o->layer != layer || !between(x, o->x, o->x1) || !between(z, o->z, o->z1) || !o->on) continue;
        if (o->by != OHB_BY_A_SHOT || o->state != OHB_QUAKE_STILL || (o->whom[0] >= 0 && o->whom[0] != weapon)) continue;
        which[1] = i;
        set_off(o);
        break;
    }
}

/* ---- a step */
typedef struct { const OhbQuakeHost *host; OhbQuake *q; int32_t at[3]; } Here;
static void sound(const Here *h, int which) { if (h->q->sound[which][0]) h->host->sound(h->host->who, h->q->sound[which], h->at); }

/* So far in this step, when all of the way takes that long. */
static int32_t part_of(int32_t way, int32_t takes, int32_t step) {
    if (step <= 0) return 0;
    const int32_t steps = takes / step;
    return way / (steps ? steps : 1);
}
/* It has arrived: on or back at once, or it is over. May it (a box, or a rectangle's last corner) say so? */
static void arrived(const Here *h, int way, OhbQuakeState back, int box, int may) {
    OhbQuake *q = h->q;
    q->ways = (uint8_t)(q->ways + way);
    if (q->often == OHB_FOR_EVER || (q->both && q->ways < 3)) { if (may) q->state = back; }
    else if (may && q->often == OHB_ONCE) {
        if (box) h->host->face(h->host->who, q, 1);
        q->state = OHB_QUAKE_STILL, q->on = 0;
    } else if (may) q->state = OHB_QUAKE_STILL, q->ways = 0;
}
/* The time at the top or the bottom is over. The sound of going down is only
 * heard when there is one of going up too, but for the kind that goes by the ship. */
static void stay(const Here *h, int32_t step, int box) {
    OhbQuake *q = h->q;
    const int top = q->state == OHB_QUAKE_TOP;
    const OhbQuakeState back = top ? OHB_QUAKE_DOWN : OHB_QUAKE_UP;
    q->since += step;
    if ((top ? q->top : q->bottom) >= q->since) return;
    arrived(h, top ? 1 : 2, back, box, 1);
    if (q->state == back && (q->on == 3 || q->sound[OHB_SOUND_UP][0])) sound(h, top ? OHB_SOUND_DOWN : OHB_SOUND_UP);
}
/* Up or down first; the other way when it is there already. high and low are how the place it is at compares. */
static void begin(const Here *h, int at_high, int at_low, int odd) {
    OhbQuake *q = h->q;
    const int first = q->down_first & 255;
    if (first > 1) return;
    const int up = first ? at_low : !at_high;
    q->state = up ? OHB_QUAKE_UP : OHB_QUAKE_DOWN;
    if (up || !odd || !first) sound(h, up ? OHB_SOUND_UP : OHB_SOUND_DOWN);
    else if (q->sound[OHB_SOUND_DOWN][0]) h->host->sound(h->host->who, q->sound[OHB_SOUND_UP], h->at);   /* the original's slip */
}

static int16_t *corner(const OhbEarth *e, const OhbQuake *q, int x, int z) {
    switch (q->layer) {
    case OHB_QUAKE_GROUND:  return &e->ground[z][x].height;
    case OHB_QUAKE_FLOOR:   return &e->cave[z][x].floor;
    case OHB_QUAKE_CEILING: return &e->cave[z][x].ceiling;
    default:                return NULL;
    }
}
/* Where the ship is: that kind of them goes by it. */
typedef struct { const int32_t (*at)[3]; int ships; } Ships;
/* One corner of the map (0x411B80; for the kind that goes by the ship, 0x411530). */
static void step_corner(OhbQuakes *all, OhbQuake *q, const OhbEarth *e, int x, int z, int last, const Ships *ship, int32_t step, const OhbQuakeHost *host) {
    const Here h = { host, q, { (int32_t)((uint32_t)x << 19), 0, (int32_t)((uint32_t)z << 19) } };
    const int by_ship = q->on == 3, sounds_only = !by_ship && !q->low && !q->high, may = by_ship || last;
    int16_t none = 0, *p = corner(e, q, x, z);
    if (!p) p = &none;
    const int32_t at = *p;
    int32_t by = 0;
    switch (q->state) {
    case OHB_QUAKE_STILL:
        if (by_ship) {
            int32_t sx = 0;
            for (int i = 0; i < ship->ships && !sx; i++) {   /* in its row; the original forgets the column */
                const int32_t *at_it = ship->at[i];
                if (z == (at_it[2] >> 19 & M) && (q->layer == OHB_QUAKE_GROUND ? 1 : 2) == (at_it[1] > 0 ? 1 : 2)) sx = at_it[0] >> 19 & M;
            }
            if (!sx) return;
            begin(&h, q->high <= at, q->low >= at, 1);
            follow(all->ground, all->grounds, z, sx, q->layer, q->number);
            follow(all->box, all->boxes, -1, -1, -1, q->number);
        } else if (q->often == OHB_FOR_EVER && q->at_once && last) set_off(q);
        return;
    case OHB_QUAKE_UP:
        by = part_of(q->high - q->low, q->up, step);
        if (sounds_only || at + by > q->high) {
            sound(&h, OHB_SOUND_TOP);
            by = sounds_only ? 0 : q->high - at;
            if (q->top > 0) { if (may) q->state = OHB_QUAKE_TOP, q->since = 0; }
            else {
                arrived(&h, 1, OHB_QUAKE_DOWN, 0, may);
                if (q->state == OHB_QUAKE_DOWN) sound(&h, OHB_SOUND_DOWN);
            }
        }
        *p = (int16_t)(*p + by);
        return;
    case OHB_QUAKE_TOP:
    case OHB_QUAKE_BOTTOM:
        if (may) stay(&h, step, 0);
        return;
    case OHB_QUAKE_DOWN:
        by = part_of(q->high - q->low, q->down, step);
        if (sounds_only || at - by < q->low) {
            sound(&h, OHB_SOUND_BOTTOM);
            by = sounds_only ? 0 : at - q->low;
            if (q->bottom > 0) { if (may) q->state = OHB_QUAKE_BOTTOM, q->since = 0; }
            else {
                arrived(&h, 2, OHB_QUAKE_UP, 0, may);
                if (q->state == OHB_QUAKE_UP) sound(&h, OHB_SOUND_UP);
            }
        }
        *p = (int16_t)(*p - by);
        return;
    case OHB_QUAKE_WAITS:
        if (!may) return;
        q->since += step;
        if (q->wait >= q->since && (by_ship || q->by != OHB_BY_ITSELF)) return;
        if (sounds_only) q->state = OHB_QUAKE_UP, sound(&h, OHB_SOUND_UP);
        else begin(&h, q->high <= at, q->low >= at, 0);
        follow(all->ground, all->grounds, z, x, q->layer, q->number);
        follow(all->box, all->boxes, -1, -1, -1, q->number);
        return;
    }
}
/* 0x4121D0. The last corner is told by its numbers as the file has them. */
static void step_ground(OhbQuakes *all, OhbQuake *q, const OhbEarth *e, const Ships *ship, int32_t step, const OhbQuakeHost *host) {
    const int across = (q->x1 - q->x) & M, along = (q->z1 - q->z) & M;
    for (int32_t z = q->z; z <= q->z + along; z++) for (int32_t x = q->x; x <= q->x + across; x++)
        if (q->on == 1 || q->on == 3) step_corner(all, q, e, x & M, z & M, q->z1 == (z & M) && q->x1 == (x & M), ship, step, host);
}

/* 0x410EC0 */
static void step_box(OhbQuakes *all, OhbQuake *q, const OhbEarth *e, int32_t step, const OhbQuakeHost *host) {
    OhbBlock *b = block(e, q);
    const Here h = { host, q, { (int32_t)((uint32_t)q->x << 19), b->top, (int32_t)((uint32_t)q->z << 19) } };
    const int sounds_only = !q->low && !q->high;
    const int32_t bottom = b->bottom, top = b->top, way = q->on == 1 ? q->high - abs(top - bottom) - q->low : 0;
    int32_t by = 0;
    switch (q->state) {
    case OHB_QUAKE_STILL:
        if (q->often == OHB_FOR_EVER && q->at_once) set_off(q);
        q->bottom_now = bottom, q->top_now = top;
        if (q->is_switch && q->watches >= 0) {
            const OhbQuake *o = &all->box[q->watches];
            const OhbBlock *its = block(e, o);
            const int first = o->down_first & 255;
            host->face(host->who, q, first == 1 ? its->top < o->high : first == 0 ? its->bottom > o->low : -1);
        }
        return;
    case OHB_QUAKE_UP:
        by = part_of(way, q->up, step);
        if (sounds_only || top + by >= q->high) {
            sound(&h, OHB_SOUND_TOP);
            by = sounds_only ? 0 : q->high - top;
            if (q->top > 0) q->state = OHB_QUAKE_TOP, q->since = 0;
            else {
                arrived(&h, 1, OHB_QUAKE_DOWN, 1, 1);
                if (q->state == OHB_QUAKE_DOWN) sound(&h, OHB_SOUND_DOWN);
            }
        }
        b->bottom = (int16_t)(bottom + by), b->top = (int16_t)(top + by);
        q->bottom_now = bottom + by, q->top_now = top + by;
        return;
    case OHB_QUAKE_DOWN:
        by = part_of(way, q->down, step);
        if (sounds_only || bottom - by <= q->low) {
            sound(&h, OHB_SOUND_BOTTOM);
            by = sounds_only ? 0 : bottom - q->low;
            if (q->bottom > 0) q->state = OHB_QUAKE_BOTTOM, q->since = 0;
            else {
                arrived(&h, 2, OHB_QUAKE_UP, 1, 1);
                if (q->state == OHB_QUAKE_UP) sound(&h, OHB_SOUND_UP);
            }
        }
        b->bottom = (int16_t)(bottom - by), b->top = (int16_t)(top - by);
        q->bottom_now = bottom - by, q->top_now = top - by;
        return;
    case OHB_QUAKE_TOP:
    case OHB_QUAKE_BOTTOM:
        stay(&h, step, 1);
        return;
    case OHB_QUAKE_WAITS:
        q->since += step;
        if (q->wait >= q->since && q->by != OHB_BY_ITSELF) return;
        if (sounds_only) q->state = OHB_QUAKE_UP, sound(&h, OHB_SOUND_UP);
        else begin(&h, q->high <= top, bottom <= q->low, 0);
        const int which = follow(all->box, all->boxes, q->z, q->x, q->layer & 255, q->number);
        follow(all->ground, all->grounds, -1, -1, -1, q->number);
        if (q->is_switch && q->watches == -1 && which >= 0) q->watches = which;
        return;
    }
}

void ohb_quakes_step(OhbQuakes *q, const OhbEarth *e, const int32_t (*ship)[3], int ships, int32_t seconds, const OhbQuakeHost *host) {
    const Ships there = { ship, ships };
    for (int i = 0; i < q->grounds; i++) if (q->ground[i].on) step_ground(q, &q->ground[i], e, &there, seconds, host);
    for (int i = 0; i < q->boxes; i++) if (q->box[i].on) step_box(q, &q->box[i], e, seconds, host);
}

static int32_t edge_of(int32_t cell) { return ohb_signed32((uint32_t)(cell & M) << 25) >> 6; }   /* 0x4288E0 */
int ohb_quakes_moving(const OhbQuakes *q, const int32_t at[3]) {
    for (int box = 0; box < 2; box++) for (int i = 0; i < (box ? q->boxes : q->grounds); i++) {
        const OhbQuake *k = box ? &q->box[i] : &q->ground[i];
        if (!k->on || k->state == OHB_QUAKE_STILL || k->high * 256 < at[1] || k->low * 256 > at[1]) continue;
        if (box ? k->x == (int32_t)((uint32_t)at[0] >> 19 & M) && k->z == (int32_t)((uint32_t)at[2] >> 19 & M)
                : ohb_less(at[0], edge_of(k->x - 1)) >= 0 && ohb_less(at[0], edge_of(k->x1 + 1)) <= 0 &&
                  ohb_less(at[2], edge_of(k->z - 1)) >= 0 && ohb_less(at[2], edge_of(k->z1 + 1)) <= 0) return 1;
    }
    return 0;
}
