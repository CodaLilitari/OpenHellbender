/* world.c - see world.h */
#include "world.h"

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
    const OhbBlock *b = &(at[1] < 0 ? h->cave_box : h->box)[(uint32_t)z >> 19 & (OHB_MAP - 1)][(uint32_t)x >> 19 & (OHB_MAP - 1)];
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
    if (!ohb_model_load(&s->model, w->game, name)) { ohb_model_free(&s->model); return -1; }
    return w->shapes++;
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
    const OhbHeights h = ohb_heights(&w->terrain);
    for (int i = 0; i < w->things.things; i++) settle(&h, w->things.thing[i].at);
    return 1;
}
void ohb_world_free(OhbWorld *w) {
    for (int i = 0; i < w->shapes; i++) ohb_model_free(&w->shape[i].model);
    free(w->shape);
    ohb_things_free(&w->things), ohb_terrain_free(&w->terrain), ohb_palette_free(&w->palette);
    memset(w, 0, sizeof *w);
}
void ohb_world_step(OhbWorld *w, double seconds) {
    w->seconds += seconds;
    for (int i = 0; i < 2; i++) w->drift[i] = fmod(w->drift[i] + w->file.wind[i] / 16777216.0 * seconds, 1.0);
}
