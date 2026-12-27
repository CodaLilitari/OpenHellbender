/* film.c - see film.h */
#include "film.h"

#include <stdlib.h>
#include <string.h>

enum { TRACKS = 7, MOST_BIG = 1 << 18, PRESENT = 0x40000000, PACKED = (int)0x80000000u, BITS_16 = 0x20000000, STEREO = 0x10000000, NOT_OURS = 0x0C000000 };

/* ---- bits, the lowest of each byte first */
typedef struct { const uint8_t *at, *end; uint32_t bits; int has, over; } Bits;
static uint32_t bits(Bits *b, int n) {
    while (b->has < n) {
        if (b->at < b->end) b->bits |= (uint32_t)*b->at++ << b->has;
        else b->over = 1;
        b->has += 8;
    }
    const uint32_t v = b->bits & ((1u << n) - 1);
    b->bits >>= n, b->has -= n;
    return v;
}

/* ---- trees: of bytes, */
typedef struct { int16_t next[511][2]; int nodes; } Small;   /* below 0: ~ a byte */
static int small_node(Small *t, Bits *b, int depth) {    /* what stands for it with its parent */
    if (!bits(b, 1)) return ~(int)bits(b, 8);
    const int k = t->nodes++;
    if (k >= 511 || depth > 255 || b->over) { b->over = 1, t->nodes--; return ~0; }
    const int zero = small_node(t, b, depth + 1), one = small_node(t, b, depth + 1);
    t->next[k][0] = (int16_t)zero, t->next[k][1] = (int16_t)one;
    return k;
}
static int small_tree(Small *t, Bits *b) {               /* its first; ~0 when it is not there */
    t->nodes = 0;
    if (!bits(b, 1)) return ~0;
    const int first = small_node(t, b, 0);
    bits(b, 1);
    return first;
}
static int small(const Small *t, int at, Bits *b) {
    while (at >= 0) at = t->next[at][bits(b, 1)];
    return ~at;
}
/* and of two bytes, three of whose leaves are what came last, the one before that, and the one before that. */
typedef struct { int32_t (*next)[2]; int nodes, first; uint16_t *leaf; int leaves, recent[3]; } Big;
typedef struct { Big *t; Bits *b; Small part[2]; int at[2]; uint16_t mark[3]; } Making;
static int32_t big_node(Making *m, int depth) {          /* ~ a leaf's number, or a node's */
    Big *t = m->t;
    if (!bits(m->b, 1)) {
        const int k = t->leaves++;
        if (k >= MOST_BIG || m->b->over) { m->b->over = 1, t->leaves--; return ~0; }
        const int low = small(&m->part[0], m->at[0], m->b);
        t->leaf[k] = (uint16_t)(low | small(&m->part[1], m->at[1], m->b) << 8);
        for (int i = 0; i < 3; i++) if (t->leaf[k] == m->mark[i]) t->recent[i] = k, i = 3;
        return ~k;
    }
    const int k = t->nodes++;
    if (k >= MOST_BIG || depth > 500 || m->b->over) { m->b->over = 1, t->nodes--; return ~0; }
    const int32_t zero = big_node(m, depth + 1), one = big_node(m, depth + 1);
    t->next[k][0] = zero, t->next[k][1] = one;
    return k;
}
static int big_tree(Big *t, Bits *b) {
    t->next = malloc(MOST_BIG * sizeof *t->next), t->leaf = calloc(MOST_BIG, sizeof *t->leaf);
    t->nodes = t->leaves = 0, t->recent[0] = t->recent[1] = t->recent[2] = -1, t->first = ~0;
    if (!t->next || !t->leaf) return 0;
    if (!bits(b, 1)) { t->leaves = 1; return 1; }        /* nothing of this kind is in the film */
    Making m = { .t = t, .b = b };
    for (int i = 0; i < 2; i++) m.at[i] = small_tree(&m.part[i], b);
    for (int i = 0; i < 3; i++) m.mark[i] = (uint16_t)bits(b, 16);
    t->first = big_node(&m, 0);
    bits(b, 1);
    for (int i = 0; i < 3; i++) if (t->recent[i] < 0 && t->leaves < MOST_BIG) t->recent[i] = t->leaves++;   /* one that no way leads to */
    return !b->over;
}
static void big_begin(Big *t) { for (int i = 0; i < 3; i++) if (t->recent[i] >= 0) t->leaf[t->recent[i]] = 0; }
static uint32_t big(Big *t, Bits *b) {
    int32_t at = t->first;
    while (at >= 0) at = t->next[at][bits(b, 1)];
    const uint16_t v = t->leaf[~at];
    if (t->recent[0] >= 0 && v != t->leaf[t->recent[0]]) {
        t->leaf[t->recent[2]] = t->leaf[t->recent[1]], t->leaf[t->recent[1]] = t->leaf[t->recent[0]], t->leaf[t->recent[0]] = v;
    }
    return v;
}

