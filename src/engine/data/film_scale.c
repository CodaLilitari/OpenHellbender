/* film_scale.c - see film_scale.h. Live enhancement and source overlays during pack playback. */
#include "film_scale.h"

#include <stdlib.h>

static int small(int a, int b) { return a < b ? a : b; }
static int large(int a, int b) { return a > b ? a : b; }
static int channel(uint32_t c, int shift) { return (c >> shift) & 255; }

void ohb_film_rgb(uint32_t *rgb, const OhbFilmFrame *frame) {
    uint32_t colors[256];
    for (int k = 0; k < 256; k++) {
        const uint8_t *c = frame->color[k];
        colors[k] = 0xff000000u | (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2];
    }
    for (int i = 0; i < FILM_PIXELS; i++) rgb[i] = colors[frame->picture[i]];
}

/* Smooth small steps of the palette, especially alternating dots of two
 * colours. A large change in ANY channel stops the filter. A point brighter
 * than everything around it (a star, a light on a ship) keeps its centre. */
void ohb_film_clean(uint32_t *clean, const uint32_t *rgb, int briefing) {
    static const int offset[] = { -1, 1, -FILM_W, FILM_W, -FILM_W-1, -FILM_W+1,
                                  FILM_W-1, FILM_W+1, -2, 2, -2*FILM_W, 2*FILM_W };
    for (int y = 0; y < FILM_H; y++) for (int x = 0; x < FILM_W; x++) {
        const int i = y * FILM_W + x;
        const uint32_t p = rgb[i];
        if (x < 2 || y < 2 || x >= FILM_W-2 || y >= FILM_H-2 || (briefing && (x >= 242 || y >= 162))) {
            clean[i] = p;
            continue;
        }
        const int r = channel(p, 16), g = channel(p, 8), b = channel(p, 0);
        int rr = 0, gg = 0, bb = 0, weight = 56, brightest = 0, along_x = 0, along_y = 0;
        for (int k = 0; k < 12; k++) {
            const uint32_t q = rgb[i + offset[k]];
            const int qr = channel(q, 16), qg = channel(q, 8), qb = channel(q, 0);
            const int d = large(abs(qr-r), large(abs(qg-g), abs(qb-b)));
            if (k < 2) along_x = large(along_x, d);
            else if (k < 4) along_y = large(along_y, d);
            if (k < 8) brightest = large(brightest, qr + 2*qg + qb);
            if (d >= 26) continue;
            const int w = small(16, 26-d) * (k < 4 ? 3 : k < 8 ? 2 : 1);
            rr += w * (qr-r), gg += w * (qg-g), bb += w * (qb-b), weight += w;
        }
        if (r + 2*g + b > brightest + 36) { clean[i] = p; continue; }
        /* Keep fine straight panel lines. Repeated dither has comparable
         * variation on both axes, unlike a light seam along a dark hull. */
        const int line = large(0, 4-small(along_x, along_y));
        weight += 18 * line * small(12, large(along_x, along_y));
        rr = (rr + r*weight + weight/2) / weight;
        gg = (gg + g*weight + weight/2) / weight;
        bb = (bb + b*weight + weight/2) / weight;
        clean[i] = 0xff000000u | (uint32_t)rr << 16 | (uint32_t)gg << 8 | (uint32_t)bb;
    }
}

static int distance(uint32_t p, uint32_t q) {
    return abs(channel(p,16) - channel(q,16)) + 2*abs(channel(p,8) - channel(q,8)) + abs(channel(p,0) - channel(q,0));
}

/* Which diagonal continues beyond this square? Use four neighbouring
 * comparisons as well as the central one: a single bright point has no
 * preferred direction. The answer is signed, in sixteenths. */
static int direction(const uint32_t c[4][4]) {
    int a = 2*distance(c[1][1],c[2][2]), b = 2*distance(c[1][2],c[2][1]);
    a += distance(c[0][1], c[1][2]) + distance(c[2][1], c[3][2])
       + distance(c[1][0], c[2][1]) + distance(c[1][2], c[2][3]);
    b += distance(c[0][2], c[1][1]) + distance(c[2][2], c[3][1])
       + distance(c[1][1], c[2][0]) + distance(c[1][3], c[2][2]);
    const int strength = small(16, large(0, 28*abs(a-b)/(a+b+80)-5));
    return a <= b ? strength : -strength;
}

