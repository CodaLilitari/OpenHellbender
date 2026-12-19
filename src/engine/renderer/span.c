/* Perspective-correct indexed spans, software command 37, mode 5. */
#include "span.h"
#include "../math/fixed.h"
#include <string.h>

static uint32_t sar(uint32_t x, unsigned bits) {
    return (x >> 31) ? ~(~x >> bits) : x >> bits;
}

static uint32_t high_product(uint32_t a, uint32_t b) {
    int64_t p = (int64_t)ohb_signed32(a) * ohb_signed32(b);
    return (uint32_t)((uint64_t)p >> 32);
}

static uint32_t reciprocal(const OhbSpanMaterial *m, unsigned divisor) {
    return m->reciprocal ? m->reciprocal[divisor] : UINT32_MAX / divisor;
}

static OhbSpanPoint point(const OhbScanEdge *edge) {
    OhbSpanPoint p = { edge->field[OHB_EDGE_U].value, edge->field[OHB_EDGE_V].value,
                       edge->field[OHB_EDGE_Z].value };
    return p;
}

static OhbSpanUV project(OhbSpanPoint p) {
    OhbSpanUV uv = {0, 0};
    int32_t z = ohb_signed32(p.z);
    /* Match the generated reference on zero depth and quotient overflow. */
    if (z) {
        uv.u = (uint32_t)((int64_t)ohb_signed32(p.u) * 16777216 / z);
        uv.v = (uint32_t)((int64_t)ohb_signed32(p.v) * 16777216 / z);
    }
    return uv;
}

/* Test the entire linear ramp before drawing. A rejected span must leave
 * the destination untouched so the caller can use a different drawer. */
static int valid_ramp(uint32_t first, uint32_t delta, unsigned count, unsigned prefix) {
    int64_t start = ohb_signed32(first);
    int64_t last = start + (int64_t)ohb_signed32(delta) * (count - 1u);
    return start >= -(int64_t)prefix && start < OHB_TABLE_BYTES &&
           last >= -(int64_t)prefix && last < OHB_TABLE_BYTES;
}

static void fill_span(uint8_t *out, unsigned count, unsigned phase, uint32_t pattern) {
    /* rep stosb uses address & 3, even when that doesn't align the dwords. */
    unsigned prefix = count < 3 ? count : phase & 3u;
    unsigned end = count - ((count - prefix) & 3u);
    memset(out, (uint8_t)pattern, prefix);
    for (unsigned i = prefix; i < end; i += 4u) {
        out[i] = (uint8_t)pattern;
        out[i+1] = (uint8_t)(pattern >> 8);
        out[i+2] = (uint8_t)(pattern >> 16);
        out[i+3] = (uint8_t)(pattern >> 24);
    }
    memset(out + end, (uint8_t)pattern, count - end);
}

static void draw_block(uint8_t *out, unsigned count, const OhbSpanMaterial *m,
                       OhbSpanState *s) {
    uint32_t u = sar(s->uv.u, 8), v = sar(s->uv.v, 8);
    uint32_t light = s->light, extra = s->extra;
    const uint8_t *table = s->path == OHB_SPAN_SINGLE ? m->shaded : m->light;
    for (unsigned i = 0; i < count; ++i) {
        unsigned address = (v & 0xff00u) | ((u >> 8) & 255u);
        uint32_t index = (light & ~255u) | m->page[address];
        /* High-product rounding can put samples just below row zero.
         * Add the validated bias in unsigned arithmetic before indexing. */
        uint8_t pixel = table[index + m->prefix];
        if (s->path == OHB_SPAN_DOUBLE) {
            index = (extra & ~255u) | pixel;
            pixel = m->extra[index + m->prefix];
        }
        out[i] = pixel;
        if (count < OHB_SPAN_BLOCK && i + 1u == count) {
            s->last.u = u;
            s->last.v = v;
            s->lookup = index;
            return;
        }
        u += s->duv.u;
        v += s->duv.v;
        light += s->dlight;
        extra += s->dextra;
    }
    s->light = light;
    s->extra = extra;
}

int ohb_draw_span(uint8_t *row, unsigned width, unsigned row_phase,
                  const OhbScanEdge *a, const OhbScanEdge *b,
                  const OhbSpanMaterial *m, OhbSpanState *s) {
    if (a->field[OHB_EDGE_X].value > b->field[OHB_EDGE_X].value) {
        const OhbScanEdge *tmp = a;
        a = b;
        b = tmp;
    }
    unsigned start = a->field[OHB_EDGE_X].value >> 16;
    unsigned end = b->field[OHB_EDGE_X].value >> 16;
    unsigned count = end - start;
    if (end > width || count + 1u >= OHB_RECIPROCALS) return 0;
    memset(s, 0, sizeof *s);
    s->x = start;
    s->count = count;
    if (!count) return 1;
    if (m->prefix > OHB_MAX_PREFIX || (m->prefix & 255u)) return 0;

    uint32_t inv = reciprocal(m, count + 1u);
    s->current = point(a);
    s->right = point(b);
    s->step.u = high_product(s->right.u - s->current.u, inv) << 4;
    s->step.v = high_product(s->right.v - s->current.v, inv) << 4;
    s->step.z = high_product(s->right.z - s->current.z, inv) << 4;
    s->uv = project(s->current);

    uint32_t left = a->field[OHB_EDGE_EXTRA].value, right = b->field[OHB_EDGE_EXTRA].value;
    if (!(left | right)) {
        s->path = OHB_SPAN_SINGLE;
        if (!m->shaded) return 0;
    } else {
        left = sar(left, 4);
        right = sar(right, 4);
        if (left == 0xfffu && right == left) {
            s->path = OHB_SPAN_FILL;
            fill_span(row + start, count, row_phase + start, m->fill);
            return 1;
        }
        s->path = OHB_SPAN_DOUBLE;
        s->extra = left + 256u;
        s->dextra = high_product(right - left, inv);
        if (!m->light || !m->extra || !valid_ramp(s->extra, s->dextra, count, m->prefix)) return 0;
    }
    s->light = sar(a->field[OHB_EDGE_LIGHT].value, 8);
    s->dlight = high_product(sar(b->field[OHB_EDGE_LIGHT].value, 8) - s->light, inv);
    if (!m->page || !valid_ramp(s->light, s->dlight, count, m->prefix)) return 0;

    uint8_t *out = row + start;
    while (count >= OHB_SPAN_BLOCK) {
        s->current.u += s->step.u;
        s->current.v += s->step.v;
        s->current.z += s->step.z;
        s->end_uv = project(s->current);
        s->duv.u = sar(s->end_uv.u - s->uv.u, 12);
        s->duv.v = sar(s->end_uv.v - s->uv.v, 12);
        draw_block(out, OHB_SPAN_BLOCK, m, s);
        s->uv = s->end_uv;
        count -= OHB_SPAN_BLOCK;
        out += OHB_SPAN_BLOCK;
    }
    if (count) {
        /* A short final block uses the actual right edge. Even the one-pixel
         * case computes the increments with the signed multiplier -1. */
        inv = reciprocal(m, count);
        s->end_uv = project(s->right);
        s->duv.u = sar(high_product(s->end_uv.u - s->uv.u, inv), 8);
        s->duv.v = sar(high_product(s->end_uv.v - s->uv.v, inv), 8);
        draw_block(out, count, m, s);
    }
    return 1;
}
