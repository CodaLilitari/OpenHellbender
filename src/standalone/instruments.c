/* instruments.c - see instruments.h */
#include "instruments.h"
#include "battle.h"
#include "emblem.h"
#include "map.h"
#include "ui_sdl.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* What is not there has the colour of what is beside it, so that an edge that is made smooth does not get dark. */
static void bleed(uint32_t *p, int w, int h) {
    uint32_t *was = (uint32_t *)malloc((size_t)w * (size_t)h * 4);
    for (int pass = 0; was && pass < 3; pass++) {
        memcpy(was, p, (size_t)w * (size_t)h * 4);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            uint32_t sum[3] = { 0 }, n = 0;
            if (was[y * w + x]) continue;
            for (int dy = -1; dy < 2; dy++) for (int dx = -1; dx < 2; dx++) {
                const int a = x + dx, b = y + dy;
                const uint32_t c = a >= 0 && b >= 0 && a < w && b < h ? was[b * w + a] : 0;
                if (c) for (int k = 0; k < 3; k++) sum[k] += c >> 8 * k & 255;
                n += c != 0;
            }
            if (n) p[y * w + x] = (sum[0] / n) | (sum[1] / n) << 8 | (sum[2] / n) << 16;
        }
    }
    free(was);
}
/* Colour 0 is what one sees through. Twice as large as it is. */
static void picture(const OhbPod *pod, const OhbPalette *palette, int id, const char *name, int w, int h, int clear) {
    char path[32];
    size_t size;
    snprintf(path, sizeof path, "ART\\%s.RAW", name);
    uint8_t *raw = ohb_pod_read(pod, path, &size);
    uint32_t *p = raw && size >= (size_t)w * (size_t)h ? (uint32_t *)malloc((size_t)w * (size_t)h * 4) : NULL, *twice = NULL;
    for (int i = 0; p && i < w * h; i++) {
        const uint8_t *c = palette->colour[raw[i]];
        p[i] = clear && !raw[i] ? 0 : 0xFF000000u | (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2];
    }
    if (p) bleed(p, w, h), twice = ohb_double(p, w, h);
    if (twice) ui_sdl_picture(id, NULL, 0, 0), ui_sdl_picture(id, twice, 2 * w, 2 * h);
    free(raw), free(p), free(twice);
}
void ohb_instruments(const OhbPod *startup, const OhbPalette *palette) {
    static const char *const view[4] = { "CKPT480", "CKPT480L", "CKPT480B", "CKPT480R" }, *const held = "BMF", *const side = "LMR", *const pressed = "NPT";
    static const struct { int arm; const char *name; } weapon[] = {   /* 0x501868 and 0x501838 */
        { OHB_ARM_VALKYRIE, "VALK" }, { OHB_ARM_DISPERSION, "D4S" }, { OHB_ARM_SERVO_KINETIC, "SKL" }, { OHB_ARM_RAPID_FIRE, "F6RFL1" }, { OHB_ARM_DEAD_ON, "DOM4S" },
        { OHB_ARM_CRUISE, "C4S" }, { OHB_ARM_VIPER, "VIP4S" }, { OHB_ARM_CLUSTER, "CLS4S" }, { OHB_ARM_MIRV, "M4S" }, { OHB_ARM_GUIDED_MIRV, "MG4S" }, { OHB_ARM_MINE, "F6MINE1" },
        { OHB_ARM_SUPER, "F6SUPER" } };
    char name[16];
    for (int i = 0; i < 4; i++) picture(startup, palette, OHB_PICTURE_COCKPIT + i, view[i], 640, 480, 1);
    for (size_t i = 0; i < sizeof weapon / sizeof *weapon; i++) picture(startup, palette, OHB_PICTURE_WEAPON + weapon[i].arm, weapon[i].name, 64, 64, 1);
    for (int i = 0; i < 27; i++) {
        snprintf(name, sizeof name, "H%c%c%c480", pressed[i / 9], held[i / 3 % 3], side[i % 3]);
        picture(startup, palette, OHB_PICTURE_EVE + i, name, 280, 110, 1);
    }
}
void ohb_map_picture(const OhbWorld *w, int caves) {
    uint32_t *p = (uint32_t *)malloc(sizeof *p * OHB_MAP_SIDE * OHB_MAP_SIDE);
    if (p && ohb_map(p, w, caves)) ui_sdl_picture(OHB_PICTURE_MAP + caves, NULL, 0, 0), ui_sdl_picture(OHB_PICTURE_MAP + caves, p, OHB_MAP_SIDE, OHB_MAP_SIDE);
    free(p);
}
