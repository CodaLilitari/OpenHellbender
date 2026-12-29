/* ways.c - see ways.h */
#include "ways.h"
#include "collide.h"
#include "../math/way.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { M = OHB_CELLS - 1, CELLS = OHB_CELLS * OHB_CELLS, UNIT = 0x10000, CELL = 8 * UNIT, HALF = CELL / 2, HIGH = 2 * UNIT + UNIT / 32 /* a ship's two, and less than 1/16 to spare */, WIDE = UNIT /* half of one */, OFF = 2 * UNIT /* the floor, where there is room */,
       ROOMS = 4 * CELLS, KEPT = 10, ENDS = 11 * 11 * 2, NO_WAY = 0xFFFF, STRAIGHT = 2, ASLANT = 3, UP = 3, DOOR = 12, TIGHT = 40 /* what it costs, 4 units each */,
       SHOT = 50 * UNIT /* from no farther one shoots at a switch */ };
enum { UNDER = 0 /* the box in a cell of the caves */, ABOVE, ROOFED /* under the box that stands on the ground, or hangs over it */, OUT /* and above that */ };
static const int8_t k_x[8] = { 1, 0, -1, 0, 1, -1, -1, 1 }, k_z[8] = { 0, 1, 0, -1, 1, 1, -1, -1 };   /* the four sides, and the corners */

typedef struct {
    uint32_t as, used;
    int      ends, avoid;                               /* for a switch, the door still to be opened */
    uint16_t to[ENDS];                                   /* every room that would do, in order */
    uint16_t far[ROOMS];                                 /* how far it is from everywhere to there */
} Field;
struct OhbWays {
    uint32_t as, used;                                   /* how often the ways have changed, and the last time that one of the fields was asked for */
    uint32_t now, looked;                                /* when that was looked at, and that it was at all */
    uint64_t sum;                                        /* of all heights then */
    int       freed;                                     /* a door has moved that was barred */
    OhbGround ground[OHB_CELLS][OHB_CELLS];              /* as open as it can be */
    OhbBlock  box[OHB_CELLS][OHB_CELLS], cave_box[OHB_CELLS][OHB_CELLS];
    OhbCave   cave[OHB_CELLS][OHB_CELLS];
    uint8_t   door[2 * CELLS];                           /* that is more than it is now, in the caves and on the ground: 1 by itself, 2 by a shot */
    uint8_t   leads[ROOMS];                              /* a bit for each room beside one: twice the side, and 1 for the one above the box there. From OUT to OUT: always */
    uint8_t   barred[ROOMS];                             /* the same bits, for doors that cannot be opened from there, */
    uint8_t   tight[ROOMS];                              /* and where a ship hardly gets through, if at all */
    uint16_t  past[ROOMS];                               /* two for each of them: how much something stands in the way there, k_past. */
    OhbObstacle thing[OHB_STANDING];                     /* That is one of these; */
    int       things;
    uint8_t   about[CELLS];                              /* some are near; */
    uint64_t  stood;                                     /* and how the level was when they were looked at last, */
    uint32_t  stood_as;
    uint8_t   up[CELLS];                                 /* it is open to the sky: 4, 1 for the room in the caves that is, and 2 for the one on the ground */
    Field     field[KEPT];
    uint16_t  line[ROOMS];                               /* while one of them is made, */
    uint8_t   waits[ROOMS];                              /* and who is in it */
};
OhbWays *ohb_ways_new(void) { return calloc(1, sizeof(OhbWays)); }
void ohb_ways_end(OhbWays *w) { free(w); }

/* ---- rooms ------------------------------------------------------------- */
typedef struct { int32_t low, high; } Span;
static int room_of(int x, int z, int layer) { return layer << 14 | (z & M) << 7 | (x & M); }
static int x_of(int room) { return room & M; }
static int z_of(int room) { return room >> 7 & M; }
static int cell_of(int room) { return room & (CELLS - 1); }
static int layer_of(int room) { return room >> 14; }
static int half_of(int room) { return cell_of(room) | (room >> 15) << 14; }           /* for its door: the caves', the ground's */
static int fits(Span s) { return s.high - s.low >= HIGH; }
/* From where to where a ship can fly, as wide as it is, in the middle of a room's cell, or of one of its sides. Walls are floors that rise as steep as that:
 * what is highest under it is so at one of its corners, or where the side is. */
static Span span_at(const OhbHeights *h, int room, int32_t x, int32_t z, int side) {
    const int out = layer_of(room) >= ROOFED, above = layer_of(room) & 1;
    const OhbBlock *box = &(out ? h->box : h->cave_box)[z_of(room)][x_of(room)];
    const int32_t top = box->top * 256, bottom = box->bottom * 256;
    Span s = { -OHB_OPEN, OHB_OPEN };
    for (int k = 0; k < (side < 0 ? 4 : 6); k++) {
        const int32_t at = ohb_add(x, k > 3 && k_x[side] ? 0 : k & 1 ? WIDE : -WIDE), by = ohb_add(z, k > 3 ? k_x[side] ? k & 1 ? WIDE : -WIDE : 0 : k & 2 ? WIDE : -WIDE);
        const int32_t low = out ? ohb_ground_at(h, at, by) : ohb_floor_at(h, at, by);
        const int32_t high = out ? OHB_OPEN : ohb_ceiling_at(h, at, by);
        if (low > s.low) s.low = low;
        if (high < s.high) s.high = high;
    }
    if (top == bottom) { if (above != out) s.high = s.low; }                          /* there is one room without a box: in the caves the lower one */
    else if (above) s.low = top > s.low ? top : s.low;
    else s.high = bottom < s.high ? bottom : s.high;
    return s;
}
static Span middle(const OhbHeights *h, int room) { return span_at(h, room, x_of(room) * CELL + HALF, z_of(room) * CELL + HALF, -1); }
/* The same in the middle of the side between two of them. */
static Span between(const OhbHeights *h, int room, int side, int other) {
    const int32_t x = (x_of(room) + (k_x[side] > 0)) * CELL + (k_x[side] ? 0 : HALF), z = (z_of(room) + (k_z[side] > 0)) * CELL + (k_z[side] ? 0 : HALF);
    const Span a = span_at(h, room, x, z, side), b = span_at(h, other, x, z, side);
    return (Span){ a.low > b.low ? a.low : b.low, a.high < b.high ? a.high : b.high };
}
/* No ship gets through the middle of that side. Right before it, one reaches into the next cell already, and right behind it, it is not out of this one yet:
 * past the edge of a box, for one, where a roof comes down. */
