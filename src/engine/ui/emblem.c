/* emblem.c - see emblem.h */
#include "emblem.h"

#include <stdlib.h>
#include <string.h>

static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

uint32_t *ohb_bmp(const uint8_t *f, size_t size, int *w, int *h) {
    if (size < 54 || f[0] != 'B' || f[1] != 'M') return NULL;
    uint32_t bits = u32(f + 10), head = u32(f + 14), colors = u32(f + 46);
    int32_t wide = (int32_t)u32(f + 18), tall = (int32_t)u32(f + 22);
    int up = tall > 0;                                   /* the bottom row first, as usual */
    if (tall < 0) tall = -tall;
    if (!colors) colors = 256;
    if (head < 40 || (f[28] | f[29] << 8) != 8 || u32(f + 30) || wide < 1 || wide > 4096 || tall < 1 || tall > 4096 || colors > 256) return NULL;
    size_t pitch = ((size_t)wide + 3) & ~(size_t)3, pal = 14 + (size_t)head;
    if (pal + colors * 4 > size || bits > size || pitch * (size_t)tall > size - bits) return NULL;
    uint32_t *out = (uint32_t *)malloc((size_t)wide * (size_t)tall * 4);
    if (!out) return NULL;
    for (int y = 0; y < tall; y++) {
        const uint8_t *row = f + bits + pitch * (size_t)(up ? tall - 1 - y : y);
        for (int x = 0; x < wide; x++) out[(size_t)y * (size_t)wide + (size_t)x] = 0xFF000000u | (row[x] < colors ? u32(f + pal + row[x] * 4u) & 0xFFFFFFu : 0);
    }
    *w = wide, *h = tall;
    return out;
}

static int brightest(uint32_t c) {
    int r = (int)(c >> 16 & 0xFF), g = (int)(c >> 8 & 0xFF), b = (int)(c & 0xFF);
    return r > g ? (r > b ? r : b) : g > b ? g : b;
}
static int plain(uint32_t c) {                           /* without a color */
    int r = (int)(c >> 16 & 0xFF), g = (int)(c >> 8 & 0xFF), b = (int)(c & 0xFF);
    return abs(r - g) < 14 && abs(g - b) < 14;
}
/* Each touching group of pixels with that `want` gets a number of its own in
 * part[], from first on; size[] says how many it has. */
static int number_parts(const uint8_t *is, uint8_t want, int w, int h, int32_t *part, int32_t *size, int32_t *stack, int first) {
    int parts = first;
    for (int at = 0; at < w * h; at++) {
        if (is[at] != want || part[at] >= 0) continue;
        int n = 0;
        stack[n++] = at, part[at] = parts, size[parts] = 0;
        while (n) {
            int p = stack[--n], x = p % w, y = p / w;
            size[parts]++;
            for (int k = 0; k < 4; k++) {
                int nx = x + (k == 0) - (k == 1), ny = y + (k == 2) - (k == 3), q = ny * w + nx;
                if (nx < 0 || ny < 0 || nx >= w || ny >= h || is[q] != want || part[q] >= 0) continue;
                part[q] = parts, stack[n++] = q;
            }
        }
        parts++;
    }
    return parts;
}

uint32_t *ohb_cut_out(const uint32_t *in, int w, int h, int *cw, int *ch) {
    enum { DARK = 22, LEAST = 1500, HOLE = 90, BRIGHT = 96, STAR = 14 };   /* of 255; in pixels */
    size_t n = (size_t)w * (size_t)h;
    uint8_t *lit = (uint8_t *)calloc(n, 1), *gray = (uint8_t *)calloc(n, 1);
    int32_t *part = (int32_t *)malloc(n * 4), *size = (int32_t *)malloc(n * 4), *stack = (int32_t *)malloc(n * 4);
    uint32_t *out = NULL;
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    if (!lit || !gray || !part || !size || !stack) goto end;
    for (size_t i = 0; i < n; i++) lit[i] = brightest(in[i]) > DARK, part[i] = -1;
    (void)number_parts(lit, 1, w, h, part, size, stack, 0);
    for (size_t i = 0; i < n; i++) lit[i] = lit[i] && size[part[i]] >= LEAST;
    for (size_t i = 0; i < n; i++) part[i] = -1;
    (void)number_parts(lit, 0, w, h, part, size, stack, 0);   /* its small dark holes are its own */
    for (size_t i = 0; i < n; i++) if (!lit[i] && size[part[i]] <= HOLE) lit[i] = 1;
    /* Stars that touch it are part of it so far: small, bright, without a
     * color, and at its edge. They go, with the glow around them. */
    for (size_t i = 0; i < n; i++) gray[i] = lit[i] && plain(in[i]) && brightest(in[i]) > BRIGHT, part[i] = -1;
    (void)number_parts(gray, 1, w, h, part, size, stack, 0);
    for (int y = 1; y < h - 1; y++)
        for (int x = 1; x < w - 1; x++) {
            size_t i = (size_t)y * (size_t)w + (size_t)x, up = (size_t)w;
            if (gray[i] && size[part[i]] <= STAR && size[part[i]] > 0 && (!lit[i - 1] || !lit[i + 1] || !lit[i - up] || !lit[i + up] ||
                !lit[i - up - 1] || !lit[i - up + 1] || !lit[i + up - 1] || !lit[i + up + 1])) size[part[i]] = -1;
        }
    for (int y = 1; y < h - 1; y++)
        for (int x = 1; x < w - 1; x++) {
            size_t i = (size_t)y * (size_t)w + (size_t)x;
            if (!gray[i] || size[part[i]] > 0) continue;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    size_t k = (size_t)(y + dy) * (size_t)w + (size_t)(x + dx);
                    if (plain(in[k])) lit[k] = 0;
                }
        }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (lit[(size_t)y * (size_t)w + (size_t)x]) {
                x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1;
                y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
            }
    if (x1 < 0) goto end;
    *cw = x1 - x0 + 5, *ch = y1 - y0 + 5;                /* two pixels of nothing around it */
    out = (uint32_t *)calloc((size_t)*cw * (size_t)*ch, 4);
    if (!out) goto end;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            size_t i = (size_t)y * (size_t)w + (size_t)x;
            if (lit[i]) out[(size_t)(y - y0 + 2) * (size_t)*cw + (size_t)(x - x0 + 2)] = 0xFF000000u | (in[i] & 0xFFFFFFu);
        }
