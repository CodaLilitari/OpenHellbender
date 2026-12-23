/* animations.c - see animations.h */
#include "animations.h"
#include "../data/lines.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int same(const char *a, const char *b) {
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
    return !*a && !*b;
}

int ohb_animations_load(OhbAnimations *a, const OhbPod *game, const char *name, const OhbTerrain *t) {
    char path[64] = "DATA\\", what[32];
    int32_t n = 0, v[2];
    int ok = 1;
    memset(a, 0, sizeof *a);
    strncat(path, name, 40);
    char *text = (char *)ohb_pod_read(game, path, NULL);
    if (!text) return 1;
    OhbLines l = { text };
    ohb_numbers(&l, &n, 1);
    if (n > 0 && n <= 256) ok = (a->animation = (OhbAnimation *)calloc((size_t)n, sizeof *a->animation)) != NULL;
    for (; ok && a->animations < n && *l.at; a->animations++) {
        OhbAnimation *k = &a->animation[a->animations];
        ohb_line(&l, what, sizeof what);
        v[0] = v[1] = 0;
        ohb_numbers(&l, v, 2);
        k->frames = v[0] < 0 || v[0] > 256 ? 0 : v[0], k->period = v[1] > 0 ? v[1] : 1, k->texture = -1;
        if (!(k->frame = (char (*)[16])calloc((size_t)k->frames + 1, sizeof *k->frame))) { ok = 0; break; }
        for (int i = 0; i < k->frames; i++) ohb_line(&l, k->frame[i], sizeof k->frame[i]);
        for (int i = 0; i < t->textures && k->texture < 0; i++) if (same(t->texture[i], what)) k->texture = i;
    }
    free(text);
    return ok;
}
void ohb_animations_free(OhbAnimations *a) {
    for (int i = 0; i < a->animations; i++) free(a->animation[i].frame);
    free(a->animation), memset(a, 0, sizeof *a);
}
int ohb_animation_frame(const OhbAnimation *a, double seconds) {
    return a->frames ? (int)fmod(floor(seconds * 65536.0 / a->period), a->frames) : 0;
}