static int is_tight(const OhbHeights *h, int room, int side, int other, Span s) {
    const int32_t x = (x_of(room) + (k_x[side] > 0)) * CELL + (k_x[side] ? 0 : HALF), z = (z_of(room) + (k_z[side] > 0)) * CELL + (k_z[side] ? 0 : HALF);
    for (int off = -WIDE; off <= WIDE && s.high - s.low < CELL; off += 2 * WIDE) {    /* higher ones never are */
        const Span a = span_at(h, room, x + k_x[side] * off, z + k_z[side] * off, -1), b = span_at(h, other, x + k_x[side] * off, z + k_z[side] * off, -1);
        if (!fits((Span){ a.low > b.low ? a.low : b.low, a.high < b.high ? a.high : b.high })) return 1;
    }
    return 0;
}
static int solid(const OhbHeights *h, int room) {        /* rock, or a wall that fills the cell */
    int shut = 0;
    for (int i = 0; i < 4; i++) { const OhbCave *c = &h->cave[(z_of(room) + (i >> 1)) & M][(x_of(room) + (i & 1)) & M]; shut += c->floor >= c->ceiling; }
    return layer_of(room) < ROOFED && shut > 2;
}
static int is_open(const OhbHeights *h, int cell) {      /* neither ground nor ceiling, as in collide.c */
    for (int i = 0; i < 4; i++) {
        const int x = (x_of(cell) + (i & 1)) & M, z = (z_of(cell) + (i >> 1)) & M;
        if (h->ground[z][x].height || h->cave[z][x].ceiling) return 0;
    }
    return 1;
}

/* ---- doors ------------------------------------------------------------- */
static const OhbQuake *quake(const OhbQuakes *q, int i) { return i < q->boxes ? &q->box[i] : &q->ground[i - q->boxes]; }
/* When that one is set off, the other one is, too (follow in quakes.c).
 * A place names a quake in the same table. A number can cross tables. */
static int sets_off(const OhbQuakes *q, int from, int to) {
    const OhbQuake *o = quake(q, from), *other = quake(q, to);
    if (other->by == OHB_BY_A_NUMBER) return o->number && other->whom[0] == o->number;
    const int box = from < q->boxes;
    return other->by == OHB_BY_A_PLACE && box == (to < q->boxes) && other->whom[0] == (box ? o->z : o->z1) &&
           other->whom[1] == (box ? o->x : o->x1) && (other->whom[2] & 255) == (o->layer & 255);
}
static int any_shot(const OhbQuake *o) { return o->on && (o->by == OHB_BY_A_SHOT || o->breaks) && o->whom[0] < 0; }
/* 0 shut, 1 opens by itself, 2 a shot. Follow the same links
 * forward that switches() follows back. Mark a quake when queued,
 * so a loop of relays neither starts itself nor fills the queue.
 * A moving shutter stays on the map even after a one-use trigger
 * is gone. Queues here and in switches() reuse the flood storage. */
static void triggers(OhbWays *w, const OhbQuakes *q) {
    const int all = q->boxes + q->grounds;
    uint8_t *by = w->waits;
    for (int i = 0; i < all; i++) {
        const OhbQuake *o = quake(q, i);
        by[i] = !o->on ? 0 : any_shot(o) ? 2 :
                o->state != OHB_QUAKE_STILL || o->on == 3 || (o->by == OHB_BY_ITSELF && o->often == OHB_FOR_EVER);
    }
    /* Prefer a switch over waiting when either can open the door. */
    for (int kind = 2; kind; kind--) {
        int queued = 0;
        for (int i = 0; i < all; i++) if (by[i] == kind) w->line[queued++] = (uint16_t)i;
        for (int k = 0; k < queued; k++) for (int i = 0; i < all; i++) {
            if (!by[i] && quake(q, i)->on && sets_off(q, w->line[k], i))
                by[i] = (uint8_t)kind, w->line[queued++] = (uint16_t)i;
        }
    }
}
/* It is this one that moves in a cell: its box, or a corner of it. Door: as in an OhbWay. */
static int moves_in(const OhbQuakes *q, int i, int door) {
    const OhbQuake *o = quake(q, i);
    const int x = x_of(door), z = z_of(door), out = door >> 14;
    if (i < q->boxes) return o->on && (o->layer & 255) == (out ? 1 : 2) && (o->x & M) == x && (o->z & M) == z && (o->high || o->low || o->breaks);
    /* A zero excursion only plays a sound (step_corner in quakes.c). */
    return o->on && (o->on == 3 || o->low || o->high) && (o->layer == OHB_QUAKE_GROUND) == out && ((x + 1 - o->x) & M) <= ((o->x1 - o->x + 1) & M) && ((z + 1 - o->z) & M) <= ((o->z1 - o->z + 1) & M);
}
/* A floor can span several cells. Two shutters can also have just
 * one switch between them. Crossing either to reach that same switch
 * would send the pilot back and forth between them. */
