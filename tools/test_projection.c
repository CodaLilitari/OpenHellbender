/* Does not require game data or pcrecomp. Run from the repository root:
 * cc -std=c11 -Wall -Wextra -Werror tools/test_projection.c \
 *    src/engine/math/projection.c -o /tmp/test_projection && /tmp/test_projection
 */
#include <stdio.h>
#include "../src/engine/math/projection.h"

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "test_projection:%d: %s\n", __LINE__, #expr); return 1; \
} } while (0)

static int projection_cases(void) {
    const OhbViewport view = {319 * 65536, -143 * 65536, 320 * 65536, 216 * 65536};
    const OhbVec3 points[] = {
        {0,0,0}, {INT32_MIN,0,INT32_MIN}, {-7,7,7}, {7,-7,7},
        {8,8,7}, {-8,-8,7}, {-8,8,7}, {8,-8,7}, {INT32_MIN,0,INT32_MAX}
    };
    const unsigned codes[] = {16,16,0,0,5,10,6,9,2};
    for (unsigned i = 0; i < sizeof points / sizeof points[0]; ++i)
        CHECK(ohb_clip_code(points[i]) == codes[i]);
    OhbScreen s = ohb_project(view, points[0]);
    CHECK(s.x == view.center_x && s.y == view.center_y);
    s = ohb_project(view, points[2]);
    CHECK(s.x == 65536 && s.y == 73 * 65536);
    s = ohb_project(view, points[3]);
    CHECK(s.x == 639 * 65536 && s.y == 359 * 65536);
    OhbViewport odd = {10, -11, 0, 0};
    OhbVec3 p = {-2, 1, 3};
    s = ohb_project(odd, p);
    CHECK(s.x == -6 && s.y == -3);
    p.z = -3;
    s = ohb_project(odd, p);
    CHECK(s.x == 6 && s.y == 3);
    odd.center_x = INT32_MAX;
    s = ohb_project(odd, p);
    CHECK(s.x == INT32_MIN + 5);
    p.x = p.y = p.z = INT32_MAX;
    s = ohb_project(view, p);
    CHECK(s.x == 639 * 65536 && s.y == 73 * 65536);
    return 0;
}

static int transform_cases(void) {
    const OhbMatrix matrix = {
        {32768,32768,32768}, {-32768,-32768,-32768}, {0,0,65536}
    };
    OhbVec3 camera = {20,40,60}, point = {21,41,61};
    OhbVec3 p = ohb_transform(&matrix, camera, point, 0);
    CHECK(p.x == 0 && p.y == -3 && p.z == 1);
    p = ohb_transform(&matrix, camera, point, 33);
    CHECK(p.x == 0 && p.y == -6 && p.z == 2);
    point.z = INT32_MIN;
    camera.z = 1;
    p = ohb_transform(&matrix, camera, point, 0);
    CHECK(p.z == INT32_MAX);
    p = ohb_transform(&matrix, camera, point, 31);
    CHECK(p.z == INT32_MIN);
    return 0;
}

static int camera_cases(void) {
    const OhbSinCos zero = {0,65536}, quarter = {65536,0};
    const OhbSinCos next = {1608,65516};
    const OhbViewport square = {65536,-65536,0,0};
    OhbSinCos s = ohb_interpolate(zero, next, 255);
    CHECK(s.sine == 1601 && s.cosine == 65517);
    OhbMatrix m = ohb_camera_basis(zero, zero, zero, square, 640, 480);
    CHECK(m.x.x == 65536 && m.y.y == 65536 && m.z.z == 65536);
    CHECK(!m.x.y && !m.x.z && !m.y.x && !m.y.z && !m.z.x && !m.z.y);
    m = ohb_camera_basis(zero, zero, quarter, square, 640, 240);
    CHECK(m.x.z == -131072 && m.z.x == 65536 && m.y.y == 65536);
    m = ohb_camera_zoom(m, 0xc000);
    CHECK(m.x.z == -174762 && m.z.x == 65536 && m.y.y == 87381);
    m = ohb_camera_basis(quarter, zero, zero, square, 320, 400);
    CHECK(m.x.x == 43690 && m.z.y == -65536 && m.y.z == 65536);
    m = ohb_camera_basis(zero, quarter, zero, square, 320, 200);
    CHECK(m.x.y == 87381 && m.y.x == -65536 && m.z.z == 65536);
    m = ohb_camera_zoom(m, 0);
    CHECK(!m.x.y && !m.y.x && m.z.z == 65536);
    return 0;
}

int main(void) {
    if (projection_cases() || transform_cases() || camera_cases()) return 1;
    printf("Projection tests passed (%u-bit).\n", (unsigned)(8 * sizeof(void *)));
    return 0;
}
