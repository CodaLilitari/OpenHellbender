/* Hand-computed, asset-free indexed spans. Also built by GEOMETRY_ONLY. */
#include <stdio.h>
#include <string.h>
#include "../src/engine/renderer/span.h"

#define CHECK(e) do { if (!(e)) { \
    fprintf(stderr, "test_span:%d: %s\n", __LINE__, #e); return 1; \
} } while (0)

static uint8_t page[OHB_PAGE_BYTES], shaded[OHB_TABLE_BYTES];
static uint8_t light[OHB_TABLE_BYTES], extra[OHB_TABLE_BYTES];
static const OhbSpanMaterial material = { page, shaded, light, extra, NULL, 0x44332211u, 0 };

static OhbScanEdge edge(unsigned x, uint32_t u, uint32_t v) {
    OhbScanEdge e = {0};
    e.field[OHB_EDGE_X].value = x << 16;
    e.field[OHB_EDGE_LIGHT].value = 2u << 16;
    e.field[OHB_EDGE_U].value = u;
    e.field[OHB_EDGE_V].value = v;
    e.field[OHB_EDGE_Z].value = 1u << 24;
    return e;
}

static int indexed(void) {
    uint8_t row[24];
    OhbSpanState s;
    OhbScanEdge a = edge(2, 0xffff0000u, 2u << 16), b = edge(5, 0x20001u, 2u << 16);
    page[0x2ff] = 7;
    page[0x200] = 8;
    page[0x201] = 9;
    for (unsigned i = 7; i <= 9; ++i) {
        shaded[0x200 + i] = (uint8_t)(10 + i);
        light[0x200 + i] = (uint8_t)(20 + i);
        extra[20 + i] = (uint8_t)(30 + i);
        extra[0x100 + 20 + i] = (uint8_t)(40 + i);
    }
    memset(row, 99, sizeof row);
    CHECK(ohb_draw_span(row, sizeof row, 0, &b, &a, &material, &s));
    CHECK(s.path == OHB_SPAN_SINGLE && s.x == 2 && s.count == 3);
    CHECK(row[1] == 99 && row[2] == 17 && row[3] == 18 && row[4] == 19 && row[5] == 99);
    CHECK(s.duv.u == 256 && s.last.u == 256 && s.lookup == 0x209);
    a.field[OHB_EDGE_EXTRA].value = b.field[OHB_EDGE_EXTRA].value = UINT32_MAX;
    CHECK(ohb_draw_span(row, sizeof row, 0, &a, &b, &material, &s));
    CHECK(s.path == OHB_SPAN_DOUBLE && s.extra == 255u && s.lookup == 29);
    CHECK(row[2] == 37 && row[3] == 38 && row[4] == 39);
    a.field[OHB_EDGE_EXTRA].value = b.field[OHB_EDGE_EXTRA].value = 1;
    CHECK(ohb_draw_span(row, sizeof row, 0, &a, &b, &material, &s));
    CHECK(s.path == OHB_SPAN_DOUBLE && row[2] == 47 && row[3] == 48 && row[4] == 49);
    return 0;
}

static int blocks(void) {
    OhbSpanState s;
    uint8_t row[40];
    OhbScanEdge a = edge(0, 0, 0);
    for (unsigned i = 0; i < sizeof row; ++i) {
        page[i] = (uint8_t)i;
        shaded[0x200 + i] = (uint8_t)(100 + i);
    }
    for (unsigned n = 16; n <= 33; ++n) {
        /* +1 compensates for truncating the reciprocal. The full block
         * advances exactly 16 texels. The tail starts at its endpoint. */
        OhbScanEdge b = edge(n, ((n + 1) << 16) + 1, 0);
        memset(row, 0, sizeof row);
        CHECK(ohb_draw_span(row, sizeof row, 0, &a, &b, &material, &s));
        CHECK(s.step.u == 16u << 16 && s.uv.u == (n & ~15u) << 16);
        for (unsigned i = 0; i < n; ++i) CHECK(row[i] == 100u + i);
        CHECK(!row[n]);
        if (n % 16 == 1) CHECK(s.duv.u == UINT32_MAX);
    }
    /* Z changes across the block. Projection halves the final U. */
    OhbScanEdge b = edge(16, (34u << 16) + 1, 0);
    b.field[OHB_EDGE_Z].value += (17u << 20) + 1;
    CHECK(ohb_draw_span(row, sizeof row, 0, &a, &b, &material, &s));
    CHECK(s.current.z == 2u << 24 && s.current.u == 32u << 16 && s.uv.u == 16u << 16);
    for (unsigned i = 0; i < 16; ++i) CHECK(row[i] == 100u + i);
    return 0;
}

static int fill(void) {
    OhbSpanState s;
    OhbScanEdge a = edge(1, 0, 0), b = edge(11, 0, 0);
    a.field[OHB_EDGE_EXTRA].value = 0xfff1;
    b.field[OHB_EDGE_EXTRA].value = 0xffff;
    uint8_t row[12] = {0};
    const uint8_t expected[] = {0, 17, 17, 34, 51, 68, 17, 34, 51, 68, 17, 0};
    CHECK(ohb_draw_span(row, sizeof row, 0, &a, &b, &material, &s));
    CHECK(s.path == OHB_SPAN_FILL && !memcmp(expected, row, sizeof row));
    memset(row, 0, sizeof row);
    b.field[OHB_EDGE_X].value = 3u << 16;
    CHECK(ohb_draw_span(row, sizeof row, 2, &a, &b, &material, &s));
    CHECK(!row[0] && row[1] == 17 && row[2] == 17 && !row[3]);
    return 0;
}

/* Flight, frame 578 after a held right turn and fire. Two source light
 * words differ by one after shifting. Delta -1 reaches -22 by the end. */
