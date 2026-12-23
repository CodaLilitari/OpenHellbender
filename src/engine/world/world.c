/* world.c - see world.h */
#include "world.h"
#include "../math/angle.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Up onto the ground or the caves' floor (0x405A0B). What is in a box would go
 * up on it too, but the original compares its height, in 1/256 of a unit, with
 * the thing's in 1/65536, and so it only does within half a unit of 0. */
static void settle(const OhbHeights *h, int32_t at[3]) {
    for (int i = 0; i < 3; i += 2) at[i] = (int32_t)((uint32_t)at[i] << 6) >> 6;
    const int32_t x = at[0], z = at[2], low = at[1] < 0 ? ohb_floor_at(h, x, z) : ohb_ground_at(h, x, z);
    const OhbBlock *b = &(at[1] < 0 ? h->cave_box : h->box)[(uint32_t)z >> 19 & (OHB_CELLS - 1)][(uint32_t)x >> 19 & (OHB_CELLS - 1)];
    if (at[1] < low) at[1] = low;
    else if (b->bottom < at[1] && b->top > at[1]) at[1] = ohb_below(h, x, at[1], z);
}

int ohb_world_shape(OhbWorld *w, const char *name) {
    for (int i = 0; i < w->shapes; i++) {
        int k = 0;
        while (name[k] && tolower((unsigned char)name[k]) == tolower((unsigned char)w->shape[i].name[k])) k++;
        if (!name[k] && !w->shape[i].name[k]) return i;
    }
    OhbShape *all = (OhbShape *)realloc(w->shape, (size_t)(w->shapes + 1) * sizeof *all);
    if (!all) return -1;
    w->shape = all;
    OhbShape *s = &all[w->shapes];
    memset(s, 0, sizeof *s);
    strncpy(s->name, name, sizeof s->name - 1);
    if (ohb_model_load(&s->model, w->game, name)) return w->shapes++;
    ohb_model_free(&s->model);
    if (w->startup && ohb_model_load(&s->model, w->startup, name)) return w->shapes++;   /* the player's ship, shots, what is picked up */
    ohb_model_free(&s->model);
    return -1;
}

/* What the player's ship cannot fly through: buildings (kinds 0 and 9), each in
 * its model's box, turned as it stands (0x427BE0). */
static int solids(OhbWorld *w) {
    /* The files have a radius too, but the original goes by the models' own. */
    for (int i = 0; i < w->things.types; i++) {
        OhbThingType *k = &w->things.type[i];
        const int shape = ohb_world_shape(w, k->model);
        float low[3], high[3];
        if (shape >= 0) k->radius = (int32_t)(ohb_model_bounds(&w->shape[shape].model, low, high) * 65536.0f);
    }
    w->solid = (OhbObstacle *)malloc((size_t)(w->things.things + 1) * sizeof *w->solid);
    if (!w->solid) return 0;
    for (int i = 0; i < w->things.things; i++) {
        const OhbThing *t = &w->things.thing[i];
        const OhbThingType *k = &w->things.type[t->type];
        const int shape = (k->kind == 0 || k->kind == 9) && t->toughness > 0 && !k->attack[2] ? ohb_world_shape(w, k->model) : -1;
        float low[3], high[3];
        if (shape < 0) continue;
        OhbObstacle *o = &w->solid[w->solids++];
        o->radius = (int32_t)(ohb_model_bounds(&w->shape[shape].model, low, high) * 65536.0f);
        const OhbMatrix a = ohb_axes((uint32_t)t->angle[0], (uint32_t)t->angle[1], (uint32_t)t->angle[2]);
        const OhbVec3 *const row[3] = { &a.x, &a.y, &a.z };
        for (int n = 0; n < 3; n++) {
            o->at[n] = t->at[n], o->low[n] = (int32_t)(low[n] * 65536.0f), o->high[n] = (int32_t)(high[n] * 65536.0f);
            o->axis[0][n] = row[n]->x, o->axis[1][n] = row[n]->y, o->axis[2][n] = row[n]->z;
        }
    }
    return 1;
}
OhbSolids ohb_world_solids(const OhbWorld *w) {
    const OhbSolids s = { ohb_heights(&w->terrain), w->solid, w->solids };
    return s;
}

