/* campaign.c - see campaign.h */
#include "campaign.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

/* In the order in which the original fills its table of them (0x482720). */
static const struct { const char *level; int parts; } k_places[OHB_PLACES] = {
    { "morbos", 3 }, { "float", 2 }, { "iowah", 3 }, { "kreash", 3 }, { "jurasic", 3 }, { "roid", 4 }, { "hoth", 3 }, { "ship", 2 }
};

static int starts(const char *line, const char *word) {
    while (*word) if (toupper((unsigned char)*line++) != *word++) return 0;
    return 1;
}
static void copy(char *out, size_t n, const char *from, const char *end) {   /* without the spaces around it */
    size_t k = 0;
    while (from < end && isspace((unsigned char)*from)) from++;
    while (end > from && isspace((unsigned char)end[-1])) end--;
    for (; from < end && k + 1 < n; from++) out[k++] = *from;
    out[k] = 0;
}

void ohb_place_read(OhbPlace *p, const char *text) {
    size_t n = 0;
    int rank = 9, body = 0, gap = 0;
    p->briefing = (char *)malloc(strlen(text) + 1);
    if (p->briefing) p->briefing[0] = 0;
    for (const char *line = text, *end; *line; line = *end ? end + 1 : end) {
        for (end = line; *end && *end != '\n'; end++) {}
        static const char *const names[] = { "PLANET:", "LOCATION:", "OBJECTIVE:" };   /* the first of them names the place */
        int named = 0;
        if (starts(line, "MISSION:")) copy(p->name, sizeof p->name, line + 8, end), named = body = 1;
        for (int k = 0; k < 3 && !named; k++)
            if (!body && starts(line, names[k])) {
                if (k < rank) copy(p->planet, sizeof p->planet, line + strlen(names[k]), end), rank = k;
                named = 1;
            }
        if (named || !body || !p->briefing) continue;
        if (*line == '.' && end - line <= 2) break;      /* a period alone ends it */
        const char *s = line;
        while (s < end && isspace((unsigned char)*s)) s++;
        if (s == end) { gap = n > 0; continue; }
        if (gap) p->briefing[n++] = '\n', p->briefing[n++] = '\n';
        else if (n) p->briefing[n++] = ' ';
        for (gap = 0; s < end; s++)                      /* its lines are cut for a screen of 320: ours are not */
            if (!isspace((unsigned char)*s)) p->briefing[n++] = *s;
            else if (p->briefing[n - 1] != ' ') p->briefing[n++] = ' ';
        while (n && p->briefing[n - 1] == ' ') n--;
        p->briefing[n] = 0;
    }
}

void ohb_campaign_load(OhbCampaign *c, const OhbPod *game) {
    int at = 0;
    memset(c, 0, sizeof *c);
    for (int i = 0; i < OHB_PLACES; i++) {
        char file[24];
        strcpy(file, k_places[i].level), strcat(file, ".txt");
        uint8_t *text = game && game->file ? ohb_pod_read(game, file, NULL) : NULL;
        if (text) ohb_place_read(&c->place[i], (const char *)text);
        free(text);
        if (!c->place[i].planet[0]) {
            strcpy(c->place[i].planet, k_places[i].level);
            c->place[i].planet[0] = (char)toupper((unsigned char)c->place[i].planet[0]);
        }
        for (int part = 1; part <= k_places[i].parts && at < OHB_LEVELS; part++, at++) {
            OhbLevel *l = &c->level[at];
            size_t n = strlen(strcpy(l->level, k_places[i].level));
            if (part > 1) l->level[n] = (char)('0' + part);
            l->place = i, l->part = part, l->parts = k_places[i].parts;
        }
    }
}
void ohb_campaign_free(OhbCampaign *c) {
    for (int i = 0; i < OHB_PLACES; i++) free(c->place[i].briefing);
    memset(c, 0, sizeof *c);
}