static int same_gate(const OhbQuakes *q, int door, int other) {
    if (other < 0) return 0;
    if (door == other) return 1;
    const int n = q->boxes + q->grounds;
    for (int i = 0; i < n; i++) if (moves_in(q, i, door)) {
        const OhbQuake *part = quake(q, i);
        if (moves_in(q, i, other)) return 1;
        if (part->by != OHB_BY_A_NUMBER || !part->whom[0]) continue;
        for (int k = 0; k < n; k++) {
            const OhbQuake *p = quake(q, k);
            if (p->by == OHB_BY_A_NUMBER && p->whom[0] == part->whom[0] && moves_in(q, k, other)) return 1;
        }
    }
    return 0;
}
/* The level as open as it can be. */
static OhbHeights opened(const OhbWays *w) {
    return (OhbHeights){ (const OhbGround (*)[OHB_CELLS])w->ground, (const OhbBlock (*)[OHB_CELLS])w->box, (const OhbCave (*)[OHB_CELLS])w->cave, (const OhbBlock (*)[OHB_CELLS])w->cave_box };
}
static void frees(OhbWays *w, int room, int ways) { if (w->barred[room] & ways) w->barred[room] &= (uint8_t)~ways, w->freed = 1; }
static void open_all(OhbWays *w, const OhbHeights *h, const OhbQuakes *q) {
    const OhbHeights is = opened(w);
    memcpy(w->ground, h->ground, sizeof w->ground), memcpy(w->box, h->box, sizeof w->box), memcpy(w->cave, h->cave, sizeof w->cave), memcpy(w->cave_box, h->cave_box, sizeof w->cave_box);
    memset(w->door, 0, sizeof w->door);
    if (q->boxes + q->grounds > ROOMS) return;
    triggers(w, q);
    for (int i = q->boxes; i < q->boxes + q->grounds; i++) {
        const OhbQuake *o = quake(q, i);
        if (o->on != 3 && !o->low && !o->high) continue;
        const int out = o->layer == OHB_QUAKE_GROUND, by = out && o->low ? 0 : w->waits[i];    /* hills that come and go are no doors */
        for (int k = 0; by && k <= ((o->z1 - o->z) & M); k++) for (int n = 0; n <= ((o->x1 - o->x) & M); n++) {
            const int x = (o->x + n) & M, z = (o->z + k) & M;
            int16_t *at = out ? &w->ground[z][x].height : o->layer == OHB_QUAKE_FLOOR ? &w->cave[z][x].floor : &w->cave[z][x].ceiling;
            if (o->layer == OHB_QUAKE_CEILING ? o->high > *at : o->low < *at) *at = o->layer == OHB_QUAKE_CEILING ? o->high : o->low;
            for (int c = 0; c < 4; c++) w->door[out << 14 | room_of(x - (c & 1), z - (c >> 1), 0)] = (uint8_t)by;
        }
    }
    for (int i = 0; i < q->boxes; i++) {                 /* down, or up: where there is room below it and above, or else more of it */
        const OhbQuake *o = &q->box[i];
        const int out = (o->layer & 255) == 1, room = room_of(o->x, o->z, out ? ROOFED : UNDER), by = o->high || o->low || o->breaks ? w->waits[i] : 0;
        if (o->state != OHB_QUAKE_STILL) {
            /* A door that sinks into the ground is crossed from the room
             * above it. It can bar the way out as well as the way in. */
            frees(w, room, 255), frees(w, room + CELLS, 255);
            for (int k = 0; k < 8; k++) frees(w, room_of(x_of(room) + k_x[k >> 1], z_of(room) + k_z[k >> 1], (out ? ROOFED : UNDER) + (k & 1)), 3 << ((k >> 1 ^ 2) * 2));
        }
        if (!by) continue;
        OhbBlock *b = &(out ? w->box : w->cave_box)[z_of(room)][x_of(room)], best = *b;
        const int16_t high = (int16_t)(b->top - b->bottom);
        int32_t most = -1;
        for (int k = o->breaks ? 2 : 0; k < (o->breaks ? 3 : 2); k++) {
            b->bottom = (int16_t)(k == 2 ? 0 : k ? o->high - high : o->low), b->top = (int16_t)(k == 2 ? 0 : b->bottom + high);
            int32_t room_is = 0;
            for (int above = 0; above < 2 - out; above++) {
                const Span s = middle(&is, room + above * CELLS);
                if (fits(s)) room_is += OHB_OPEN + s.high - s.low;
            }
            if (room_is > most) most = room_is, best = *b;
        }
        *b = best, w->door[half_of(room)] = (uint8_t)by;
    }
}
/* Which rooms are open to each other where a cell is open to the sky: that above the box in the caves, if there is one, and that below the one on the ground. */
static uint8_t up_from(const OhbHeights *h, int cell) {
    const OhbBlock *in = &h->cave_box[z_of(cell)][x_of(cell)], *out = &h->box[z_of(cell)][x_of(cell)];
    const int above = in->top != in->bottom, below = out->top != out->bottom;
    if (!is_open(h, cell) || !fits(middle(h, cell | (above ? ABOVE : UNDER) << 14)) || !fits(middle(h, cell | (below ? ROOFED : OUT) << 14))) return 0;
    return (uint8_t)(4 | above | (below ? 0 : 2));
}
/* All the heights in one number, much the quickest way to see that nothing has changed. */
static uint64_t heights(const OhbWays *w) {
    uint64_t sum = 0xCBF29CE484222325u;
    for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) {
        const OhbBlock *box = &w->box[z][x], *in = &w->cave_box[z][x];
        const OhbCave *cave = &w->cave[z][x];
        sum = (sum ^ ((uint64_t)(uint16_t)box->bottom << 48 | (uint64_t)(uint16_t)box->top << 32 | (uint64_t)(uint16_t)in->bottom << 16 | (uint16_t)in->top)) * 0x100000001B3u;
        sum = (sum ^ ((uint64_t)(uint16_t)w->ground[z][x].height << 32 | (uint64_t)(uint16_t)cave->floor << 16 | (uint16_t)cave->ceiling)) * 0x100000001B3u;
        sum ^= sum >> 29;
    }
    return sum;
}
int ohb_ways_look(OhbWays *w, const OhbHeights *h, const OhbQuakes *q, uint32_t now) {
    const OhbHeights is = opened(w);
    if (w->looked && now >= w->now && now - w->now < 60) return 0;
    uint8_t leads[ROOMS] = { 0 }, tight[ROOMS] = { 0 }, up[CELLS] = { 0 }, here[ROOMS] = { 0 }, doors[2 * CELLS];
    const uint64_t sum = w->sum;
    const int same = w->looked && now >= w->now;
    memcpy(doors, w->door, sizeof doors);
    if (now < w->now) memset(w->barred, 0, sizeof w->barred);                         /* another flight */
    w->now = now, w->looked = 1, w->freed = 0;
    open_all(w, h, q);
    w->sum = heights(w);
    if (same && !w->freed && sum == w->sum && !memcmp(doors, w->door, sizeof doors)) return 1;
    for (int room = 0; room < ROOMS; room++) here[room] = (uint8_t)(!solid(&is, room) && fits(middle(&is, room)));
    for (int cell = 0; cell < CELLS; cell++) up[cell] = up_from(&is, cell);
    for (int room = 0; room < ROOMS; room++) for (int side = 0; here[room] && side < 2; side++) for (int above = 0; above < 2; above++) {
        const int other = room_of(x_of(room) + k_x[side], z_of(room) + k_z[side], (layer_of(room) & 2) + above);
        if (!here[other] || (layer_of(room) == OUT && above)) continue;
        const Span s = between(&is, room, side, other);
        const uint8_t to = (uint8_t)(1 << (side * 2 + above)), back = (uint8_t)(1 << (side * 2 + 4 + (layer_of(room) & 1)));
        if (!fits(s)) continue;
        leads[room] |= to, leads[other] |= back;
        if (is_tight(&is, room, side, other, s)) tight[room] |= to, tight[other] |= back;
    }
    for (int room = 0; room < ROOMS; room++) leads[room] &= (uint8_t)~w->barred[room];
    if (w->as && !memcmp(doors, w->door, sizeof doors) && !memcmp(leads, w->leads, sizeof leads) && !memcmp(tight, w->tight, sizeof tight) && !memcmp(up, w->up, sizeof up)) return 1;
    memcpy(w->leads, leads, sizeof leads), memcpy(w->tight, tight, sizeof tight), memcpy(w->up, up, sizeof up), w->as++;
    return 1;
}