/* The credits are in cyan. Preserve even partially lit letters over
 * stars and the two logos, without trying to recognise any words. */
static int ink(uint32_t p) {
    return small(channel(p, 8), channel(p, 0)) > channel(p, 16) + 8;
}

/* Use the diagram's border and companion inks where available. For
 * unframed labels, look for short strokes across several rows. Work
 * from this frame alone, so a seek and continuous playback agree. */
static int labels(uint8_t mark[256], const OhbFilmFrame *f) {
    int count[256] = {0}, runs[256] = {0}, rows[256] = {0};
    for (int y = 0; y < FILM_H; y++) {
        const uint8_t *line = f->picture + y*FILM_W;
        int strokes[256] = {0};
        for (int x = 0; x < FILM_W;) {
            int start = x, i = line[x++];
            while (x < FILM_W && line[x] == i) x++;
            count[i] += x-start;
            if (!start || x == FILM_W || x-start > 3) continue;
            const uint8_t *color = f->color[i];
            int r = color[0];
            if (r < 64 || r + 8 < color[1] || r + 8 < color[2]) continue;
            if (r - f->color[line[start-1]][0] < 42 || r - f->color[line[x]][0] < 42) continue;
            runs[i]++;
            if (++strokes[i] == 6) rows[i]++;
        }
    }
    /* The edge on a diagram is already there before the first letter
     * appears. Follow its ink from the start. Waiting for enough strokes
     * to appear would also change the outline halfway through a caption. */
    int edge = -1;
    for (int y = 0; y < 6; y++) {
        const uint8_t *line = f->picture + y*FILM_W;
        const int i = line[10];
        if (count[i] > FILM_PIXELS / 3 || (f->color[i][0] < 112 && f->color[i][1] < 112)) continue;
        int across = 0;
        for (int x = 0; x < FILM_W; x++) across += line[x] == i;
        if (across >= 192) { edge = i; break; }
    }
    int any = 0;
    for (int i = 0; i < 256; i++) {
        if (edge >= 0) {
            /* A second ink for warnings, diagrams and call signs. Avoid
             * picking up the moving copper pod or flames behind a label. */
            const uint8_t *c = f->color[i];
            const int red = c[0] >= 128 && c[1] <= 32 && c[2] <= 32;
            const int white = c[0] >= 230 && c[1] >= 224 && c[2] >= 188;
            const int gold = f->color[edge][1] > f->color[edge][0] + 64 &&
                             c[0] >= 192 && c[1] >= 176 && c[2] <= 160;
            const int amber = c[0] > 192 && c[1] > 80 && c[1] < 148 && c[2] < 32 &&
                              runs[i] >= 12 && 4*runs[i] >= count[i];
            mark[i] = (uint8_t)(i == edge || red || white || gold || amber);
        } else {
            mark[i] = (uint8_t)(rows[i] >= 3 && count[i] < 15000 && 50*runs[i] >= count[i]);
        }
        any |= mark[i];
    }
    return any;
}

/* Centres at 1, 3, 5 and 7 eighths. Cubic interpolation with a little
 * headroom, bounded by the four nearest colours. Pull towards triangles
 * along well-supported edges. The difference from bilinear interpolation
 * is a tent times the mixed difference of the four corner values. */
