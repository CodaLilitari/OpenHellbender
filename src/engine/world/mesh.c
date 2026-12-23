/* mesh.c - see mesh.h */
#include "mesh.h"
#include "../math/fixed.h"

#include <string.h>

enum { M = OHB_CELLS - 1 };

int32_t ohb_sunlight(const OhbSun *sun, int32_t nx, int32_t ny, int32_t nz) {
    int32_t light = -(mul16(sun->direction[1], ny) + mul16(sun->direction[2], nz) + mul16(sun->direction[0], nx));
    light = light < 0 ? 0 : light > 0xFFFF ? 0xFFFF : light;
    light = mul16(0xFFFF - sun->ambient, light) + sun->ambient;
    return light > 0xFFFF ? 0xFFFF : light;
}
static uint8_t in_bytes(int32_t light) { return (uint8_t)(light < 0 ? 0 : light > 0xFFFF ? 255 : light >> 8); }

/* The texture's corners for a face's four, in the original's order (0x413C20,
 * 0x414F60, 0x413940): bottom left, bottom right, top right, top left; then
 * turned, then mirrored one way and the other. */
static void lay(OhbCorner c[4], uint16_t texture) {
    static const uint8_t u[4] = { 0, 255, 255, 0 }, v[4] = { 255, 255, 0, 0 };
    for (int i = 0; i < 4; i++) {
        int k = i;
        if (OHB_MIRROR_Z(texture)) k = 3 - k;
        if (OHB_MIRROR_X(texture)) k ^= 1;
        k = (k + OHB_TURNS(texture)) & 3;
        c[i].u = u[k], c[i].v = v[k], c[i].texture = OHB_TEXTURE(texture);
    }
}
static OhbCorner at(int x, int z, int corner, int side, int16_t height, int32_t light, int flags) {
    OhbCorner c = { (uint8_t)x, (uint8_t)z, (uint8_t)corner, (uint8_t)side, height, 0, 0, 0, in_bytes(light), (uint8_t)flags };
    return c;
}

/* A square between four corners of the map, in the original's order: (x, z),
 * (x + 1, z), (x + 1, z + 1), (x, z + 1). Where both ends of a triangle's
 * sides are at 0, there is a hole: the caves' mouths. */
static const uint8_t k_round[4] = { 0, 1, 3, 2 };
static int square(OhbFace *out, OhbCorner c[4], uint16_t texture, int odd, int from_below) {
    int flat = c[0].height == c[1].height && c[0].height == c[2].height && c[0].height == c[3].height, n = 0;
    int first = odd ? 1 : 0;                             /* the diagonals turn from cell to cell, as on a chessboard */
    lay(c, texture);
    OhbCorner a = c[first], b = c[first + 1], d = c[(first + 2) & 3], e = c[(first + 3) & 3];
    int one = flat || a.height || b.height || d.height, two = flat || a.height || d.height || e.height;
    if (one && two) out[n++] = (OhbFace){ { a, b, d, e } };
    else if (one) out[n++] = (OhbFace){ { a, b, d, d } };
    else if (two) out[n++] = (OhbFace){ { a, d, e, e } };
    if (n && from_below) {                               /* round the other way; the diagonal stays */
        OhbCorner t = out[0].corner[1];
        if (one && two) out[0].corner[1] = out[0].corner[3], out[0].corner[3] = t;
        else out[0].corner[1] = out[0].corner[2], out[0].corner[2] = out[0].corner[3] = t;
    }
    return n;
}

static int box(OhbFace *out, const OhbBlock *b, const OhbSun *sun, int x, int z, int flags) {
    /* Each side's corners, 0 to 3 at the bottom and 4 to 7 at the top. */
    static const uint8_t side[6][4] = { { 0, 1, 5, 4 }, { 2, 3, 7, 6 }, { 1, 2, 6, 5 }, { 3, 0, 4, 7 }, { 4, 5, 6, 7 }, { 0, 1, 2, 3 } };
    static const int8_t normal[6][3] = { { 0, 0, -1 }, { 0, 0, 1 }, { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 } };
    if (b->bottom == b->top) return 0;
    for (int f = 0; f < 6; f++) {
        int32_t light = ohb_sunlight(sun, normal[f][0] * 0xFFFF, normal[f][1] * 0xFFFF, normal[f][2] * 0xFFFF);
        OhbCorner c[4];
        for (int i = 0; i < 4; i++) {
            int k = side[f][i];
            c[i] = at(x, z, k_round[k & 3], f, k < 4 ? b->bottom : b->top, b->dark >> k & 1 ? sun->ambient : light, flags);
        }
        lay(c, b->texture[f]);
        if (f == OHB_DOWN) { OhbCorner t = c[1]; c[1] = c[3], c[3] = t; }
        memcpy(out[f].corner, c, sizeof c);
    }
    return 6;
}
/* All four are inside the box that fills the cell: nothing to see of them. */
static int within(const OhbBlock *b, const OhbCorner c[4]) {
    if (b->bottom == b->top) return 0;
    for (int i = 0; i < 4; i++) if (c[i].height < b->bottom || c[i].height > b->top) return 0;
    return 1;
}

int ohb_cell_faces(const OhbTerrain *t, const OhbLevelFile *level, int x, int z, OhbFace out[OHB_CELL_FACES]) {
    const int space = !strcmp(level->sky, "space.vox");  /* there is no floor in space, nor a ceiling (0x59D144) */
    int n = 0, solid = 1, x1 = (x + 1) & M, z1 = (z + 1) & M;
    const int cx[4] = { x, x1, x1, x }, cz[4] = { z, z, z1, z1 };
    const OhbSun *sun = &level->outside, *lamp = &level->inside;
    OhbCorner c[4], floor[4], ceiling[4];
    for (int i = 0; i < 4; i++) {
        const OhbGround *g = &t->ground[cz[i]][cx[i]];
        const OhbCave *v = &t->cave[cz[i]][cx[i]];
        int corner = k_round[i];
        c[i] = at(x, z, corner, OHB_GROUND, g->height, g->dark & 1 ? sun->ambient : g->light << 8, 0);
        floor[i] = at(x, z, corner, OHB_GROUND, v->floor, v->dark & 1 ? lamp->ambient : v->floor_light << 8, OHB_INSIDE);
        ceiling[i] = at(x, z, corner, OHB_CEILING, v->ceiling, v->dark & 2 ? lamp->ambient : v->ceiling_light << 8, OHB_INSIDE);
        if (v->floor != v->ceiling) solid = 0;
    }
    const int odd = (x ^ z) & 1;
    #define FOUR_ZEROS(c) (!(c)[0].height && !(c)[1].height && !(c)[2].height && !(c)[3].height)
    if (!FOUR_ZEROS(c) && !within(&t->box[z][x], c)) n += square(out + n, c, t->ground[z][x].texture, odd, 0);
    n += box(out + n, &t->box[z][x], sun, x, z, 0);
    if (!solid && !space) {
        const OhbBlock *b = &t->cave_box[z][x];
        if (!within(b, floor)) n += square(out + n, floor, t->cave[z][x].floor_texture, odd, 0);
        if (!FOUR_ZEROS(ceiling) && !within(b, ceiling)) n += square(out + n, ceiling, t->cave[z][x].ceiling_texture, odd, 1);
    }
    n += box(out + n, &t->cave_box[z][x], lamp, x, z, OHB_INSIDE);
    return n;
}
