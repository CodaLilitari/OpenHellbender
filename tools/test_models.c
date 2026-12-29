/*
 * test_models.c - models of our own making through the engine's reader of the
 * original's display lists (src/engine/data/model.c): faces with a texture in
 * the light, a picture that changes and glows, a face with colours of the
 * palette, lists that part at a plane and jump. And how big one is that is put
 * together from parts. No game files.
 */
#undef NDEBUG                                            /* a release build must not leave the tests out */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L                          /* mkstemp */
#endif
#include "model.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int32_t v[256]; int n; } List;
static void put(List *l, int n, const int32_t *v) { memcpy(l->v + l->n, v, (size_t)n * 4), l->n += n; }
#define PUT(l, ...) put(l, (int)(sizeof((int32_t[]){ __VA_ARGS__ }) / 4), (int32_t[]){ __VA_ARGS__ })
static void name(List *l, const char *s, int room) { memset(l->v + l->n, 0, (size_t)room), strcpy((char *)(l->v + l->n), s), l->n += room / 4; }
static void square(List *l) { PUT(l, 20, 0x4000, 2, 0, 4, -0x4000, 0x4000, 0, 0x4000, 0x4000, 0, 0x4000, -0x4000, 0, -0x4000, -0x4000, 0); }   /* a unit to either side */
enum { ONE = 0x10000, L = 0x40000, H = 0xFC0000 };

/* An archive with one file in it. */
static OhbModel load(const char *file, const List *l) {
    char path[] = "/tmp/ohb-model-XXXXXX";
#ifdef _WIN32
    strcpy(path, "ohb-model.pod");
    FILE *f = fopen(path, "wb");
#else
    FILE *f = fdopen(mkstemp(path), "wb");
#endif
    const uint32_t count = 1, size = (uint32_t)l->n * 4, at = 4 + 80 + 40;
    char comment[80] = "made up", entry[32] = "MODELS\\";
    strcat(entry, file);
    assert(f);
    fwrite(&count, 4, 1, f), fwrite(comment, 80, 1, f), fwrite(entry, 32, 1, f), fwrite(&size, 4, 1, f), fwrite(&at, 4, 1, f), fwrite(l->v, 4, (size_t)l->n, f);
    assert(!fclose(f));
    OhbPod pod;
    OhbModel m;
    assert(ohb_pod_open(&pod, path));
    if (!ohb_model_load(&m, &pod, file)) ohb_model_free(&m), m.corners = 0;
    ohb_pod_close(&pod), remove(path);
    return m;
}

