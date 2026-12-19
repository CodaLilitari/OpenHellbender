#ifndef OHB_FIXED_H
#define OHB_FIXED_H

#include <stdint.h>

/* Interpret wrapped 32-bit arithmetic without out-of-range signed casts. */
static inline int32_t ohb_signed32(uint32_t bits) {
    if (bits <= INT32_MAX) return (int32_t)bits;
    return -1 - (int32_t)(UINT32_MAX - bits);
}

#endif
