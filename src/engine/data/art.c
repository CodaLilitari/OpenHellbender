/* art.c - see art.h */
#include "art.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

enum { TEXELS = OHB_TEXELS * OHB_TEXELS };

static uint32_t rgba(const uint8_t *c, int a) { return (uint32_t)c[0] | (uint32_t)c[1] << 8 | (uint32_t)c[2] << 16 | (uint32_t)a << 24; }

/* FOLDER\name, with another ending where one is given; at least so many bytes of it. */
static uint8_t *file(const OhbPod *pod, const char *folder, const char *name, const char *ending, size_t least) {
    char path[80];
    size_t size;
    if (!pod || !pod->file || strlen(name) > 40) return NULL;
    strcpy(path, folder), strcat(path, name);
    if (ending) {
        char *dot = strrchr(path, '.');
        strcpy(dot ? dot : path + strlen(path), ending);
    }
    uint8_t *d = ohb_pod_read(pod, path, &size);
    if (d && size >= least) return d;
    free(d);
    return NULL;
}

int ohb_palette_load(OhbPalette *p, const OhbPod *game, const OhbLevelFile *level) {
    memset(p, 0, sizeof *p);
    uint8_t *own = file(game, "ART\\", level->palette, NULL, 768), *sky;
    if (!own) return 0;
    memcpy(p->colour, own, 768);
    free(own);
    /* The original knows these two by their names (0x44F770). */
    p->stars = !strcmp(level->sky, "stars.vox") ? OHB_SKY_STARS : !strcmp(level->sky, "space.vox") ? OHB_SKY_SPACE : OHB_SKY_CLOUDS;
    sky = p->stars ? NULL : file(game, "ART\\", level->sky_palette, NULL, 768);
    if (sky) memcpy(p->colour[240], sky + 3 * 192, 3 * 16);
    free(sky);
    p->nearest = file(game, "FOG\\", level->palette, ".MAP", 32768);
    p->fog = rgba(p->colour[level->fog_colour & 255], 255);
    return 1;
}
void ohb_palette_free(OhbPalette *p) { free(p->nearest), memset(p, 0, sizeof *p); }

/* # is a digit. tools/textures.py has the same list, and tools/test_own_colours.py compares both with the game's files. */
static const char *const not_theirs[] = { "msteam##.raw", "trteam##.raw", "enca####.raw", "back2.raw", "exp1.raw" };
static int is(const char *name, const char *like) {
    for (;; name++, like++) {
        int c = tolower((unsigned char)*name);
        if (*like == '#' ? c < '0' || c > '9' : c != *like) return 0;
        if (!c) return 1;
    }
}
int ohb_texture_has_own_colours(const char *name) {
    for (size_t i = 0; i < sizeof not_theirs / sizeof *not_theirs; i++) if (is(name, not_theirs[i])) return 0;
    return 1;
}

int ohb_texture_load(uint32_t texel[OHB_TEXELS * OHB_TEXELS], const OhbPod *game, const OhbPod *more, const OhbPalette *p,
                     const char *name, int artists) {
    uint8_t *raw = file(game, "ART\\", name, NULL, TEXELS), *own = NULL;
    if (!raw) raw = file(game = more, "ART\\", name, NULL, TEXELS);
    if (!raw) return 0;
    if (ohb_texture_has_own_colours(name)) own = file(game, "ART\\", name, ".ACT", 768);
    for (int i = 0; i < TEXELS; i++) {
        int n = raw[i];
        if (own && !artists && p->nearest) {
            const uint8_t *c = own + 3 * n;
            n = p->nearest[(c[0] >> 3) << 10 | (c[1] >> 3) << 5 | c[2] >> 3];
            texel[i] = rgba(p->colour[n], n ? 255 : 0);
        } else texel[i] = rgba(own ? own + 3 * n : p->colour[n], n ? 255 : 0);
    }
    free(raw), free(own);
    return 1;
}