/* ---- what moves the ground */
/* A corner of the map belongs to the four cells about it. */
static void changed(OhbWorld *w, const OhbQuake *q, int box) {
    const int across = (q->x1 - q->x) & (OHB_CELLS - 1), along = (q->z1 - q->z) & (OHB_CELLS - 1);
    uint32_t seen[OHB_PATCHES] = { 0 };
    for (int z = box ? 0 : -1; z <= along; z++) for (int x = box ? 0 : -1; x <= across; x++) {
        const int pz = ((q->z + z) & (OHB_CELLS - 1)) / OHB_PATCH, px = ((q->x + x) & (OHB_CELLS - 1)) / OHB_PATCH;
        if (!(seen[pz] >> px & 1)) seen[pz] |= 1u << px, w->changes[pz][px]++;
    }
}
static void heard(void *who, const char *name, const int32_t at[3]) { (void)who, (void)name, (void)at; }   /* no sound yet */
static void burst(void *who, const int32_t at[3]) { (void)who, (void)at; }
/* A switch shows by its sides whether what it watches has moved (0x412A50). */
static void face(void *who, OhbQuake *q, int on) {
    OhbWorld *w = (OhbWorld *)who;
    if (on < 0 || q->lit == on) return;
    q->lit = on;
    const int t = q->is_switch ? ohb_terrain_texture(&w->terrain, q->face[on]) : -1;
    OhbBlock *b = &(q->layer == 1 ? w->terrain.box : w->terrain.cave_box)[q->z & (OHB_CELLS - 1)][q->x & (OHB_CELLS - 1)];
    for (int i = 0; i < 4 && t >= 0; i++) b->texture[i] = (uint16_t)t;
    changed(w, q, 1);
}
void ohb_world_quakes(OhbWorld *w, const int32_t ship[3], int32_t seconds) {
    const OhbQuakeHost host = { w, heard, face, burst };
    const OhbEarth e = ohb_earth(&w->terrain);
    for (int i = 0; i < w->quakes.grounds + w->quakes.boxes; i++) {
        const int box = i >= w->quakes.grounds;
        const OhbQuake *q = box ? &w->quakes.box[i - w->quakes.grounds] : &w->quakes.ground[i];
        if (q->on && (q->high || q->low) && (q->state == OHB_QUAKE_UP || q->state == OHB_QUAKE_DOWN)) changed(w, q, box);
    }
    ohb_quakes_step(&w->quakes, &e, ship, seconds, &host);
}
/* The switches' textures are in the list before anyone needs them. */
static int quakes(OhbWorld *w) {
    if (!ohb_quakes_load(&w->quakes, w->game, w->file.quakes)) return 0;
    for (int i = 0; i < w->quakes.boxes; i++) for (int k = 0; k < 2 && w->quakes.box[i].is_switch; k++)
        if (ohb_terrain_texture(&w->terrain, w->quakes.box[i].face[k]) < 0) return 0;
    return 1;
}

int ohb_world_load(OhbWorld *w, const OhbPod *game, const OhbPod *startup, const char *level, const char **missing) {
    memset(w, 0, sizeof *w);
    w->game = game, w->startup = startup;
    if (missing) *missing = "LVL";
    if (!ohb_level_load(&w->file, game, level)) return 0;
    if (missing) *missing = "ACT";
    if (!ohb_palette_load(&w->palette, game, &w->file)) return 0;
    if (!ohb_terrain_load(&w->terrain, game, &w->file, missing)) return 0;
    if (missing) *missing = "DEF";
    if (!ohb_things_load(&w->things, game, w->file.things)) return 0;
    if (missing) *missing = "NAV";
    if (!ohb_objectives_load(&w->objectives, game, w->file.objectives)) return 0;
    const OhbHeights h = ohb_heights(&w->terrain);
    for (int i = 0; i < w->things.things; i++) settle(&h, w->things.thing[i].at);
    if (missing) *missing = "room in memory";
    return quakes(w) && ohb_lamps_load(&w->lamps, game, w->file.lamps, &w->terrain) && ohb_animations_load(&w->animations, game, w->file.animations, &w->terrain) &&
           solids(w);
}
void ohb_world_free(OhbWorld *w) {
    for (int i = 0; i < w->shapes; i++) ohb_model_free(&w->shape[i].model);
    free(w->shape), free(w->solid);
    ohb_quakes_free(&w->quakes), ohb_animations_free(&w->animations), ohb_lamps_free(&w->lamps), ohb_objectives_free(&w->objectives), ohb_things_free(&w->things), ohb_terrain_free(&w->terrain), ohb_palette_free(&w->palette);
    memset(w, 0, sizeof *w);
}
void ohb_world_step(OhbWorld *w, const int32_t eye[3], int32_t step) {
    const double seconds = (double)step / 65536.0;
    w->seconds += seconds;
    for (int i = 0; i < 2; i++) w->drift[i] = fmod(w->drift[i] + w->file.wind[i] / 16777216.0 * seconds, 1.0);
    ohb_lamps_step(&w->lamps, eye, step);
    ohb_weather_step(&w->weather, &w->file, eye, step);
}
