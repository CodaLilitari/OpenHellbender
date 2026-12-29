/*
 * test_world_data.c - what our readers make of a level's files, against what
 * the running game has in its memory: test_world_data.py takes the memory.
 *
 *   test_world_data GAME.POD LEVEL MEMORY       MEMORY.bin is 0x4EB000 and on, MEMORY.things and .types
 */
#include "world.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FROM = 0x4EB000 };
static uint8_t *g_memory;
static size_t   g_size;
static int      g_wrong, g_checked;

static uint8_t *file(const char *path, size_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "no %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    uint8_t *d = (uint8_t *)malloc((size_t)n + 1);
    if (!d || fread(d, 1, (size_t)n, f) != (size_t)n) exit(2);
    fclose(f);
    d[n] = 0, *size = (size_t)n;
    return d;
}
static const uint8_t *at(uint32_t address) { return g_memory + (address - FROM); }
static int32_t dword(uint32_t address) { int32_t v; memcpy(&v, at(address), 4); return v; }

static void number(const char *what, int64_t ours, int64_t game) {
    g_checked++;
    if (ours != game && ++g_wrong < 40) printf("  %s: %lld, the game has %lld\n", what, (long long)ours, (long long)game);
}
/* The game keeps "null" for nothing, and the spaces at a line's end. */
static int alike(const char *ours, const char *game) {
    size_t n = strlen(game);
    while (n && game[n - 1] == ' ') n--;
    return (strlen(ours) == n && !memcmp(ours, game, n)) || (!*ours && !strncmp(game, "null", 4));
}
static void name(const char *what, const char *ours, uint32_t address) {
    g_checked++;
    if (!alike(ours, (const char *)at(address)) && ++g_wrong < 40) printf("  %s: %s, the game has %s\n", what, ours, at(address));
}

static void level(const OhbLevelFile *v) {
    const uint32_t b = 0x666CB0;
    number("version", v->version, dword(b));
    const struct { const char *what, *ours; uint32_t place; } k[] = {
        { "briefing", v->briefing, 0x4 }, { "heights", v->heights, 0x2C }, { "ground", v->ground, 0x54 }, { "palette", v->palette, 0x7C },
        { "textures", v->textures, 0xA4 }, { "sky", v->sky, 0xCC }, { "sky's palette", v->sky_palette, 0xF4 }, { "things", v->things, 0x11C },
        { "objectives", v->objectives, 0x144 }, { "music", v->music, 0x16C }, { "fog", v->fog, 0x194 }, { "light", v->light, 0x1BC },
        { "quakes", v->quakes, 0x1E4 }, { "pickups", v->pickups, 0x20C }, { "animations", v->animations, 0x234 }, { "tunnels", v->tunnels, 0x25C },
        { "film 0", v->film[0], 0x2A8 }, { "film 1", v->film[1], 0x2D0 }, { "film 2", v->film[2], 0x2F8 }, { "film 3", v->film[3], 0x320 },
        { "film 4", v->film[4], 0x348 }, { "paths", v->paths, 0x374 }, { "lamps", v->lamps, 0x39C },
        { "briefing's film", v->briefing_film, 0x3CC }, { "lost film", v->lost_film, 0x3F4 }
    };
    for (size_t i = 0; i < sizeof k / sizeof *k; i++) name(k[i].what, k[i].ours, b + k[i].place);
    for (int i = 0; i < 3; i++) {
        number("light outside", v->outside.direction[i], dword(b + 0x284 + 4 * (uint32_t)i));
        number("light inside", v->inside.direction[i], dword(b + 0x294 + 4 * (uint32_t)i));
    }
    number("ambient outside", v->outside.ambient, dword(b + 0x290)), number("ambient inside", v->inside.ambient, dword(b + 0x2A0));
    number("fog's colour", v->fog_colour, dword(b + 0x2A4)), number("clouds", v->clouds, dword(b + 0x370));
    number("unknown", v->unknown, dword(b + 0x3C4)), number("track", v->track, dword(b + 0x3C8)), number("weather", v->weather, dword(b + 0x41C));
    for (uint32_t i = 0; i < 2; i++)
        number("wind", v->wind[i], dword(b + 0x420 + 4 * i)), number("lightning", v->lightning[i], dword(b + 0x428 + 4 * i));
}

