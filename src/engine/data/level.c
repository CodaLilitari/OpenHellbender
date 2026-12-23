/* level.c - see level.h */
#include "level.h"
#include "lines.h"

#include <stdlib.h>
#include <string.h>

static void sun(OhbLines *l, OhbSun *s) {
    ohb_numbers(l, s->direction, 3);
    ohb_numbers(l, &s->ambient, 1);
}

void ohb_level_read(OhbLevelFile *v, const char *text) {
    OhbLines l = { text };
    memset(v, 0, sizeof *v);
    ohb_numbers(&l, &v->version, 1);
    char *const names[] = { v->briefing, v->heights, v->ground, v->palette, v->textures, v->quakes, v->pickups, v->animations, v->tunnels,
                            v->sky, v->sky_palette, v->things, v->objectives, v->music, v->fog, v->light };
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) ohb_line(&l, names[i], sizeof(OhbName));
    sun(&l, &v->outside);
    sun(&l, &v->inside);
    ohb_numbers(&l, &v->fog_colour, 1);
    /* Later additions, each under a heading of its own: without it, what the
     * original takes in its place. */
    int films = ohb_heading(&l, ';');
    for (int i = 0; i < 5; i++) if (!films || !ohb_line(&l, v->film[i], sizeof(OhbName))) strcpy(v->film[i], "null");
    v->clouds = 255, v->unknown = v->fog_colour;
    if (ohb_heading(&l, '!')) {
        ohb_numbers(&l, &v->clouds, 1);
        ohb_line(&l, v->paths, sizeof(OhbName));
        ohb_line(&l, v->lamps, sizeof(OhbName));
        ohb_numbers(&l, &v->unknown, 1);
    }
    if (ohb_heading(&l, '@')) ohb_numbers(&l, &v->track, 1);
    int more = ohb_heading(&l, '=');
    if (!more || !ohb_line(&l, v->briefing_film, sizeof(OhbName))) strcpy(v->briefing_film, "null");
    if (!more || !ohb_line(&l, v->lost_film, sizeof(OhbName))) strcpy(v->lost_film, "null");
    v->lightning[0] = 15 << 16, v->lightning[1] = 30 << 16;
    if (ohb_heading(&l, '{')) {
        ohb_numbers(&l, &v->weather, 1);
        ohb_numbers(&l, v->wind, 2);
        ohb_numbers(&l, v->lightning, 2);
    } else if (ohb_heading(&l, '-')) {                   /* an older way, with a line for each: none of the game's 26 has it */
        ohb_numbers(&l, &v->weather, 1);
        ohb_numbers(&l, &v->wind[0], 1);
        ohb_numbers(&l, &v->wind[1], 1);
    }
}

int ohb_level_load(OhbLevelFile *v, const OhbPod *game, const char *level) {
    char name[64] = "LEVELS\\";
    strncat(name, level, 40), strcat(name, ".LVL");
    char *text = (char *)ohb_pod_read(game, name, NULL);
    if (!text) return 0;
    ohb_level_read(v, text);
    free(text);
    return 1;
}