/* ---- what stands about ------------------------------------------------- */
enum { NEAR = 16, FREE = 8 * UNIT };
static const uint8_t k_past[4] = { 0, 2, 6, 12 };        /* what it costs to pass where something stands, and leaves much room over it or under, or a little, or none */
static void middle_at(int room, int32_t at[2]) { at[0] = x_of(room) * CELL + HALF, at[1] = z_of(room) * CELL + HALF; }
static void side_at(int room, int side, int32_t at[2]) { middle_at(room, at), at[0] += k_x[side] * HALF, at[1] += k_z[side] * HALF; }
/* From where to where it takes the height on a stretch, for a ship with that in its middle. They all stand upright. */
static int takes(const OhbObstacle *t, const int32_t from[2], const int32_t to[2], Span *is) {
    const int32_t a[2] = { ohb_less(from[0], t->at[0]), ohb_less(from[1], t->at[2]) }, b[2] = { ohb_add(a[0], ohb_less(to[0], from[0])), ohb_add(a[1], ohb_less(to[1], from[1])) };
    float in = 0, out = 1;
    for (int i = 0; i < 3; i += 2) {
        const int32_t x = t->axis[0][i], z = t->axis[2][i], wide = abs(x) + abs(z);   /* WIDE of it, however it is turned */
        const int32_t p = (int32_t)(((int64_t)a[0] * x + (int64_t)a[1] * z) / UNIT), q = (int32_t)(((int64_t)b[0] * x + (int64_t)b[1] * z) / UNIT), low = t->low[i] - wide, high = t->high[i] + wide;
        if (p <= low ? q <= low : p >= high && q >= high) return 0;
        if (p == q) continue;
        const float one = (float)(low - p) / (float)(q - p), other = (float)(high - p) / (float)(q - p);
        in = fmaxf(in, fminf(one, other)), out = fminf(out, fmaxf(one, other));
    }
    *is = (Span){ t->at[1] + t->low[1], t->at[1] + t->high[1] };
    return in < out;
}
/* Those that can be in the way in a cell, and on the way out of it. */
typedef struct { const OhbObstacle *thing[NEAR]; int things; } Near;
static Near near_to(const OhbWays *w, int cell) {
    Near all = { { NULL }, 0 };
    int32_t at[2];
    middle_at(cell, at);
    for (int i = 0; w->about[cell] && i < w->things && all.things < NEAR; i++) {
        const OhbObstacle *t = &w->thing[i];
        const int32_t far = t->radius + CELL + WIDE;
        if (abs(ohb_less(at[0], t->at[0])) < far && abs(ohb_less(at[1], t->at[2])) < far) all.thing[all.things++] = t;
    }
    return all;
}
/* What they leave of a height on that stretch: the part that is nearest to y, of those with room for a ship. 0 when none of them is there, 1 when some are, and
 * -1 when there is no such part: then all of it. */
static int leaves(const Near *near, const int32_t from[2], const int32_t to[2], int32_t y, Span *s) {
    Span is[NEAR], best = *s;
    int n = 0;
    int32_t least = -1;
    for (int i = 0; i < near->things; i++) n += takes(near->thing[i], from, to, &is[n]) && is[n].low < s->high && is[n].high > s->low;
    for (int k = -1; k < n; k++) {                       /* from the floor up, or from the top of one of them */
        Span room = { k < 0 ? s->low : is[k].high, s->high };
        for (int i = 0; i < n; i++) if (is[i].high > room.low && is[i].low < room.high) room.high = is[i].low;
        const int32_t off = y < room.low ? room.low - y : y > room.high ? y - room.high : 0;
        if (room.low >= s->low && fits(room) && (least < 0 || off < least)) least = off, best = room;
    }
    *s = best;
    return !n ? 0 : least < 0 ? -1 : 1;
}
/* How much they are in the way there: one of k_past. */
static int in_way(const Near *near, const int32_t from[2], const int32_t to[2], Span s) {
    const int is = leaves(near, from, to, s.low, &s);
    return !is ? 0 : is < 0 ? 3 : s.high - s.low < FREE ? 2 : 1;
}
void ohb_ways_about(OhbWays *w, const OhbObstacle *thing, int things) {
    const OhbHeights is = opened(w);
    uint16_t past[ROOMS] = { 0 };
    if (things > OHB_STANDING) things = OHB_STANDING;
    if (things == w->things && w->stood == w->sum && w->stood_as == w->as && !memcmp(w->thing, thing, (size_t)things * sizeof *thing)) return;
    memset(w->about, 0, sizeof w->about), memcpy(w->thing, thing, (size_t)things * sizeof *thing), w->things = things;
    for (int i = 0; i < things; i++) {
        const int r = (thing[i].radius + WIDE) / CELL + 1, x = ohb_cell(thing[i].at[0]), z = ohb_cell(thing[i].at[2]);
        for (int k = -r; k <= r; k++) for (int n = -r; n <= r; n++) w->about[room_of(x + n, z + k, 0)] = 1;
    }
    for (int cell = 0; cell < CELLS; cell++) if (w->about[cell]) {
        const Near near = near_to(w, cell);
        for (int layer = UNDER; near.things && layer < OUT; layer++) for (int k = 0; k < 4; k++) {    /* two of its sides; the others are its neighbours' */
            const int room = cell | layer << 14, side = k >> 1, other = room_of(x_of(room) + k_x[side], z_of(room) + k_z[side], (layer & 2) + (k & 1)), back = (side ^ 2) * 2 + (layer & 1);
            if (!(w->leads[room] >> k & 1) && !(w->leads[other] >> back & 1)) continue;
            int32_t from[2], half[2], to[2];
            middle_at(room, from), side_at(room, side, half), middle_at(other, to);
            const Span s = between(&is, room, side, other);
            const int a = in_way(&near, from, half, s), b = in_way(&near, half, to, s), how = a > b ? a : b;
            past[room] |= (uint16_t)(how << 2 * k), past[other] |= (uint16_t)(how << 2 * back);
        }
    }
    if (memcmp(past, w->past, sizeof past)) memcpy(w->past, past, sizeof past), w->as++;
    w->stood = w->sum, w->stood_as = w->as;
}

