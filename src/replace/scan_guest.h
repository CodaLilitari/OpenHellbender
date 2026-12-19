#ifndef OHB_SCAN_GUEST_H
#define OHB_SCAN_GUEST_H

#include "polygon_guest.h"
#include "../engine/renderer/scan.h"

#define OHB_EDGES       0x53B5C8u
#define OHB_LAST_ROW    0x53B948u
#define OHB_FIRST_ROW   0x53B94Cu
#define OHB_EDGE_COUNT  0x53B950u

enum { OHB_EDGE_SLOTS = 16, OHB_EDGE_SIZE = 56 };
typedef char OhbCheckEdgeSize[sizeof(OhbScanEdge) == OHB_EDGE_SIZE ? 1 : -1];

static inline uint32_t guest_edge(unsigned index) {
    return OHB_EDGES + index * OHB_EDGE_SIZE;
}

#endif
