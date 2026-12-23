/* ground.c - see ground.h */
#include "ground.h"
#include "../math/fixed.h"

enum { M = OHB_CELLS - 1 };

OhbHeights ohb_heights(const OhbTerrain *t) {
    OhbHeights h = { t->ground, t->box, t->cave, t->cave_box };
    return h;
}
static int cell(int32_t at) { return (int)((uint32_t)at >> 19 & M); }

/* Between a cell's four corners, on the triangle that the place is in. The
 * diagonals turn from cell to cell (mesh.c). */
static int32_t between(int32_t x, int32_t z, int32_t h00, int32_t h10, int32_t h11, int32_t h01) {
    const int32_t fx = (x & 0x7FFFF) >> 3, fz = (z & 0x7FFFF) >> 3, rx = 0x10000 - fx;
    h00 *= 256, h10 *= 256, h11 *= 256, h01 *= 256;
    if ((cell(x) ^ cell(z)) & 1) {
        if (fz >= rx) return mul16(h11 - h10, fz) + h10 + mul16(h01 - h11, rx);
        return mul16(h01 - h00, fz) + h10 + mul16(h00 - h10, rx);
    }
    if (fz < fx) return mul16(h11 - h10, fz) + h00 + mul16(h10 - h00, fx);
    return mul16(h01 - h00, fz) + h00 + mul16(h11 - h01, fx);
}
#define CORNERS(layer, what) \
    const int cx = cell(x), cz = cell(z), x1 = (cx + 1) & M, z1 = (cz + 1) & M; \
    return between(x, z, h->layer[cz][cx].what, h->layer[cz][x1].what, h->layer[z1][x1].what, h->layer[z1][cx].what)
int32_t ohb_ground_at(const OhbHeights *h, int32_t x, int32_t z)  { CORNERS(ground, height); }
int32_t ohb_floor_at(const OhbHeights *h, int32_t x, int32_t z)   { CORNERS(cave, floor); }
int32_t ohb_ceiling_at(const OhbHeights *h, int32_t x, int32_t z) { CORNERS(cave, ceiling); }

/* The box a place is in; on the very edge of two, the higher one. */
static const OhbBlock *box_at(const OhbBlock (*box)[OHB_CELLS], int32_t x, int32_t z) {
    int cx = cell(x), cz = cell(z);
    if (cx * 0x80000 == x && box[cz][cx].top < box[cz][(cx - 1) & M].top) cx = (cx - 1) & M;
    if (cz * 0x80000 == z && box[cz][cx].top < box[(cz - 1) & M][cx].top) cz = (cz - 1) & M;
    return &box[cz][cx];
}
int32_t ohb_below(const OhbHeights *h, int32_t x, int32_t y, int32_t z) {
    const OhbBlock *b = box_at(y < 0 ? h->cave_box : h->box, x, z);
    if (b->bottom < y / 256 && b->top != b->bottom) return b->top * 256;
    int32_t ground = y < 0 ? 0 : ohb_ground_at(h, x, z);
    return ground ? ground : ohb_floor_at(h, x, z);      /* no ground there: down to the caves' */
}
int32_t ohb_above(const OhbHeights *h, int32_t x, int32_t y, int32_t z) {
    if (y > 0) {
        int32_t bottom = h->box[cell(z)][cell(x)].bottom;
        return y / 256 >= bottom ? OHB_OPEN : bottom * 256;
    }
    int32_t bottom = h->cave_box[cell(z)][cell(x)].bottom, ceiling;
    if (y / 256 < bottom) return bottom * 256;
    ceiling = ohb_ceiling_at(h, x, z);
    return ceiling ? ceiling : OHB_OPEN;
}
