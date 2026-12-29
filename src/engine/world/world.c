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
    if (w->game && ohb_model_load(&s->model, w->game, name)) return w->shapes++;
    ohb_model_free(&s->model);
    if (w->startup && ohb_model_load(&s->model, w->startup, name)) return w->shapes++;   /* the player's ship, shots, what is picked up */
    ohb_model_free(&s->model);
    return -1;
}

/* The files have a radius for each kind of thing, but the original goes by the models' own. */
static void radii(OhbWorld *w) {
    for (int i = 0; i < w->things.types; i++) {
        OhbThingType *k = &w->things.type[i];
        const int shape = ohb_world_shape(w, k->model);
        int32_t low[3], high[3], middle[3], reach[3];
        if (shape >= 0) k->radius = ohb_model_box(&w->shape[shape].model, low, high, middle, reach);
    }
}

/* ---- what moves the ground */
/* Which patches it moves something in, a bit for each: a corner of the map belongs to the four cells about it. */
static void patches(uint32_t in[OHB_PATCHES], const OhbQuake *q, int box) {
    const int across = (q->x1 - q->x) & (OHB_CELLS - 1), along = (q->z1 - q->z) & (OHB_CELLS - 1);
    for (int z = box ? 0 : -1; z <= along; z++) for (int x = box ? 0 : -1; x <= across; x++)
        in[((q->z + z) & (OHB_CELLS - 1)) / OHB_PATCH] |= 1u << ((q->x + x) & (OHB_CELLS - 1)) / OHB_PATCH;
}
static void changed(OhbWorld *w, const OhbQuake *q, int box) {
    uint32_t in[OHB_PATCHES] = { 0 };
    patches(in, q, box);
    for (int z = 0; z < OHB_PATCHES; z++) for (int x = 0; x < OHB_PATCHES; x++) w->changes[z][x] += in[z] >> x & 1;
}
void ohb_world_patch(const OhbWorld *w, int x, int z, OhbPatch *out) {
    const OhbTerrain *t = &w->terrain;
    out->x = x, out->z = z;
    for (int k = 0; k < OHB_PATCH; k++) {
        const int row = z * OHB_PATCH + k, from = x * OHB_PATCH;
        memcpy(out->ground[k], &t->ground[row][from], sizeof out->ground[k]), memcpy(out->cave[k], &t->cave[row][from], sizeof out->cave[k]);
        memcpy(out->box[k], &t->box[row][from], sizeof out->box[k]), memcpy(out->cave_box[k], &t->cave_box[row][from], sizeof out->cave_box[k]);
    }
}
void ohb_world_patch_back(OhbWorld *w, const OhbPatch *p) {
    OhbTerrain *t = &w->terrain;
    OhbPatch is;
    ohb_world_patch(w, p->x, p->z, &is);
    if (!memcmp(&is, p, sizeof is)) return;
    for (int k = 0; k < OHB_PATCH; k++) {
        const int row = p->z * OHB_PATCH + k, from = p->x * OHB_PATCH;
        memcpy(&t->ground[row][from], p->ground[k], sizeof p->ground[k]), memcpy(&t->cave[row][from], p->cave[k], sizeof p->cave[k]);
        memcpy(&t->box[row][from], p->box[k], sizeof p->box[k]), memcpy(&t->cave_box[row][from], p->cave_box[k], sizeof p->cave_box[k]);
    }
    w->changes[p->z][p->x]++;
}
int ohb_world_firsts(OhbWorld *w) {
    uint32_t in[OHB_PATCHES] = { 0 };
    int n = 0;
    for (int i = 0; i < w->quakes.grounds; i++) patches(in, &w->quakes.ground[i], 0);
    for (int i = 0; i < w->quakes.boxes; i++) patches(in, &w->quakes.box[i], 1);
    for (int i = 0; i < OHB_PATCHES * OHB_PATCHES; i++) n += in[i / OHB_PATCHES] >> i % OHB_PATCHES & 1;
    w->first = (OhbPatch *)malloc((size_t)(n + 1) * sizeof *w->first);
    for (int i = 0; i < OHB_PATCHES * OHB_PATCHES && w->first; i++) if (in[i / OHB_PATCHES] >> i % OHB_PATCHES & 1) ohb_world_patch(w, i % OHB_PATCHES, i / OHB_PATCHES, &w->first[w->firsts++]);
    return w->first != NULL;
}
static void heard(void *who, const char *name, const int32_t at[3]) {
    OhbWorld *w = (OhbWorld *)who;
    if (w->hears == OHB_HEARD) return;
    OhbHeard *h = &w->heard[w->hears++];
    memset(h, 0, sizeof *h), strncpy(h->name, name, sizeof h->name - 1), memcpy(h->at, at, sizeof h->at);
}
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
void ohb_world_box(OhbWorld *w, OhbQuake *q, int lit) {
    OhbBlock *b = &(q->layer == 1 ? w->terrain.box : w->terrain.cave_box)[q->z & (OHB_CELLS - 1)][q->x & (OHB_CELLS - 1)];
    const int gone = q->breaks && !q->on && !q->bottom_now && !q->top_now && q->layer != 1;   /* shot, in the caves: see OhbQuake's breaks */
    const int16_t bottom = (int16_t)(gone ? OHB_NO_CAVE_BOX : q->bottom_now), top = (int16_t)(gone ? OHB_NO_CAVE_BOX : q->top_now);
    if (b->bottom != bottom || b->top != top) b->bottom = bottom, b->top = top, changed(w, q, 1);
    if (lit >= 0) q->lit = -1, face(w, q, lit);
}
void ohb_world_quakes(OhbWorld *w, const int32_t (*ship)[3], int ships, int32_t seconds) {
    const OhbQuakeHost host = { w, heard, face, burst };
    const OhbEarth e = ohb_earth(&w->terrain);
    for (int i = 0; i < w->quakes.grounds + w->quakes.boxes; i++) {
        const int box = i >= w->quakes.grounds;
        const OhbQuake *q = box ? &w->quakes.box[i - w->quakes.grounds] : &w->quakes.ground[i];
        if (q->on && (q->high || q->low) && (q->state == OHB_QUAKE_UP || q->state == OHB_QUAKE_DOWN)) changed(w, q, box);
    }
    ohb_quakes_step(&w->quakes, &e, ship, ships, seconds, &host);
}
void ohb_world_shot(OhbWorld *w, const int32_t at[3], int32_t weapon) {
    const OhbQuakeHost host = { w, heard, face, burst };
    const OhbEarth e = ohb_earth(&w->terrain);
    int which[2] = { -1, -1 };
    ohb_quakes_shot(&w->quakes, &e, at, weapon, &host, which);
    if (which[0] >= 0) changed(w, &w->quakes.box[which[0]], 1);
    if (which[1] >= 0) changed(w, &w->quakes.ground[which[1]], 0);
}
void ohb_world_objective(OhbWorld *w, int32_t number) { ohb_quakes_objective(&w->quakes, number); }
int ohb_world_lamp_shot(OhbWorld *w, const int32_t at[3], const int32_t was[3]) { return ohb_lamps_shot(&w->lamps, &w->terrain, at, was); }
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
    if (missing) *missing = "CRS";
    if (!ohb_paths_load(w->path, game, w->file.paths)) return 0;
    if (missing) *missing = "PUP";
    if (!ohb_pickups_load(&w->pickups, game, w->file.pickups)) return 0;
    const OhbHeights h = ohb_heights(&w->terrain);
    for (int i = 0; i < w->things.things; i++) settle(&h, w->things.thing[i].at);
    if (missing) *missing = "room in memory";
    radii(w);
    return quakes(w) && ohb_world_firsts(w) && ohb_lamps_load(&w->lamps, game, w->file.lamps, &w->terrain) && ohb_animations_load(&w->animations, game, w->file.animations, &w->terrain);
}
void ohb_world_free(OhbWorld *w) {
    for (int i = 0; i < w->shapes; i++) ohb_model_free(&w->shape[i].model);
    free(w->shape), free(w->first);
    ohb_quakes_free(&w->quakes), ohb_animations_free(&w->animations), ohb_lamps_free(&w->lamps), ohb_objectives_free(&w->objectives), ohb_things_free(&w->things), ohb_terrain_free(&w->terrain), ohb_palette_free(&w->palette);
    memset(w, 0, sizeof *w);
}
void ohb_world_step(OhbWorld *w, const int32_t eye[3], int32_t step) {
    const double seconds = (double)step / 65536.0;
    w->seconds += seconds;
    for (int i = 0; i < 2; i++) w->drift[i] = fmod(w->drift[i] + w->file.wind[i] / 16777216.0 * seconds, 1.0);
    ohb_lamps_step(&w->lamps, eye, step);
    if (eye) ohb_world_weather(w, eye, step);
}
void ohb_world_weather(OhbWorld *w, const int32_t eye[3], int32_t step) {
    const int sounds = ohb_weather_step(&w->weather, &w->file, eye, step);
    if (sounds & 1) heard(w, "lghtng.wav", (const int32_t[3]){ w->weather.bolt[0], eye[1], w->weather.bolt[2] });
    if (sounds & 2) heard(w, "thun-c.wav", w->weather.bolt);
}
