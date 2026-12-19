/* Signed camera-space coordinates. Matrix entries and screen coordinates
 * are 16.16 fixed point. No assumptions about host pointer size. */
#ifndef OHB_PROJECTION_H
#define OHB_PROJECTION_H

#include <stdint.h>

typedef struct { int32_t x, y, z; } OhbVec3;
typedef struct { int32_t x, y; } OhbScreen;
typedef struct { OhbVec3 x, y, z; } OhbMatrix; /* rows */
typedef struct { int32_t sine, cosine; } OhbSinCos;
typedef struct {
    int32_t half_width, neg_half_height, center_x, center_y;
} OhbViewport;

enum {
    OHB_CLIP_RIGHT = 1, OHB_CLIP_LEFT = 2, OHB_CLIP_TOP = 4,
    OHB_CLIP_BOTTOM = 8, OHB_CLIP_BEHIND = 16
};

/* The four side planes include their edges. A point on or behind the
 * camera has only OHB_CLIP_BEHIND. No packed flags in screen coordinates. */
unsigned ohb_clip_code(OhbVec3 point);

/* Project without clipping. Signed division truncates towards zero.
 * A zero depth gives the viewport centre, matching the lifted divider. */
OhbScreen ohb_project(OhbViewport view, OhbVec3 point);

/* Each product is rounded down to the next integer before addition.
 * Translation precedes rotation. The output shift uses its low five bits. */
OhbVec3 ohb_transform(const OhbMatrix *matrix, OhbVec3 origin, OhbVec3 point,
                      unsigned shift);

/* Interpolate adjacent 16.16 samples in steps of 1/256. */
OhbSinCos ohb_interpolate(OhbSinCos start, OhbSinCos end, uint8_t fraction);

/* Build aspect-correct camera rows, then apply zoom to x and y only.
 * Width and height describe the backing picture, not the window. */
OhbMatrix ohb_camera_basis(OhbSinCos pitch, OhbSinCos bank, OhbSinCos heading,
                           OhbViewport view, unsigned width, unsigned height);
OhbMatrix ohb_camera_zoom(OhbMatrix basis, int32_t zoom);

#endif
