/* caves.c - see caves.h */
#include "caves.h"
#include "../math/fixed.h"
#include "../math/way.h"

#include <string.h>

enum { M = OHB_CELLS - 1, HIGH_ENOUGH = 0x500 };         /* of a cave's heights: 5 units */

/* ---- cells ------------------------------------------------------------- */
static int counted(const int16_t low[4], const int16_t high[4], int32_t more) {
    int n = 0;
    for (int i = 0; i < 4; i++) n += high[i] - low[i] > more;
    return n;
}
static int corners(const OhbHeights *h, int x, int z, int16_t low[4], int16_t high[4]) {
    for (int i = 0; i < 4; i++) {
        const OhbCave *c = &h->cave[(z + (i >> 1)) & M][(x + (i == 1 || i == 2)) & M];
        low[i] = c->floor, high[i] = c->ceiling;
    }
    return counted(low, high, 0);
}
int ohb_cave_at(const OhbHeights *h, int x, int z) {
    int16_t low[4], high[4];
    if (!corners(h, x, z, low, high)) return 0;
    const OhbBlock *box = &h->cave_box[z & M][x & M];
    int fills = 1, open = 0;
    for (int i = 0; i < 4; i++) fills = fills && box->top >= high[i] && box->bottom <= low[i], open += !high[i];
    return fills ? 0 : open >= 3 ? 2 : 1;
}
/* Which of 0, 4 and 5 it is (0x498C30). */
static uint8_t room(const OhbHeights *h, int x, int z) {
    int16_t low[4], high[4], under[4], over[4];
    corners(h, x, z, low, high);
    if (counted(low, high, HIGH_ENOUGH) <= 1) return 0;
    const OhbBlock *box = &h->cave_box[z & M][x & M];
    for (int i = 0; i < 4; i++) under[i] = box->bottom, over[i] = box->top;
    if (box->bottom == box->top || counted(low, under, HIGH_ENOUGH) > 2) return 5;
    return counted(over, high, HIGH_ENOUGH) > 2 ? 4 : 0;
}
/* From one cell to those next to it, as deep as the original goes; never beyond the map's edge (0x476320). */
static void spread(uint8_t cell[OHB_CELLS][OHB_CELLS], const OhbHeights *h, int x, int z, int deep) {
    while (deep <= 256 && x >= 0 && z >= 0 && x < OHB_CELLS && z < OHB_CELLS && !cell[z][x]) {
        cell[z][x] = 1;
        const int is = ohb_cave_at(h, x, z);
        if (!is) return;
        cell[z][x] = is == 2 ? 3 : 2, deep++;
        spread(cell, h, x + 1, z, deep), spread(cell, h, x - 1, z, deep), spread(cell, h, x, z + 1, deep);
        z--;
    }
}
void ohb_caves(uint8_t cell[OHB_CELLS][OHB_CELLS], const OhbHeights *h) {
    for (int z = 0; z < M; z++) for (int x = 0; x < M; x++) if (ohb_cave_at(h, x, z)) spread(cell, h, x, z, 0);
    for (int z = 0; z < OHB_CELLS; z++) for (int x = 0; x < OHB_CELLS; x++) if (cell[z][x] == 2) cell[z][x] = room(h, x, z);
}

/* ---- what is in sight -------------------------------------------------- */
/* From the ship's cell to those next to it (0x475C60). */
static void reach(OhbSight *s, const OhbHeights *h, int i, int k, int maps) {
    while (i >= 0 && k >= 0 && i < OHB_ABOUT && k < OHB_ABOUT && !s->cell[k][i]) {
        s->cell[k][i] = 1;
        const int x = (s->x + i) & M, z = (s->z + k) & M, is = ohb_cave_at(h, x, z);
        if (!is) return;
        if (maps) s->map[z][x] = is == 2 ? 152 : 31;
        s->cell[k][i] = is == 2 ? 3 : 2, s->open |= is == 2;
        reach(s, h, i + 1, k, maps), reach(s, h, i - 1, k, maps), reach(s, h, i, k + 1, maps);
        k--;
    }
}
/* A corner of the map at height 0 is ahead of the eye. */
static int is_ahead(const int32_t eye[3], const int32_t ahead[3], int x, int z) {
    const int32_t at[3] = { ohb_signed32((uint32_t)x << 19), 0, ohb_signed32((uint32_t)z << 19) };
    int64_t along = 0;
    for (int i = 0; i < 3; i++) along += (int64_t)(i == 1 ? at[i] - eye[i] : ohb_less(at[i], eye[i])) * ahead[i];
    return along >= 0;
}
void ohb_sight_ahead(OhbSight *s, const OhbHeights *h, const int32_t eye[3], const int32_t ahead[3]) {
    const int32_t x = ohb_cell(eye[0]), z = ohb_cell(eye[2]), level = eye[1] / 256 / 128;
    s->ground = s->caves = 0;
    for (int k = z - 10; k <= z + 10; k++) for (int i = x - 10; i <= x + 10; i++) {
        const int ground = !h->ground[k & M][i & M].height, cave = !h->cave[k & M][i & M].ceiling;
        if (level <= 6 && level >= -6) {                 /* within three units of where the one becomes the other: any hole will do */
            if (ground && cave) s->ground = s->caves = 1;
        } else {
            if (ground && !s->ground) s->ground = is_ahead(eye, ahead, i, k);
            if (cave && !s->caves) s->caves = is_ahead(eye, ahead, i, k);
        }
    }
}
void ohb_sight_about(OhbSight *s, const OhbHeights *h, const int32_t eye[3], const int32_t ship[3]) {
    s->x = (ohb_cell(ship[0]) - OHB_ABOUT / 2) & M, s->z = (ohb_cell(ship[2]) - OHB_ABOUT / 2) & M, s->open = 0;
    memset(s->cell, 0, sizeof s->cell);
    if (ship[1] < 0 || eye[1] < 0 || s->ground) reach(s, h, OHB_ABOUT / 2, OHB_ABOUT / 2, s->map && ship[1] < 0);
    if (!s->open && eye[1] < 0) s->ground = s->caves = 0;
}
int ohb_sight_near(const OhbSight *s, const int32_t eye[3], const int32_t at[3]) {
    const int32_t x = ohb_less(at[0], eye[0]), z = ohb_less(at[2], eye[2]), most = 80 << 16;
    if (((eye[1] < 0 && at[1] > 0) || (eye[1] > 0 && at[1] < 0)) && !(s->ground && s->caves)) return 0;
    if (x > most || x < -most || z > most || z < -most) return 0;
    if (at[1] >= 0) return 1;
    const int32_t i = (ohb_cell(at[0]) - s->x) & M, k = (ohb_cell(at[2]) - s->z) & M;
    return i < OHB_ABOUT && k < OHB_ABOUT && s->cell[k][i];
}
