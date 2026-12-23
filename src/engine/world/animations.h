/*
 * animations.h - DATA\*.ANI: textures of the ground, the boxes and the caves
 * that are several pictures, one after the other (0x425D50, 0x426060).
 */
#ifndef OHB_ANIMATIONS_H
#define OHB_ANIMATIONS_H

#include "terrain.h"

typedef struct {
    int     texture;                                     /* its number in the terrain's list, or -1: nothing has it */
    int     frames;
    int32_t period;                                      /* seconds a picture, 16.16 */
    char    (*frame)[16];                                /* the pictures' names */
} OhbAnimation;
typedef struct { OhbAnimation *animation; int animations; } OhbAnimations;

int  ohb_animations_load(OhbAnimations *a, const OhbPod *game, const char *name, const OhbTerrain *t);   /* 0 only without memory */
void ohb_animations_free(OhbAnimations *a);
/* Which of its pictures it shows so long after the flight began. */
int  ohb_animation_frame(const OhbAnimation *a, double seconds);

#endif
