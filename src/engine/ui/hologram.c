/* hologram.c - see hologram.h */
#include "hologram.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static int same(const float a[3], const float b[3]) { return fabsf(a[0] - b[0]) + fabsf(a[1] - b[1]) + fabsf(a[2] - b[2]) < 1e-4f; }
static float along(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

int ohb_hologram_of(OhbHologram *h, const OhbModelCorner *corner, int corners, float size) {
    memset(h, 0, sizeof *h);
    if (corners >= 3) h->facet = (OhbFacet *)calloc((size_t)corners / 3, sizeof *h->facet);
    for (int i = 0; h->facet && i + 2 < corners; i += 3) {
        OhbFacet *f = &h->facet[h->facets];
        for (int k = 0; k < 3; k++) for (int a = 0; a < 3; a++) f->at[k][a] = corner[i + k].at[a] * size;
        float one[3], two[3], *n = f->normal;
        for (int a = 0; a < 3; a++) one[a] = f->at[1][a] - f->at[0][a], two[a] = f->at[2][a] - f->at[0][a];
        for (int a = 0; a < 3; a++) n[a] = one[(a + 1) % 3] * two[(a + 2) % 3] - one[(a + 2) % 3] * two[(a + 1) % 3];
        const float length = sqrtf(along(n, n)), told[3] = { corner[i].normal[0], corner[i].normal[1], corner[i].normal[2] };
        if (length < 1e-9f) continue;                    /* nothing of it is to be seen */
        for (int a = 0; a < 3; a++) n[a] /= along(n, told) < 0 ? -length : length;
        for (int k = 0; k < 3; k++) { const float far = sqrtf(along(f->at[k], f->at[k])); if (far > h->radius) h->radius = far; }
        f->edges = 7, h->facets++;
    }
    /* Two that lie in one plane have no edge between them. */
    for (int i = 0; i < h->facets; i++) for (int k = i + 1; k < h->facets; k++) {
        OhbFacet *f = &h->facet[i], *g = &h->facet[k];
        if (along(f->normal, g->normal) < 0.99f) continue;   /* 8 degrees: some that were meant to be flat are not quite */
        for (int s = 0; s < 3; s++) for (int t = 0; t < 3; t++) {
            const float *a = f->at[s], *b = f->at[(s + 1) % 3], *p = g->at[t], *q = g->at[(t + 1) % 3];
            if ((same(a, q) && same(b, p)) || (same(a, p) && same(b, q))) f->edges &= (uint8_t)~(1 << s), g->edges &= (uint8_t)~(1 << t);
        }
    }
    return h->facets > 0;
}
int ohb_hologram_load(OhbHologram *h, const OhbPod *game, const char *name, float size) {
    OhbModel m;
    int32_t box[4][3];
    const int there = ohb_model_load(&m, game, name);
    if (ohb_hologram_of(h, m.corner, there ? m.corners : 0, size)) h->size = (float)ohb_model_box(&m, box[0], box[1], box[2], box[3]) / 65536.0f * size;
    ohb_model_free(&m);
    return h->facets > 0;
}
void ohb_hologram_free(OhbHologram *h) { free(h->facet), memset(h, 0, sizeof *h); }

typedef struct { float xy[6], far, lit; uint8_t edges; } Seen;
static int farther(const void *a, const void *b) { const float x = ((const Seen *)a)->far, y = ((const Seen *)b)->far; return (x < y) - (x > y); }

void ohb_hologram_draw(const OhbHologram *h, const OhbCanvas *c, OhbBox b, float scale, float turn, float down, OhbColor light) {
    static const float sun[3] = { -0.42f, 0.78f, -0.46f };   /* over his left shoulder */
    const float cs = cosf(turn), sn = sinf(turn), cd = cosf(down), sd = sinf(down), eye = h->radius * 4.5f, x = b.x + b.w / 2, y = b.y + b.h / 2;
    const float line = scale / 26 < 1 ? 1 : scale / 26;
    Seen *all = h->facets ? (Seen *)malloc((size_t)h->facets * sizeof *all) : NULL;
    int n = 0;
    for (int i = 0; all && i < h->facets; i++) {
        const OhbFacet *f = &h->facet[i];
        float to[4][3];                                  /* its corners, and its normal, as one looks at it: right, up, and away */
        for (int k = 0; k < 4; k++) {
            const float *v = k < 3 ? f->at[k] : f->normal, right = v[0] * cs + v[2] * sn, away = v[2] * cs - v[0] * sn;
            to[k][0] = right, to[k][1] = v[1] * cd + away * sd, to[k][2] = away * cd - v[1] * sd;
        }
        if (to[0][0] * to[3][0] + to[0][1] * to[3][1] + (to[0][2] + eye) * to[3][2] >= 0) continue;   /* its back */
        Seen *s = &all[n++];
        s->far = 0, s->edges = f->edges, s->lit = along(to[3], sun);
        for (int k = 0; k < 3; k++) {
            const float near = eye / (eye + to[k][2]) * scale;
            s->xy[k * 2] = x + to[k][0] * near, s->xy[k * 2 + 1] = y - to[k][1] * near, s->far += to[k][2];
        }
    }
    if (n) qsort(all, (size_t)n, sizeof *all, farther);
    for (int i = 0; i < n; i++) {
        const Seen *s = &all[i];
        const float lit = s->lit > 0 ? s->lit : 0;
        c->poly(c->ctx, s->xy, 3, ohb_mix(ohb_mix(OHB_GLASS, light, 0.06f), light, 0.34f * lit));
        for (int k = 0; k < 3; k++) if (s->edges >> k & 1) {
            const int t = (k + 1) % 3;
            const float side[4] = { s->xy[k * 2], s->xy[k * 2 + 1], s->xy[t * 2], s->xy[t * 2 + 1] };
            c->line(c->ctx, side, 2, 0, line, ohb_fade(light, 0.45f + 0.5f * lit));
        }
    }
    free(all);
}
