/*
 * vector.h - three floats, as the original's flyers reckon with them: products
 * and sums as doubles, in its order, and each result kept as a float (0x487600
 * to 0x4878C0).
 */
#ifndef OHB_VECTOR_H
#define OHB_VECTOR_H

#include <math.h>

static inline void ohb_v_scale(float out[3], const float a[3], float by) {
    for (int i = 0; i < 3; i++) out[i] = by ? (float)((double)a[i] * by) : 0.0f;
}
static inline void ohb_v_less(float out[3], const float a[3], const float b[3]) {
    for (int i = 0; i < 3; i++) out[i] = (float)((double)a[i] - b[i]);
}
static inline double ohb_v_length(const float a[3]) {
    return sqrt((double)a[0] * a[0] + (double)a[2] * a[2] + (double)a[1] * a[1]);
}
static inline void ohb_v_unit(float out[3], const float a[3]) {
    const double length = ohb_v_length(a);
    for (int i = 0; i < 3; i++) out[i] = (float)((double)a[i] / length);
}
static inline void ohb_v_cross(float out[3], const float a[3], const float b[3]) {
    const float x = (float)((double)b[2] * a[1] - (double)b[1] * a[2]), y = (float)((double)a[2] * b[0] - (double)b[2] * a[0]);
    const float z = (float)((double)b[1] * a[0] - (double)a[1] * b[0]);
    out[0] = x, out[1] = y, out[2] = z;
}

#endif
