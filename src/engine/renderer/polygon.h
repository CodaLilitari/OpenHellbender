#ifndef OHB_POLYGON_H
#define OHB_POLYGON_H

#include "../math/projection.h"

/* A camera-space vertex. The four interpolated attributes keep their
 * integer representation until the selected span or D3D path reads them. */
typedef struct {
    OhbVec3 position;
    int32_t attribute[3];
    uint32_t screen_x, screen_y;
    int32_t extra;
} OhbVertex;

typedef enum {
    OHB_RIGHT, OHB_LEFT, OHB_TOP, OHB_BOTTOM
} OhbPlane;

/* Inside is always the first endpoint. Equal indices mean a direct copy.
 * Keeping indices here allows the host to call an individual reference
 * intersection routine while the rest of the pass stays native. */
typedef struct { unsigned inside, outside; } OhbClipStep;

typedef enum { OHB_REJECT, OHB_COPY, OHB_CLIP } OhbGatherAction;
typedef struct { OhbGatherAction action; uint32_t common; } OhbGather;

/* On input, screen_x contains either an outcode with bit 31 set or a
 * nonnegative (possibly biased) coordinate. Only the low byte rejects. */
OhbGather ohb_gather(const OhbVertex *vertices, unsigned count);

/* The original uses a signed 64-bit dot product with wraparound.
 * Expose the bit pattern to callers that must preserve its high word. */
typedef struct { OhbVec3 normal; int32_t constant; } OhbFacePlane;
typedef struct { uint64_t dot; int visible; } OhbFacing;
OhbFacing ohb_facing(OhbFacePlane plane, OhbVec3 camera);

/* Zero means that the polygon's texture coordinates are already final. */
unsigned ohb_texture_divisor(uint32_t dimension);
int32_t ohb_texture_coord(int32_t value, unsigned divisor, int32_t offset);

/* Shading for command 24. Diffuse and final intensity are in [0, 65535]. */
typedef struct { uint32_t diffuse, intensity; } OhbLighting;
OhbLighting ohb_polygon_light(OhbVec3 normal, OhbVec3 light, int32_t ambient);
uint32_t ohb_polygon_color(int32_t selector, int32_t low, int32_t high, int32_t mix);

/* Build the ordered edge list. Return -1 for insufficient output capacity.
 * Points exactly on a side plane are outside during polygon clipping. */
int ohb_clip_steps(OhbPlane plane, const OhbVec3 *points, unsigned count,
                   OhbClipStep *steps, unsigned capacity);

/* Interpolate an edge crossing. The caller supplies the destination's
 * previous screen_y, which survives until projection. */
OhbVertex ohb_intersect(OhbPlane plane, const OhbVertex *inside,
                        const OhbVertex *outside, uint32_t screen_y);

/* Correct a zero depth or the first off-plane component, X before Y. */
OhbVec3 ohb_clamp_point(OhbVec3 p);

/* Caller-owned workspace for preparing a textured polygon without a
 * runtime or address map. Zero it before first use. Slots retain screen_y
 * until projection, just as they do in the four separate clipping passes. */
enum { OHB_GATHER_SLOTS = 64, OHB_CLIP_SLOTS = 32 };
typedef struct { OhbVertex side[4][OHB_CLIP_SLOTS]; } OhbClipWorkspace;
typedef struct {
    OhbFacePlane plane;
    const uint32_t *indices;
    unsigned count;
} OhbIndexedFace;
typedef struct {
    uint32_t dimension;
    int32_t offset_u, offset_v;
} OhbTextureMapping;

enum { OHB_INVALID_FACE = -1, OHB_CLIP_OVERFLOW = -2 };

/* Return a drawable vertex count, zero if discarded, or a negative error.
 * The output is in work->side[OHB_BOTTOM]. A screen_x of UINT32_MAX
 * marks an intersection that still needs projecting. The input pool and
 * indices must be separate from work. No input is modified. */
int ohb_prepare_textured(OhbClipWorkspace *work, const OhbVertex *pool,
                         unsigned pool_count, const OhbIndexedFace *face,
                         OhbVec3 camera, OhbTextureMapping texture);

/* Finalize screen coordinates exactly once before scan or submission.
 * Only vertices projected earlier carry a positive widescreen bias. */
OhbScreen ohb_polygon_screen(OhbViewport view, const OhbVertex *v, uint32_t bias);

#endif
