/* model.c - see model.h */
#include "model.h"
#include "lines.h"
#include "../math/angle.h"
#include "../math/fixed.h"
#include "../math/trig.h"
#include "../math/way.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { MOST = 1 << 20 };                                 /* of anything in a file: more is damage */

static int32_t dword(const uint8_t *p) {
    uint32_t v = (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
    return (int32_t)v;
}
static uint8_t *file(const OhbPod *game, const char *name, size_t *size) {
    char path[64] = "MODELS\\";
    strncat(path, name, 40);
    return ohb_pod_read(game, path, size);
}
static void *more(void *old, int n, size_t each) {       /* room for one after n, doubling */
    if (n & (n - 1)) return old;
    return realloc(old, (size_t)(n ? n * 2 : 1) * each);
}
static int one_more(OhbModel *m, const OhbMaterial *n) {
    OhbMaterial *all = (OhbMaterial *)more(m->material, m->materials, sizeof *all);
    if (!all) return -1;
    m->material = all, all[m->materials] = *n;
    return m->materials++;
}
static int material(OhbModel *m, const char *texture, int dark, int bright, int glows) {
    OhbMaterial n = { { 0 }, (uint8_t)dark, (uint8_t)bright, (uint8_t)glows, 0, 0 };
    for (int i = 0; i < 15 && texture[i]; i++) n.texture[i] = (char)toupper((unsigned char)texture[i]);
    for (int i = 0; i < m->materials; i++) if (!memcmp(&m->material[i], &n, sizeof n)) return i;
    return one_more(m, &n);
}

/* A vertex, and what a display list's commands 4 and 31 say of it: where it is in the texture, and its colour in the palette. */
typedef struct { int32_t at[3], u, v, colour; } Vertex;
/* A face of 3 or 4 corners, as triangles. */
typedef struct { int32_t vertex, u, v; } Turn;
static int face(OhbModel *m, const Vertex *vertex, int vertices, const int32_t normal[3], const Turn *t, int n, int material, float scale) {
    if (material < 0 || n < 3) return n < 3;
    for (int i = 0; i < n; i++) if (t[i].vertex < 0 || t[i].vertex >= vertices) return 0;
    for (int i = 1; i + 1 < n; i++) {
        const Turn *const three[3] = { &t[0], &t[i], &t[i + 1] };
        for (int k = 0; k < 3; k++) {
            OhbModelCorner *all = (OhbModelCorner *)more(m->corner, m->corners, sizeof *all);
            if (!all || m->corners >= MOST) return 0;
            m->corner = all;
            OhbModelCorner *c = &all[m->corners++];
            const int32_t *v = vertex[three[k]->vertex].at;
            for (int a = 0; a < 3; a++) {
                int32_t s = normal[a] / 2;
                c->at[a] = (float)v[a] * scale, c->normal[a] = (int16_t)(s > 32767 ? 32767 : s < -32767 ? -32767 : s);
            }
            c->u = (float)three[k]->u / 16777216.0f, c->v = (float)three[k]->v / 16777216.0f;
            c->material = (uint16_t)material;
        }
        /* The files' corners go with the clock, but for one face in two hundred: a face looks where its normal does. */
        OhbModelCorner *c = &m->corner[m->corners - 3], swap = c[1];
        float a[3], b[3], turn = 0;
        for (int k = 0; k < 3; k++) a[k] = c[1].at[k] - c[0].at[k], b[k] = c[2].at[k] - c[0].at[k];
        for (int k = 0; k < 3; k++) turn += (a[(k + 1) % 3] * b[(k + 2) % 3] - a[(k + 2) % 3] * b[(k + 1) % 3]) * (float)c[0].normal[k];
        if (turn >= 0) c[1] = c[2], c[2] = swap;
    }
    return 1;
}

/* ---- .BIN: a display list */
static size_t length(const uint8_t *p, size_t left) {    /* a command's, or 0 */
    if (left < 4) return 0;
    size_t n = 0;
    const int32_t op = dword(p), second = op == 2 || op == 3 || op == 4 || op == 29 || op == 31, k = left >= 12 && op != 12 ? dword(p + (second ? 8 : 4)) : 0;
    if (k < 0 || k > MOST) return 0;
    switch (op) {
    case 1: n = 16; break;
    case 2: case 3: n = 12 + 12 * (size_t)k; break;
    case 4: n = 12 + 8 * (size_t)k; break;
    case 5: case 6: case 7: case 8: case 15: case 21: case 25: case 33: case 36: case 37: n = 24 + 4 * (size_t)k; break;
    case 10: case 18: case 20: n = 8; break;
    case 12: n = 28; break;
    case 13: n = 24; break;
    case 14: case 17: case 24: case 30: case 34: n = 24 + 12 * (size_t)k; break;
    case 23: n = 12; break;
    case 29: n = 28 + 32 * (size_t)k; break;
    case 31: n = 12 + 4 * (size_t)k; break;
    default: return 0;                                   /* none of the game's models has another */
    }
    return n <= left ? n : 0;
}
/* The ramps of colours a face without a texture is lit with (0x50C4E8 and 0x50C528). */
static void ramp(int colour, int *dark, int *bright) {
    static const uint8_t from[16] = { 0, 0, 32, 64, 96, 128, 144, 160, 176, 192, 208, 224, 240, 255, 0, 216 };
    static const uint8_t to[16] = { 31, 15, 63, 95, 127, 143, 159, 175, 191, 207, 223, 239, 240, 255, 0, 216 };
    if (colour < 0) *dark = *bright = -colour & 255;
    else *dark = from[colour & 15], *bright = to[colour & 15];
}
typedef struct {
    OhbModel *m;
    const uint8_t *d;
    size_t   size;
    Vertex  *vertex;
    int      vertices;
    const uint8_t *texture;                              /* the last command that has named one: 13, or 29 with several */
    int      made[2];                                    /* that one's material, in the light and glowing, or -1 */
    int      dark, bright;
    int32_t  divisor;
    float    scale;
    int      done;                                       /* how many commands: a file with more than MOST is damaged */
} List;

/* The material for the next face; one that changes is followed by those that it changes into. */
static int textured(List *l, int glows) {
    const uint8_t *p = l->texture;
    if (!p || l->made[glows] >= 0) return p ? l->made[glows] : -1;
    char name[17] = { 0 };
    if (dword(p) == 13) return memcpy(name, p + 8, 16), l->made[glows] = material(l->m, name, 0, 0, glows);
    const int n = dword(p + 8);
    if (n < 1 || n > 64) return -1;
    for (int i = -1; i < n; i++) {
        OhbMaterial one = { .glows = (uint8_t)glows, .pictures = (uint8_t)(i < 0 ? n : 0), .seconds = i < 0 ? (float)dword(p + 16) / 65536.0f : 0 };
        for (int k = 0; k < 15 && p[28 + 32 * (i < 0 ? 0 : i) + k]; k++) one.texture[k] = (char)toupper(p[28 + 32 * (i < 0 ? 0 : i) + k]);
        const int made = one_more(l->m, &one);
        if (made < 0) return -1;
        if (i < 0) l->made[glows] = made;
    }
    return l->made[glows];
}
static int vertices(List *l, const uint8_t *p) {
    OhbModel *m = l->m;
    const int n = dword(p + 8);
    free(l->vertex);
    l->vertices = n, l->vertex = (Vertex *)calloc((size_t)n + 1, sizeof *l->vertex);
    if (!l->vertex || dword(p + 4)) return 0;
    for (int i = 0; i < n; i++) for (int a = 0; a < 3; a++) l->vertex[i].at[a] = dword(p + 12 + 12 * i + 4 * a);
    if (m->point || !n || !(m->point = malloc((size_t)n * sizeof *m->point))) return 1;
    for (int i = 0; i < n; i++) memcpy(m->point[i], l->vertex[i].at, sizeof m->point[i]);
    m->points = n, m->divisor = l->divisor;
    return 1;
}
static int polygon(List *l, const uint8_t *p) {
    const int op = dword(p), k = dword(p + 4), own = op == 14 || op == 24;   /* its corners' places in the texture stand with it */
    const int32_t normal[3] = { dword(p + 8), dword(p + 12), dword(p + 16) };
    Turn t[16];
    if (k > 16) return 0;
    int low = 255, high = 0;
    for (int i = 0; i < l->vertices; i++) low = l->vertex[i].colour < low ? l->vertex[i].colour : low, high = l->vertex[i].colour > high ? l->vertex[i].colour : high;
    for (int i = 0; i < k; i++) {
        const int32_t n = dword(p + 24 + (own ? 12 : 4) * i);
        if (n < 0 || n >= l->vertices) return 0;
        const Vertex *v = &l->vertex[n];
        t[i] = own ? (Turn){ n, dword(p + 28 + 12 * i), dword(p + 32 + 12 * i) } : (Turn){ n, v->u, v->v };
        if (op == 6) t[i].u = high > low ? 0x20000 + (int32_t)((int64_t)0xFC0000 * (v->colour - low) / (high - low)) : 0x800000, t[i].v = 0x800000;
    }
    return face(l->m, l->vertex, l->vertices, normal, t, k, op == 25 ? material(l->m, "", l->dark, l->bright, 0) : op == 6 ? material(l->m, "", low & 255, high, 1) : textured(l, op == 15), l->scale);
}
/* From there to its end. Command 12 goes on with two others: what is in front of a plane, and what is behind it. */
static int commands(List *l, size_t at, int depth) {
    while (at + 4 <= l->size && dword(l->d + at) > 0) {
        const uint8_t *p = l->d + at;
        size_t n = length(p, l->size - at);
        if (!n || ++l->done > MOST) return 0;
        switch (dword(p)) {
        case 2: if (!vertices(l, p)) return 0; break;
        case 4: for (int i = 0, first = dword(p + 4); i < dword(p + 8); i++) if (first + i >= 0 && first + i < l->vertices)
                    l->vertex[first + i].u = dword(p + 12 + 8 * i), l->vertex[first + i].v = dword(p + 16 + 8 * i);
                break;
        case 31: for (int i = 0, first = dword(p + 4); i < dword(p + 8); i++) if (first + i >= 0 && first + i < l->vertices) l->vertex[first + i].colour = dword(p + 12 + 4 * i) & 255;
                break;
        case 10: ramp(dword(p + 4), &l->dark, &l->bright); break;
        case 12: {
            const int32_t front = dword(p + 20), back = dword(p + 24);
            if (depth > 64 || front < 28 || back < 28) return 0;
            return commands(l, at + (size_t)front, depth + 1) && commands(l, at + (size_t)back, depth + 1);
        }
        case 18: if (dword(p + 4) < 8) return 0; n = (size_t)dword(p + 4); break;   /* on from there */
        case 13: case 29: l->texture = p, l->made[0] = l->made[1] = -1; break;
        case 20: if (dword(p + 4) > 0) l->divisor = dword(p + 4), l->scale = 1.0f / (float)l->divisor; break;
        case 6: case 14: case 15: case 24: case 25: if (!polygon(l, p)) return 0; break;
        default: break;
        }
        at += n;
    }
    return 1;
}
static int display_list(OhbModel *m, const uint8_t *d, size_t size) {
    List l = { .m = m, .d = d, .size = size, .made = { -1, -1 }, .bright = 31, .divisor = 65536, .scale = 1.0f / 65536.0f };
    const int ok = commands(&l, 0, 0);
    free(l.vertex);
    m->scale = l.scale;
    return ok && m->corners;
}
static int one_part(OhbModel *m) {
    m->part = (OhbModelPart *)calloc(1, sizeof *m->part);
    if (!m->part) return 0;
    m->parts = 1, m->part[0].corners = m->corners, m->part[0].parent = -1;
    return 1;
}

/* Command 32: how many frames, how long each is, and their models' names. */
static int changing(OhbModel *m, const OhbPod *game, const uint8_t *d, size_t size) {
    if (size < 280) return 0;
    const int frames = dword(d + 8);
    if (frames < 1 || frames > 16) return 0;
    for (int f = 0; f < frames; f++) {
        char name[17] = { 0 };
        size_t n;
        OhbModel one = { 0 };
        memcpy(name, d + 24 + 16 * f, 16);
        uint8_t *b = file(game, name, &n);
        int ok = b && display_list(&one, b, n) && (f == 0 || one.corners == m->corners);
        free(b);
        if (ok && f == 0) {
            *m = one, memset(&one, 0, sizeof one);
            m->shape = malloc((size_t)frames * (size_t)m->corners * sizeof *m->shape);
            ok = m->shape != NULL;
        }
        for (int i = 0; ok && i < m->corners; i++)
            memcpy(m->shape[(size_t)f * (size_t)m->corners + (size_t)i], f ? one.corner[i].at : m->corner[i].at, sizeof *m->shape);
        ohb_model_free(&one);
        if (!ok) return 0;
    }
    m->frames = frames, m->frame_seconds = (float)dword(d + 12) / 65536.0f;
    return 1;
}

/* ---- .TXT: parts that move. A heading stands before everything. */
static int three(OhbLines *l, int32_t (*out)[3], int n) {
    for (int i = 0; i < n; i++) if (ohb_numbers(l, out[i], 3) != 3) return 0;
    return 1;
}
static int text(OhbModel *m, const char *s) {
    OhbLines l = { s };
    int32_t v[4] = { 0 };
    int materials[64], count = 0;
    ohb_line(&l, NULL, 0);
    if (ohb_numbers(&l, v, 2) != 2 || v[0] < 1 || v[0] > 1024) return 0;
    m->frames = v[0], m->frame_seconds = (float)v[1] / 65536.0f;
    ohb_line(&l, NULL, 0);
    if (ohb_numbers(&l, v, 1) != 1 || (count = v[0]) < 0 || count > 64) return 0;
    ohb_line(&l, NULL, 0);
    for (int i = 0; i < count; i++) {
        char name[24];
        ohb_line(&l, name, sizeof name);
        materials[i] = material(m, name, 0, 0, 0);
    }
    ohb_line(&l, NULL, 0);
    if (!three(&l, &m->whole_angle, 1)) return 0;
    ohb_line(&l, NULL, 0);
    if (!three(&l, &m->whole_middle, 1)) return 0;
    ohb_line(&l, NULL, 0);
    if (ohb_numbers(&l, v, 1) != 1 || v[0] <= 0) return 0;
    m->scale = 1.0f / (float)v[0], m->divisor = v[0];
    ohb_line(&l, NULL, 0);
    if (ohb_numbers(&l, v, 1) != 1 || v[0] < 1 || v[0] > 256) return 0;
    const int parts = v[0];
    const size_t all = (size_t)parts * (size_t)m->frames;
    m->part = (OhbModelPart *)calloc((size_t)parts, sizeof *m->part);
    m->angle = calloc(all, sizeof *m->angle), m->middle = calloc(all, sizeof *m->middle);
    if (!m->part || !m->angle || !m->middle) return 0;
    for (int p = 0; p < parts; p++) {
        OhbModelPart *k = &m->part[p];
        int32_t low[3], high[3], pivot[3];
        for (int i = 0; i < 3; i++) ohb_line(&l, NULL, 0);   /* its name with a heading, and one more */
        if (!three(&l, &pivot, 1)) return 0;
        ohb_line(&l, NULL, 0);
        if (!three(&l, m->angle + (size_t)p * (size_t)m->frames, m->frames)) return 0;
        ohb_line(&l, NULL, 0);
        if (!three(&l, m->middle + (size_t)p * (size_t)m->frames, m->frames)) return 0;
        ohb_line(&l, NULL, 0);
        v[2] = 0;
        if (ohb_numbers(&l, v, 3) < 2) return 0;
        k->parent = v[0], k->toughness = v[1], k->leg = v[2] != 0;
        ohb_line(&l, NULL, 0);
        if (!three(&l, &low, 1)) return 0;
        ohb_line(&l, NULL, 0);
        if (!three(&l, &high, 1)) return 0;
        for (int a = 0; a < 3; a++) k->low[a] = (float)low[a] * m->scale, k->high[a] = (float)high[a] * m->scale;
        ohb_line(&l, NULL, 0);
        if (ohb_numbers(&l, v, 2) != 2 || v[0] < 0 || v[0] > MOST || v[1] < 0 || v[1] > MOST) return 0;
        const int vertices = v[0], faces = v[1];
        int32_t (*point)[3] = malloc((size_t)(vertices ? vertices : 1) * sizeof *point);
        Vertex *vertex = (Vertex *)calloc((size_t)vertices + 1, sizeof *vertex);
        ohb_line(&l, NULL, 0);
        int ok = point && vertex && three(&l, point, vertices);
        for (int i = 0; ok && i < vertices; i++) memcpy(vertex[i].at, point[i], sizeof vertex[i].at);
        int32_t (*more)[3] = ok ? realloc(m->point, (size_t)(m->points + vertices + 1) * sizeof *more) : NULL;
        if ((ok = more != NULL)) memcpy(more + m->points, point, (size_t)vertices * sizeof *more), m->point = more, k->first_point = m->points, k->points = vertices, m->points += vertices;
        ohb_line(&l, NULL, 0);
        k->first = m->corners;
        for (int f = 0; ok && f < faces; f++) {          /* a material, then the corners' number, the plane, and three numbers a corner */
            char line[400], *s = line, *end;
            int32_t n[5 + 3 * 4];
            int have = 0;
            if (ohb_numbers(&l, v, 1) != 1) { ok = 0; break; }
            ohb_line(&l, line, sizeof line);
            while (have < 17) {
                n[have] = (int32_t)strtol(s, &end, 10);
                if (end == s) break;
                have++, s = end;
                while (*s == ' ' || *s == ',') s++;
            }
            ok = have >= 5 && n[0] >= 3 && n[0] <= 4 && have >= 5 + 3 * n[0];
            if (!ok) break;
            Turn t[4];
            for (int i = 0; i < n[0]; i++) {
                int32_t *q = n + 5 + 3 * i;              /* the original keeps the edges of the textures away */
                for (int a = 1; a < 3; a++) q[a] = q[a] < 0x50000 ? 0x50000 : q[a] > 0xFA0000 ? 0xFA0000 : q[a];
                t[i] = (Turn){ q[0], q[1], q[2] };
            }
            const int what = v[0] >= 0 && v[0] < count ? materials[v[0]] : material(m, "", 0, 31, 0);
            ok = face(m, vertex, vertices, n + 1, t, n[0], what, m->scale);
        }
        free(point), free(vertex);
        if (!ok) return 0;
        k->corners = m->corners - k->first;
        m->parts = p + 1;
    }
    return m->corners > 0;
}

int ohb_model_load(OhbModel *m, const OhbPod *game, const char *name) {
    size_t size;
    const char *dot = strrchr(name, '.');
    memset(m, 0, sizeof *m);
    uint8_t *d = file(game, name, &size);
    if (!d) return 0;
    int ok;
    m->frames = 1;
    if (dot && toupper((unsigned char)dot[1]) == 'T') ok = text(m, (const char *)d);
    else ok = (size >= 4 && dword(d) == 32 ? changing(m, game, d, size) : display_list(m, d, size)) && one_part(m);
    free(d);
    return ok;
}
void ohb_model_free(OhbModel *m) {
    free(m->corner), free(m->material), free(m->part), free(m->angle), free(m->middle), free(m->shape), free(m->point);
    memset(m, 0, sizeof *m);
}

static OhbPose pose(const int32_t angle[3], const float at[3]) {
    const OhbMatrix a = ohb_axes((uint32_t)angle[0], (uint32_t)angle[1], (uint32_t)angle[2]);
    const OhbVec3 *const row[3] = { &a.x, &a.y, &a.z };
    OhbPose p;
    for (int i = 0; i < 3; i++) {
        p.axis[i][0] = (float)row[i]->x / 65536.0f, p.axis[i][1] = (float)row[i]->y / 65536.0f, p.axis[i][2] = (float)row[i]->z / 65536.0f;
        p.at[i] = at[i];
    }
    return p;
}
static OhbPose within(const OhbPose *outer, const OhbPose *inner) {
    OhbPose p;
    for (int a = 0; a < 3; a++) {
        p.at[a] = outer->at[a];
        for (int k = 0; k < 3; k++) p.at[a] += inner->at[k] * outer->axis[k][a];
        for (int i = 0; i < 3; i++) {
            p.axis[i][a] = 0;
            for (int k = 0; k < 3; k++) p.axis[i][a] += inner->axis[i][k] * outer->axis[k][a];
        }
    }
    return p;
}
OhbPose ohb_model_pose(const OhbModel *m, int part, double seconds) {
    float at[3] = { 0, 0, 0 };
    int32_t turn[3] = { 0, 0, 0 };
    if (!m->angle) return pose(turn, at);
    double when = m->frame_seconds > 0 ? seconds / m->frame_seconds : 0;
    const int now = (int)fmod(floor(when), m->frames), next = (now + 1) % m->frames;
    const float part_of = (float)(when - floor(when));
    const int32_t (*a)[3] = (const int32_t (*)[3])m->angle + (size_t)part * (size_t)m->frames;
    const int32_t (*c)[3] = (const int32_t (*)[3])m->middle + (size_t)part * (size_t)m->frames;
    for (int i = 0; i < 3; i++) {                        /* the shorter way round, as 0x4685D0 */
        turn[i] = a[now][i] + (int32_t)((float)(int16_t)(uint16_t)(a[next][i] - a[now][i]) * part_of);
        at[i] = ((float)c[now][i] + (float)(c[next][i] - c[now][i]) * part_of) * m->scale;
    }
    OhbPose inner = pose(turn, at), outer;
    for (int i = 0; i < 3; i++) at[i] = (float)m->whole_middle[i] * m->scale;
    outer = pose(m->whole_angle, at);
    return within(&outer, &inner);
}
void ohb_model_point(const OhbModel *m, int n, double seconds, int32_t out[3]) {
    out[0] = out[1] = out[2] = 0;
    if (m->angle && n >= 0 && n < m->parts) {
        const OhbPose p = ohb_model_pose(m, n, seconds);
        for (int i = 0; i < 3; i++) out[i] = (int32_t)(p.at[i] * 65536.0f);
    } else if (!m->angle && n >= 0 && n < m->points) for (int i = 0; i < 3; i++) out[i] = (int32_t)((int64_t)m->point[n][i] * 65536 / m->divisor);
}
/* How a part lies in the first frame, in doubles that are cut to floats on the way, and where its middle is (0x467870). */
static void lies(const int32_t angle[3], const int32_t at[3], float row[3][4]) {
    double s[3], c[3];
    for (int i = 0; i < 3; i++) {
        const double turn = (double)(float)angle[i] * 9.58737992401123e-05;
        s[i] = ohb_fsin(turn), c[i] = ohb_fcos(turn), row[i][3] = (float)((double)(float)at[i] * 0.00390625);
    }
    const float ss = (float)(s[2] * s[1]), cc = (float)(c[2] * c[1]), sc = (float)(s[2] * c[1]), cs = (float)(c[2] * s[1]);
    row[0][0] = (float)((double)ss * s[0] + (double)cc), row[0][1] = (float)((double)sc * s[0] - (double)cs), row[0][2] = (float)(s[2] * c[0]);
    row[1][0] = (float)(s[1] * c[0]), row[1][1] = (float)(c[1] * c[0]), row[1][2] = (float)-s[0];
    row[2][0] = (float)((double)cs * s[0] - (double)sc), row[2][1] = (float)(s[0] * (double)cc + (double)ss), row[2][2] = (float)(c[2] * c[0]);
}
/* How all of it lies, 16.16 (0x4681D0). */
static void whole_lies(const int32_t angle[3], int32_t row[3][3]) {
    const OhbSinCos p = ohb_angle((uint32_t)angle[0]), b = ohb_angle((uint32_t)angle[1]), h = ohb_angle((uint32_t)angle[2]);
    const int32_t both = mul16(p.sine, b.sine), one = mul16(b.cosine, p.sine);
    row[0][0] = mul16(h.cosine, b.cosine) + mul16(both, h.sine), row[0][1] = mul16(-h.cosine, b.sine) + mul16(one, h.sine), row[0][2] = mul16(p.cosine, h.sine);
    row[1][0] = mul16(p.cosine, b.sine), row[1][1] = mul16(p.cosine, b.cosine), row[1][2] = -p.sine;
    row[2][0] = mul16(-h.sine, b.cosine) + mul16(both, h.cosine), row[2][1] = mul16(b.sine, h.sine) + mul16(h.cosine, one), row[2][2] = mul16(p.cosine, h.cosine);
}
/* One with parts, in the numbers of its file, which are cut to units last: that much coarser it is, and so is the original (0x46D760). */
static int32_t box_of_parts(const OhbModel *m, int32_t low[3], int32_t high[3], int32_t middle[3], int32_t reach[3]) {
    int32_t whole[3][3], n = 0;
    uint32_t sum[3] = { 0 };
    double far = 0;
    whole_lies(m->whole_angle, whole);
    for (int a = 0; a < 3; a++) low[a] = INT32_MAX, high[a] = INT32_MIN;
    for (int i = 0; i < m->parts; i++) {
        const size_t first = (size_t)i * (size_t)m->frames;
        float row[3][4];
        lies(m->angle[first], m->middle[first], row);
        for (int k = 0; k < m->part[i].points; k++, n++) {
            const int32_t *at = m->point[m->part[i].first_point + k];
            const double x = (double)at[0] * 0.00390625, y = (double)at[1] * 0.00390625, z = (double)at[2] * 0.00390625;
            int32_t p[3];
            for (int a = 0; a < 3; a++) p[a] = ohb_whole((((double)row[a][1] * y + (double)row[a][2] * z) + (double)row[a][0] * x + (double)row[a][3]) * 256.0);
            for (int a = 0; a < 3; a++) {
                const int32_t v = (int32_t)((uint32_t)mul16(p[0], whole[a][0]) + (uint32_t)mul16(p[1], whole[a][1]) + (uint32_t)mul16(p[2], whole[a][2]) + (uint32_t)m->whole_middle[a]);
                if (v < low[a]) low[a] = v;
                if (v > high[a]) high[a] = v;
                sum[a] += (uint32_t)v;
            }
        }
    }
    #define UNITS(v) (int32_t)((int64_t)(v) * 0x10000 / m->divisor)
    for (int a = 0; a < 3 && n; a++) far += (double)high[a] * high[a];
    const int32_t size = UNITS(ohb_whole(sqrt(far)));
    for (int a = 0; a < 3; a++) {
        reach[a] = n ? UNITS(high[a] < 0 ? -(int64_t)high[a] : high[a]) : 0, middle[a] = n ? UNITS((int32_t)sum[a] / n) : 0;
        low[a] = n ? UNITS(low[a]) : 0, high[a] = n ? UNITS(high[a]) : 0;
    }
    #undef UNITS
    return size;
}
int32_t ohb_model_box(const OhbModel *m, int32_t low[3], int32_t high[3], int32_t middle[3], int32_t reach[3]) {
    if (m->angle) return box_of_parts(m, low, high, middle, reach);
    const int32_t scale = 0x7FFFFFFF / (m->divisor ? m->divisor : 65536) * 2;
    double sum = 0;
    for (int a = 0; a < 3; a++) {
        int32_t least = m->points ? INT32_MAX : 0, most = m->points ? INT32_MIN : 0;
        float all = 0;
        for (int i = 0; i < m->points; i++) {
            const int32_t v = m->point[i][a];
            if (v < least) least = v;
            if (v > most) most = v;
            all = (float)((double)v + (double)all);
        }
        low[a] = mul16(least, scale), high[a] = mul16(most, scale), middle[a] = m->points ? mul16((int32_t)(all / (float)m->points), scale) : 0;
        const int32_t up = abs(high[a]), down = abs(low[a]);
        reach[a] = up > down ? up : down;
        sum += (double)reach[a] * reach[a];
    }
    return (int32_t)sqrt(sum);
}
