/* world.c - see world.h */
#include "world.h"

#include <math.h>
#include <string.h>

int ohb_world_load(OhbWorld *w, const OhbPod *game, const OhbPod *startup, const char *level, const char **missing) {
    memset(w, 0, sizeof *w);
    w->game = game, w->startup = startup;
    if (missing) *missing = "LVL";
    if (!ohb_level_load(&w->file, game, level)) return 0;
    if (missing) *missing = "ACT";
    if (!ohb_palette_load(&w->palette, game, &w->file)) return 0;
    return ohb_terrain_load(&w->terrain, game, &w->file, missing);
}
void ohb_world_free(OhbWorld *w) {
    ohb_terrain_free(&w->terrain), ohb_palette_free(&w->palette);
    memset(w, 0, sizeof *w);
}
void ohb_world_step(OhbWorld *w, double seconds) {
    w->seconds += seconds;
    for (int i = 0; i < 2; i++) w->drift[i] = fmod(w->drift[i] + w->file.wind[i] / 16777216.0 * seconds, 1.0);
}
