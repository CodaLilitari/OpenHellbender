/* collide.c - see collide.h */
#include "collide.h"
#include "../math/fixed.h"

#include <math.h>
#include <string.h>

enum { M = OHB_CELLS - 1, ONE = 0x10000, CELL = OHB_CELL };

static int cell(int32_t at) { return (int)((uint32_t)at >> 19 & M); }
/* The short way round the map, which is 1024 units: 26 bits. */
static int32_t wrap(uint32_t v) { return ohb_signed32(v << 6) >> 6; }
static int32_t less(int32_t a, int32_t b) { return wrap((uint32_t)a - (uint32_t)b); }
static int32_t add(int32_t a, int32_t b) { return ohb_signed32((uint32_t)a + (uint32_t)b); }
static int32_t dot(const int32_t a[3], int32_t x, int32_t y, int32_t z) { return add(add(mul16(a[0], x), mul16(a[1], y)), mul16(a[2], z)); }

/* The original's way from a double to 32 bits, toward 0. What does not fit, it cuts; we are not sure then. */
static int32_t whole(double v, int *sure) {
    if (!(v > -2147483649.0 && v < 2147483648.0)) { *sure = 0; return -1; }
    return (int32_t)v;
}

/* ---- the ground, and the caves' floor and ceiling: two triangles a cell */
static int32_t corner(const OhbHeights *h, int layer, int x, int z) {
    x &= M, z &= M;
    return (layer == OHB_HIT_GROUND ? h->ground[z][x].height : layer == OHB_HIT_FLOOR ? h->cave[z][x].floor : h->cave[z][x].ceiling) * 256;
}
static void unit(int32_t out[3], int32_t x, int32_t y, int32_t z, int *sure) {   /* 0x42BB80 */
    const double a = x, b = y, c = z, length = sqrt(b * b + a * a + c * c);
    out[0] = whole(a / length * 65535.0, sure), out[1] = whole(b / length * 65535.0, sure), out[2] = whole(c / length * 65535.0, sure);
}
/* 0x41B0B0, 0x41B3C0 and 0x41B6D0. */
static void normal_of(const OhbHeights *h, int layer, int cx, int cz, int half, int32_t out[3], int *sure) {
    #define AT(x, z) corner(h, layer, cx + (x), cz + (z))
    int32_t x, z;
    if ((cx ^ cz) & 1) {
        if (half) x = AT(0, 0) - AT(1, 0), z = AT(0, 0) - AT(0, 1);
        else      x = AT(0, 1) - AT(1, 1), z = AT(1, 0) - AT(1, 1);
    } else {
        if (half) x = AT(0, 0) - AT(1, 0), z = AT(1, 0) - AT(1, 1);
        else      x = AT(0, 1) - AT(1, 1), z = AT(0, 0) - AT(0, 1);
    }
    #undef AT
    if (layer == OHB_HIT_CEILING) unit(out, -x, -CELL, -z, sure); else unit(out, x, CELL, z, sure);
}
void ohb_normal(const OhbHeights *h, int layer, int cx, int cz, int half, int32_t out[3]) {
    int sure = 1;
    normal_of(h, layer, cx, cz, half, out, &sure);
}
static int on_triangle(int cx, int cz, int half, const int32_t at[3]) {          /* 0x428E30 */
    if (cell(at[0]) != cx || cell(at[2]) != cz) return 0;
    const int32_t fx = (at[0] & (CELL - 1)) >> 3, fz = (at[2] & (CELL - 1)) >> 3;
    if ((cx ^ cz) & 1) return (ONE - fx > fz) == half;
    return fz == fx || (fz < fx) == half;
}
/* When the way crosses the plane through a point, 0 to ONE, or -1; and where (0x428F30). */
static int32_t cross(const int32_t from[3], const int32_t to[3], const int32_t point[3], const int32_t normal[3], int32_t at[3], int *sure) {
    const int32_t dx = less(to[0], from[0]), dy = add(to[1], -from[1]), dz = less(to[2], from[2]);
    const int32_t along = dot(normal, dx, dy, dz);
    if (!along) { *sure = 0; return -1; }                /* it says 0, and nothing of where */
    const int32_t above = dot(normal, less(from[0], point[0]), add(from[1], -point[1]), less(from[2], point[2]));
    const int32_t when = -whole((double)above / (double)along * 65536.0, sure);
    if (when < 0 || when > ONE) return -1;
    const double part = (double)when * (1.0 / 65536.0);
    at[0] = add(from[0], (int32_t)((double)dx * part)), at[1] = add(from[1], (int32_t)((double)dy * part)), at[2] = add(from[2], (int32_t)((double)dz * part));
    return when;
}
static void triangle(const OhbHeights *h, const int32_t from[3], const int32_t to[3], int cx, int cz, int layer, int half, OhbHit *hit, int *sure) {
    /* A point well inside it: a third of the cell, and what was to be two thirds. */
    enum { THIRD = 0x2AAA8, OTHER = 0x55DC8 };
    const int odd = (cx ^ cz) & 1;
    int32_t point[3], normal[3], at[3];
    point[0] = add(wrap((uint32_t)cx * CELL), odd ? (half ? THIRD : OTHER) : (half ? OTHER : THIRD));
    point[2] = add(wrap((uint32_t)cz * CELL), half ? THIRD : OTHER);
    point[1] = layer == OHB_HIT_GROUND ? ohb_ground_at(h, point[0], point[2]) : layer == OHB_HIT_FLOOR ? ohb_floor_at(h, point[0], point[2])
             : ohb_ceiling_at(h, point[0], point[2]);
    normal_of(h, layer, cx, cz, half, normal, sure);
    const int32_t when = cross(from, to, point, normal, at, sure);
    if (when < 0 || !on_triangle(cx, cz, half, at) || when >= hit->when) return;
    hit->hit = 1, hit->when = when, hit->what = layer, hit->half = half, hit->cell[0] = cx, hit->cell[1] = cz;
    memcpy(hit->normal, normal, sizeof normal), memcpy(hit->at, at, sizeof at);
}

