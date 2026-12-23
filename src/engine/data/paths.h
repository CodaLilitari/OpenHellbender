/*
 * paths.h - DATA\*.CRS: the ways that things of a level go along, from point to
 * point (the original's loader is 0x49D7D0). The records are the original's.
 */
#ifndef OHB_PATHS_H
#define OHB_PATHS_H

#include "pod.h"

enum { OHB_PATHS = 20, OHB_PATH_POINTS = 150 };
typedef struct {
    int32_t ground;                                      /* on the ground */
    int32_t points;                                      /* 0: there is none here */
    int32_t round;                                       /* from the last on to the first, and not back again */
    int32_t point[OHB_PATH_POINTS][3];
} OhbPath;

void ohb_paths_read(OhbPath path[OHB_PATHS], const char *text);
int  ohb_paths_load(OhbPath path[OHB_PATHS], const OhbPod *game, const char *name);   /* 0 when there is no such file */

#endif
