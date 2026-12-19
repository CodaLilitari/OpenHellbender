#ifndef OHB_FIXED_H
#define OHB_FIXED_H

#include <stdint.h>

/* Interpret wrapped 32-bit arithmetic without out-of-range signed casts. */
static inline int32_t ohb_signed32(uint32_t bits) {
    if (bits <= INT32_MAX) return (int32_t)bits;
    return -1 - (int32_t)(UINT32_MAX - bits);
}

/* Bits 16..47 of a signed product. Shift unsigned so negative products
 * round down on every host, without relying on signed right shift. */
static inline int32_t mul16(int32_t a, int32_t b) {
    return ohb_signed32((uint32_t)((uint64_t)((int64_t)a * b) >> 16));
}

#endif
