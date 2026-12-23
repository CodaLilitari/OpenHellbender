/*
 * lamps.h - DATA\*.GLT: the lamps in a level's ground, boxes and caves. A face
 * with the texture of a lamp is one (0x48BD60 finds them): it lights what is
 * near it and in front of it, and some of them blink.
 */
#ifndef OHB_LAMPS_H
#define OHB_LAMPS_H

#include "terrain.h"

typedef struct {
    char    name[3][16];                                 /* its texture when it is on, off and broken: "ZLTE1ON.RAW" */
    int32_t reach;                                       /* cells, 16.16 */
    int32_t bright;                                      /* 16.16; above 1 where two of them do not add up to more than one */
    int32_t on, off;                                     /* seconds, when it blinks */
    int32_t shines;                                      /* OHB_SHINES_...: what there is of it */
    int32_t begins_on;
    int32_t toughness, blinks_at;                        /* with no more than that left of it, it blinks */
} OhbLampKind;
enum { OHB_SHINES_AROUND = 1, OHB_SHINES_AHEAD = 2 /* 45 degrees to each side of straight ahead */, OHB_SHINES_NEAR = 4 /* a cell */ };

typedef enum { OHB_LAMP_ON, OHB_LAMP_OFF, OHB_LAMP_BROKEN } OhbLampState;
typedef struct {
    int     kind;
    int     x, z, layer, side;                           /* the face: its cell; an OHB_HIT_... ; a box's side */
    int32_t at[3];                                       /* the face's middle, 16.16 */
    float   way[3];                                      /* where it looks */
    int     blinks;
    int32_t since;                                       /* how long it has been as it is */
    int32_t left;                                        /* how many more shots it takes */
    OhbLampState state;
} OhbLamp;

typedef struct { OhbLampKind *kind; OhbLamp *lamp; int kinds, lamps; } OhbLamps;

/* The kinds, and every face of them. A level without the file has none: 1. 0 only without memory. */
int  ohb_lamps_load(OhbLamps *l, const OhbPod *game, const char *name, const OhbTerrain *t);
void ohb_lamps_free(OhbLamps *l);
/* As in the original, those farther than 10 cells away stand still. */
void ohb_lamps_step(OhbLamps *l, const int32_t eye[3], int32_t seconds);   /* those near the eye, or with NULL all of them */
/* The texture word of a lamp's face. */
/* A shot has come from one place to another, and met something there: 1 when a lamp is broken by it (0x48C800). */
int  ohb_lamps_shot(OhbLamps *l, OhbTerrain *t, const int32_t at[3], const int32_t was[3]);
uint16_t *ohb_lamp_face(OhbTerrain *t, const OhbLamp *lamp);
/* The light of all of them at a place, 0 to 0xFFFF (0x48B550, which looks at ten at the most). */
int32_t ohb_lamps_light(const OhbLamps *l, const int32_t at[3]);

#endif
