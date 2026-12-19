#include <stddef.h>
#include "scan.h"
#include "../math/fixed.h"

static int32_t shift8(int32_t value) {
    return ohb_signed32(((uint32_t)value >> 8) | (value < 0 ? 0xff000000u : 0u));
}

void ohb_perspective(OhbVertex *vertices, unsigned count, uint32_t *remainder) {
    int32_t nearest = INT32_MAX;
    for (unsigned i = 0; i < count; ++i)
        if (vertices[i].position.z < nearest) nearest = vertices[i].position.z;

    int64_t scale = (int64_t)nearest * 0x1000000;
    for (unsigned i = 0; i < count; ++i) {
        OhbVertex *v = vertices + i;
        int32_t z = v->position.z;
        if (!z) continue;
        for (unsigned j = 0; j < 2; ++j)
            v->attribute[j] = ohb_signed32((uint32_t)((int64_t)v->attribute[j] * nearest / z));
        v->position.z = ohb_signed32((uint32_t)(scale / z));
        if (remainder) *remainder = (uint32_t)(scale % z);
    }
}

void ohb_scan_attribute(OhbVertex *v, unsigned mode, uint32_t depth_bias) {
    int32_t z = v->position.z;
    switch (mode) {
    case OHB_SCAN_DEPTH: {
        int32_t divisor = shift8(z);
        int32_t depth = divisor ? 0x7fffff / divisor : 0x7fffff;
        v->position.z = ohb_signed32(depth_bias + (uint32_t)depth);
        break;
    }
    case OHB_SCAN_RECIPROCAL: {
        int32_t scale = z > 256 ? INT32_MAX / shift8(z) : INT32_MAX;
        for (unsigned j = 0; j < 2; ++j)
            v->attribute[j] = mul16(shift8(v->attribute[j]), scale);
        v->position.z = scale;
        break;
    }
    case OHB_SCAN_SHADE:
    case OHB_SCAN_SHADED_PERSPECTIVE: {
        int32_t c = v->attribute[2];
        if (c < 0) c = 0;
        if (c > 65535) c = 65535;
        v->attribute[2] = 65536 + (65535 - c) * 16;
        break;
    }
    }
}

int32_t ohb_scan_row(uint32_t y) {
    return ohb_signed32((y >> 16) | (y & 0x80000000u ? 0xffff0000u : 0u));
}

static OhbScanField slope(uint32_t start, uint32_t end, int32_t inverse, int32_t fraction) {
    int32_t step = mul16(ohb_signed32(end - start), inverse);
    OhbScanField field = {start + (uint32_t)mul16(step, fraction), (uint32_t)step};
    return field;
}

int ohb_build_edge(OhbScanEdge *edge, const OhbVertex *a, const OhbVertex *b) {
    if (ohb_scan_row(a->screen_y) == ohb_scan_row(b->screen_y)) return 0;
    if (ohb_signed32(a->screen_y) > ohb_signed32(b->screen_y)) {
        const OhbVertex *tmp = a;
        a = b;
        b = tmp;
    }
    edge->first = ohb_scan_row(a->screen_y);
    edge->last = ohb_scan_row(b->screen_y);
    /* Even an edge straddling two rows gets zero slope if shorter than
     * one pixel. The fractional advance is 0xffff - frac, not 1 - frac. */
    uint32_t dy = b->screen_y - a->screen_y;
    int32_t inverse = dy < 65536u ? 0 : (int32_t)(UINT32_MAX / dy);
    int32_t fraction = (int32_t)(~a->screen_y & 65535u);
    edge->field[OHB_EDGE_X] = slope(a->screen_x, b->screen_x, inverse, fraction);
    edge->field[OHB_EDGE_LIGHT] = slope((uint32_t)a->attribute[2], (uint32_t)b->attribute[2], inverse, fraction);
    edge->field[OHB_EDGE_U] = slope((uint32_t)a->attribute[0], (uint32_t)b->attribute[0], inverse, fraction);
    edge->field[OHB_EDGE_V] = slope((uint32_t)a->attribute[1], (uint32_t)b->attribute[1], inverse, fraction);
    edge->field[OHB_EDGE_Z] = slope((uint32_t)a->position.z, (uint32_t)b->position.z, inverse, fraction);
    edge->field[OHB_EDGE_EXTRA] = slope((uint32_t)a->extra, (uint32_t)b->extra, inverse, fraction);
    return 1;
}

void ohb_step_edge(OhbScanEdge *edge) {
    for (unsigned i = 0; i < OHB_EDGE_FIELDS; ++i)
        edge->field[i].value += edge->field[i].step;
}

int ohb_prepare_scan(OhbScanEdge *edges, unsigned capacity, int32_t *first_row,
                     const OhbVertex *vertices, unsigned count, OhbViewport view,
                     unsigned mode, uint32_t depth_bias) {
    if (!first_row || (count && (!edges || !vertices))) return OHB_INVALID_FACE;
    if (count > capacity || count > OHB_CLIP_SLOTS) return OHB_CLIP_OVERFLOW;
    OhbVertex projected[OHB_CLIP_SLOTS];
    for (unsigned i = 0; i < count; ++i) {
        OhbScreen point = ohb_polygon_screen(view, &vertices[i], 0);
        projected[i] = vertices[i];
        projected[i].screen_x = (uint32_t)point.x;
        projected[i].screen_y = (uint32_t)point.y;
    }
    if (mode == OHB_SCAN_PERSPECTIVE || mode == OHB_SCAN_SHADED_PERSPECTIVE)
        ohb_perspective(projected, count, NULL);
    for (unsigned i = 0; i < count; ++i)
        ohb_scan_attribute(&projected[i], mode, depth_bias);

    int n = 0;
    for (unsigned i = 0; i < count; ++i) {
        unsigned next = i + 1 == count ? 0 : i + 1;
        if (ohb_build_edge(&edges[n], &projected[i], &projected[next])) {
            if (edges[n].first < *first_row) *first_row = edges[n].first;
            ++n;
        }
    }
    return n;
}

int ohb_scan_pair(OhbScanEdge *edges, unsigned count, int32_t row, unsigned pair[2]) {
    for (unsigned side = 0; side < 2; ++side) {
        unsigned k = pair[side];
        if (k < count) {
            if (edges[k].last > row) continue;
            edges[k].first = -1;
        }
        for (k = 0; k < count; ++k)
            if (edges[k].first == row && k != pair[1 - side]) break;
        pair[side] = k;
        if (k == count) return 0;
    }
    return 1;
}
