/*
 * world_made_up.h - a world of nobody's making but ours, for the tests that have
 * no game files: hills, boxes to fly around, eight places to begin at, houses
 * that leave something, and a cube for whatever has a model. And a mission in it.
 */
#ifndef OHB_WORLD_MADE_UP_H
#define OHB_WORLD_MADE_UP_H

#include "world.h"

#include <stdlib.h>
#include <string.h>

enum { OHB_MADE_HOUSES = 12 };
static inline void ohb_made_up(OhbWorld *w) {
    static const int8_t begin[8][2] = { { -6, -6 }, { 6, 6 }, { -6, 6 }, { 6, -6 }, { 0, -8 }, { 0, 8 }, { -8, 0 }, { 8, 0 } };
    static const int32_t leaves[OHB_MADE_HOUSES] = { 0, 2, 3, 4, 13, 14, 9, 15, 16, 18, 19, 21 };
    enum { ONE = 0x10000 };
    memset(w, 0, sizeof *w);
    for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) {
        const int hill = (x * 7 + z * 3) % 13 < 2 ? 14 : 1 + (x + z) % 5;
        w->terrain.ground[z][x].height = (int16_t)(hill * 256);
        w->terrain.cave[z][x].floor = -60 * 256, w->terrain.cave[z][x].ceiling = -40 * 256;
        w->terrain.box[z][x].bottom = w->terrain.box[z][x].top = w->terrain.cave_box[z][x].bottom = w->terrain.cave_box[z][x].top = -255 * 128;
        if ((x * 11 + z * 5) % 37 == 0) w->terrain.box[z][x].bottom = 0, w->terrain.box[z][x].top = 24 * 256;
    }
    w->shape = (OhbShape *)calloc(64, sizeof *w->shape);
    strcpy(w->shape[0].name, "cube.bin");
    OhbModel *m = &w->shape[0].model;
    m->point = malloc(8 * sizeof *m->point), m->points = 8, m->divisor = ONE, m->frames = 1;
    for (int i = 0; i < 8; i++) for (int a = 0; a < 3; a++) m->point[i][a] = i >> a & 1 ? 2 * ONE : -2 * ONE;
    w->shapes = 1;
    w->things.type = (OhbThingType *)calloc(OHB_MADE_HOUSES, sizeof *w->things.type), w->things.thing = (OhbThing *)calloc(OHB_MADE_HOUSES, sizeof *w->things.thing);
    w->things.types = w->things.things = OHB_MADE_HOUSES;
    for (int i = 0; i < OHB_MADE_HOUSES; i++) {
        OhbThingType *t = &w->things.type[i];
        strcpy(t->model, "cube.bin"), strcpy(t->ruin, "cube.bin");
        t->kind = 9, t->radius = 4 * ONE, t->b[2] = 100, t->b[3] = leaves[i], t->damage[0] = t->damage[1] = t->damage[2] = ONE;
        w->things.thing[i] = (OhbThing){ i, 0x8000, { (i % 4 * 24 - 36) * ONE, 20 * ONE, (i / 4 * 32 - 32) * ONE }, { 0, 0, 0 } };
    }
    w->objectives.aim = (OhbObjectiveFile *)calloc(9, sizeof *w->objectives.aim), w->objectives.aims = 9;
    for (int i = 0; i < 8; i++) {
        OhbObjectiveFile *o = &w->objectives.aim[i];
        o->aim = OHB_START, o->at[0] = begin[i][0] * 8 * ONE, o->at[1] = 30 * ONE, o->at[2] = begin[i][1] * 8 * ONE, o->number[2] = i * 0x2000, o->numbers = 3;
    }
    w->objectives.aim[8].aim = OHB_LAST;
    w->file.clouds = 255;
}
/* To a checkpoint, two of the houses, another checkpoint, and the jump zone. */
static inline void ohb_made_up_mission(OhbWorld *w) {
    enum { ONE = 0x10000 };
    static const OhbObjectiveFile aim[] = {
        { .aim = OHB_START, .at = { -80 * ONE, 0, -80 * ONE }, .number = { 0, 0, 0x2000 }, .numbers = 3 }, { .aim = OHB_CHECKPOINT, .at = { 90 * ONE, 0, 60 * ONE } },
        { .aim = OHB_DESTROY, .number = { 1, 10 }, .numbers = 2 }, { .aim = OHB_CHECKPOINT, .at = { -100 * ONE, 0, 40 * ONE } }, { .aim = OHB_JUMP, .at = { -20 * ONE, 0, -110 * ONE } } };
    memset(w->objectives.aim, 0, 9 * sizeof *aim), memcpy(w->objectives.aim, aim, sizeof aim), w->objectives.aims = sizeof aim / sizeof *aim;
}

#endif