static void in_the_light(void) {
    List l = { .n = 0 };
    square(&l);
    PUT(&l, 13, 0), name(&l, "wall.raw", 16);
    PUT(&l, 24, 4, 0, 0, -ONE, 0, 0, 0, 0, 1, 0x800000, 0, 2, 0x800000, 0x800000, 3, 0, 0x800000);
    PUT(&l, 10, 5, 25, 3, 0, 0, -ONE, 0, 0, 1, 2, 0);
    OhbModel m = load("A.BIN", &l);
    int32_t low[3], high[3], middle[3], reach[3];
    assert(m.corners == 9 && m.materials == 2 && m.points == 4);
    assert(!strcmp(m.material[0].texture, "WALL.RAW") && !m.material[0].glows && !m.material[0].pictures);
    assert(!m.material[1].texture[0] && m.material[1].dark == 128 && m.material[1].bright == 143);   /* the fifth ramp */
    for (int i = 0; i < 6; i++) assert(m.corner[i].normal[2] < -32000 && fabsf(fabsf(m.corner[i].at[0]) - 1) < 1e-6f && m.corner[i].u <= 0.5f && m.corner[i].material == 0);
    assert(ohb_model_box(&m, low, high, middle, reach) > ONE && abs(high[0] - ONE) < 16 && abs(low[1] + ONE) < 16);
    ohb_model_free(&m);
}
static void changes(void) {                              /* as what one picks up, and most shots */
    List l = { .n = 0 };
    square(&l);
    PUT(&l, 4, 0, 4, L, L, H, L, H, H, L, H);
    PUT(&l, 29, 0, 3, 0, 0x4000, 0, 0);
    for (int i = 0; i < 3; i++) name(&l, (const char *[]){ "can0.raw", "can1.raw", "can2.raw" }[i], 32);
    PUT(&l, 15, 4, 0, 0, -ONE, 0, 0, 1, 2, 3, 15, 4, 0, 0, ONE, 0, 3, 2, 1, 0, 0);
    OhbModel m = load("B.BIN", &l);
    assert(m.corners == 12 && m.materials == 4);
    assert(m.material[0].pictures == 3 && m.material[0].glows && m.material[0].seconds == 0.25f && !strcmp(m.material[0].texture, "CAN0.RAW"));
    for (int i = 1; i < 4; i++) assert(m.material[i].texture[3] == '0' + i - 1 && !m.material[i].pictures && m.material[i].glows);
    for (int i = 0; i < 12; i++) {
        const float u = m.corner[i].at[0] < 0 ? L / 16777216.0f : H / 16777216.0f, v = m.corner[i].at[1] > 0 ? L / 16777216.0f : H / 16777216.0f;
        assert(m.corner[i].u == u && m.corner[i].v == v && !m.corner[i].material);
    }
    ohb_model_free(&m);
}
static void colours(void) {                              /* as a laser's */
    List l = { .n = 0 };
    square(&l);
    PUT(&l, 31, 0, 4, 0xDF, 0xDF, 0xD5, 0xD5, 6, 4, 0, 0, -ONE, 0, 0, 1, 2, 3, 0);
    OhbModel m = load("C.BIN", &l);
    assert(m.corners == 6 && m.materials == 1 && m.material[0].dark == 0xD5 && m.material[0].bright == 0xDF && m.material[0].glows);
    for (int i = 0; i < 6; i++) assert(m.corner[i].at[1] > 0 ? m.corner[i].u > 0.99f && m.corner[i].u < 1 : m.corner[i].u > 0 && m.corner[i].u < 0.01f);
    ohb_model_free(&m);
}
static void parts(void) {
    List l = { .n = 0 };
    square(&l);
    PUT(&l, 13, 0), name(&l, "a.raw", 16);
    const int plane = l.n;
    PUT(&l, 12, 0, 0, ONE, 0, 28 + 48, 28);              /* what is behind it stands right after this, and what is in front of it after that */
    PUT(&l, 15, 4, 0, 0, -ONE, 0, 0, 1, 2, 3, 18, 48);   /* ... from where a jump goes over the other one, to the end */
    PUT(&l, 15, 4, 0, 0, ONE, 0, 3, 2, 1, 0);
    PUT(&l, 0);
    OhbModel m = load("D.BIN", &l);
    assert(m.corners == 12 && m.materials == 1);
    ohb_model_free(&m);
    l.v[plane + 6] = 0;                                  /* a list that would go on with itself */
    m = load("E.BIN", &l);
    assert(!m.corners);
    ohb_model_free(&m);
}

/* Two parts, one of them turned by an eighth, and the whole of it by a quarter. The original reckons in the numbers of the file, an 8192nd
 * of a unit here, and cuts what is left over: 707 of them to a side, where 707.8 are right. */
static void put_together(void) {
    static const char text[] = "x\n1, 65536\nx\n1\nx\nwall.raw\nx\n0, 0, 16384\nx\n10, 20, 30\nx\n8192\nx\n2\n"
        "x\nx\nx\n0, 0, 0\nx\n0, 0, 8192\nx\n0, 0, 0\nx\n-1, 100, 0\nx\n-1, -1, -1\nx\n1, 1, 1\nx\n3, 1\nx\n1001, 0, 0\n0, 300, 0\n-1001, 0, 0\nx\n0\n"
        "3, 0, 0, 65536, 0, 0, 0, 0, 1, 0, 0, 2, 0, 0\n"
        "x\nx\nx\n0, 0, 0\nx\n0, 0, 0\nx\n5, -400, 7\nx\n0, 100, 0\nx\n-1, -1, -1\nx\n1, 1, 1\nx\n3, 1\nx\n0, 0, 0\n0, 1, 0\n1, 0, 0\nx\n0\n"
        "3, 0, 0, 65536, 0, 0, 0, 0, 1, 0, 0, 2, 0, 0\n";
    List l = { .n = 0 };
    int32_t low[3], high[3], middle[3], reach[3];
    name(&l, text, (int)(sizeof text + 3) / 4 * 4);
    OhbModel m = load("F.TXT", &l);
    assert(m.parts == 2 && m.points == 6 && m.angle);
    const int32_t size = ohb_model_box(&m, low, high, middle, reach);
    /* 707 to each side and as much ahead, and the whole's own place added; the other part is the lowest. */
    static const int32_t box[4][3] = { { -697, -380, -677 }, { 717, 320, 737 }, { 13, -129, 27 }, { 717, 320, 737 } };
    for (int a = 0; a < 3; a++) assert(low[a] == box[0][a] * 8 && high[a] == box[1][a] * 8 && middle[a] == box[2][a] * 8 && reach[a] == box[3][a] * 8);
    assert(size == 1076 * 8);
    ohb_model_free(&m);
}

int main(void) {
    in_the_light(), changes(), colours(), parts(), put_together();
    puts("models: ok");
    return 0;
}
