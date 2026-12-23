/* pickups.c - see pickups.h */
#include "pickups.h"
#include "lines.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void ohb_pickups_read(OhbPickups *p, const char *text) {
    OhbLines l = { text };
    int32_t n = 0, v[4];
    memset(p, 0, sizeof *p);
    ohb_numbers(&l, &n, 1);
    while (p->pickups < n && p->pickups < OHB_PICKUPS && ohb_numbers(&l, v, 4) == 4) p->pickup[p->pickups++] = (OhbPickup){ { v[0], v[1], v[2] }, v[3] };
}
int ohb_pickups_load(OhbPickups *p, const OhbPod *game, const char *name) {
    char file[64];
    memset(p, 0, sizeof *p);
    if (!name[0]) return 1;
    snprintf(file, sizeof file, "DATA\\%s", name);
    char *text = (char *)ohb_pod_read(game, file, NULL);
    if (!text) return 0;
    ohb_pickups_read(p, text);
    free(text);
    return 1;
}
