/* objectives.c - see objectives.h */
#include "objectives.h"
#include "lines.h"

#include <stdlib.h>
#include <string.h>

enum { MOST = 50 };                                      /* the original's */

static void word(OhbLines *l, char *out, size_t n) {
    ohb_line(l, out, n);
    if (!strcmp(out, "null")) out[0] = 0;
}
static void one(OhbLines *l, OhbObjectiveFile *o) {
    int32_t v[3] = { 0 };
    ohb_numbers(l, &o->aim, 1);
    ohb_numbers(l, o->at, 3);
    if (ohb_heading(l, '!')) ohb_numbers(l, v, 2), o->priority = v[0], o->time = v[1];
    if (ohb_heading(l, '@')) {
        word(l, o->done_sound, sizeof o->done_sound);
        word(l, o->done_text, sizeof o->done_text);
        if (!strncmp(o->done_text, "null", 4)) o->done_text[0] = 0;   /* "null: line ignored" */
    }
    if (ohb_heading(l, ';')) word(l, o->near_sound, sizeof o->near_sound);
    ohb_line(l, o->text, sizeof o->text);
    int count = 0;
    if (o->aim == OHB_START) o->numbers = ohb_numbers(l, o->number, 3);
    else if (o->aim == OHB_DESTROY && ohb_numbers(l, v, 1) == 1) count = v[0];
    else if (o->aim == OHB_ESCORT || o->aim == OHB_MESSAGE || o->aim == OHB_DESTROY_ONE) count = 1;
    else if (o->aim == OHB_GUARDIAN) count = 1;
    for (int i = 0; i < count; i++) if (ohb_numbers(l, v, 1) == 1 && o->numbers < OHB_AIM_NUMBERS) o->number[o->numbers++] = v[0];
    if (o->aim == OHB_GUARDIAN) word(l, o->music, sizeof o->music);
    while (*l->at && *l->at != '-') ohb_line(l, NULL, 0);
    ohb_heading(l, '-');
}

void ohb_objectives_read(OhbObjectives *o, const char *text) {
    OhbLines l = { text };
    int32_t n = 0;
    memset(o, 0, sizeof *o);
    ohb_numbers(&l, &n, 1);
    if (n < 1 || n > MOST || !(o->aim = (OhbObjectiveFile *)calloc((size_t)n, sizeof *o->aim))) return;
    for (; o->aims < n && *l.at; o->aims++) one(&l, &o->aim[o->aims]);
}
int ohb_objectives_load(OhbObjectives *o, const OhbPod *game, const char *name) {
    char path[64] = "DATA\\";
    memset(o, 0, sizeof *o);
    strncat(path, name, 40);
    char *text = (char *)ohb_pod_read(game, path, NULL);
    if (!text) return 0;
    ohb_objectives_read(o, text);
    free(text);
    return o->aims > 0;
}
void ohb_objectives_free(OhbObjectives *o) { free(o->aim), memset(o, 0, sizeof *o); }