/* Cells of the map that differ, and the first of them; the original's unused bytes are not looked at. */
static void cells(const char *what, const void *ours, uint32_t address, size_t each, size_t used) {
    int n = 0, first = -1;
    for (int i = 0; i < OHB_CELLS * OHB_CELLS; i++)
        if (memcmp((const uint8_t *)ours + (size_t)i * each, at(address) + (size_t)i * each, used)) if (!n++) first = i;
    g_checked += OHB_CELLS * OHB_CELLS;
    if (!n) return;
    printf("  %s: %d of 16384 cells differ, the first at x %d, z %d:", what, n, first % OHB_CELLS, first / OHB_CELLS);
    for (size_t k = 0; k < used; k++) printf(" %02x/%02x", ((const uint8_t *)ours)[(size_t)first * each + k], at(address)[(size_t)first * each + k]);
    printf("\n");
    g_wrong += n;
}
static void terrain(const OhbTerrain *t, const OhbAnimations *a) {
    cells("ground", t->ground, 0x73BCC0, 6, 6);
    cells("boxes", t->box, 0x675FA0, 18, 17);
    cells("caves", t->cave, 0x6BDFB0, 12, 11);
    cells("boxes in the caves", t->cave_box, 0x6EDFC0, 18, 17);
    for (int i = 0; i < t->listed; i++) {                /* the level's own: after them come those of lamps and switches, as each program first needs them */
        const char *game = (const char *)at(0x753CD8 + 24 * (uint32_t)i);
        int shown = 0;                                   /* one of the pictures of an animation */
        for (int k = 0; k < a->animations; k++)
            for (int f = 0; f < a->animation[k].frames && a->animation[k].texture == i; f++) shown |= !strcmp(a->animation[k].frame[f], game);
        if (!shown) name("texture", t->texture[i], 0x753CD8 + 24 * (uint32_t)i);
    }
}

/* The kinds of thing, 0x298 bytes each, and the things, 0x194. */
static int32_t part(const uint8_t *p, int at) { int32_t v; memcpy(&v, p + at, 4); return v; }
static void words(const char *what, const char *ours, const uint8_t *game) {
    g_checked++;
    if (!alike(ours, (const char *)game) && ++g_wrong < 40) printf("  %s: %s, the game has %s\n", what, ours, game);
}
/* Within so many 65536ths. */
static void nearly(const char *what, const char *of, float ours, int32_t game, float most) {
    g_checked++;
    if (fabsf(ours - (float)game / 65536.0f) * 65536.0f > most && ++g_wrong < 40) printf("  %s of %s: %.4f, the game has %.4f\n", what, of, ours, game / 65536.0);
}
static void things(OhbWorld *w, const char *memory) {
    char path[1024];
    size_t size, size2;
    snprintf(path, sizeof path, "%s.types", memory);
    uint8_t *types = file(path, &size);
    snprintf(path, sizeof path, "%s.things", memory);
    uint8_t *all = file(path, &size2);
    const OhbThings *t = &w->things;
    number("kinds of thing", t->types, (int64_t)(size / 0x298)), number("things", t->things, (int64_t)(size2 / 0x194));
    for (int i = 0; i < t->types && (size_t)i < size / 0x298; i++) {
        const uint8_t *p = types + 0x298 * i;
        const OhbThingType *k = &t->type[i];
        static const int a[5] = { 0x64, 0x68, 0x6C, 0x70, 0xDC };
        static const int hit[17] = { 0x1B4, 0x1B8, 0x1D8, 0x1BC, 0x1DC, 0x1C0, 0x1E0, 0x1C4, 0x1E4, 0x1C4, 0x1E8, 0x1C4, 0x1EC, 0x1C4, 0x1F0, 0x1C4, 0x1F4 };
        number("kind", k->kind, part(p, 0xC)), number("unknown", k->unknown, part(p, 0x1C));
        for (int j = 0; j < 3; j++) number("origin", k->origin[j], part(p, 0x10 + 4 * j)), number("damage", k->damage[j], part(p, 0x248 + 4 * j));
        words("model", k->model, p + 0x44), words("ruin", k->ruin, p + 0x24), words("said", k->said, p + 0xF0);
        for (int j = 0; j < 5; j++) number("a", k->a[j], part(p, a[j]));
        for (int j = 0; j < 4; j++) number("b", k->b[j], part(p, 0xE0 + 4 * j)), number("second weapon", k->second_weapon[j], part(p, 0x20C + 4 * j));
        for (int j = 0; j < 9; j++) number("c", k->c[j], part(p, 0x190 + 4 * j));
        for (int j = 0; j < 17; j++) if (hit[j] != 0x1C4 || j == 15) number("hit", k->hit[j], part(p, hit[j]));
        for (int j = 0; j < 3; j++) number("attack", k->attack[j], part(p, 0x1F8 + 4 * j));
        words("sound", k->sound[0], p + 0x21C), words("sound", k->sound[1], p + 0x230);
        number("path", k->path, part(p, 0x244)), number("friendly", k->friendly, part(p, 0x254));
        words("escaped", k->escaped, p + 0x258), words("destroyed", k->destroyed, p + 0x278);
        if (ohb_world_shape(w, k->model) >= 0) number(k->model, k->radius, part(p, 8));
        for (int ruin = 0; ruin < 2; ruin++) {           /* how big: low, high and middle, how far it is to a corner, and to each side, which goes by the kind but for a ruin */
            const char *name = ruin ? k->ruin : k->model;
            const int shape = ohb_world_shape(w, name);
            int32_t box[13];
            if (shape < 0) continue;
            box[9] = ohb_model_box(&w->shape[shape].model, box, box + 3, box + 6, box + 10);
            for (int j = 0; j < (ruin ? 13 : 10); j++) number(name, box[j], part(p, 0x74 + 52 * ruin + 4 * j));
        }
    }
    int moved = 0;                                       /* what flies or drives has left its place by now */
    for (int i = 0; i < t->things && (size_t)i < size2 / 0x194; i++) {
        const uint8_t *p = all + 0x194 * i;
        const OhbThing *k = &t->thing[i];
        number("type", k->type, part(p, 0x18));
        int same = 1;
        for (int j = 0; j < 3; j++) same &= k->at[j] == part(p, 4 * j);
        const int kind = t->type[k->type].kind;
        g_checked++;
        if (!same && (kind == 0 || kind == 9 || kind == 47)) {
            if (++g_wrong < 40)
                printf("  thing %d, of kind %d: %.3f %.3f %.3f, the game has %.3f %.3f %.3f\n", i, kind, k->at[0] / 65536.0, k->at[1] / 65536.0,
                       k->at[2] / 65536.0, part(p, 0) / 65536.0, part(p, 4) / 65536.0, part(p, 8) / 65536.0);
        } else moved += !same;
    }
    printf("  %d of %d things have moved\n", moved, t->things);
    free(types), free(all);
}