void ohb_film_scale(uint32_t *wide, const uint32_t *rgb, OhbFilmArea area, const OhbFilmFrame *frame) {
    uint8_t mark[256];
    if (area == OHB_FILM_LABELS && (!frame || !labels(mark, frame))) return;
    static const int weight[4][4] = {
        { -69, 990, 113, -10 }, { -105, 763, 429, -63 },
        { -63, 429, 763, -105 }, { -10, 113, 990, -69 }
    };
    static const int tent[4][4] = {
        {7,5,3,1}, {5,15,9,3}, {3,9,15,5}, {1,3,5,7}
    };
    for (int y = -1; y < FILM_H; y++) for (int x = -1; x < FILM_W; x++) {
        /* The inset ends at the inside edge of its red border. The
         * four-tap footprint here is entirely outside the noise filter. */
        if (area == OHB_FILM_PANEL && x < 243 && y < 163) continue;
        if (area == OHB_FILM_LABELS) {
            const uint8_t *a = frame->picture + FILM_W*large(0, y);
            const uint8_t *b = frame->picture + FILM_W*small(FILM_H-1, y+1);
            const int i = large(0, x), k = small(FILM_W-1, x+1);
            if (!mark[a[i]] && !mark[a[k]] && !mark[b[i]] && !mark[b[k]]) continue;
        }
        /* Each output channel is bounded by the four central values.
         * A constant square can be copied even across a sharp edge. */
        if (x >= 0 && x+1 < FILM_W && y >= 0 && y+1 < FILM_H) {
            const uint32_t *p = rgb + y*FILM_W+x;
            if (p[0] == p[1] && p[0] == p[FILM_W] && p[0] == p[FILM_W+1]) {
                if (area != OHB_FILM_NAMES || ink(p[0])) {
                    for (int j = 0; j < 4; j++) {
                        uint32_t *to = wide + (4*y+2+j)*FILM_HD_W + 4*x+2;
                        to[0] = to[1] = to[2] = to[3] = 0xff000000u | p[0];
                    }
                }
                continue;
            }
        }
        uint32_t c[4][4], pixel[4][4];
        for (int j = 0; j < 4; j++) {
            const uint32_t *line = rgb + FILM_W*large(0, small(y+j-1, FILM_H-1));
            for (int k = 0; k < 4; k++) {
                c[j][k] = line[large(0, small(x+k-1, FILM_W-1))];
                pixel[j][k] = 0xff;
            }
        }
        if (area == OHB_FILM_NAMES && !ink(c[1][1]) && !ink(c[1][2]) && !ink(c[2][1]) && !ink(c[2][2])) continue;
        const int dir = direction(c);
        /* A slightly steeper transition on strong edges only. Use one
         * strength for all three channels and leave gradients alone. */
        const int contrast = large(distance(c[1][1],c[2][2]), distance(c[1][2],c[2][1]));
        const int steep = small(16, large(0, contrast-52)/8);
        for (int shift = 16; shift >= 0; shift -= 8) {
            const int a = channel(c[1][1], shift), b = channel(c[1][2], shift);
            const int d = channel(c[2][1], shift), e = channel(c[2][2], shift);
            const int lo = small(small(a,b), small(d,e)), hi = large(large(a,b), large(d,e));
            if (lo == hi) {
                for (int j = 0; j < 4; j++) for (int k = 0; k < 4; k++)
                    pixel[j][k] = pixel[j][k] << 8 | (uint32_t)lo;
                continue;
            }
            const int along = dir * (a - b - d + e);
            int row[4][4];
            for (int j = 0; j < 4; j++) for (int k = 0; k < 4; k++)
                row[j][k] = weight[k][0] * channel(c[j][0],shift) + weight[k][1] * channel(c[j][1],shift)
                          + weight[k][2] * channel(c[j][2],shift) + weight[k][3] * channel(c[j][3],shift);
            for (int j = 0; j < 4; j++) for (int k = 0; k < 4; k++) {
                int v = weight[j][0]*row[0][k] + weight[j][1]*row[1][k]
                            + weight[j][2]*row[2][k] + weight[j][3]*row[3][k]
                            + along * tent[j][dir >= 0 ? k : 3-k] * 1024;
                v += (v - ((hi+lo)<<19)) / 64 * steep;
                pixel[j][k] = pixel[j][k] << 8 | (uint32_t)large(lo, small(hi, (v + (1<<19)) >> 20));
            }
        }
        for (int j = 0; j < 4; j++) {
            const int dy = 4*y+2+j;
            if (dy < 0 || dy >= FILM_HD_H) continue;
            for (int k = 0; k < 4; k++) {
                const int dx = 4*x+2+k;
                if (dx >= 0 && dx < FILM_HD_W) wide[dy*FILM_HD_W+dx] = pixel[j][k];
            }
        }
    }
}
