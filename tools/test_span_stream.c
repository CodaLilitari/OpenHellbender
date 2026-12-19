/* Feed a sample of real indexed rows to a standalone process of either
 * width. This local test stream includes game data. Never save it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/engine/renderer/span.h"

enum { MAX_WIDTH = 4096, TABLE = OHB_TABLE_BYTES + OHB_MAX_PREFIX };
typedef struct {
    uint32_t width, phase, fill, path;
    OhbScanEdge a, b;
} Sample;

#ifdef OHB_SPAN_PROBE
#include <sys/stat.h>
#include <unistd.h>
#include "replace.h"

void span_sample(uint32_t a, uint32_t b, uint32_t row, unsigned width, unsigned path,
                 const uint8_t *original, const uint8_t *expected) {
    static int initialized;
    static FILE *pipe;
    if (!initialized) {
        initialized = 1;
        const char *value = getenv("OHB_TEST_SPAN_PIPE");
        if (value && !strcmp(value, "1")) {
            struct stat st;
            if (getenv("OHB_TEST_POLYGON_PIPE") || fstat(3, &st) ||
                !S_ISFIFO(st.st_mode) || !(pipe = fdopen(3, "wb"))) {
                fprintf(stderr, "Span comparison needs its own pipe on fd 3\n");
                exit(1);
            }
        }
    }
    if (!pipe) return;
    Sample s = {0};
    s.width = width;
    s.phase = row & 3u;
    s.fill = MEM32(0x606370u);
    s.path = path;
    memcpy(&s.a, (const void *)ADDR(a), sizeof s.a);
    memcpy(&s.b, (const void *)ADDR(b), sizeof s.b);
    if (width > MAX_WIDTH || !fwrite(&s, sizeof s, 1, pipe) ||
        !fwrite(original, width, 1, pipe) || !fwrite(expected, width, 1, pipe)) exit(1);
    if (path == OHB_SPAN_SINGLE || path == OHB_SPAN_DOUBLE) {
        uint32_t base = MEM32(0x5B334Cu) & 0xffff0000u;
        uint32_t first = path == OHB_SPAN_SINGLE ? 0x606A20u : 0x604070u;
        if (!fwrite((const void *)ADDR(base), OHB_PAGE_BYTES, 1, pipe) ||
            !fwrite((const void *)ADDR(first - OHB_MAX_PREFIX), TABLE, 1, pipe)) exit(1);
        if (path == OHB_SPAN_DOUBLE &&
            !fwrite((const void *)ADDR(0x605270u - OHB_MAX_PREFIX), TABLE, 1, pipe)) exit(1);
    }
    if (fflush(pipe)) exit(1);
}
#else
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main(void) {
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) == -1) return 1;
#endif
    static uint8_t row[MAX_WIDTH], expected[MAX_WIDTH], page[OHB_PAGE_BYTES];
    static uint8_t first[TABLE], second[TABLE];
    unsigned paths[4] = {0}, samples = 0;
    unsigned long long pixels = 0;
    for (;;) {
        Sample s;
        size_t n = fread(&s, 1, sizeof s, stdin);
        if (!n && feof(stdin)) break;
        if (n != sizeof s || s.path > OHB_SPAN_FILL || !s.width || s.width > MAX_WIDTH ||
            s.phase > 3 || !fread(row, s.width, 1, stdin) || !fread(expected, s.width, 1, stdin))
            return 1;
        if (s.path == OHB_SPAN_SINGLE || s.path == OHB_SPAN_DOUBLE) {
            if (!fread(page, sizeof page, 1, stdin) || !fread(first, TABLE, 1, stdin)) return 1;
            if (s.path == OHB_SPAN_DOUBLE && !fread(second, TABLE, 1, stdin)) return 1;
        }
        /* Compute reciprocals locally, independently of the host table. */
        OhbSpanMaterial m = { page, first, first, second, NULL, s.fill, OHB_MAX_PREFIX };
        OhbSpanState state;
        if (!ohb_draw_span(row, s.width, s.phase, &s.a, &s.b, &m, &state) ||
            state.path != s.path || memcmp(row, expected, s.width)) {
            fprintf(stderr, "Standalone row differs at sample %u\n", samples + 1);
            return 1;
        }
        ++samples;
        ++paths[s.path];
        pixels += state.count;
    }
    printf("%u-bit standalone: %u spans, %llu writes, paths %u/%u/%u/%u\n",
           (unsigned)sizeof(void *) * 8u, samples, pixels, paths[0], paths[1], paths[2], paths[3]);
    return ferror(stdin) || !paths[0] || !paths[1] || !paths[2] || !paths[3];
}
#endif
