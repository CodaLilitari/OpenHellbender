/* Standalone fixed-point polygon tests. No game files or host required. */
#include <stdio.h>
#include <string.h>
#include "../src/engine/renderer/polygon.h"

#define CHECK(e) do { if (!(e)) { \
    fprintf(stderr, "test_polygon:%d: %s\n", __LINE__, #e); return 1; \
} } while (0)

static int steps(void) {
    OhbVec3 points[] = {{10,2,10}, {2,4,10}, {5,0,10}, {12,-2,10}};
    OhbClipStep out[8];
    CHECK(ohb_clip_steps(OHB_RIGHT, NULL, 0, NULL, 0) == 0);
    CHECK(ohb_clip_steps(OHB_RIGHT, points, 4, out, 3) == -1);
    CHECK(ohb_clip_steps(OHB_RIGHT, points, 4, out, 4) == 4);
    CHECK(out[0].inside == 1 && out[0].outside == 0);
    CHECK(out[1].inside == 1 && out[1].outside == 1);
    CHECK(out[2].inside == 2 && out[2].outside == 2);
    CHECK(out[3].inside == 2 && out[3].outside == 3);
    CHECK(ohb_clip_steps(OHB_LEFT, points, 4, out, 8) == 4);
    points[3].x = -10;
    CHECK(ohb_clip_steps(OHB_LEFT, points, 4, out, 8) == 5);
    CHECK(out[4].inside == 0 && out[4].outside == 3);
    for (int i = 0; i < 4; ++i) points[i].y = 10;
    CHECK(ohb_clip_steps(OHB_TOP, points, 4, out, 8) == 0);
    for (int i = 0; i < 4; ++i) points[i].y = -10;
    CHECK(ohb_clip_steps(OHB_BOTTOM, points, 4, out, 8) == 0);
    return 0;
}

static int intersections(void) {
    OhbVertex a = {{0,0,10}, {7,2,3}, 1,2,10};
    OhbVertex b = {{20,11,10}, {2,-5,5}, 3,4,-3};
    OhbVertex v = ohb_intersect(OHB_RIGHT, &a, &b, 101);
    CHECK(v.position.x == 10 && v.position.y == 5 && v.position.z == 10);
    CHECK(v.attribute[0] == 4 && v.attribute[1] == -2 && v.attribute[2] == 4);
    CHECK(v.screen_x == UINT32_MAX && v.screen_y == 101 && v.extra == 3);
    b.position.x = -20;
    v = ohb_intersect(OHB_LEFT, &a, &b, 100);
    CHECK(v.position.x == -10 && v.position.y == 5 && v.screen_y == 100);
    b.position.y = 20;
    v = ohb_intersect(OHB_TOP, &a, &b, 0);
    CHECK(v.position.x == -10 && v.position.y == 10);
    b.position.y = -20;
    v = ohb_intersect(OHB_BOTTOM, &a, &b, 0);
    CHECK(v.position.x == -10 && v.position.y == -10);
    b.position.y = -10; /* fraction saturates at 0x7fffffff */
    v = ohb_intersect(OHB_BOTTOM, &a, &b, 0);
    CHECK(v.attribute[2] == 4 && v.attribute[0] == 2);
    OhbVec3 p = {8,9,2};
    p = ohb_clamp_point(p);
    CHECK(p.x == 2 && p.y == 9);
    p = ohb_clamp_point(p);
    CHECK(p.x == 2 && p.y == 2);
    p.z = 0;
    p = ohb_clamp_point(p);
    CHECK(!p.x && !p.y && p.z == 1);
    return 0;
}

static int gather(void) {
    OhbVertex v[3] = {0};
    CHECK(ohb_gather(NULL, 0).action == OHB_REJECT);
    v[0].screen_x = 0x40000000u;
    CHECK(ohb_gather(v, 3).action == OHB_COPY);
    v[0].screen_x = 0x80000001u;
    v[1].screen_x = 0x80000005u;
    CHECK(ohb_gather(v, 3).action == OHB_CLIP);
    v[2].screen_x = 0x80000009u;
    CHECK(ohb_gather(v, 3).action == OHB_REJECT);
    v[2].screen_x = 0x80000008u;
    CHECK(ohb_gather(v, 3).action == OHB_CLIP);
    v[0].screen_x = v[1].screen_x = v[2].screen_x = 0x80000100u;
    CHECK(ohb_gather(v, 3).action == OHB_CLIP);
    return 0;
}

static int submission(void) {
    OhbFacePlane plane = {{0,0,0}, 0};
    OhbVec3 camera = {3,4,5};
    CHECK(ohb_facing(plane, camera).visible);
    plane.normal.y = -2;
    plane.constant = -8;
    CHECK(!ohb_facing(plane, camera).visible);
    plane.constant = -9;
    CHECK(ohb_facing(plane, camera).visible);
    plane.normal.x = plane.normal.y = plane.normal.z = INT32_MIN;
    camera = plane.normal;
    CHECK(ohb_facing(plane, camera).dot == UINT64_C(0xc000000000000000));
    CHECK(!ohb_facing(plane, camera).visible);
    for (unsigned dim = 0; dim <= 256; ++dim) {
        unsigned div = ohb_texture_divisor(dim);
        if (dim == 16 || dim == 32 || dim == 64 || dim == 128)
            CHECK(dim * div == 256);
        else CHECK(!div);
    }
    CHECK(ohb_texture_coord(-31, 16, 5) == 4);
    CHECK(ohb_texture_coord(INT32_MIN, 0, -7) == INT32_MIN);
    CHECK(ohb_texture_coord(2, 2, INT32_MAX) == INT32_MIN);
    OhbVec3 normal = {65536,0,0}, light = {-65536,0,0};
    OhbLighting lit = ohb_polygon_light(normal, light, 0);
    CHECK(lit.diffuse == 65535 && lit.intensity == 65534);
    light.x = 65536;
    lit = ohb_polygon_light(normal, light, 13000);
    CHECK(!lit.diffuse && lit.intensity == 13000);
    CHECK(ohb_polygon_color(-43, 100, 200, 32768) == 0x2b2b2b2bu);
    CHECK(ohb_polygon_color(0, 100, 200, 32768) == 0x96969696u);
    return 0;
}

int main(void) {
    if (steps() || intersections() || gather() || submission()) return 1;
    printf("Polygon tests passed (%u-bit).\n", (unsigned)(sizeof(void *) * 8));
    return 0;
}
