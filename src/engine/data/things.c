/* things.c - see things.h */
#include "things.h"
#include "lines.h"

#include <stdlib.h>
#include <string.h>

enum { TYPES = 100, THINGS = 500 };                      /* the original's most */

static void sound(OhbLines *l, char *out, size_t n) {
    ohb_line(l, out, n);
    if (!strcmp(out, "null")) out[0] = 0;
}
static void type(OhbLines *l, OhbThingType *t) {
    char line[256], *names, *comma;
    int32_t v[6] = { 0 };
    ohb_line(l, line, sizeof line);
    OhbLines numbers = { line };
    ohb_numbers(&numbers, v, 6);
    t->kind = v[0], t->unknown = v[1], t->radius = v[2], memcpy(t->origin, v + 3, sizeof t->origin);
    names = line;
    for (int i = 0; i < 6 && names; i++) names = strchr(names, ','), names = names ? names + 1 : NULL;
    if (names && (comma = strchr(names, ',')) != NULL) {
        *comma = 0;
        strncpy(t->model, names, sizeof t->model - 1), strncpy(t->ruin, comma + 1, sizeof t->ruin - 1);
    }
    ohb_numbers(l, t->a, 5), ohb_numbers(l, t->b, 4), ohb_numbers(l, t->c, 9);
    if (ohb_heading(l, ';')) ohb_numbers(l, t->hit, 17);
    t->attack[0] = 32, t->attack[1] = 16;
    if (ohb_heading(l, '!')) ohb_numbers(l, t->attack, 4);
    ohb_line(l, t->said, sizeof t->said);
    if (ohb_heading(l, '#')) ohb_numbers(l, t->second_weapon, 4);
    if (ohb_heading(l, '%')) sound(l, t->sound[0], sizeof t->sound[0]), sound(l, t->sound[1], sizeof t->sound[1]);
    t->path = -1;
    if (ohb_heading(l, ':')) ohb_numbers(l, &t->path, 1);
    t->damage[0] = t->damage[1] = t->damage[2] = 0x10000;
    if (ohb_heading(l, '=')) for (int i = 0; i < 3; i++) ohb_numbers(l, &t->damage[i], 1);
    if (ohb_heading(l, '@')) ohb_numbers(l, &t->friendly, 1);
    if (ohb_heading(l, '{')) ohb_line(l, t->escaped, sizeof t->escaped), ohb_line(l, t->destroyed, sizeof t->destroyed);
}

void ohb_things_read(OhbThings *t, const char *text) {
    OhbLines l = { text };
    int32_t n = 0;
    memset(t, 0, sizeof *t);
    ohb_numbers(&l, &n, 1);
    if (n < 1 || n > TYPES || !(t->type = (OhbThingType *)calloc((size_t)n, sizeof *t->type))) return;
    for (; t->types < n && *l.at; t->types++) type(&l, &t->type[t->types]);
    n = 0;
    ohb_numbers(&l, &n, 1);
    if (n < 1 || n > THINGS || !(t->thing = (OhbThing *)calloc((size_t)n, sizeof *t->thing))) return;
    for (int32_t v[8] = { 0 }; t->things < n && ohb_numbers(&l, v, 8) == 8; ) {
        OhbThing *k = &t->thing[t->things];
        if (v[0] < 0 || v[0] >= t->types) break;
        k->type = v[0], k->toughness = v[1];
        memcpy(k->at, v + 2, sizeof k->at), memcpy(k->angle, v + 5, sizeof k->angle);
        t->things++;
    }
}
int ohb_things_load(OhbThings *t, const OhbPod *game, const char *name) {
    char path[64] = "DATA\\";
    memset(t, 0, sizeof *t);
    strncat(path, name, 40);
    char *text = (char *)ohb_pod_read(game, path, NULL);
    if (!text) return 0;
    ohb_things_read(t, text);
    free(text);
    return t->types > 0;
}
void ohb_things_free(OhbThings *t) { free(t->type), free(t->thing), memset(t, 0, sizeof *t); }
