/* paths.c - see paths.h */
#include "paths.h"
#include "lines.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void ohb_paths_read(OhbPath path[OHB_PATHS], const char *text) {
    OhbLines l = { text };
    int32_t n = 0;
    memset(path, 0, OHB_PATHS * sizeof *path);
    if (ohb_numbers(&l, &n, 1) != 1) return;
    for (int i = 0; i < n && i < OHB_PATHS; i++) {
        int32_t v[3] = { 0, 0, 0 };
        ohb_line(&l, NULL, 0), ohb_line(&l, NULL, 0);    /* a row of stars, and what the numbers are */
        if (ohb_numbers(&l, v, 3) != 3 || v[0] < 0 || v[0] > OHB_PATH_POINTS) return;
        for (int k = 0; k < v[0]; k++) if (ohb_numbers(&l, path[i].point[k], 3) != 3) return;
        path[i].points = v[0], path[i].ground = v[1], path[i].round = v[2];
    }
}
int ohb_paths_load(OhbPath path[OHB_PATHS], const OhbPod *game, const char *name) {
    char file[64];
    memset(path, 0, OHB_PATHS * sizeof *path);
    if (!name[0]) return 1;
    snprintf(file, sizeof file, "DATA\\%s", name);
    char *text = (char *)ohb_pod_read(game, file, NULL);
    if (!text) return 0;
    ohb_paths_read(path, text);
    free(text);
    return 1;
}
