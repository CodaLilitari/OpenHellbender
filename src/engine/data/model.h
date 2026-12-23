/*
 * model.h - what stands and flies in a level: MODELS\*.BIN and *.TXT.
 *
 * A .BIN is one of the original's display lists (docs/renderer.md): a scale,
 * vertices, then textures and the faces that have them. Two begin with command
 * 32 and name several others, which they change into one after the other. A
 * .TXT has parts, each with its own vertices, that turn and move from frame to
 * frame.
 */
#ifndef OHB_MODEL_H
#define OHB_MODEL_H

#include "pod.h"
#include "../math/projection.h"

/* A corner of a triangle, laid out as the graphics card takes it. */
typedef struct {
    float    at[3];                                      /* units, from its part's own middle: x right, y up, z ahead */
    float    u, v;                                       /* 0 to 1 */
    int16_t  normal[3];                                  /* its face's, 32767 for 1 */
    uint16_t material;
} OhbModelCorner;

typedef struct {
    char    texture[16];                                 /* "MOBOSLMP.RAW", or empty: */
    uint8_t dark, bright;                                /* ... colours of the palette, by the light that falls on it */
} OhbMaterial;

typedef struct { int first, corners, parent; int32_t toughness; float low[3], high[3]; } OhbModelPart;

/* How a part lies at a frame, as rows of its axes, and where its middle is. */
typedef struct { float axis[3][3], at[3]; } OhbPose;

typedef struct {
    OhbModelCorner *corner;                              /* three to a triangle, against the clock from its front */
    int corners;
    OhbMaterial  *material;
    int materials;
    OhbModelPart *part;
    int parts;
    int frames;                                          /* 1: it does not move by itself */
    float frame_seconds;
    /* A .TXT's: each part's angles and middle for each frame, frames x parts. */
    int32_t (*angle)[3], (*middle)[3];
    int32_t whole_angle[3], whole_middle[3];
    float   scale;                                       /* its numbers times this are units */
    /* A changing .BIN's: every corner's place for each frame, frames x corners. */
    float (*shape)[3];
} OhbModel;

/* 0 when there is no such model or it is not one. For ohb_model_free either way. */
int  ohb_model_load(OhbModel *m, const OhbPod *game, const char *name);
void ohb_model_free(OhbModel *m);

/* A part's pose, seconds after the model's first frame, in between two frames. */
OhbPose ohb_model_pose(const OhbModel *m, int part, double seconds);
/* The box about all of it as it is at first, and its radius as the original
 * has it: to the farthest of the box's corners, or in a .TXT to the high one. */
float ohb_model_bounds(const OhbModel *m, float low[3], float high[3]);

#endif