/* ---- how far ----------------------------------------------------------- */
static int door_of(const OhbWays *w, int room) { return layer_of(room) == OUT ? 0 : w->door[half_of(room)]; }
/* The rooms beside one that one gets to from there (or, back, that one comes there from), one after the other, from *way = 0 on: -1 after the last. And what
 * that costs. */
static int next(const OhbWays *w, int room, int back, int *way, int *cost) {
    const int layer = layer_of(room), cell = cell_of(room), up = w->up[cell];
    while (*way < 17) {
        const int k = (*way)++;
        if (k == 16) {
            const int in = up & 1 ? ABOVE : UNDER, out = up & 2 ? OUT : ROOFED;
            *cost = UP;
            return up && (layer == in || layer == out) ? cell | (layer == in ? out : in) << 14 : -1;
        }
        if (k > 7) {
            if (layer != OUT) continue;
            *cost = k > 11 ? ASLANT : STRAIGHT;
            return room_of(x_of(room) + k_x[k - 8], z_of(room) + k_z[k - 8], OUT);
        }
        const int other = room_of(x_of(room) + k_x[k >> 1], z_of(room) + k_z[k >> 1], (layer & 2) + (k & 1)), a = door_of(w, room), b = door_of(w, other);
        if (!(back ? w->leads[other] >> ((k >> 1 ^ 2) * 2 + (layer & 1)) & 1 : w->leads[room] >> k & 1)) continue;
        *cost = STRAIGHT + (layer_of(room) == ROOFED || layer_of(other) == ROOFED) + (!a == !b ? 0 : a + b == 2 ? DOOR / 2 : DOOR / 4) /* the same both ways: half a door in, and half of it out */
              + (w->tight[room] >> k & 1) * TIGHT + k_past[w->past[room] >> 2 * k & 3];
        return other;
    }
    return -1;
}
static void flood(OhbWays *w, Field *f, const uint16_t *start, int starts) {
    int first = 0, many = 0;
    for (int i = 0; i < ROOMS; i++) f->far[i] = NO_WAY;
    memset(w->waits, 0, sizeof w->waits);
    for (int i = 0; i < starts; i++) if (f->far[start[i]]) f->far[start[i]] = 0, w->line[many++] = start[i], w->waits[start[i]] = 1;
    while (many) {
        const int room = w->line[first];
        first = (first + 1) % ROOMS, many--, w->waits[room] = 0;
        if (layer_of(room) != OUT && half_of(room) == f->avoid) continue;
        for (int way = 0, cost, other; (other = next(w, room, 1, &way, &cost)) >= 0;) {
            const int far = f->far[room] + cost;
            if (f->far[other] <= far) continue;
            f->far[other] = (uint16_t)far;
            if (!w->waits[other]) w->line[(first + many) % ROOMS] = (uint16_t)other, many++, w->waits[other] = 1;
        }
    }
}
static int32_t within(Span s, int32_t y) {               /* as high as one is, but off the floor and the ceiling */
    const int32_t half = (s.high - s.low) / 2, off = half < OFF ? half : OFF;
    return y < s.low + off ? s.low + off : y > s.high - off ? s.high - off : y;
}
static void place(int32_t at[3], int room, int32_t y) { at[0] = ohb_less(x_of(room) * CELL + HALF, 0), at[1] = y, at[2] = ohb_less(z_of(room) * CELL + HALF, 0); }
int ohb_ways_sees(const OhbHeights *h, const int32_t from[3], const int32_t to[3]) {
    const OhbSolids all = { *h, NULL, 0 };
    const OhbBlock *box = &(to[1] < 0 ? h->cave_box : h->box)[ohb_cell(to[2])][ohb_cell(to[0])];
    const int32_t low = box->bottom * 256, high = box->top * 256;
    const int parts = ohb_far(from, to) / (6 * UNIT) + 1;
    int32_t at[3] = { from[0], from[1], from[2] }, there[3];
    for (int k = 1; k <= parts; k++) {
        for (int i = 0; i < 3; i++) there[i] = ohb_add(from[i], (int32_t)((int64_t)ohb_less(to[i], from[i]) * k / parts));
        OhbHit hit = { .when = UNIT };
        ohb_trace(&all, at, there, OHB_SOLID_ALL, &hit);
        /* The hill over a cave is in the same cell as the box down
         * there. What counts is how high it was hit, as in quakes.c,
         * with a little for what the trace rounds. */
        if (hit.hit) return low <= to[1] && to[1] <= high && low - UNIT / 64 <= hit.at[1] && hit.at[1] <= high + UNIT / 64 &&
                            hit.cell[0] == ohb_cell(to[0]) && hit.cell[1] == ohb_cell(to[2]);
        memcpy(at, there, sizeof at);
    }
    return 1;
}
static int is_there(const OhbWays *w, int room) {       /* one gets to it from somewhere */
    const int up = w->up[cell_of(room)], layer = layer_of(room);
    return layer == OUT || w->leads[room] || (up && (layer == (up & 1) || (layer == ROOFED && !(up & 2))));
}
/* A ship gets there: each of its corners does. */
static int comes(const OhbHeights *h, const int32_t from[3], const int32_t to[3]) {
    const OhbSolids all = { *h, NULL, 0 };
    const int parts = ohb_far(from, to) / (6 * UNIT) + 1;
    for (int c = 0; c < 8; c++) {
        int32_t at[3], there[3];
        for (int k = 0; k <= parts; k++) {
            OhbHit hit = { .when = UNIT };
            for (int i = 0; i < 3; i++) there[i] = ohb_add(ohb_add(from[i], (int32_t)((int64_t)ohb_less(to[i], from[i]) * k / parts)), c >> i & 1 ? WIDE * 15 / 16 : -WIDE * 15 / 16);
            if (k) ohb_trace(&all, at, there, OHB_SOLID_ALL, &hit);
            if (hit.hit) return 0;
            memcpy(at, there, sizeof at);
        }
    }
    return 1;
}
/* The room that a place is in, or that it is not far off; or, where there is none, those that a ship comes there from, or that one can see it from, as near as
 * there are any; and else simply the nearest. How many. */