/* ---- boxes: from outside, through one of three sides (0x4295D0) */
static int box(const int32_t from[3], const int32_t to[3], const int32_t low[3], const int32_t high[3], OhbHit *hit, int *sure) {
    static const uint8_t side[3][2] = { { 2, 3 }, { 4, 5 }, { 1, 0 } };           /* 0x502880 */
    static const int32_t normal[6][3] = { { 0, 0, -65535 }, { 0, 0, 65535 }, { 65535, 0, 0 }, { -65535, 0, 0 }, { 0, 65535, 0 }, { 0, -65535, 0 } };
    int32_t d[3], plane[3] = { 0 }, when[3], at[3];
    int is[3], first = 0;                                /* below it, above it, or within */
    enum { ABOVE, BELOW, WITHIN };
    for (int i = 0; i < 3; i++) {
        #define LESS(a, b) (i == 1 ? ((a) > (b)) - ((a) < (b)) : less(a, b))      /* a height does not go round */
        d[i] = i == 1 ? add(to[1], -from[1]) : less(to[i], from[i]);
        is[i] = LESS(from[i], low[i]) < 0 ? BELOW : LESS(from[i], high[i]) > 0 ? ABOVE : WITHIN;
        plane[i] = is[i] == BELOW ? low[i] : high[i];
    }
    if (is[0] == WITHIN && is[1] == WITHIN && is[2] == WITHIN) return 0;
    for (int i = 0; i < 3; i++) {
        const int32_t far = i == 1 ? add(plane[1], -from[1]) : less(plane[i], from[i]);
        when[i] = is[i] == WITHIN || !d[i] ? -1 : whole((double)far / (double)d[i] * 65536.0, sure);
        if (when[first] < when[i]) first = i;
    }
    if (when[first] < 0 || when[first] >= ONE || hit->when <= when[first]) return 0;
    for (int i = 0; i < 3; i++) {
        at[i] = i == first ? plane[i] : add(from[i], (int32_t)((double)d[i] * (1.0 / 65536.0) * (double)when[first]));
        if (i != first && (LESS(at[i], low[i]) < 0 || LESS(at[i], high[i]) > 0)) return 0;
        #undef LESS
    }
    hit->hit = 1, hit->side = side[first][is[first]], hit->when = when[first], hit->thing = 0;
    memcpy(hit->normal, normal[hit->side], sizeof hit->normal), memcpy(hit->at, at, sizeof at);
    return 1;
}
static void block(const OhbBlock *b, const int32_t from[3], const int32_t to[3], int cx, int cz, int what, OhbHit *hit, int *sure) {   /* 0x4294C0 */
    const int32_t low[3] = { wrap((uint32_t)cx * CELL), b->bottom * 256, wrap((uint32_t)cz * CELL) };
    const int32_t high[3] = { wrap((uint32_t)(cx + 1) * CELL), b->top * 256, wrap((uint32_t)(cz + 1) * CELL) };
    if (b->bottom != b->top && box(from, to, low, high, hit, sure)) hit->what = what, hit->cell[0] = cx, hit->cell[1] = cz;
}

