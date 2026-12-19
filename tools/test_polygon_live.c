/* Compare the 32-bit renderer's actual command 37 calls with the standalone
 * polygon implementation in another process. See docs/polygons.md. The
 * diagnostic build sends only fixed-width values through a local pipe.
 * Compile this file without OHB_POLYGON_PROBE for the standalone checker. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/engine/renderer/scan.h"

enum { MAX_ROWS = 1024 }; /* diagnostic limit per software polygon */
typedef struct {
    int32_t row;
    uint32_t index[2];
    OhbScanEdge edge[2];
} SpanSample;

typedef struct {
    uint32_t count, submitted;
    OhbFacePlane plane;
    OhbVec3 camera;
    OhbTextureMapping texture;
    OhbViewport view;
    uint32_t bias, d3d_count;
    uint32_t software, mode, depth_bias, spans;
    int32_t first_row;
    uint32_t previous_y[4][OHB_CLIP_SLOTS];
    OhbVertex pool[OHB_GATHER_SLOTS];
    OhbVertex expected[OHB_CLIP_SLOTS];
    OhbScreen screen[OHB_CLIP_SLOTS];
} Sample;

#ifdef OHB_POLYGON_PROBE
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include "scan_guest.h"

void __real_sub_004597D0(void);
void __real_sub_00437F90(void);
void __real_sub_004261F0(void);
void __real_sub_004A9581(void);
static Sample *active;
static SpanSample rows[MAX_ROWS];

static void fail(const char *message) {
    fprintf(stderr, "Polygon probe: %s\n", message);
    exit(1);
}

static int enabled(void) {
    static int on = -1;
    if (on < 0) {
        const char *value = getenv("OHB_TEST_POLYGON_PIPE");
        on = value && !strcmp(value, "1");
        if (on) {
            struct stat st;
            if (fstat(3, &st) || !S_ISFIFO(st.st_mode))
                fail("expected a pipe on file descriptor 3");
        }
    }
    return on;
}

static void send_bytes(const void *data, size_t left) {
    const char *bytes = data;
    while (left) {
        ssize_t written = write(3, bytes, left);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) fail("could not write sample");
        bytes += written;
        left -= (size_t)written;
    }
}

void __wrap_sub_004597D0(void) {
    if (!enabled()) {
        __real_sub_004597D0();
        return;
    }
    if (active) fail("unexpected nested command 37");
    Sample sample = {0};
    uint32_t cmd = ARG(0);
    sample.count = MEM32(cmd + 4u);
    if (sample.count > OHB_GATHER_SLOTS) fail("input exceeds workspace");
    sample.plane.normal = guest_vec(cmd + 8u);
    sample.plane.constant = ohb_signed32(MEM32(cmd + 20u));
    sample.camera = guest_vec(0x5B37D8u);
    sample.texture.dimension = MEM32(0x5D29E0u);
    sample.texture.offset_u = ohb_signed32(MEM32(0x5B37E8u));
    sample.texture.offset_v = ohb_signed32(MEM32(0x5B3A0Cu));
    for (uint32_t i = 0; i < sample.count; ++i) {
        uint32_t index = MEM32(cmd + 24u + 4u * i);
        uint32_t addr = OHB_POOL_BASE + index * OHB_VERTEX_SIZE;
        memcpy(&sample.pool[i], (const void *)ADDR(addr), sizeof(OhbVertex));
    }
    for (unsigned p = 0; p < 4; ++p)
        for (unsigned i = 0; i < OHB_CLIP_SLOTS; ++i)
            sample.previous_y[p][i] = MEM32(polygon_buffers[p+1].data + i * OHB_VERTEX_SIZE + 28u);

    active = &sample;
    __real_sub_004597D0();
    active = NULL;
    send_bytes(&sample, sizeof sample);
    send_bytes(rows, sample.spans * sizeof *rows);
}

void __wrap_sub_00437F90(void) {
    if (active) {
        if (active->submitted || ARG(1) < 3 || ARG(1) > OHB_CLIP_SLOTS)
            fail("unexpected scan count");
        active->submitted = ARG(1);
        active->view = guest_view();
        active->bias = ohb_wide_main_3d() ? OHB_WIDE_SX_BIAS : 0;
        active->software = !MEM32(0x502268u);
        active->mode = MEM32(0x6670FCu);
        active->depth_bias = MEM32(0x504280u);
        active->first_row = ohb_signed32(MEM32(0x512644u));
        memcpy(active->expected, (const void *)ADDR(ARG(0)), ARG(1) * sizeof(OhbVertex));
    }
    __real_sub_00437F90();
}

void __wrap_sub_004261F0(void) {
    if (active) {
        if (active->d3d_count || ARG(1) != active->submitted)
            fail("unexpected Direct3D count");
        active->d3d_count = ARG(1);
        for (unsigned i = 0; i < active->d3d_count; ++i) {
            uint32_t addr = ARG(0) + OHB_VERTEX_SIZE * i;
            active->screen[i].x = ohb_signed32(MEM32(addr + 24u));
            active->screen[i].y = ohb_signed32(MEM32(addr + 28u));
        }
    }
    __real_sub_004261F0();
}

