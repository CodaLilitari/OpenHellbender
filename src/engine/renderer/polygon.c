#include "polygon.h"
#include "../math/fixed.h"

OhbGather ohb_gather(const OhbVertex *vertices, unsigned count) {
    OhbGather result = { OHB_COPY, UINT32_MAX };
    unsigned clipped = 0;
    for (unsigned i = 0; i < count; ++i) {
        uint32_t sx = vertices[i].screen_x;
        if (sx & 0x80000000u) {
            ++clipped;
            result.common &= sx;
        }
    }
    if (clipped == count && (result.common & 255u)) result.action = OHB_REJECT;
    else if (clipped) result.action = OHB_CLIP;
    return result;
}

OhbFacing ohb_facing(OhbFacePlane plane, OhbVec3 camera) {
    OhbVec3 n = plane.normal;
    uint64_t dot = (uint64_t)((int64_t)n.x * camera.x)
                 + (uint64_t)((int64_t)n.y * camera.y)
                 + (uint64_t)((int64_t)n.z * camera.z);
    uint64_t sign = UINT64_C(1) << 63;
    int always = !n.x && !n.y && !n.z && !plane.constant;
    OhbFacing result = {dot, always || (dot ^ sign) > ((uint64_t)plane.constant ^ sign)};
    return result;
}

unsigned ohb_texture_divisor(uint32_t dimension) {
    switch (dimension) {
    case 16: return 16;
    case 32: return 8;
    case 64: return 4;
    case 128: return 2;
    default: return 0;
    }
}

int32_t ohb_texture_coord(int32_t value, unsigned divisor, int32_t offset) {
    if (!divisor) return value;
    int64_t coordinate = (int64_t)value / divisor + offset;
    return ohb_signed32((uint32_t)coordinate);
}

static uint32_t clamp_light(int32_t value) {
    if (value < 0) return 0;
    if (value > 65535) return 65535;
    return (uint32_t)value;
}

OhbLighting ohb_polygon_light(OhbVec3 normal, OhbVec3 light, int32_t ambient) {
    /* Each product loses 16 bits separately. The facing test above uses
     * a full-precision dot product, which can round differently. */
    uint32_t dot = (uint32_t)mul16(normal.x, light.x)
                 + (uint32_t)mul16(normal.y, light.y)
                 + (uint32_t)mul16(normal.z, light.z);
    uint32_t diffuse = clamp_light(ohb_signed32(0u - dot));
    int32_t range = ohb_signed32(65535u - (uint32_t)ambient);
    uint32_t value = (uint32_t)ambient + (uint32_t)mul16(range, (int32_t)diffuse);
    OhbLighting result = {diffuse, clamp_light(ohb_signed32(value))};
    return result;
}

uint32_t ohb_polygon_color(int32_t selector, int32_t low, int32_t high, int32_t mix) {
    int32_t delta = ohb_signed32((uint32_t)high - (uint32_t)low);
    uint32_t shade = selector < 0 ? 0u - (uint32_t)selector :
                     (uint32_t)low + (uint32_t)mul16(delta, mix);
    return shade * 0x01010101u;
}

static int32_t axis(OhbPlane plane, OhbVec3 p) {
    return plane == OHB_RIGHT || plane == OHB_LEFT ? p.x : p.y;
}

static int positive_side(OhbPlane plane) {
    return plane == OHB_RIGHT || plane == OHB_TOP;
}

static int inside_plane(OhbPlane plane, OhbVec3 p) {
    int32_t a = axis(plane, p);
    return positive_side(plane) ? a < p.z : a > ohb_signed32(0u - (uint32_t)p.z);
}

int ohb_clip_steps(OhbPlane plane, const OhbVec3 *points, unsigned count,
                   OhbClipStep *steps, unsigned capacity) {
    unsigned n = 0;
    if (!count) return 0;
    if (!points || !steps || capacity > INT32_MAX) return -1;
    int current_in = inside_plane(plane, points[0]);
    for (unsigned i = 0; i < count; ++i) {
        unsigned next = i + 1 == count ? 0 : i + 1;
        int next_in = inside_plane(plane, points[next]);
        if (current_in) {
            if (n == capacity) return -1;
            steps[n].inside = steps[n].outside = i;
            ++n;
        }
        if (current_in != next_in) {
            if (n == capacity) return -1;
            steps[n].inside = current_in ? i : next;
            steps[n].outside = current_in ? next : i;
            ++n;
        }
        current_in = next_in;
    }
    return (int)n;
}

/* Signed distances wrap before division. The original saturates at both
 * ends of the 1.31 interval, including a crossing exactly at the far end. */
static uint32_t distance_bits(OhbPlane plane, OhbVec3 p) {
    uint32_t a = (uint32_t)axis(plane, p);
    return (uint32_t)p.z + (positive_side(plane) ? 0u - a : a);
}

static int32_t fraction(OhbPlane plane, OhbVec3 a, OhbVec3 b) {
    uint32_t d = distance_bits(plane, a);
    int32_t num = ohb_signed32(d);
    int32_t den = ohb_signed32(d - distance_bits(plane, b));
    if (num >= den) return INT32_MAX;
    if (num <= ohb_signed32(0u - (uint32_t)den)) return INT32_MIN;
    return (int32_t)(((int64_t)num * INT64_C(2147483648)) / den);
}

static int32_t lerp31(int32_t a, int32_t b, int32_t t) {
    int32_t delta = ohb_signed32((uint32_t)b - (uint32_t)a);
    uint32_t step = (uint32_t)((uint64_t)((int64_t)t * delta) >> 31);
    return ohb_signed32((uint32_t)a + step);
}

OhbVertex ohb_intersect(OhbPlane plane, const OhbVertex *inside,
                        const OhbVertex *outside, uint32_t screen_y) {
    OhbVec3 a = inside->position, b = outside->position;
    int32_t t = fraction(plane, a, b);
    OhbVertex v;
    v.position.z = lerp31(a.z, b.z, t);
    int32_t edge = positive_side(plane) ? v.position.z :
                   ohb_signed32(0u - (uint32_t)v.position.z);
    if (plane == OHB_LEFT || plane == OHB_RIGHT) {
        v.position.x = edge;
        v.position.y = lerp31(a.y, b.y, t);
    } else {
        v.position.x = lerp31(a.x, b.x, t);
        v.position.y = edge;
    }
    for (unsigned i = 0; i < 3; ++i)
        v.attribute[i] = lerp31(inside->attribute[i], outside->attribute[i], t);
    v.extra = lerp31(inside->extra, outside->extra, t);
    v.screen_x = UINT32_MAX;
    v.screen_y = screen_y;
    return v;
}

OhbVec3 ohb_clamp_point(OhbVec3 p) {
    int32_t lower = ohb_signed32(0u - (uint32_t)p.z);
    if (!p.z) {
        p.x = p.y = 0;
        p.z = 1;
    } else if (p.x > p.z) p.x = p.z;
    else if (p.x < lower) p.x = lower;
    else if (p.y > p.z) p.y = p.z;
    else if (p.y < lower) p.y = lower;
    return p;
}