end:
    free(lit), free(gray), free(part), free(size), free(stack);
    return out;
}

/* ---- twice as large ----
 * The pixels between four are filled first, along the diagonal on which the
 * brightness bends least; then those between two, along the row or the column
 * in the same way. */
typedef struct { uint32_t *px; int *lum; int w, h; } Big;
static int at(const Big *b, int x, int y) {
    x = x < 0 ? 0 : x >= b->w ? b->w - 1 : x, y = y < 0 ? 0 : y >= b->h ? b->h - 1 : y;
    return y * b->w + x;
}
static uint32_t between(uint32_t a, uint32_t b) { return (a & b) + (((a ^ b) & 0xFEFEFEFEu) >> 1); }
static int light(uint32_t c) { return (int)(((c >> 16 & 0xFF) * 77 + (c >> 8 & 0xFF) * 150 + (c & 0xFF) * 29) >> 8) + (int)(c >> 24); }
static void fill(Big *b, int x, int y, int ax, int ay, int bx, int by) {
    /* a and b: the steps to the two pairs of known neighbors. The bend along
     * one is looked at beside it, a step of the other away. */
#define L(dx, dy) b->lum[at(b, x + (dx), y + (dy))]
    int here_a = L(ax, ay) + L(-ax, -ay), here_b = L(bx, by) + L(-bx, -by);
    int bend_a = abs(L(ax + 2 * bx, ay + 2 * by) + L(-ax + 2 * bx, -ay + 2 * by) + L(ax - 2 * bx, ay - 2 * by) + L(-ax - 2 * bx, -ay - 2 * by) - 2 * here_a)
               , bend_b = abs(L(bx + 2 * ax, by + 2 * ay) + L(-bx + 2 * ax, -by + 2 * ay) + L(bx - 2 * ax, by - 2 * ay) + L(-bx - 2 * ax, -by - 2 * ay) - 2 * here_b);
    int step_a = abs(L(ax, ay) - L(-ax, -ay)), step_b = abs(L(bx, by) - L(-bx, -by));
#undef L
    uint32_t a = between(b->px[at(b, x + ax, y + ay)], b->px[at(b, x - ax, y - ay)]);
    uint32_t c = between(b->px[at(b, x + bx, y + by)], b->px[at(b, x - bx, y - by)]);
    int cost_a = 2 * step_a + bend_b, cost_b = 2 * step_b + bend_a, sum = cost_a + cost_b;
    uint32_t to = !sum || abs(cost_a - cost_b) * 5 < sum ? between(a, c) : cost_a < cost_b ? a : c;
    int i = y * b->w + x;
    b->px[i] = to, b->lum[i] = light(to);
}
uint32_t *ohb_double(const uint32_t *in, int w, int h) {
    Big b = { NULL, NULL, 2 * w, 2 * h };
    size_t n = (size_t)b.w * (size_t)b.h;
    b.px = (uint32_t *)calloc(n, 4), b.lum = (int *)calloc(n, sizeof(int));
    if (!b.px || !b.lum) { free(b.px), free(b.lum); return NULL; }
    for (int y = 0; y < b.h; y++)
        for (int x = 0; x < b.w; x++) {                  /* the known ones, and a first guess for the rest */
            uint32_t c = in[(size_t)(y / 2) * (size_t)w + (size_t)(x / 2)];
            b.px[(size_t)y * (size_t)b.w + (size_t)x] = c, b.lum[(size_t)y * (size_t)b.w + (size_t)x] = light(c);
        }
    for (int y = 1; y < b.h; y += 2) for (int x = 1; x < b.w; x += 2) fill(&b, x, y, 1, 1, 1, -1);
    for (int y = 0; y < b.h; y++) for (int x = !(y & 1); x < b.w; x += 2) fill(&b, x, y, 1, 0, 0, 1);
    free(b.lum);
    return b.px;
}
