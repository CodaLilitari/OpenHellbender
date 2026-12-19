/* Standalone fixed-point polygon tests. No game files or host required. */
#include <stdio.h>
#include <string.h>
#include "../src/engine/renderer/polygon.h"
#include "../src/engine/renderer/scan.h"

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

static int indexed_face(void) {
    OhbClipWorkspace work = {0};
    OhbVertex pool[] = {
        {{20,0,10}, {128,64,96}, 0x80000001u, 1,0},
        {{0,6,10},  {0,64,32}, 11,12,0},
        {{0,0,10},  {0,0,0}, 13,14,0}
    };
    uint32_t indices[65] = {2,0,1};
    OhbIndexedFace face = {{{0,0,0},0}, indices, 3};
    OhbTextureMapping mapping = {16, 7, -3};
    OhbVec3 camera = {0,0,0};
    work.side[OHB_RIGHT][1].screen_y = 44;
    work.side[OHB_RIGHT][2].screen_y = 45;
    CHECK(ohb_prepare_textured(&work, pool, 3, &face, camera, mapping) == 4);
    const OhbVertex *v = work.side[OHB_BOTTOM];
    CHECK(v[0].screen_x == 13 && v[3].screen_y == 12);
    CHECK(v[1].screen_x == UINT32_MAX && v[1].screen_y == 44);
    CHECK(v[2].screen_x == UINT32_MAX && v[2].screen_y == 45);
    CHECK(v[1].position.x == 10 && v[2].position.y == 3);
    CHECK(v[1].attribute[0] == 11 && v[1].attribute[1] == -1);
    CHECK(v[2].attribute[1] == 1 && v[2].attribute[2] == 64);
    OhbViewport view = {40,-20,32,16};
    OhbScreen projected = ohb_polygon_screen(view, &v[2], 64);
    CHECK(projected.x == 72 && projected.y == 10);
    projected = ohb_polygon_screen(view, &v[0], 64);
    CHECK(projected.x == -51 && projected.y == 14);
    projected = ohb_polygon_screen(view, &v[0], 0);
    CHECK(projected.x == 13 && projected.y == 14);
    CHECK(pool[0].attribute[0] == 128 && pool[2].attribute[1] == 0);
    face.plane.constant = 1;
    CHECK(ohb_prepare_textured(&work, pool, 3, &face, camera, mapping) == 0);
    face.plane.constant = 0;
    CHECK(ohb_prepare_textured(&work, pool, 2, &face, camera, mapping) == OHB_INVALID_FACE);
    CHECK(ohb_prepare_textured(&work, NULL, 3, &face, camera, mapping) == OHB_INVALID_FACE);
    indices[1] = 1;
    CHECK(ohb_prepare_textured(&work, pool, 3, &face, camera, mapping) == 3);
    CHECK(v[1].screen_x == 11 && v[2].screen_x == 11);
    for (unsigned i = 0; i < 32; ++i) indices[i] = i & 1u;
    face.count = 32;
    CHECK(ohb_prepare_textured(&work, pool, 3, &face, camera, mapping) == OHB_CLIP_OVERFLOW);
    face.count = 65;
    CHECK(ohb_prepare_textured(&work, pool, 3, &face, camera, mapping) == OHB_CLIP_OVERFLOW);
    face.count = 0;
    CHECK(ohb_prepare_textured(&work, NULL, 0, &face, camera, mapping) == 0);
    return 0;
}

static int scan(void) {
    OhbVertex v[] = {
        {{0,0,2}, {4,-8,-1}, 0, 0, 1},
        {{0,0,4}, {11,-11,65536}, 2u << 16, 2u << 16, 2},
        {{0,0,3}, {6,9,32768}, 7u << 16, 4u << 16, 3}
    };
    uint32_t remainder = 0;
    ohb_perspective(v, 3, &remainder);
    CHECK(v[0].position.z == 0x1000000 && v[1].position.z == 0x800000);
    CHECK(v[1].attribute[0] == 5 && v[1].attribute[1] == -5);
    CHECK(v[2].position.z == 0x2000000 / 3 && remainder == 2);
    ohb_scan_attribute(v, OHB_SCAN_SHADE, 0);
    ohb_scan_attribute(v + 1, OHB_SCAN_SHADED_PERSPECTIVE, 0);
    CHECK(v[0].attribute[2] == 0x10fff0 && v[1].attribute[2] == 65536);
    OhbVertex small = {{0,0,0}, {0,-1,0}, 6,65535,0};
    ohb_scan_attribute(&small, OHB_SCAN_DEPTH, 3);
    CHECK(small.position.z == 0x800002);
    small.position.z = 256;
    ohb_scan_attribute(&small, OHB_SCAN_RECIPROCAL, 0);
    CHECK(small.position.z == INT32_MAX && small.attribute[1] == -32768);
    CHECK(ohb_scan_row(UINT32_MAX) == -1 && ohb_scan_row(0x80000000u) == -32768);

    OhbScanEdge edges[3], reversed;
    CHECK(!ohb_build_edge(edges, &small, v));
    small.screen_y = 65536;
    OhbVertex tiny = small;
    tiny.screen_x = 0;
    tiny.screen_y = 65535;
    CHECK(ohb_build_edge(edges, &tiny, &small));
    CHECK(!edges[0].field[OHB_EDGE_X].step);
    CHECK(ohb_build_edge(edges, v, v + 1));
    CHECK(ohb_build_edge(&reversed, v + 1, v));
    CHECK(!memcmp(edges, &reversed, sizeof reversed));
    CHECK(edges[0].field[OHB_EDGE_X].step == 65534);
    CHECK(edges[0].field[OHB_EDGE_X].value == 65533);
    CHECK(ohb_build_edge(edges + 1, v + 1, v + 2));
    CHECK(ohb_build_edge(edges + 2, v + 2, v));
    unsigned pair[] = {3,3};
    for (int32_t row = 0; row < 4; ++row) {
        CHECK(ohb_scan_pair(edges, 3, row, pair));
        CHECK(pair[0] == (unsigned)(row / 2) && pair[1] == 2);
        ohb_step_edge(&edges[pair[0]]);
        ohb_step_edge(&edges[pair[1]]);
    }
    CHECK(!ohb_scan_pair(edges, 3, 4, pair));
    CHECK(edges[0].first == -1 && edges[1].first == -1 && edges[2].first == 0);
    OhbViewport view = {65536, -65536, 0, 0};
    int32_t first = 20;
    CHECK(ohb_prepare_scan(edges, 2, &first, v, 3, view, 0, 0) == OHB_CLIP_OVERFLOW);
    CHECK(first == 20);
    CHECK(ohb_prepare_scan(edges, 3, &first, v, 3, view, 0, 0) == 3);
    CHECK(first == 0 && !memcmp(edges, &reversed, sizeof reversed));
    v[2].screen_x = UINT32_MAX;
    CHECK(ohb_prepare_scan(edges, 3, &first, v, 3, view, OHB_SCAN_PERSPECTIVE, 0) == 2);
    CHECK(v[2].screen_x == UINT32_MAX && v[2].screen_y == (4u << 16));
    return 0;
}

int main(void) {
    if (steps() || intersections() || gather() || submission() || indexed_face()) return 1;
    if (scan()) return 1;
    printf("Polygon tests passed (%u-bit).\n", (unsigned)(sizeof(void *) * 8));
    return 0;
}
