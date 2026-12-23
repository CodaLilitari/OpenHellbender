/*
 * level.h - a level's list of files and numbers, LEVELS\<level>.LVL, in the
 * order in which the original reads them (0x44BA00). Everything else about a
 * level is in the files it names, all of them in GAME.POD.
 */
#ifndef OHB_LEVEL_H
#define OHB_LEVEL_H

#include "pod.h"

typedef char OhbName[40];
typedef struct { int32_t direction[3], ambient; } OhbSun;   /* 16.16: where its light goes, and what there is without it */

typedef struct {
    int32_t version;                                     /* 4 */
    OhbName briefing, heights, ground, palette, textures;    /* DATA\*.TXT .RAW .CLR, ART\*.ACT, DATA\*.TEX */
    OhbName quakes, pickups, animations, tunnels;            /* .QKE .PUP .ANI .TDF */
    OhbName sky, sky_palette;                                /* ART\*.RAW, or stars.vox and space.vox; .ACT */
    OhbName things, objectives, music, fog, light;           /* DATA\*.DEF .NAV, MUSIC\*.MOD, FOG\*.FOG .LTE */
    OhbSun  outside, inside;                             /* above the ground, and in the caves */
    int32_t fog_colour;                                  /* its number in the palette */
    OhbName film[5];                                     /* 2, 0 and 3 before the mission, 1 and 4 when it is won (0x45B9F0, 0x45BA50); "null" for none */
    int32_t clouds;                                      /* how high they are, in half units */
    OhbName paths, lamps;                                /* .CRS .GLT */
    int32_t unknown;                                     /* 0, and 255 in JURASIC */
    int32_t track;                                       /* of the disc */
    OhbName briefing_film, lost_film;                    /* after those before it; when the mission has failed */
    int32_t weather;                                     /* 1 snow, 2 rain, 4 lightning */
    int32_t wind[2];                                     /* the clouds' way in a second, 0x1000000 for a whole picture of them */
    int32_t lightning[2];                                /* seconds in 16.16: at least, and up to so much more */
} OhbLevelFile;

void ohb_level_read(OhbLevelFile *l, const char *text);
/* 0 when the archive has no such level. */
int  ohb_level_load(OhbLevelFile *l, const OhbPod *game, const char *level);

#endif