static int rooms_at(const OhbWays *w, const OhbHeights *h, const int32_t at[3], uint16_t *found, int most) {
    const int out = at[1] >= 0 ? ROOFED : UNDER;
    int n = 0, other = -1;
    int32_t least = 4 * UNIT;
    for (int above = 0; above < 2; above++) {            /* what stands on a floor is as often as not a little in it */
        const int room = room_of(ohb_cell(at[0]), ohb_cell(at[2]), out + above);
        const Span s = middle(h, room);
        const int32_t off = at[1] < s.low ? s.low - at[1] : at[1] > s.high ? at[1] - s.high : 0;
        if (is_there(w, room) && fits(s) && off < least) least = off, found[0] = (uint16_t)room, n = 1;
    }
    if (n) return n;
    for (int how = 0; how < 2 && !n; how++)              /* a ship first, and then a line of sight */
    for (int ring = 1; ring < 6 && !n; ring++) for (int k = -ring; k <= ring; k++) for (int i = -ring; i <= ring; i += k == -ring || k == ring ? 1 : 2 * ring) for (int above = 1; above >= 0; above--) {
        const int room = room_of(ohb_cell(at[0]) + i, ohb_cell(at[2]) + k, out + above);
        const Span s = middle(h, room);
        int32_t from[3];
        if (!is_there(w, room)) continue;
        place(from, room, at[1] < s.low + UNIT ? s.low + UNIT : at[1] > s.high - UNIT ? s.high - UNIT : at[1]);
        if (fits(s) && n < most && (how ? ohb_ways_sees(h, from, at) : comes(h, from, at))) found[n++] = (uint16_t)room;
        else if (other < 0) other = room;
    }
    if (!n && other >= 0) found[n++] = (uint16_t)other;
    return n;
}
/* One sees it well from there: not from right above it or below. */
static int beside_it(const int32_t from[3], const int32_t it[3]) {
    const float x = (float)ohb_less(it[0], from[0]) / UNIT, y = (float)ohb_less(it[1], from[1]) / UNIT, z = (float)ohb_less(it[2], from[2]) / UNIT, flat = sqrtf(x * x + z * z);
    return flat > 6 && flat * 1.2f > fabsf(y);
}
/* A shot from there gets to it: from either wing, too, and not only from the ship's middle, past the edge of something. */
static int is_hit(const OhbHeights *h, const int32_t from[3], const int32_t it[3]) {
    const float x = (float)ohb_less(it[0], from[0]), z = (float)ohb_less(it[2], from[2]), flat = sqrtf(x * x + z * z) + 1;
    for (int k = -1; k <= 1; k++) {
        const int32_t at[3] = { ohb_add(from[0], (int32_t)(z / flat * (float)(k * 3 * UNIT / 2))), from[1], ohb_add(from[2], (int32_t)(-x / flat * (float)(k * 3 * UNIT / 2))) };
        if (!ohb_ways_sees(h, at, it)) return 0;
    }
    return 1;
}
/* Vantage points to either side, or on a separate pass those above and below. */
static int rooms_about(const OhbWays *w, const OhbHeights *h, const int32_t at[3], uint16_t *found, int most, int level_shot) {
    int n = 0;
    for (int k = -3; k <= 3; k++) for (int i = -3; i <= 3; i++) for (int layer = UNDER; layer <= OUT; layer++) {
        const int room = room_of(ohb_cell(at[0]) + i, ohb_cell(at[2]) + k, layer);
        const Span s = middle(h, room);
        int32_t from[3];
        if (n == most || !is_there(w, room) || !fits(s)) continue;
        place(from, room, within(s, at[1]));
        if (beside_it(from, at) == level_shot && is_hit(h, from, at)) found[n++] = (uint16_t)room;
    }
    return n;
}
/* To those rooms. */
static const Field *field_to(OhbWays *w, const uint16_t *start, int starts, int avoid) {
    Field *f = &w->field[0];
    const size_t bytes = (size_t)starts * sizeof *start;
    w->used++;
    for (int i = 0; i < KEPT; i++) {
        Field *o = &w->field[i];
        if (o->as == w->as && o->avoid == avoid && o->ends == starts && !memcmp(o->to, start, bytes)) { o->used = w->used; return o; }
        if (o->used < f->used) f = o;
    }
    memcpy(f->to, start, bytes), f->ends = starts, f->avoid = avoid, f->as = w->as, f->used = w->used;
    flood(w, f, start, starts);
    return f;
}

/* ---- the way ----------------------------------------------------------- */
enum { POINTS = sizeof ((OhbWay *)0)->point / sizeof ((OhbWay *)0)->point[0] };
static void add(OhbWay *way, const int32_t at[3]) { if (way->points < POINTS) memcpy(way->point[way->points++], at, sizeof *way->point); }
static int32_t clear(const OhbHeights *h, int room) {    /* above what stands about there */
    int32_t high = 0;
    for (int k = -1; k <= 2; k++) for (int i = -1; i <= 2; i++) {
        const int z = (z_of(room) + k) & M, x = (x_of(room) + i) & M;
        const int32_t ground = h->ground[z][x].height * 256, box = k < 2 && i < 2 && h->box[z][x].top != h->box[z][x].bottom ? h->box[z][x].top * 256 : 0;
        high = ground > high ? ground : high, high = box > high ? box : high;
    }
    return high + 6 * UNIT;
}
/* It closes: whoever would go in now would not get through. */
static int closes(const OhbWays *w, const OhbHeights *h, const OhbQuakes *q, int room) {
    const int x = x_of(room), z = z_of(room), out = room >> 15;
    for (int i = 0; w->door[half_of(room)] && i < q->boxes + q->grounds; i++) {
        const OhbQuake *o = quake(q, i);
        if (!o->on || (o->state != OHB_QUAKE_UP && o->state != OHB_QUAKE_DOWN) || o->breaks || !moves_in(q, i, half_of(room))) continue;
        if (i >= q->boxes) return (o->state == OHB_QUAKE_DOWN) == (o->layer == OHB_QUAKE_CEILING);
        return (o->state == OHB_QUAKE_UP) != ((out ? w->box : w->cave_box)[z][x].top > (out ? h->box : h->cave_box)[z][x].top);
    }
    return 0;
}
/* From one room to the next, or up or down where the ground is open (by: -1): it cannot be done just now. */
static int is_shut(const OhbWays *w, const OhbHeights *h, const OhbQuakes *q, int room, int other, int by) {
    if (by < 0) return !up_from(h, cell_of(room));
    return !fits(between(h, room, by >> 1, other)) || !fits(middle(h, other)) || (layer_of(other) != OUT && !w->door[half_of(room)] && closes(w, h, q, other));
}
static int beside(int room, int by) { return room_of(x_of(room) + k_x[by >> 1], z_of(room) + k_z[by >> 1], (layer_of(room) & 2) + (by & 1)); }
int ohb_ways_shut(const OhbWays *w, const OhbHeights *h, const OhbQuakes *q, const OhbDoor *door) {
    return is_shut(w, h, q, door->before, door->by < 0 ? door->before : beside(door->before, door->by), door->by);
}
/* Checkpoints count horizontal distance. The route to the middle
 * can go all the way around a wall although the near edge is in
 * the tunnel we are flying through. Take a point inside each room. */