static int undershoot(void) {
    OhbSpanState s;
    OhbScanEdge a = edge(40, 0, 0), b = edge(319, 0, 0);
    a.field[OHB_EDGE_LIGHT].value = 0x1001e;
    b.field[OHB_EDGE_LIGHT].value = 0xfffa;
    uint8_t row[320] = {0}, table[OHB_TABLE_BYTES + 256] = {0};
    OhbSpanMaterial m = material;
    m.shaded = table;
    page[0] = 42;
    table[42] = 71;
    table[256 + 42] = 72;
    table[512 + 42] = 73;
    CHECK(!ohb_draw_span(row, sizeof row, 0, &a, &b, &m, &s));
    m.prefix = 255;
    CHECK(!ohb_draw_span(row, sizeof row, 0, &a, &b, &m, &s));
    m.prefix = 256;
    CHECK(ohb_draw_span(row, sizeof row, 0, &a, &b, &m, &s));
    CHECK(s.dlight == UINT32_MAX && s.lookup == 0xffffff2au);
    CHECK(row[40] == 73 && row[41] == 72 && row[296] == 72);
    for (unsigned i = 297; i < 319; ++i) CHECK(row[i] == 71);
    CHECK(!row[39] && !row[319]);
    return 0;
}

static int bounds(void) {
    OhbSpanState s;
    uint8_t row[1024] = {0}, clean[1024] = {0};
    OhbScanEdge a = edge(0, 0, 0), b = edge(1023, 0, 0);
    CHECK(!ohb_draw_span(row, sizeof row, 0, &a, &b, &material, &s));
    b.field[OHB_EDGE_X].value = 0xffff;
    CHECK(ohb_draw_span(row, 0, 0, &a, &b, &material, &s));
    CHECK(s.path == OHB_SPAN_EMPTY && !s.count);
    b.field[OHB_EDGE_X].value = 20u << 16;
    CHECK(!ohb_draw_span(row, 19, 0, &a, &b, &material, &s));
    /* A rounded negative delta can take the final sample below row zero. */
    a.field[OHB_EDGE_LIGHT].value = 1u << 8;
    b.field[OHB_EDGE_LIGHT].value = 0;
    CHECK(!ohb_draw_span(row, sizeof row, 0, &a, &b, &material, &s));
    a.field[OHB_EDGE_LIGHT].value = 0;
    a.field[OHB_EDGE_EXTRA].value = 0x11000u;
    CHECK(!ohb_draw_span(row, sizeof row, 0, &a, &b, &material, &s));
    CHECK(!memcmp(row, clean, sizeof row));
    return 0;
}

/* Exercise the portable path from camera space to all 192 framebuffer
 * bytes. Each row of the rectangle crosses one perspective boundary. */
static int textured_quad(void) {
    const OhbVec3 corners[] = {{-9,6,12}, {9,6,12}, {9,-6,12}, {-9,-6,12}};
    const OhbViewport view = {12*65536, -4*65536, 12*65536, 4*65536};
    const uint32_t indices[] = {0, 1, 2, 3};
    const OhbIndexedFace face = {{{0,0,0}, 0}, indices, 4};
    const OhbTextureMapping mapping = {256, 0, 0};
    const OhbVec3 camera = {0,0,0};
    OhbVertex pool[4] = {0};
    OhbClipWorkspace work = {0};
    OhbScanEdge edges[4];
    uint8_t frame[8][24] = {0};
    memset(page, 0, sizeof page);
    memset(shaded, 0, sizeof shaded);
    for (unsigned i = 0; i < 4; ++i) {
        OhbScreen screen = ohb_project(view, corners[i]);
        pool[i].position = corners[i];
        pool[i].screen_x = (uint32_t)screen.x;
        pool[i].screen_y = (uint32_t)screen.y;
        pool[i].attribute[0] = corners[i].x > 0 ? 19*65536 + 1 : 0;
        pool[i].attribute[1] = corners[i].y < 0 ? 4*65536 : 0;
        pool[i].attribute[2] = 65535;
        for (unsigned j = 0; j < 18; ++j) {
            uint8_t index = (uint8_t)(1 + i*18 + j);
            page[i*256 + j] = shaded[256 + index] = index;
        }
    }
    CHECK(ohb_prepare_textured(&work, pool, 4, &face, camera, mapping) == 4);
    int32_t row = 8;
    CHECK(ohb_prepare_scan(edges, 4, &row, work.side[OHB_BOTTOM], 4, view,
                           OHB_SCAN_SHADED_PERSPECTIVE, 0) == 2);
    CHECK(row == 2);
    unsigned pair[2] = {2, 2};
    while (ohb_scan_pair(edges, 2, row, pair)) {
        OhbSpanState state;
        CHECK(row >= 2 && row < 6);
        CHECK(ohb_draw_span(frame[row], 24, 0, &edges[pair[0]], &edges[pair[1]],
                            &material, &state));
        CHECK(state.path == OHB_SPAN_SINGLE && state.x == 3 && state.count == 18);
        ohb_step_edge(&edges[pair[0]]);
        ohb_step_edge(&edges[pair[1]]);
        ++row;
    }
    CHECK(row == 6);
    for (unsigned y = 0; y < 8; ++y) {
        for (unsigned x = 0; x < 24; ++x) {
            unsigned inside = y >= 2 && y < 6 && x >= 3 && x < 21;
            CHECK(frame[y][x] == (inside ? 1 + (y - 2)*18 + (x - 3) : 0));
        }
    }
    return 0;
}

int main(void) {
    if (indexed() || blocks() || fill() || undershoot() || bounds() || textured_quad()) return 1;
    puts("span tests passed");
    return 0;
}
