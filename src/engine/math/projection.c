#include "projection.h"

/* Interpret wrapped 32-bit arithmetic without out-of-range signed casts. */
static int32_t signed32(uint32_t bits) {
    if (bits <= INT32_MAX) return (int32_t)bits;
    return -1 - (int32_t)(UINT32_MAX - bits);
}

/* Bits 16..47 of a signed product. Shift unsigned so negative products
 * round down on every host, without relying on signed right shift. */
static int32_t mul16(int32_t a, int32_t b) {
    return signed32((uint32_t)((uint64_t)((int64_t)a * b) >> 16));
}

static int32_t dot(OhbVec3 row, OhbVec3 delta, unsigned shift) {
    uint32_t sum = (uint32_t)mul16(row.x, delta.x)
                 + (uint32_t)mul16(row.y, delta.y)
                 + (uint32_t)mul16(row.z, delta.z);
    return signed32(sum << (shift & 31u));
}

OhbVec3 ohb_transform(const OhbMatrix *matrix, OhbVec3 origin, OhbVec3 point,
                      unsigned shift) {
    OhbVec3 delta = {
        signed32((uint32_t)point.x - (uint32_t)origin.x),
        signed32((uint32_t)point.y - (uint32_t)origin.y),
        signed32((uint32_t)point.z - (uint32_t)origin.z)
    };
    OhbVec3 result = {
        dot(matrix->x, delta, shift),
        dot(matrix->y, delta, shift),
        dot(matrix->z, delta, shift)
    };
    return result;
}

unsigned ohb_clip_code(OhbVec3 p) {
    if (p.z <= 0) return OHB_CLIP_BEHIND;
    return (p.x > p.z ? OHB_CLIP_RIGHT : p.x < -p.z ? OHB_CLIP_LEFT : 0)
         | (p.y > p.z ? OHB_CLIP_TOP : p.y < -p.z ? OHB_CLIP_BOTTOM : 0);
}

static int32_t project_axis(int32_t axis, int32_t scale, int32_t depth, int32_t center) {
    int64_t offset = depth ? (int64_t)axis * scale / depth : 0;
    return signed32((uint32_t)center + (uint32_t)offset);
}

OhbScreen ohb_project(OhbViewport view, OhbVec3 p) {
    OhbScreen result;
    result.x = project_axis(p.x, view.half_width, p.z, view.center_x);
    result.y = project_axis(p.y, view.neg_half_height, p.z, view.center_y);
    return result;
}

static int32_t interpolate(int32_t a, int32_t b, uint8_t fraction) {
    int32_t delta = signed32(((uint32_t)b - (uint32_t)a) * fraction);
    return signed32((uint32_t)a + (uint32_t)(delta / 256));
}

OhbSinCos ohb_interpolate(OhbSinCos a, OhbSinCos b, uint8_t fraction) {
    OhbSinCos sample = {
        interpolate(a.sine, b.sine, fraction),
        interpolate(a.cosine, b.cosine, fraction)
    };
    return sample;
}

static int32_t camera_aspect(OhbViewport view, unsigned width, unsigned height) {
    if (width == 320) {
        /* This path preserves fractional pixels and applies 4:3 correction
         * after the first division. The 400-line mode halves the result. */
        int32_t ratio = project_axis(65536, view.neg_half_height, view.half_width, 0);
        int32_t aspect = signed32((uint32_t)ratio << 2) / -3;
        return height == 400 ? aspect / 2 : aspect;
    }
    /* Other modes truncate both extents to whole pixels first. */
    int32_t half = mul16(view.half_width, 1);
    uint32_t neg_height = (uint32_t)view.neg_half_height & 0xffff0000u;
    if (width == 640 && height == 240) neg_height <<= 1;
    int32_t ratio = project_axis(1, signed32(neg_height), half, 0);
    return signed32(0u - (uint32_t)ratio);
}

static int32_t add32(int32_t a, int32_t b) {
    return signed32((uint32_t)a + (uint32_t)b);
}

static int32_t negate32(int32_t a) {
    return signed32(0u - (uint32_t)a);
}

OhbMatrix ohb_camera_basis(OhbSinCos pitch, OhbSinCos bank, OhbSinCos heading,
                           OhbViewport view, unsigned width, unsigned height) {
    /* Keep the order of fixed-point products. In particular a negation
     * before the multiply can differ by one unit from negating the result. */
    int32_t pitch_bank_s = mul16(pitch.sine, bank.sine);
    int32_t pitch_bank_c = mul16(pitch.sine, bank.cosine);
    OhbMatrix m;
    m.x.x = add32(mul16(bank.cosine, heading.cosine), mul16(heading.sine, pitch_bank_s));
    m.x.y = mul16(bank.sine, pitch.cosine);
    m.x.z = add32(mul16(negate32(heading.sine), bank.cosine), mul16(heading.cosine, pitch_bank_s));
    m.y.x = add32(mul16(negate32(heading.cosine), bank.sine), mul16(heading.sine, pitch_bank_c));
    m.y.y = mul16(bank.cosine, pitch.cosine);
    m.y.z = add32(mul16(heading.sine, bank.sine), mul16(heading.cosine, pitch_bank_c));
    m.z.x = mul16(heading.sine, pitch.cosine);
    m.z.y = negate32(pitch.sine);
    m.z.z = mul16(heading.cosine, pitch.cosine);

    int32_t aspect = camera_aspect(view, width, height);
    m.x.x = mul16(m.x.x, aspect);
    m.x.y = mul16(m.x.y, aspect);
    m.x.z = mul16(m.x.z, aspect);
    return m;
}

static OhbVec3 zoom_row(OhbVec3 row, int32_t zoom) {
    OhbVec3 scaled = {
        project_axis(row.x, 65536, zoom, 0),
        project_axis(row.y, 65536, zoom, 0),
        project_axis(row.z, 65536, zoom, 0)
    };
    return scaled;
}

OhbMatrix ohb_camera_zoom(OhbMatrix basis, int32_t zoom) {
    basis.x = zoom_row(basis.x, zoom);
    basis.y = zoom_row(basis.y, zoom);
    return basis;
}
