/* lamps.c - see lamps.h */
#include "lamps.h"
#include "collide.h"
#include "../data/lines.h"
#include "../math/fixed.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { M = OHB_CELLS - 1, ONE = 0x10000 };

static int same(const char *a, const char *b) {
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
    return !*a && !*b;
}

/* ---- the kinds (0x48C4C0) */
static void read_kinds(OhbLamps *l, const char *text) {
    OhbLines t = { text };
    int32_t n = 0;
    ohb_numbers(&t, &n, 1);
    if (n < 1 || n > 256 || !(l->kind = (OhbLampKind *)calloc((size_t)n, sizeof *l->kind))) return;
    for (; l->kinds < n && *t.at; l->kinds++) {
        OhbLampKind *k = &l->kind[l->kinds];
        int32_t v[5] = { 0 }, w[3] = { 0 };
        for (int i = 0; i < 3; i++) ohb_line(&t, k->name[i], sizeof k->name[i]);
        const int given = ohb_numbers(&t, v, 5);
        k->reach = v[0], k->bright = v[1], k->shines = 6, k->begins_on = 1, k->toughness = 1;
        if (given < 3) continue;                         /* the older kind of file: these two alone */
        ohb_numbers(&t, w, 3);
        k->on = v[2], k->shines = v[3], k->begins_on = v[4], k->off = w[0], k->toughness = w[1], k->blinks_at = w[2];
    }
}

/* ---- where they are (0x48BD60, 0x48BB50) */
uint16_t *ohb_lamp_face(OhbTerrain *t, const OhbLamp *lamp) {
    switch (lamp->layer) {
    case OHB_HIT_GROUND:  return &t->ground[lamp->z][lamp->x].texture;
    case OHB_HIT_FLOOR:   return &t->cave[lamp->z][lamp->x].floor_texture;
    case OHB_HIT_CEILING: return &t->cave[lamp->z][lamp->x].ceiling_texture;
    case OHB_HIT_BOX:     return &t->box[lamp->z][lamp->x].texture[lamp->side];
    default:              return &t->cave_box[lamp->z][lamp->x].texture[lamp->side];
    }
}
static int32_t wrap(uint32_t v) { return ohb_signed32(v << 6) >> 6; }

static int put(OhbLamps *l, const OhbTerrain *t, const OhbHeights *h, int x, int z, int layer, int side, uint16_t word) {
    const char *texture = OHB_TEXTURE(word) < (unsigned)t->textures ? t->texture[OHB_TEXTURE(word)] : "";
    int kind = -1, off = 0;
    for (int i = 0; i < l->kinds && kind < 0; i++) {
        if (same(texture, l->kind[i].name[0])) kind = i;
        else if (same(texture, l->kind[i].name[1])) kind = i, off = 1;
    }
    if (kind < 0) return 1;
    if (!(l->lamps & 63)) {
        OhbLamp *all = (OhbLamp *)realloc(l->lamp, sizeof *all * (size_t)(l->lamps + 64));
        if (!all) return 0;
        l->lamp = all;
    }
    const OhbLampKind *k = &l->kind[kind];
    OhbLamp *o = &l->lamp[l->lamps++];
    memset(o, 0, sizeof *o);
    o->kind = kind, o->x = x, o->z = z, o->layer = layer, o->side = side;
    o->left = k->toughness, o->blinks = (k->on || k->off) && k->blinks_at >= k->toughness;
    o->state = o->blinks ? k->begins_on ? OHB_LAMP_ON : OHB_LAMP_OFF : off ? OHB_LAMP_OFF : OHB_LAMP_ON;
    const uint32_t cell = OHB_CELL;
    uint32_t at[3] = { (uint32_t)x * cell + cell / 2, 0, (uint32_t)z * cell + cell / 2 };
    if (layer == OHB_HIT_BOX || layer == OHB_HIT_CAVE_BOX) {
        static const int8_t way[6][3] = { { 0, 0, -1 }, { 0, 0, 1 }, { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 } };
        const OhbBlock *b = &(layer == OHB_HIT_BOX ? t->box : t->cave_box)[z][x];
        for (int i = 0; i < 3; i++) o->way[i] = way[side][i];
        at[0] += (uint32_t)(way[side][0] * (OHB_CELL / 2)), at[2] += (uint32_t)(way[side][2] * (OHB_CELL / 2));
        o->at[1] = side == 4 ? b->top * 256 : side == 5 ? b->bottom * 256 : ((b->top - b->bottom) / 2 + b->bottom) * 256;
    } else {
        int32_t n[3];
        ohb_normal(h, layer, x, z, 0, n);
        for (int i = 0; i < 3; i++) o->way[i] = (float)n[i] / 65535.0f;
        o->at[1] = layer == OHB_HIT_GROUND ? ohb_ground_at(h, (int32_t)at[0], (int32_t)at[2]) : layer == OHB_HIT_FLOOR ? ohb_floor_at(h, (int32_t)at[0], (int32_t)at[2])
                 : ohb_ceiling_at(h, (int32_t)at[0], (int32_t)at[2]);
    }
    o->at[0] = wrap(at[0]), o->at[2] = wrap(at[2]);
    return 1;
}