/* Where a cave's floor and ceiling meet, there is a wall: two units of it
 * along a side that is shut, or the whole cell (0x4290F0). */
static int shut(const OhbHeights *h, int x, int z) { const OhbCave *c = &h->cave[z & M][x & M]; return c->floor == c->ceiling; }
static void wall(const OhbHeights *h, const int32_t from[3], const int32_t to[3], int cx, int cz, OhbHit *hit, int *sure) {
    enum { THICK = 0x20000 };
    const int a = shut(h, cx, cz), b = shut(h, cx + 1, cz), c = shut(h, cx, cz + 1), d = shut(h, cx + 1, cz + 1), n = a + b + c + d;
    if (n != 2 && n != 3) return;
    uint32_t x0 = (uint32_t)cx * CELL, x1 = x0 + CELL, z0 = (uint32_t)cz * CELL, z1 = z0 + CELL;
    if (n == 2) {
        if (a && c) x1 = x0 + THICK;
        else if (c && d) z0 = z1 - THICK;
        else if (d && b) x0 = x1 - THICK;
        else if (b && a) z1 = z0 + THICK;
        else { *sure = 0; return; }
    }
    int32_t low[3] = { wrap(x0), INT32_MAX, wrap(z0) }, high[3] = { wrap(x1), INT32_MIN, wrap(z1) };
    for (int i = 0; i < 4; i++) {
        const int32_t floor = corner(h, OHB_HIT_FLOOR, cx + (i & 1), cz + (i >> 1)), top = corner(h, OHB_HIT_CEILING, cx + (i & 1), cz + (i >> 1));
        if (floor < low[1]) low[1] = floor;
        if (top > high[1]) high[1] = top;
    }
    if (box(from, to, low, high, hit, sure)) hit->what = OHB_HIT_CAVE_BOX, hit->cell[0] = cx, hit->cell[1] = cz;
}

/* ---- a cell, and everything (0x428790, 0x4279B0) */
static int hole(const OhbHeights *h, int cx, int cz) {   /* neither ground nor ceiling: the way down (0x4286E0) */
    for (int i = 0; i < 4; i++) if (corner(h, OHB_HIT_GROUND, cx + (i & 1), cz + (i >> 1)) || corner(h, OHB_HIT_CEILING, cx + (i & 1), cz + (i >> 1))) return 0;
    return 1;
}
static void look(const OhbHeights *h, const int32_t from[3], const int32_t to[3], int cx, int cz, uint32_t at, OhbHit *hit, int *sure) {
    const int open = hole(h, cx, cz);
    if (from[1] >= 0 || to[1] >= 0) {
        if (!open && at & OHB_SOLID_GROUND) for (int half = 0; half < 2; half++) triangle(h, from, to, cx, cz, OHB_HIT_GROUND, half, hit, sure);
        if (at & OHB_SOLID_BOXES) block(&h->box[cz][cx], from, to, cx, cz, OHB_HIT_BOX, hit, sure);
    }
    if (from[1] >= 0 && to[1] >= 0) return;
    if (at & OHB_SOLID_CAVE_WALLS) wall(h, from, to, cx, cz, hit, sure);
    if (at & OHB_SOLID_CAVES) {
        if (!open) for (int half = 0; half < 2; half++) triangle(h, from, to, cx, cz, OHB_HIT_CEILING, half, hit, sure);
        for (int half = 0; half < 2; half++) triangle(h, from, to, cx, cz, OHB_HIT_FLOOR, half, hit, sure);
    }
    if (at & OHB_SOLID_CAVE_BOXES) block(&h->cave_box[cz][cx], from, to, cx, cz, OHB_HIT_CAVE_BOX, hit, sure);
}
/* Where it begins, where it ends, and the two beside them when those meet at a corner. */
int ohb_trace_cells(const int32_t from[3], const int32_t to[3], int out[4][2]) {
    const int x = cell(from[0]), z = cell(from[2]), x1 = cell(to[0]), z1 = cell(to[2]);
    out[0][0] = x, out[0][1] = z, out[1][0] = x1, out[1][1] = z1;
    if (x == x1 && z == z1) return 1;
    if (x == x1 || z == z1) return 2;
    out[2][0] = (x1 < x ? x - 1 : x + 1) & M, out[2][1] = z;
    out[3][0] = x, out[3][1] = (z1 < z ? z - 1 : z + 1) & M;
    return 4;
}