void __wrap_sub_004A9581(void) {
    if (active) {
        if (!active->software || active->spans >= MAX_ROWS) fail("unexpected span count");
        SpanSample *span = &rows[active->spans++];
        span->row = ohb_signed32(ARG(0));
        for (unsigned i = 0; i < 2; ++i) {
            uint32_t addr = ARG(i + 1);
            uint32_t offset = addr - OHB_EDGES;
            if (offset % OHB_EDGE_SIZE || offset / OHB_EDGE_SIZE >= OHB_EDGE_SLOTS)
                fail("unexpected edge address");
            span->index[i] = offset / OHB_EDGE_SIZE;
            memcpy(&span->edge[i], (const void *)ADDR(addr), sizeof(OhbScanEdge));
        }
    }
    __real_sub_004A9581();
}

#else

static int check_spans(const Sample *sample, const OhbVertex *vertices) {
    OhbScanEdge edges[OHB_CLIP_SLOTS];
    int32_t row = sample->first_row;
    int n = ohb_prepare_scan(edges, OHB_CLIP_SLOTS, &row, vertices, sample->submitted,
                             sample->view, sample->mode, sample->depth_bias);
    if (n < 0) return 0;
    unsigned pair[] = {(unsigned)n, (unsigned)n};
    unsigned seen = 0;
    while (ohb_scan_pair(edges, (unsigned)n, row, pair)) {
        SpanSample span;
        if (seen >= sample->spans || fread(&span, sizeof span, 1, stdin) != 1 ||
            span.row != row) return 0;
        for (unsigned i = 0; i < 2; ++i) {
            OhbScanEdge *edge = &edges[pair[i]];
            if (span.index[i] != pair[i] || memcmp(&span.edge[i], edge, sizeof *edge)) return 0;
            ohb_step_edge(edge);
        }
        ++row;
        ++seen;
    }
    return seen == sample->spans;
}

int main(void) {
    Sample sample;
    unsigned calls = 0, draws = 0, crossings = 0, vertices = 0, screens = 0;
    uint64_t spans = 0;
    uint32_t indices[OHB_GATHER_SLOTS];
    for (unsigned i = 0; i < OHB_GATHER_SLOTS; ++i) indices[i] = i;

    for (;;) {
        size_t received = fread(&sample, 1, sizeof sample, stdin);
        if (!received && feof(stdin)) break;
        if (received != sizeof sample || sample.count > OHB_GATHER_SLOTS ||
            sample.submitted > OHB_CLIP_SLOTS ||
            sample.spans > MAX_ROWS || (!sample.software && sample.spans) ||
            sample.d3d_count != (sample.software ? 0u : sample.submitted)) {
            fprintf(stderr, "Incomplete or invalid polygon sample after %u commands\n", calls);
            return 1;
        }
        ++calls;
        OhbClipWorkspace work = {0};
        for (unsigned p = 0; p < 4; ++p)
            for (unsigned i = 0; i < OHB_CLIP_SLOTS; ++i)
                work.side[p][i].screen_y = sample.previous_y[p][i];
        OhbIndexedFace face = {sample.plane, indices, sample.count};
        int n = ohb_prepare_textured(&work, sample.pool, sample.count, &face,
                                     sample.camera, sample.texture);
        if (n < 0 || (unsigned)n != sample.submitted) {
            fprintf(stderr, "Command %u: expected %u vertices, got %d\n", calls, sample.submitted, n);
            return 1;
        }
        draws += n != 0;
        for (int i = 0; i < n; ++i) {
            const OhbVertex *v = &work.side[OHB_BOTTOM][i];
            if (memcmp(v, &sample.expected[i], sizeof *v)) {
                fprintf(stderr, "Command %u, vertex %d differs\n", calls, i);
                return 1;
            }
            ++vertices;
            if (v->screen_x == UINT32_MAX) ++crossings;
            if (sample.d3d_count) {
                OhbScreen point = ohb_polygon_screen(sample.view, v, sample.bias);
                if (point.x != sample.screen[i].x || point.y != sample.screen[i].y) {
                    fprintf(stderr, "Command %u, projected vertex %d differs\n", calls, i);
                    return 1;
                }
                ++screens;
            }
        }
        if (sample.software && !check_spans(&sample, work.side[OHB_BOTTOM])) {
            fprintf(stderr, "Command %u: software spans differ or are incomplete\n", calls);
            return 1;
        }
        spans += sample.spans;
    }
    printf("%u-bit: %u commands, %u draws, %u vertices, %u pending projection, "
           "%u D3D checks, %llu software spans\n",
           (unsigned)(sizeof(void *) * 8), calls, draws, vertices, crossings, screens,
           (unsigned long long)spans);
    return !draws;
}
#endif
