#ifndef OHB_SCAN_H
#define OHB_SCAN_H

#include "polygon.h"

/* Software polygon setup. Rows are half-open. The order below is the
 * order consumed by the span routines, independent of vertex layout. */
enum { OHB_EDGE_X, OHB_EDGE_LIGHT, OHB_EDGE_U, OHB_EDGE_V,
       OHB_EDGE_Z, OHB_EDGE_EXTRA, OHB_EDGE_FIELDS };
typedef struct { uint32_t value, step; } OhbScanField;
typedef struct {
    int32_t first, last;
    OhbScanField field[OHB_EDGE_FIELDS];
} OhbScanEdge;

enum { OHB_SCAN_DEPTH = 1, OHB_SCAN_PERSPECTIVE, OHB_SCAN_RECIPROCAL,
       OHB_SCAN_SHADE, OHB_SCAN_SHADED_PERSPECTIVE };

/* Modes 2 and 5 first normalize texture coordinates and depth against
 * the nearest vertex. The optional remainder tracks the last nonzero Z. */
void ohb_perspective(OhbVertex *vertices, unsigned count, uint32_t *remainder);
void ohb_scan_attribute(OhbVertex *vertex, unsigned mode, uint32_t depth_bias);

int32_t ohb_scan_row(uint32_t y);
int ohb_build_edge(OhbScanEdge *edge, const OhbVertex *a, const OhbVertex *b);
void ohb_step_edge(OhbScanEdge *edge);

/* Prepare directed software edges from the output of ohb_prepare_textured.
 * Pass space for count edges. Returns the number of non-horizontal edges
 * or a negative error. The caller supplies the initial upper bound for
 * the first row, normally the viewport height. */
int ohb_prepare_scan(OhbScanEdge *edges, unsigned capacity, int32_t *first_row,
                     const OhbVertex *vertices, unsigned count, OhbViewport view,
                     unsigned mode, uint32_t depth_bias);

/* Start with both indices set to count. Select the next pair in polygon
 * order, without sorting by X. Retire expired edges in place. After each
 * successful call emit this row, step both edges, then increment row. */
int ohb_scan_pair(OhbScanEdge *edges, unsigned count, int32_t row, unsigned pair[2]);

#endif