static void objectives(const OhbObjectives *o) {
    number("objectives", o->aims, dword(0x6283AC));
    for (int i = 0; i < o->aims && i < dword(0x6283AC); i++) {
        const OhbObjectiveFile *k = &o->aim[i];
        const uint32_t p = 0x625140 + 0x100 * (uint32_t)i;
        number("aim", k->aim, dword(p + 0xC));
        for (uint32_t a = 0; a < 3; a += 2) number("objective's place", k->at[a], dword(p + 4 * a));
        name("objective's text", k->text, p + 0x10);
        number("priority", k->priority, dword(p + 0x60)), number("time", k->time, dword(p + 0x64));
        name("done sound", k->done_sound, p + 0x6C), name("near sound", k->near_sound, p + 0xA8);
        const int listed = k->aim == OHB_DESTROY;        /* a list begins with how many there are */
        if (listed) number("how many", k->numbers, dword(p + 0xBC));
        if (k->aim != OHB_GUARDIAN)
            for (int j = 0; j < k->numbers; j++) number("number", k->number[j], dword(p + (listed ? 0xC0 : 0xBC) + 4 * (uint32_t)j));
    }
}

static void lamps(const OhbLamps *l) {                  /* the original has one for each way it shines */
    int n = 0;
    static const int way[3] = { OHB_SHINES_AHEAD, OHB_SHINES_NEAR, OHB_SHINES_AROUND };
    for (int i = 0; i < l->lamps; i++) for (int w = 0; w < 3; w++) {
        const OhbLamp *o = &l->lamp[i];
        const OhbLampKind *k = &l->kind[o->kind];
        if (!(k->shines & way[w])) continue;
        const uint32_t p = 0x5C13A0 + 80 * (uint32_t)n++;
        number("lamp's way of shining", way[w], dword(p));
        for (uint32_t a = 0; a < 3; a++) {
            number("lamp's place", (int32_t)((uint32_t)(o->at[a] - dword(p + 4 + 4 * a)) << 6), 0);
            nearly("lamp's direction", k->name[0], o->way[a] * 65535.0f / 65536.0f, dword(p + 24 + 4 * a), 1);
        }
        /* One that is off at first has a kind from a table that only knows the textures of those that are on. */
        if (o->state != OHB_LAMP_ON) continue;
        number("lamp's reach", way[w] == OHB_SHINES_NEAR ? 0x80000 : k->reach * 8, dword(p + 16)), number("lamp's brightness", k->bright, dword(p + 20));
        number("lamp's state", o->blinks ? 2 : 1, dword(p + 44)), number("lamp's kind", o->kind, dword(p + 56));
        number("lamp's z", o->z, dword(p + 60)), number("lamp's x", o->x, dword(p + 64)), number("lamp's layer", o->layer, dword(p + 68));
        number("lamp's side", o->side, dword(p + 72)), number("lamp's toughness", k->toughness, dword(p + 76));
    }
    number("lamps", n, dword(0x5CAFE0));
}

int main(int argc, char **argv) {
    static OhbWorld world;
    OhbPod game;
    const char *missing = "";
    char path[1024];
    if (argc != 4) { fprintf(stderr, "usage: %s GAME.POD LEVEL MEMORY\n", argv[0]); return 2; }
    if (!ohb_pod_open(&game, argv[1])) { fprintf(stderr, "no archive %s\n", argv[1]); return 2; }
    snprintf(path, sizeof path, "%s.bin", argv[3]);
    g_memory = file(path, &g_size);
    if (g_size < 0x784000 - FROM) { fprintf(stderr, "%s is too short\n", path); return 2; }
    if (!ohb_world_load(&world, &game, NULL, argv[2], &missing)) { fprintf(stderr, "%s: no .%s\n", argv[2], missing); return 1; }
    level(&world.file), terrain(&world.terrain, &world.animations), things(&world, argv[3]), objectives(&world.objectives), lamps(&world.lamps);
    printf("%s: %d checked, %d wrong\n", argv[2], g_checked, g_wrong);
    ohb_world_free(&world), ohb_pod_close(&game);
    free(g_memory);
    return g_wrong != 0;
}
