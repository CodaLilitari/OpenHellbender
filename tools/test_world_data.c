/*
 * test_world_data.c - what our readers make of a level's files, against what
 * the running game has in its memory: test_world_data.py takes the memory.
 *
 *   test_world_data GAME.POD LEVEL MEMORY       MEMORY.bin is 0x4EB000 and on, MEMORY.things and .types
 */
#include "level.h"
#include "terrain.h"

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
static void name(const char *what, const char *ours, uint32_t address) {
    g_checked++;
    if (strcmp(ours, (const char *)at(address)) && ++g_wrong < 40) printf("  %s: %s, the game has %s\n", what, ours, at(address));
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
    for (int i = 0; i < OHB_MAP * OHB_MAP; i++)
        if (memcmp((const uint8_t *)ours + (size_t)i * each, at(address) + (size_t)i * each, used)) if (!n++) first = i;
    g_checked += OHB_MAP * OHB_MAP;
    if (!n) return;
    printf("  %s: %d of 16384 cells differ, the first at x %d, z %d:", what, n, first % OHB_MAP, first / OHB_MAP);
    for (size_t k = 0; k < used; k++) printf(" %02x/%02x", ((const uint8_t *)ours)[(size_t)first * each + k], at(address)[(size_t)first * each + k]);
    printf("\n");
    g_wrong += n;
}
static void terrain(const OhbTerrain *t) {
    cells("ground", t->ground, 0x73BCC0, 6, 6);
    cells("boxes", t->box, 0x675FA0, 18, 17);
    cells("caves", t->cave, 0x6BDFB0, 12, 11);
    cells("boxes in the caves", t->cave_box, 0x6EDFC0, 18, 17);
    number("textures", t->textures, dword(0x75ACD4));
    for (int i = 0; i < t->textures; i++) name("texture", t->texture[i], 0x753CD8 + 24 * (uint32_t)i);
}

int main(int argc, char **argv) {
    static OhbTerrain ground;
    OhbPod game;
    OhbLevelFile file_of;
    const char *missing = "";
    char path[1024];
    if (argc != 4) { fprintf(stderr, "usage: %s GAME.POD LEVEL MEMORY\n", argv[0]); return 2; }
    if (!ohb_pod_open(&game, argv[1])) { fprintf(stderr, "no archive %s\n", argv[1]); return 2; }
    snprintf(path, sizeof path, "%s.bin", argv[3]);
    g_memory = file(path, &g_size);
    if (g_size < 0x784000 - FROM) { fprintf(stderr, "%s is too short\n", path); return 2; }
    if (!ohb_level_load(&file_of, &game, argv[2])) { fprintf(stderr, "no level %s\n", argv[2]); return 1; }
    if (!ohb_terrain_load(&ground, &game, &file_of, &missing)) { fprintf(stderr, "no .%s\n", missing); return 1; }
    level(&file_of), terrain(&ground);
    printf("%s: %d checked, %d wrong\n", argv[2], g_checked, g_wrong);
    ohb_terrain_free(&ground), ohb_pod_close(&game);
    free(g_memory);
    return g_wrong != 0;
}