int ohb_trace_meets(const int32_t from[3], const int32_t to[3], const int32_t at[3], int32_t radius) {
    const int32_t low[2] = { wrap((uint32_t)at[0] - (uint32_t)radius), wrap((uint32_t)at[2] - (uint32_t)radius) };
    const int32_t high[2] = { wrap((uint32_t)at[0] + (uint32_t)radius), wrap((uint32_t)at[2] + (uint32_t)radius) };
    const int32_t x[2] = { from[0], to[0] }, z[2] = { from[2], to[2] }, bx[2] = { low[0], high[0] }, bz[2] = { low[1], high[1] };
    #define IN(px, pz, x0, x1, z0, z1) (less(px, x0) >= 0 && less(px, x1) <= 0 && less(pz, z0) >= 0 && less(pz, z1) <= 0)
    for (int i = 0; i < 4; i++) if (IN(x[i & 1], z[i >> 1], low[0], high[0], low[1], high[1])) return 1;
    for (int i = 0; i < 4; i++) if (IN(bx[i & 1], bz[i >> 1], from[0], to[0], from[2], to[2])) return 1;
    #undef IN
    return 0;
}
static void thing(const OhbObstacle *t, const int32_t from[3], const int32_t to[3], OhbHit *hit, int *sure) {   /* 0x427BE0 */
    int32_t a[3], b[3], in[2][3];
    if (!ohb_trace_meets(from, to, t->at, t->radius)) return;
    for (int i = 0; i < 3; i++) a[i] = less(from[i], t->at[i]), b[i] = less(to[i], t->at[i]);
    for (int i = 0; i < 3; i++) {
        const int32_t axis[3] = { t->axis[0][i], t->axis[1][i], t->axis[2][i] };
        in[0][i] = dot(axis, a[0], a[1], a[2]), in[1][i] = dot(axis, b[0], b[1], b[2]);
    }
    if (!box(in[0], in[1], t->low, t->high, hit, sure)) return;
    for (int i = 0; i < 3; i++) a[i] = hit->at[i], b[i] = hit->normal[i];
    for (int i = 0; i < 3; i++)
        hit->at[i] = wrap((uint32_t)t->at[i] + (uint32_t)dot(t->axis[i], a[0], a[1], a[2])), hit->normal[i] = dot(t->axis[i], b[0], b[1], b[2]);
    hit->what = OHB_HIT_THING, hit->cell[0] = cell(hit->at[0]), hit->cell[1] = cell(hit->at[2]);
}

int ohb_trace(const OhbSolids *s, const int32_t from[3], const int32_t to[3], uint32_t at, OhbHit *hit) {
    int c[4][2], sure = 1;
    const int n = ohb_trace_cells(from, to, c);
    for (int i = 0; i < n; i++) look(&s->ground, from, to, c[i][0], c[i][1], at, hit, &sure);
    for (int i = 0; at & OHB_SOLID_THINGS && i < s->things; i++) thing(&s->thing[i], from, to, hit, &sure);
    return sure;
}

void ohb_slide(int32_t to[3], const OhbHit *hit) {
    const int32_t *n = hit->normal;
    const int32_t in = -dot(n, less(to[0], hit->at[0]), add(to[1], -hit->at[1]), less(to[2], hit->at[2]));
    const int32_t out = mul16(in, 66536);                /* and a little more */
    for (int i = 0; i < 3; i++) to[i] = add(to[i], mul16(out, n[i]));
}

int ohb_collide(OhbTraceFn *trace, void *ctx, int32_t at[3], const int32_t was[3], OhbHit *hit) {
    static const int8_t corners[8][3] = { { 1, -1, 1 }, { 1, -1, -1 }, { -1, -1, 1 }, { -1, -1, -1 }, { 1, 1, 1 }, { 1, 1, -1 }, { -1, 1, 1 }, { -1, 1, -1 } };
    int32_t to[3] = { at[0], at[1], at[2] };
    for (int turn = 0; turn < 10; turn++) {
        hit->hit = 0;
        for (int k = 0; k < 8 && !hit->hit; k++) {
            for (int i = 0; i < 3; i++) to[i] = wrap((uint32_t)to[i] + (uint32_t)(corners[k][i] * ONE));
            memset(hit, 0, sizeof *hit), hit->when = ONE;
            trace(ctx, was, to, OHB_SOLID_ALL, hit);
            if (hit->hit) ohb_slide(to, hit);
            for (int i = 0; i < 3; i++) to[i] = wrap((uint32_t)to[i] - (uint32_t)(corners[k][i] * ONE));
        }
        if (!hit->hit) { memcpy(at, to, sizeof to); return turn > 0; }
    }
    memcpy(at, was, sizeof to);
    return 1;
}
