/* terrain.c - see terrain.h */
#include "terrain.h"
#include "lines.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

enum { CELLS = OHB_CELLS * OHB_CELLS };

/* DATA\<heights' name>.<kind>, `least` bytes of it at the least. */
static uint8_t *layer(const OhbPod *game, const char *heights, const char *kind, size_t least, const char **missing) {
    char name[64] = "DATA\\";
    size_t size, n;
    strncat(name, heights, 40);
    char *dot = strrchr(name, '.');
    n = dot ? (size_t)(dot - name) : strlen(name);
    if (kind) name[n] = '.', memcpy(name + n + 1, kind, 4);
    uint8_t *data = ohb_pod_read(game, name, &size);
    if (data && size >= least) return data;
    if (missing) *missing = kind ? kind : "RAW";
    free(data);
    return NULL;
}
static int word(const uint8_t *p) { return p[0] | p[1] << 8; }
/* The files' steps are half a unit; the caves count down from 255, the surface. */
static int16_t above(uint8_t step) { return (int16_t)(step * 128); }
static int16_t below(uint8_t step) { return (int16_t)((step - 255) * 128); }

static int texture_names(OhbTerrain *t, const OhbPod *game, const char *list, const char **missing) {
    char name[64] = "DATA\\";
    int32_t count = 0;
    strncat(name, list, 40);
    char *text = (char *)ohb_pod_read(game, name, NULL);
    if (!text) { if (missing) *missing = "TEX"; return 0; }
    OhbLines l = { text };
    ohb_numbers(&l, &count, 1);
    if (count > 0 && count <= 0x1000 && (t->texture = calloc((size_t)count, sizeof *t->texture)) != NULL)
        for (; t->textures < count && ohb_line(&l, t->texture[t->textures], sizeof *t->texture); t->textures++)
            for (char *c = t->texture[t->textures]; *c; c++) *c = (char)toupper((unsigned char)*c);
    t->listed = t->textures;
    free(text);
    return 1;
}
int ohb_terrain_texture(OhbTerrain *t, const char *name) {
    char capitals[16] = "";
    for (int i = 0; i < 15 && name[i]; i++) capitals[i] = (char)toupper((unsigned char)name[i]);
    for (int i = 0; i < t->textures; i++) if (!strcmp(t->texture[i], capitals)) return i;
    void *more = t->textures <= OHB_TEXTURE(0xFFFF) ? realloc(t->texture, (size_t)(t->textures + 1) * sizeof *t->texture) : NULL;
    if (!more) return -1;
    t->texture = more;
    memcpy(t->texture[t->textures], capitals, sizeof capitals);
    return t->textures++;
}

int ohb_terrain_load(OhbTerrain *t, const OhbPod *game, const OhbLevelFile *level, const char **missing) {
    memset(t, 0, sizeof *t);
    if (!texture_names(t, game, level->textures, missing)) return 0;
    const char *const base = level->heights;
    static const struct { const char *kind; int cell; } k[] = {
        { NULL, 1 }, { "RA0", 1 }, { "RA1", 1 }, { "CL0", 12 }, { "RA2", 1 }, { "RA3", 1 }, { "CL1", 4 }, { "RA4", 1 }, { "RA5", 1 }, { "CL2", 12 }
    };
    enum { RAW, RA0, RA1, CL0, RA2, RA3, CL1, RA4, RA5, CL2, KINDS };
    uint8_t *d[KINDS] = { 0 }, *ground, *light;
    int ok = 1;
    for (int i = 0; i < KINDS && ok; i++) ok = (d[i] = layer(game, base, k[i].kind, (size_t)CELLS * (size_t)k[i].cell, missing)) != NULL;
    ground = ok ? layer(game, level->ground, NULL, CELLS * 2, missing) : NULL;
    if (ok && !ground && missing) *missing = "CLR";
    for (int i = 0; i < CELLS && ground; i++) {
        OhbGround *g = &t->ground[i / OHB_CELLS][i % OHB_CELLS];
        OhbCave *c = &t->cave[i / OHB_CELLS][i % OHB_CELLS];
        OhbBlock *b = &t->box[i / OHB_CELLS][i % OHB_CELLS], *v = &t->cave_box[i / OHB_CELLS][i % OHB_CELLS];
        g->height = above(d[RAW][i]), g->texture = (uint16_t)word(ground + 2 * i);
        b->bottom = above(d[RA0][i]), b->top = above(d[RA1][i]);
        c->floor = below(d[RA2][i]), c->ceiling = below(d[RA3][i]);
        c->floor_texture = (uint16_t)word(d[CL1] + 4 * i), c->ceiling_texture = (uint16_t)word(d[CL1] + 4 * i + 2);
        v->bottom = below(d[RA4][i]), v->top = below(d[RA5][i]);
        for (int f = 0; f < 6; f++) {
            b->texture[f] = (uint16_t)word(d[CL0] + 12 * i + 2 * f);
            v->texture[f] = (uint16_t)word(d[CL2] + 12 * i + 2 * f);
        }
    }
    /* Seven bytes a cell, worked out beforehand: DATA\<level>.LTE. */
    light = ground ? layer(game, base, "LTE", CELLS * 7, NULL) : NULL;
    for (int i = 0; i < CELLS && light; i++) {
        const uint8_t *p = light + 7 * i;
        int z = i / OHB_CELLS, x = i % OHB_CELLS;
        OhbCave *c = &t->cave[z][x];
        t->ground[z][x].light = p[0], t->ground[z][x].dark = p[1];
        t->box[z][x].dark = p[2];
        c->floor_light = p[3], c->ceiling_light = p[4], c->dark = p[5];
        t->cave_box[z][x].dark = p[6];
    }
    t->has_light = light != NULL;
    ok = ground != NULL;
    for (int i = 0; i < KINDS; i++) free(d[i]);
    free(ground), free(light);
    return ok;
}
void ohb_terrain_free(OhbTerrain *t) { free(t->texture), memset(t, 0, sizeof *t); }