static int inside(const OhbHeights *h, int room, const int32_t to[3], int32_t at[3]) {
    int64_t d = 0;
    place(at, room, to[1]);
    for (int i = 0; i < 3; i += 2) {
        int32_t a = ohb_less(to[i], at[i]), step = UNIT / 2;
        at[i] = ohb_add(at[i], a > step ? step : a < -step ? -step : a);
        a = ohb_less(to[i], at[i]);
        d += (int64_t)a * a;
    }
    if (d >= (int64_t)(40 * UNIT) * (40 * UNIT)) return 0;
    const Span room_at = span_at(h, room, at[0], at[2], -1);
    if (!fits(room_at)) return 0;
    at[1] = within(room_at, to[1]);
    return 1;
}
static int checkpoint_rooms(const OhbWays *w, const OhbHeights *h, const int32_t to[3], uint16_t *out) {
    int n = 0;
    int32_t at[3];
    for (int z = -5; z <= 5; z++) for (int x = -5; x <= 5; x++) for (int l = UNDER; l <= ABOVE; l++) {
        const int room = room_of(ohb_cell(to[0]) + x, ohb_cell(to[2]) + z, l);
        if (is_there(w, room) && inside(h, room, to, at)) out[n++] = (uint16_t)room;
    }
    return n;
}
/* The points from the middle of a room by one of its sides to the middle of the next, from a height y on; and how high that is. Over what stands there, or under
 * it: he gets to that height before it, and not on the way. */
static int32_t onward(const OhbWays *w, const OhbHeights *h, int room, int side, int best, int32_t y, OhbWay *way) {
    const Near near = near_to(w, cell_of(room));
    int32_t from[2], half[2], to[2], at[3];
    Span s = between(h, room, side, best);
    middle_at(room, from), side_at(room, side, half), middle_at(best, to);
    int past = leaves(&near, from, half, y, &s) > 0;
    int32_t was = y;
    place(at, room, y = within(s, y));
    if (layer_of(room) == OUT || (past && abs(y - was) > UNIT)) add(way, at);
    if (k_x[side]) at[0] = ohb_add(at[0], k_x[side] * HALF); else at[2] = ohb_add(at[2], k_z[side] * HALF);
    add(way, at);
    s = middle(h, best), past = leaves(&near, half, to, y, &s) > 0;
    was = y, y = within(s, y);
    if (past && abs(y - was) > UNIT) at[1] = y, add(way, at);
    place(at, best, y), add(way, at);
    return y;
}
/* The middle of a room, as near to that height as one can fly there. 0 when something fills it. */
static int middle_of(const OhbWays *w, const OhbHeights *h, int room, int32_t y, int32_t at[3]) {
    const Near near = near_to(w, cell_of(room));
    int32_t there[2];
    Span s = middle(h, room);
    middle_at(room, there);
    const int free = leaves(&near, there, there, y, &s) >= 0;
    place(at, room, within(s, y));
    return free;
}
enum Arrival { TO_POINT, TO_CHECKPOINT, LEVEL_SHOT, STEEP_SHOT };
static int find(OhbWays *w, const OhbHeights *h, const OhbQuakes *q, const int32_t from[3], const int32_t to[3], int avoid, enum Arrival goal, OhbWay *way) {
    const int box = goal == LEVEL_SHOT || goal == STEEP_SHOT;
    uint16_t here[ENDS], there[ENDS];
    const int starts = rooms_at(w, h, from, here, ENDS);
    const int ends = goal == TO_CHECKPOINT ? checkpoint_rooms(w, h, to, there) :
                     box ? rooms_about(w, h, to, there, ENDS, goal == LEVEL_SHOT) : rooms_at(w, h, to, there, ENDS);
    int32_t at[3], y = from[1];
    way->points = 0, way->door = (OhbDoor){ -1, 0, -1 }, way->far = ohb_far(from, to) / UNIT, way->room = -1;
    if (!starts || !ends) return 0;
    if (ends == 1 && layer_of(here[0]) == OUT && layer_of(there[0]) == OUT) { add(way, to); return 1; }
    const Field *f = field_to(w, there, ends, avoid);
    int room = here[0], was = 0;
    for (int i = 1; i < starts; i++) if (f->far[here[i]] < f->far[room]) room = here[i];
    if (f->far[room] == NO_WAY) return 0;
    if (cell_of(room) != cell_of(room_of(ohb_cell(from[0]), ohb_cell(from[2]), 0))) middle_of(w, h, room, y, at), y = at[1], add(way, at);            /* he is in a corner: out of it first */
    else if (layer_of(room) != OUT && middle_of(w, h, room, y, way->middle)) way->room = room;
    way->far = f->far[room] * 4;
    for (; f->far[room]; was = 1) {
        int best = -1, least = NO_WAY;
        for (int k = 0, cost, other; (other = next(w, room, 0, &k, &cost)) >= 0;) {
            if (layer_of(other) != OUT && half_of(other) == avoid) continue;
            if (f->far[other] + cost < least) best = other, least = f->far[other] + cost;
        }
        if (best < 0 || f->far[best] >= f->far[room]) return 0;
        const int layer = layer_of(room), then = layer_of(best);
        if (way->points >= POINTS - 4) return 1;
        if (layer == OUT && then == OUT) { room = best; continue; }
        if (layer == OUT && was) place(at, room, clear(h, then == ROOFED ? room : best)), add(way, at);                                             /* down from the sky */
        int by = -1;                                     /* up or down, where the ground is open */
        for (int k = 0; k < 8 && cell_of(room) != cell_of(best); k++) if (beside(room, k) == best) by = k;
        if (is_shut(w, h, q, room, best, by)) {
            const int on_ground = by < 0 && w->door[cell_of(room) | CELLS];
            way->door = (OhbDoor){ on_ground ? cell_of(room) | CELLS : w->door[half_of(best)] || !w->door[half_of(room)] ? half_of(best) : half_of(room), room, by };
            return 1;
        }
        if (by < 0) {
            place(at, room, y = then < ROOFED ? -2 * UNIT : 3 * UNIT), add(way, at);
            if (then == OUT) place(at, room, y = clear(h, room)), add(way, at);
        } else y = onward(w, h, room, by >> 1, best, y, way);
        room = best;
    }
    if (box) {                                           /* to where one sees it from */
        if (layer_of(room) == OUT && was) place(at, room, clear(h, room)), add(way, at);
        place(at, room, within(middle(h, room), to[1])), add(way, at);
    } else if (goal == TO_CHECKPOINT && inside(h, room, to, at)) add(way, at);
    else add(way, to);
    return 1;
}