/* ---- the film */
struct OhbFilm {
    FILE    *file;
    uint8_t *source;                                     /* optional compressed file, never decoded pictures */
    size_t   length, cursor;
    OhbFilmIs is;
    int      at, stored, track, double_rows;             /* the next frame; track: which has the sound */
    long     first;                                      /* where in the file the first one is */
    uint32_t sound_is, *size;                            /* of each frame, and what is in it */
    uint8_t *what, *picture, *chunk;
    Big      map, two, all, kind;                        /* a block's shape in two colors, those two, all of its colors, and what kind it is */
    uint8_t  color[256][3];
    int16_t *sound;
    int      sound_room;
};
static uint32_t dword(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* What has changed of the colors: so many are as they were, or as others were, or one is new, in the 64 steps that a VGA had. */
static void colors(OhbFilm *f, const uint8_t *p, const uint8_t *end) {
    uint8_t was[256][3];
    memcpy(was, f->color, sizeof was);
    for (int i = 0; i < 256 && p < end; ) {
        if (*p & 0x80) i += (*p++ & 0x7F) + 1;
        else if (*p & 0x40) {
            if (p + 2 > end) return;
            for (int n = (*p & 0x3F) + 1, from = p[1]; n > 0 && i < 256 && from < 256; n--) memcpy(f->color[i++], was[from++], 3);
            p += 2;
        } else {
            if (p + 3 > end) return;
            for (int k = 0; k < 3; k++) { const int v = p[k] & 0x3F; f->color[i][k] = (uint8_t)(v << 2 | v >> 4); }
            i++, p += 3;
        }
    }
}
/* Blocks of 4 x 4, in runs of one kind, from the upper left on. */
static void picture(OhbFilm *f, const uint8_t *p, const uint8_t *end) {
    const int w = f->is.w, wide = w / 4, rows = f->double_rows ? 2 : 1, blocks = wide * (f->is.h / rows / 4), down = w * rows;
    Bits b = { p, end, 0, 0, 0 };
    big_begin(&f->map), big_begin(&f->two), big_begin(&f->all), big_begin(&f->kind);
    for (int k = 0; k < blocks && !b.over; ) {
        const uint32_t kind = big(&f->kind, &b), n = kind >> 2 & 63;
        for (int run = n < 59 ? (int)n + 1 : 128 << (n - 59); run > 0 && k < blocks && !b.over; run--, k++) {
            uint8_t *to = f->picture + (k / wide) * 4 * down + k % wide * 4;
            if ((kind & 3) == 0) {
                const uint32_t two = big(&f->two, &b), map = big(&f->map, &b);
                for (int i = 0; i < 16; i++) to[i / 4 * down + i % 4] = (uint8_t)(map >> i & 1 ? two >> 8 : two);
            } else if ((kind & 3) == 1) for (int y = 0; y < 4; y++) {
                const uint32_t right = big(&f->all, &b), left = big(&f->all, &b);
                to[y * down] = (uint8_t)left, to[y * down + 1] = (uint8_t)(left >> 8), to[y * down + 2] = (uint8_t)right, to[y * down + 3] = (uint8_t)(right >> 8);
            } else if ((kind & 3) == 3) for (int y = 0; y < 4; y++) memset(to + y * down, (int)(kind >> 8), 4);
        }
    }
    for (int y = 1; f->double_rows && y < f->is.h; y += 2) memcpy(f->picture + y * w, f->picture + (y - 1) * w, (size_t)w);
}
/* Each sample is the difference from the last, by a tree for each byte of it. How many there are for each channel. */
static int sounds(OhbFilm *f, const uint8_t *p, const uint8_t *end) {
    const int packed = (f->sound_is & (uint32_t)PACKED) != 0;
    int two = (f->sound_is & STEREO) != 0, wide = (f->sound_is & BITS_16) != 0;
    if (end - p < 4) return 0;
    const uint32_t bytes = packed ? dword(p) : (uint32_t)(end - p);
    Bits b = { p + 4, end, 0, 0, 0 };
    if (packed) {
        if (!bits(&b, 1)) return 0;
        two = (int)bits(&b, 1), wide = (int)bits(&b, 1);
    }
    const int channels = two + 1, n = bytes > 1 << 24 ? 0 : (int)(bytes / (uint32_t)(channels * (wide + 1)));
    if (channels != f->is.channels) return 0;
    if (n * channels > f->sound_room) {
        int16_t *more = realloc(f->sound, sizeof *more * (size_t)(n * channels));
        if (!more) return 0;
        f->sound = more, f->sound_room = n * channels;
    }
    if (!packed) {
        for (int i = 0; i < n * channels; i++) f->sound[i] = wide ? (int16_t)(p[2 * i] | p[2 * i + 1] << 8) : (int16_t)((p[i] - 128) * 256);
        return n;
    }
    static Small tree[4];
    int first[4] = { ~0, ~0, ~0, ~0 }, last[2] = { 0, 0 };
    for (int i = 0; i < channels * (wide + 1); i++) first[i] = small_tree(&tree[i], &b);
    for (int c = two; c >= 0; c--) last[c] = wide ? (int)(bits(&b, 8) << 8) : (int)bits(&b, 8), last[c] |= wide ? (int)bits(&b, 8) : 0;
    for (int i = 0; i < n; i++) for (int c = 0; c < channels; c++) {
        if (i && wide) {
            const int low = small(&tree[2 * c], first[2 * c], &b);
            last[c] += low | small(&tree[2 * c + 1], first[2 * c + 1], &b) << 8;
        } else if (i) last[c] += small(&tree[c], first[c], &b);
        f->sound[i * channels + c] = wide ? (int16_t)(uint16_t)last[c] : (int16_t)(((last[c] & 255) - 128) * 256);
        if (b.over) return i;
    }
    return n;
}

OhbFilm *ohb_film_open(const char *path, OhbFilmIs *is) {
    return ohb_film_open_file(fopen(path, "rb"), is);
}
OhbFilm *ohb_film_open_file(FILE *file, OhbFilmIs *is) {
    uint8_t head[104], *trees = NULL, *sizes = NULL;
    if (!file) return NULL;
    OhbFilm *f = calloc(1, sizeof *f);
    if (!f) { fclose(file); return NULL; }
    f->file = file;
    if (fread(head, 1, sizeof head, f->file) != sizeof head || memcmp(head, "SMK2", 4)) goto none;
    const uint32_t w = dword(head + 4), h = dword(head + 8), frames = dword(head + 12), flags = dword(head + 20), packed = dword(head + 52);
    const int32_t lasts = (int32_t)dword(head + 16);
    if (!w || !h || w > 4096 || h > 4096 || w % 4 || !frames || frames > 1000000 || packed > 1 << 25) goto none;
    f->is = (OhbFilmIs){ (int)w, (int)h, (int)frames, lasts > 0 ? lasts / 1e3 : lasts < 0 ? lasts / -1e5 : 0.1, 0, 0 };
    f->stored = (int)(frames + (flags & 1)), f->double_rows = (flags & 6) != 0, f->track = -1;   /* the last one of a film that goes round leads to its first */
    for (int i = 0; i < TRACKS && f->track < 0; i++) {
        const uint32_t sound = dword(head + 72 + 4 * i);
        if (sound & PRESENT && !(sound & NOT_OURS)) f->track = i, f->sound_is = sound, f->is.rate = (int)(sound & 0xFFFFFF), f->is.channels = sound & STEREO ? 2 : 1;
    }
    f->size = malloc((size_t)f->stored * 4), sizes = malloc((size_t)f->stored * 4), f->what = malloc((size_t)f->stored), f->picture = calloc(w, h), trees = malloc(packed + 1);
    if (!f->size || !sizes || !f->what || !f->picture || !trees) goto none;
    if (fread(sizes, 4, (size_t)f->stored, f->file) != (size_t)f->stored || fread(f->what, 1, (size_t)f->stored, f->file) != (size_t)f->stored || fread(trees, 1, packed, f->file) != packed) goto none;
    uint32_t most = 0;
    for (int i = 0; i < f->stored; i++) { f->size[i] = dword(sizes + 4 * i) & ~3u; if (f->size[i] > most) most = f->size[i]; }
    Bits b = { trees, trees + packed, 0, 0, 0 };
    if (most > 1 << 26 || !(f->chunk = malloc(most + 1)) || !big_tree(&f->map, &b) || !big_tree(&f->two, &b) || !big_tree(&f->all, &b) || !big_tree(&f->kind, &b)) goto none;
    free(trees), free(sizes);
    f->first = ftell(f->file);
    if (is) *is = f->is;
    return f;
none:
    free(trees), free(sizes), ohb_film_close(f);
    return NULL;
}
const uint8_t *ohb_film_preload(OhbFilm *f, size_t limit, size_t *bytes) {
    if (!f || !bytes || f->first < 0) return NULL;
    if (!f->source) {
        const long at = ftell(f->file);
        if (at < f->first || fseek(f->file, 0, SEEK_END)) return NULL;
        const long end = ftell(f->file);
        uint8_t *data = end >= at && (uintmax_t)end <= limit ? malloc((size_t)end) : NULL;
        if (!data || fseek(f->file, 0, SEEK_SET) || fread(data, 1, (size_t)end, f->file) != (size_t)end) {
            free(data);
            clearerr(f->file);
            if (fseek(f->file, at, SEEK_SET)) f->at = f->is.frames;
            return NULL;
        }
        f->source = data, f->length = (size_t)end, f->cursor = (size_t)at;
    }
    if (f->length > limit) return NULL;
    *bytes = f->length;
    return f->source;
}

void ohb_film_close(OhbFilm *f) {
    if (!f) return;
    Big *const all[] = { &f->map, &f->two, &f->all, &f->kind };
    for (int i = 0; i < 4; i++) free(all[i]->next), free(all[i]->leaf);
    if (f->file) fclose(f->file);
    free(f->source), free(f->size), free(f->what), free(f->picture), free(f->chunk), free(f->sound), free(f);
}
/* The next frame's parts: its colors, if they are wanted, its sound, and where its picture begins; NULL when there is no more. */
static const uint8_t *parts(OhbFilm *f, int seen, int *samples) {
    if (f->at >= f->is.frames) return NULL;
    const size_t size = f->size[f->at];
    if (f->source) {
        if (size > f->length - f->cursor) return NULL;
        memcpy(f->chunk, f->source + f->cursor, size);
        f->cursor += size;
    } else if (fread(f->chunk, 1, size, f->file) != size) return NULL;
    const uint8_t *p = f->chunk, *const end = p + f->size[f->at];
    const int what = f->what[f->at++];
    *samples = 0;
    if (what & 1 && p < end) {
        const size_t n = (size_t)p[0] * 4;
        if (n > (size_t)(end - p)) return NULL;
        if (seen && n) colors(f, p + 1, p + n);
        p += n;
    }
    for (int i = 0; i < TRACKS; i++) {
        if (!(what >> (i + 1) & 1)) continue;
        const size_t n = end - p < 4 ? 0 : dword(p);
        if (n < 4 || n > (size_t)(end - p)) return NULL;
        if (i == f->track) *samples = sounds(f, p + 4, p + n);
        p += n;
    }
    return p;
}
int ohb_film_next(OhbFilm *f, OhbFilmFrame *out) {
    int samples;
    const uint8_t *p = parts(f, 1, &samples);
    if (!p) return 0;
    if (p < f->chunk + f->size[f->at - 1]) picture(f, p, f->chunk + f->size[f->at - 1]);
    *out = (OhbFilmFrame){ f->picture, f->color, f->sound, samples };
    return 1;
}
static int to_first(OhbFilm *f) {
    if (!f->source) return !fseek(f->file, f->first, SEEK_SET);
    f->cursor = (size_t)f->first;
    return 1;
}
int16_t *ohb_film_sound(OhbFilm *f, int *samples) {
    int16_t *all = NULL;
    int n, have = 0, room = 0;
    *samples = 0;
    if (!f->is.rate || !to_first(f)) return NULL;
    for (f->at = 0; parts(f, 0, &n); have += n) {
        if ((have + n) * f->is.channels > room) {
            int16_t *more = realloc(all, sizeof *all * (size_t)(room = 2 * (have + n) * f->is.channels));
            if (!more) break;
            all = more;
        }
        if (n) memcpy(all + have * f->is.channels, f->sound, sizeof *all * (size_t)(n * f->is.channels));
    }
    f->at = 0, *samples = have;
    if (!to_first(f)) f->at = f->is.frames;
    memset(f->picture, 0, (size_t)f->is.w * (size_t)f->is.h), memset(f->color, 0, sizeof f->color);
    return all;
}
