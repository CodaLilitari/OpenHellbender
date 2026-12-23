/*
 * model.h - what stands and flies in a level: MODELS\*.BIN and *.TXT.
 *
 * A .BIN is one of the original's display lists (docs/renderer.md): a scale,
 * vertices, then textures and the faces that have them. Some begin with command
 * 32 and name several others, which they change into one after the other; and
 * some have textures that change, as a flame's. A .TXT has parts, each with its own vertices, that turn and move from frame to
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
    uint8_t dark, bright;                                /* ... colours of the palette, by the light that falls on it; by u where it glows */
    uint8_t glows;                                       /* light does nothing to it, and where the palette's colour 0 is, there is nothing */
    uint8_t pictures;                                    /* it is each of so many others in turn, which come after it, */
    float   seconds;                                     /* for so long each */
} OhbMaterial;

typedef struct {
    int first, corners, parent;
    int first_point, points;
    int32_t toughness;
    int leg;                                             /* it can be shot off by itself */
    float low[3], high[3];
} OhbModelPart;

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
    int32_t (*point)[3];                                 /* its points as they stand in the file: a .BIN's guns, and where it can be hit, go by their numbers */
    int     points;
    int32_t divisor;                                     /* ... and what they are to be divided by */
    /* A changing .BIN's: every corner's place for each frame, frames x corners. */
    float (*shape)[3];
} OhbModel;

/* 0 when there is no such model or it is not one. For ohb_model_free either way. */
int  ohb_model_load(OhbModel *m, const OhbPod *game, const char *name);
void ohb_model_free(OhbModel *m);

/* A part's pose, seconds after the model's first frame, in between two frames. */
OhbPose ohb_model_pose(const OhbModel *m, int part, double seconds);
/* A point of a .BIN, or the middle of a .TXT's part, by its number (0x406AC0). */
void ohb_model_point(const OhbModel *m, int n, double seconds, int32_t out[3]);
/* The box about all of it as it is at first, the middle of its points, how far
 * it goes to either side, and its radius as the original has it: to the
 * farthest of the box's corners, or in a .TXT to the high one. 16.16 (0x473EE0, 0x46D760). */
int32_t ohb_model_box(const OhbModel *m, int32_t low[3], int32_t high[3], int32_t middle[3], int32_t reach[3]);

#endif
