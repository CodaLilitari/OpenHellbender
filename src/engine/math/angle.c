/* angle.c - see angle.h */
#include "angle.h"
#include "trig.h"

OhbSinCos ohb_angle(uint32_t angle) {
    static OhbSinCos table[257];
    if (!table[0].cosine)
        for (int i = 256; i >= 0; i--) {                 /* the first last: with it the table is there */
            const double a = i * (6.283185307179586476925 / 256.0);
            table[i].sine = (int32_t)(ohb_fsin(a) * 65536.0), table[i].cosine = (int32_t)(ohb_fcos(a) * 65536.0);
        }
    unsigned i = angle >> 8 & 255;
    return ohb_interpolate(table[i], table[i + 1], (uint8_t)angle);
}

OhbMatrix ohb_axes(uint32_t pitch, uint32_t bank, uint32_t heading) {
    const OhbViewport square = { 0x10000, -0x10000, 0, 0 };
    return ohb_camera_basis(ohb_angle(pitch), ohb_angle(bank), ohb_angle(heading), square, 640, 480);
}

OhbFrame ohb_frame(const int32_t at[3], uint32_t pitch, uint32_t bank, uint32_t heading) {
    const OhbMatrix m = ohb_axes(pitch, bank, heading);
    const OhbVec3 *const row[3] = { &m.x, &m.y, &m.z };
    OhbFrame f;
    float *const to[3] = { f.right, f.up, f.ahead };
    for (int i = 0; i < 3; i++) {
        f.at[i] = at[i];
        to[i][0] = (float)row[i]->x / 65536.0f, to[i][1] = (float)row[i]->y / 65536.0f, to[i][2] = (float)row[i]->z / 65536.0f;
    }
    return f;
}
