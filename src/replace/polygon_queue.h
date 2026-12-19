/* The record and the order table are distinct. Sorting permutes 32-bit
 * pointers, leaving records (including the unused command 10 slot) intact. */
#ifndef OHB_POLYGON_QUEUE_H
#define OHB_POLYGON_QUEUE_H
#include "polygon_command.h"

#define OHB_QUEUE_COUNT 0x64FD20u
#define OHB_QUEUE_ORDER 0x64FD30u
#define OHB_QUEUE_DATA  0x650510u
#define OHB_QUEUE_LIMIT 500u

typedef struct {
    uint32_t command, material, command10;
    int32_t depth;
    uint32_t base;
    OhbVec3 light;
} GuestPolygonRecord;
typedef char OhbCheckRecordSize[sizeof(GuestPolygonRecord) == 32 ? 1 : -1];

static inline int32_t polygon_depth(uint32_t corner, uint32_t base) {
    uint32_t index = MEM32(corner) + base;
    return ohb_signed32(MEM32(OHB_POOL_BASE + index * OHB_VERTEX_SIZE + 8u));
}

/* Both producers increment the attempted-face counter before culling,
 * except when the queue is already full. */
static inline uint32_t polygon_enqueue(uint32_t cmd, uint32_t material, uint32_t command10) {
    uint32_t n = MEM32(OHB_QUEUE_COUNT);
    ++MEM32(0x50C440u);
    if (!polygon_facing(cmd)) return 0;

    uint32_t base = MEM32(OHB_BASE_INDEX);
    int32_t count = ohb_signed32(MEM32(cmd + 4u));
    int32_t nearest = polygon_depth(cmd + 24u, base);
    for (int32_t i = 1; i < count; ++i) {
        int32_t z = polygon_depth(cmd + 24u + (uint32_t)i * 12u, base);
        if (z < nearest) nearest = z;
    }
    GuestPolygonRecord record = { cmd, material, command10, nearest, base, guest_vec(OHB_LIGHT) };
    uint32_t addr = OHB_QUEUE_DATA + n * 32u;
    memcpy((void *)ADDR(addr), &record, sizeof record);
    MEM32(OHB_QUEUE_ORDER + 4u * n) = addr;
    MEM32(OHB_QUEUE_COUNT) = n + 1u;
    return addr;
}
#endif
