#ifndef OHB_SPAN_H
#define OHB_SPAN_H

#include "scan.h"

/* One 256 x 256 indexed page. Single lookup uses shaded. Double lookup
 * uses light then extra. Each color buffer starts with prefix bytes
 * followed by 18 rows of 256 bytes. Normally use prefix=0. */
enum { OHB_PAGE_BYTES = 65536, OHB_TABLE_BYTES = 18 * 256,
       OHB_RECIPROCALS = 1024, OHB_SPAN_BLOCK = 16, OHB_MAX_PREFIX = 4 * 256 };
typedef struct {
    const uint8_t *page, *shaded, *light, *extra;
    const uint32_t *reciprocal;  /* optional, otherwise UINT32_MAX / divisor */
    uint32_t fill;               /* little-endian pattern */
    unsigned prefix;             /* optional whole rows before row zero */
} OhbSpanMaterial;

enum { OHB_SPAN_EMPTY, OHB_SPAN_SINGLE, OHB_SPAN_DOUBLE, OHB_SPAN_FILL };
typedef struct { uint32_t u, v, z; } OhbSpanPoint;
typedef struct { uint32_t u, v; } OhbSpanUV;

/* Interpolation state at the last full block boundary. A partial block
 * changes end_uv and duv, but leaves current, uv, light and extra here.
 * last and lookup describe its final sample before advancing. */
typedef struct {
    unsigned path, x, count;
    OhbSpanPoint current, right, step;
    OhbSpanUV uv, end_uv, duv, last;
    uint32_t light, dlight, extra, dextra, lookup;
} OhbSpanState;

/* Draw [min(x), max(x)) on one row. row_phase is the low two address bits
 * of pixel zero in the target layout, independent of host alignment.
 * Use distinct storage for row, inputs and state. Returns 0 without
 * writing pixels for unsupported input. State is valid on success only. */
int ohb_draw_span(uint8_t *row, unsigned width, unsigned row_phase,
                  const OhbScanEdge *a, const OhbScanEdge *b,
                  const OhbSpanMaterial *material, OhbSpanState *state);

#endif