int ohb_lamps_load(OhbLamps *l, const OhbPod *game, const char *name, const OhbTerrain *t) {
    char path[64] = "DATA\\";
    int ok = 1;
    memset(l, 0, sizeof *l);
    strncat(path, name, 40);
    char *text = (char *)ohb_pod_read(game, path, NULL);
    if (!text) return 1;
    read_kinds(l, text);
    free(text);
    const OhbHeights h = ohb_heights(t);
    for (int z = 0; z < OHB_CELLS && ok; z++) for (int x = 0; x < OHB_CELLS && ok; x++) {
        const OhbCave *c = &t->cave[z][x];
        ok = put(l, t, &h, x, z, OHB_HIT_GROUND, 0, t->ground[z][x].texture) && put(l, t, &h, x, z, OHB_HIT_FLOOR, 0, c->floor_texture) &&
             put(l, t, &h, x, z, OHB_HIT_CEILING, 0, c->ceiling_texture);
        for (int i = 0; i < 6 && ok; i++)
            ok = put(l, t, &h, x, z, OHB_HIT_BOX, i, t->box[z][x].texture[i]) && put(l, t, &h, x, z, OHB_HIT_CAVE_BOX, i, t->cave_box[z][x].texture[i]);
    }
    return ok;
}
void ohb_lamps_free(OhbLamps *l) { free(l->kind), free(l->lamp), memset(l, 0, sizeof *l); }

/* ---- blinking (0x48AE30) */
void ohb_lamps_step(OhbLamps *l, const int32_t eye[3], int32_t seconds) {
    const int ex = eye ? (int)((uint32_t)eye[0] >> 19 & M) : 0, ez = eye ? (int)((uint32_t)eye[2] >> 19 & M) : 0;
    for (int i = 0; i < l->lamps; i++) {
        OhbLamp *o = &l->lamp[i];
        const int dx = eye ? (ex - o->x) & M : 0, dz = eye ? (ez - o->z) & M : 0;
        if (!o->blinks || o->state == OHB_LAMP_BROKEN || (dx > 10 && dx < 118) || (dz > 10 && dz < 118)) continue;
        o->since += seconds;
        if (o->since <= (o->state == OHB_LAMP_ON ? l->kind[o->kind].on : l->kind[o->kind].off)) continue;
        o->since = 0, o->state = o->state == OHB_LAMP_ON ? OHB_LAMP_OFF : OHB_LAMP_ON;
    }
}

/* ---- their light (0x48B1E0, 0x48B550) */
int32_t ohb_lamps_light(const OhbLamps *l, const int32_t at[3]) {
    enum { COS45 = 0xB504 };
    int64_t sum = 0;
    for (int i = 0; i < l->lamps; i++) {
        const OhbLamp *o = &l->lamp[i];
        const OhbLampKind *k = &l->kind[o->kind];
        const int32_t reach = k->reach * 8;
        int32_t d[3], most = 0;
        if (o->state != OHB_LAMP_ON) continue;
        for (int a = 0; a < 3; a++) {
            d[a] = wrap((uint32_t)at[a] - (uint32_t)o->at[a]);
            if (abs(d[a]) > most) most = abs(d[a]);
        }
        if (k->shines & OHB_SHINES_NEAR && most < 8 * ONE) sum += k->bright;
        if (most >= reach) continue;
        const double far = sqrt((double)d[0] * d[0] + (double)d[1] * d[1] + (double)d[2] * d[2]);
        const double ahead = (double)d[0] * o->way[0] + (double)d[1] * o->way[1] + (double)d[2] * o->way[2];
        if (k->shines & OHB_SHINES_AHEAD && far * COS45 / ONE < ahead) sum += k->bright;
        if (k->shines & OHB_SHINES_AROUND) sum += (int64_t)(k->bright * ((reach - far) / reach));
    }
    return sum > 0xFFFF ? 0xFFFF : sum < 0 ? 0 : (int32_t)sum;
}

int ohb_lamps_shot(OhbLamps *l, OhbTerrain *t, const int32_t at[3], const int32_t was[3]) {
    const OhbSolids ground = { ohb_heights(t), NULL, 0 };
    OhbHit hit = { .when = ONE };
    int broken = 0;
    ohb_trace(&ground, was, at, OHB_SOLID_GROUND | OHB_SOLID_BOXES | OHB_SOLID_CAVES | OHB_SOLID_CAVE_BOXES, &hit);
    if (!hit.hit) return 0;
    const int box = hit.what == OHB_HIT_BOX || hit.what == OHB_HIT_CAVE_BOX;
    for (OhbLamp *k = l->lamp; k < l->lamp + l->lamps; k++) {
        const OhbLampKind *kind = &l->kind[k->kind];
        if (k->state == OHB_LAMP_BROKEN || k->layer != hit.what || k->x != hit.cell[0] || k->z != hit.cell[1] || (box && k->side != hit.side)) continue;
        if (--k->left <= 0) k->state = OHB_LAMP_BROKEN, k->blinks = 0, broken = 1;
        else if (kind->blinks_at >= k->left) k->blinks = 1, k->since = 0;
    }
    return broken;
}
