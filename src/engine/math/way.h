/*
 * way.h - from one place to another on a map that goes on round its edges: 1024
 * units a side, of which 26 bits count. In the original's arithmetic.
 */
#ifndef OHB_WAY_H
#define OHB_WAY_H

#include "fixed.h"
#include "trig.h"

#include <math.h>

static inline int32_t ohb_add(int32_t a, int32_t b) { return ohb_signed32((uint32_t)a + (uint32_t)b); }
/* The short way from b to a. */
static inline int32_t ohb_less(int32_t a, int32_t b) { return ohb_signed32(((uint32_t)a - (uint32_t)b) << 6) >> 6; }
/* Which of the map's 128 cells a side that is, 8 units each. */
static inline int32_t ohb_cell(int32_t at) { return (int32_t)((uint32_t)at >> 19 & 127); }
/* How the original makes a whole number of a fraction (0x4ABDDC): toward 0, and the low 32 bits of it. */
static inline int32_t ohb_whole(double v) {
    if (!(v > -9.2e18 && v < 9.2e18)) return 0;
    return ohb_signed32((uint32_t)(uint64_t)(int64_t)v);
}
/* 0x42B960: how far apart they are. */
static inline int32_t ohb_far(const int32_t a[3], const int32_t b[3]) {
    const double x = ohb_less(a[0], b[0]), y = ohb_less(a[1], b[1]), z = ohb_less(a[2], b[2]);
    return ohb_whole(sqrt(x * x + z * z + y * y));
}
/* Within so much along each of the three. */
static inline int ohb_within(const int32_t a[3], const int32_t b[3], int32_t most) {
    for (int i = 0; i < 3; i++) {
        const int32_t d = ohb_less(a[i], b[i]);
        if ((d < 0 ? -d : d) >= most) return 0;
    }
    return 1;
}
/* The pitch (above 0: down) and the heading that look from one to the other. */
static inline void ohb_aim(const int32_t from[3], const int32_t to[3], int32_t *pitch, int32_t *heading) {
    const double turn = 10430.378350768575;              /* 32768 / pi, as near as the original has it (0x4EEAE8) */
    const double x = ohb_less(to[0], from[0]), y = ohb_less(to[1], from[1]), z = ohb_less(to[2], from[2]);
    int32_t h = ohb_whole(ohb_fpatan(x, z) * turn), p = ohb_whole(ohb_fpatan(y, sqrt(z * z + x * x)) * -turn);
    if (p > 0x4000) h += 0x8000, p = 0x8000 - p;
    if (p < -0x4000) h += 0x8000, p += 0x8000;
    *pitch = p, *heading = h;
}

#endif
