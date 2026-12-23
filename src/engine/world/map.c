/* map.c - see map.h */
#include "map.h"

#include <stdlib.h>
#include <string.h>

enum { M = OHB_CELLS - 1, CELL = OHB_MAP_CELL, EACH = OHB_TEXELS / CELL };
typedef struct { uint8_t there, at[CELL][CELL][3]; } Small;   /* a texture, that much smaller */

static const Small *small(Small *all, const OhbWorld *w, int t) {
    static uint32_t texel[OHB_TEXELS * OHB_TEXELS];
    Small *s = &all[t];
    if (s->there || t >= w->terrain.textures) return s;
    s->there = 1;
    if (!ohb_texture_load(texel, w->game, w->startup, &w->palette, w->terrain.texture[t], 0)) return s;
    for (int y = 0; y < CELL; y++) for (int x = 0; x < CELL; x++) for (int k = 0; k < 3; k++) {
        uint32_t sum = 0;
        for (int i = 0; i < EACH * EACH; i++) sum += texel[(y * EACH + i / EACH) * OHB_TEXELS + x * EACH + i % EACH] >> 8 * k & 255;
        s->at[y][x][k] = (uint8_t)(sum / (EACH * EACH));
    }
    return s;
}
/* Where in its texture a place in a cell is, 0 to 1 along x and z: as mesh.c lays it on the ground's square. */
static const uint8_t *there(const Small *s, uint16_t texture, float x, float z) {
    static const float u[4] = { 0, 1, 1, 0 }, v[4] = { 1, 1, 0, 0 }, part[4][2] = { { 1, 1 }, { 0, 1 }, { 0, 0 }, { 1, 0 } };
    float a = 0, b = 0;
    for (int i = 0; i < 4; i++) {
        int k = i;
        if (OHB_MIRROR_Z(texture)) k = 3 - k;
        if (OHB_MIRROR_X(texture)) k ^= 1;
        k = (k + OHB_TURNS(texture)) & 3;
        const float has = (part[i][0] ? 1 - x : x) * (part[i][1] ? 1 - z : z);
        a += u[k] * has, b += v[k] * has;
    }
    return s->at[(int)(b * CELL) & (CELL - 1)][(int)(a * CELL) & (CELL - 1)];
}
int ohb_map(uint32_t *out, const OhbWorld *w, int caves) {
    const OhbTerrain *t = &w->terrain;
    Small *all = (Small *)calloc((size_t)(t->textures > 0 ? t->textures : 1), sizeof *all);
    if (!all) return 0;
    double sum = 0, n = 0;
    for (int pass = 0; pass < 2; pass++) {               /* the second makes a night as easy to read as a day */
        const float gain = pass && n > 0 && sum / n < 96 ? (float)(96 / (sum / n < 24 ? 24 : sum / n)) : 1;
        for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) {
            const OhbCave *c = &t->cave[z][x];
            const OhbBlock *b = caves ? &t->cave_box[z][x] : &t->box[z][x];
            const int boxed = b->bottom != b->top, open = !caves || c->ceiling > c->floor;
            const uint16_t texture = boxed ? b->texture[4] : caves ? c->floor_texture : t->ground[z][x].texture;
            const Small *s = small(all, w, OHB_TEXTURE(texture) < (unsigned)t->textures ? OHB_TEXTURE(texture) : 0);
            float light[4];                              /* of the cell's corners: x, then z */
            for (int i = 0; i < 4; i++) {
                const int cx = (x + (i & 1)) & M, cz = (z + (i >> 1)) & M;
                light[i] = boxed ? 1.0f : 0.35f + (caves ? (float)t->cave[cz][cx].floor_light : (float)t->ground[cz][cx].light) / 255.0f * 0.75f;
            }
            for (int j = 0; j < CELL * CELL; j++) {
                const float fx = ((float)(j % CELL) + 0.5f) / CELL, fz = ((float)(j / CELL) + 0.5f) / CELL;
                const float lit = (light[0] * (1 - fx) + light[1] * fx) * (1 - fz) + (light[2] * (1 - fx) + light[3] * fx) * fz;
                const uint8_t *is = there(s, texture, fx, fz);
                uint32_t p = 0xFF000000u;
                for (int k = 0; k < 3 && open; k++) {
                    const float v = (float)is[k] * lit * gain;
                    p |= (uint32_t)(v > 255 ? 255 : v) << 8 * (2 - k);
                }
                if (!open) p = 0xFF0A0C0Eu;
                if (!pass && open) sum += (double)(is[0] + is[1] + is[2]) / 3 * lit, n++;
                if (pass) out[(OHB_MAP_SIDE - 1 - (z * CELL + j / CELL)) * OHB_MAP_SIDE + x * CELL + j % CELL] = p;
            }
        }
    }
    free(all);
    return 1;
}