int ohb_ways_find(OhbWays *w, const OhbHeights *h, const OhbQuakes *q, const int32_t from[3], const int32_t to[3], OhbWay *way) { return find(w, h, q, from, to, -1, TO_POINT, way); }
int ohb_ways_checkpoint(OhbWays *w, const OhbHeights *h, const OhbQuakes *q, const int32_t from[3], const int32_t to[3], OhbWay *way) {
    return find(w, h, q, from, to, -1, TO_CHECKPOINT, way);
}

/* Everything that opens it when it is shot, itself or a switch: the nearest first. How many; -1 when it moves already. */
enum { MANY = 8 };
static int switches(OhbWays *w, const OhbHeights *h, const OhbQuakes *q, int32_t door, const int32_t from[3], int32_t at[MANY][3]) {
    /* Work back from the actual moving parts. The two quake tables can
     * have 2048 entries each. Reuse the flood queue between searches. */
    const int all = q->boxes + q->grounds;
    int n = 0, queued = 0, moving = 0;
    uint8_t *is = w->waits;
    if (all > ROOMS) return 0;
    memset(is, 0, (size_t)all);
    for (int i = 0; i < all; i++) if (moves_in(q, i, door)) {
        const OhbQuake *o = quake(q, i);
        if (o->state != OHB_QUAKE_STILL && !o->breaks) { moving = 1; continue; }
        w->line[queued++] = (uint16_t)i, is[i] = 1;
    }
    for (int k = 0; k < queued; k++) for (int i = 0; i < all; i++) {
        if (!is[i] && quake(q, i)->on && sets_off(q, i, w->line[k])) w->line[queued++] = (uint16_t)i, is[i] = 1;
    }
    for (int i = 0; i < all; i++) {
        const OhbQuake *o = quake(q, i);
        if (!is[i] || !any_shot(o)) continue;
        /* The switch is already struck. The door may follow a little later. */
        if (o->state != OHB_QUAKE_STILL && !o->breaks) return -1;
        const int box = i < q->boxes, layer = o->layer & 255, cell = room_of(box ? o->x : o->x + ((o->x1 - o->x) & M) / 2, box ? o->z : o->z + ((o->z1 - o->z) & M) / 2, 0);
        const OhbBlock *its = &(layer == 1 ? h->box : h->cave_box)[z_of(cell)][x_of(cell)];
        int32_t there[3];
        place(there, cell, (its->bottom + its->top) * 128);
        if (!box) there[1] = layer == OHB_QUAKE_GROUND ? ohb_ground_at(h, there[0], there[2]) : layer == OHB_QUAKE_FLOOR ? ohb_floor_at(h, there[0], there[2]) : ohb_ceiling_at(h, there[0], there[2]);
        int k = n < MANY ? n++ : MANY;
        for (; k > 0 && ohb_far(from, at[k - 1]) > ohb_far(from, there); k--) if (k < MANY) memcpy(at[k], at[k - 1], sizeof there);
        if (k < MANY) memcpy(at[k], there, sizeof there);
    }
    return !n && (moving || w->door[door] == 1) ? -1 : n;
}
int ohb_ways_open(OhbWays *w, const OhbHeights *h, const OhbQuakes *q, OhbDoor *door, const int32_t from[3], int32_t at[3], OhbWay *way) {
    int32_t asked[4], there[MANY][3];
    for (int deep = 0; deep < 4; deep++) {
        /* Stay with a nearer door that blocks the way to the switch.
         * Turning back to the first door as soon as the second is far
         * enough away sends the pilot back and forth between them. */
        const OhbDoor this = deep ? way->door : *door;
        OhbWay one;
        int best = -1;
        const int n = switches(w, h, q, this.cell, from, there);
        /* A moving gate needs no switch. Stay on the trip through
         * it, lest waiting lead him back toward the original goal. */
        if (n < 0) return deep ? 1 : 0;
        *door = this;
        asked[deep] = this.cell;
        /* A good firing angle may exist only on the far side of this
         * door. Prefer a level shot, but check that we can reach it
         * before ruling out a steep one on our side. */
        for (int level = 1; level >= 0 && best < 0; level--) {
            for (int i = 0; i < n; i++) {
                if (ohb_far(from, there[i]) < SHOT && beside_it(from, there[i]) == level && is_hit(h, from, there[i])) {
                    memcpy(at, there[i], sizeof there[i]);
                    return 2;
                }
            }
            for (int i = 0; i < n; i++) {
                int behind = !find(w, h, q, from, there[i], this.cell, level ? LEVEL_SHOT : STEEP_SHOT, &one);
                for (int k = 0; k <= deep && !behind; k++) behind = same_gate(q, asked[k], one.door.cell);
                if (!behind && (best < 0 || one.far < way->far)) best = i, *way = one;
            }
        }
        if (best < 0) {
            if (this.by >= 0) w->barred[this.before] |= (uint8_t)(1 << this.by), w->looked = 0;
            return -1;
        }
        memcpy(at, there[best], sizeof there[best]);
        if (way->door.cell < 0 && way->points == 1 && ohb_far(from, way->point[0]) < 2 * UNIT) return 2;                                        /* he is there: it can be shot from nowhere better */
        if (way->door.cell < 0 || way->points >= POINTS / 2) return 1;
    }
    return 1;
}
