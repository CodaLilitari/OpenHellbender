/* weather.c - see weather.h */
#include "weather.h"
#include "../math/fixed.h"

#include <math.h>
#include <string.h>

enum { ONE = 0x10000, STARS = 1000, DROPS = 600 /* the original has 300 */, FLASH = 0x8000, BOLT = 200 };

static uint32_t next(uint32_t *seed) { *seed = *seed * 1664525u + 1013904223u; return *seed >> 8; }
static float unit(uint32_t *seed) { return (float)(next(seed) & 0xFFFF) / 65536.0f; }
static int32_t wrap(uint32_t v) { return ohb_signed32(v << 6) >> 6; }

int ohb_weather_step(OhbWeather *w, const OhbLevelFile *level, const int32_t eye[3], int32_t seconds) {
    int sounds = 0;
    if (!(level->weather & OHB_LIGHTNING) || eye[1] < 0) { w->flash = 0; return 0; }
    w->flash = w->flash > seconds ? w->flash - seconds : 0;
    if (w->thunder && (w->thunder -= seconds) <= 0) w->thunder = 0, sounds = 2;
    if ((w->next -= seconds) > 0) return sounds;
    /* Somewhere within 40 units of the ship. */
    const int first = !w->seed;
    const int32_t span = level->lightning[1] > 0 ? level->lightning[1] : ONE;
    if (first) w->seed = 1;
    w->next = level->lightning[0] + (int32_t)((next(&w->seed) << 8 | (next(&w->seed) & 0xFF)) % (uint32_t)span) + 1;
    if (first) return sounds;
    for (int i = 0; i < 3; i += 2) w->bolt[i] = wrap((uint32_t)eye[i] + next(&w->seed) % (80u * ONE) - 40u * ONE);
    w->bolt[1] = level->clouds * 0x8000, w->flash = FLASH;
    double far = 0;
    for (int i = 0; i < 3; i++) { const double d = i == 1 ? w->bolt[i] - eye[i] : wrap((uint32_t)w->bolt[i] - (uint32_t)eye[i]); far += d * d; }
    w->thunder = (int32_t)(sqrt(far) * 7.3982e-07) * ONE + 1;   /* whole seconds: one for about 20 units, as the original has it */
    return sounds | 1;
}
/* All at once, then flickering out. */
float ohb_weather_flash(const OhbWeather *w) {
    const float left = (float)w->flash / FLASH;
    return left <= 0 ? 0 : left > 0.75f ? 1.0f : left > 0.6f ? 0.35f : left / 0.6f * 0.8f;
}

/* ---- as lines and points */
static OhbStroke *stroke(OhbStroke *s, float x, float y, float z, float width, float alpha, const float colour[3]) {
    s->from[0] = s->to[0] = x, s->from[1] = s->to[1] = y, s->from[2] = s->to[2] = z;
    s->width = width, s->alpha = alpha;
    memcpy(s->colour, colour, 3 * sizeof *colour), s->colour[3] = 1;
    return s;
}
static void colour_of(const OhbPalette *p, int i, float out[3]) { for (int a = 0; a < 3; a++) out[a] = (float)p->colour[i][a] / 255.0f; }

/* A thousand of them in the upper half, in the palette's first 32 colours; in space.vox as many again. */
static int stars(const OhbPalette *p, int all_around, OhbStroke *out) {
    uint32_t seed = 1996;
    int n = 0;
    for (int i = 0; i < STARS; i++) {
        float x = unit(&seed) * 128 - 64, y = unit(&seed) * 128, z = unit(&seed) * 128 - 64, c[3];
        const float far = 4000.0f / (sqrtf(x * x + y * y + z * z) + 0.01f);
        colour_of(p, (int)(next(&seed) & 31), c);
        x *= far, y *= far, z *= far;
        stroke(&out[n++], x, y, z, 0, 1, c);
        if (all_around) stroke(&out[n++], z, -y, x, 0, 1, c);
    }
    return n;
}
/* Drops fill a cube of 16 units about the eye, and go round in it: they fall
 * straight, and it is the eye that moves. */
static int drops(int snow, const int32_t eye[3], const float velocity[3], double seconds, OhbStroke *out) {
    static const float rain_colour[3] = { 0.62f, 0.66f, 0.72f }, snow_colour[3] = { 1, 1, 1 };
    const double fall = snow ? 4.8828125 : 9.765625;     /* units a second: 0xFFFB1E00 and 0xFFF63C00 */
    float way[3] = { velocity[0] / 30.0f, 1.0f + velocity[1] / 30.0f, velocity[2] / 30.0f };
    const float length = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    uint32_t seed = 7;
    for (int i = 0; i < DROPS; i++) {
        float at[3];
        for (int a = 0; a < 3; a++) {
            const double v = unit(&seed) * 16.0 - (a == 1 ? fall * seconds : 0) - (double)eye[a] / 65536.0 + 8.0;
            at[a] = (float)(v - 16.0 * floor(v / 16.0)) - 8.0f;
        }
        /* None comes and goes at the cube's sides at once. */
        const float far = sqrtf(at[0] * at[0] + at[1] * at[1] + at[2] * at[2]), alpha = far > 8 ? 0 : far > 5 ? (8 - far) / 3 : 1;
        OhbStroke *s = stroke(&out[i], at[0], at[1], at[2], snow ? 0.035f : 0.006f, snow ? alpha * 0.9f : alpha * 0.45f, snow ? snow_colour : rain_colour);
        if (!snow && length > 0.01f) for (int a = 0; a < 3; a++) s->to[a] += way[a] / length * 0.30517578f;
    }
    return DROPS;
}
/* A bolt goes down from the clouds in steps, with branches, and is another one
 * each time it is drawn (0x49D640, 0x49D4C0). */
static int branch(uint32_t *seed, const OhbHeights *h, const int32_t eye[3], int32_t at[3], int forks, float width, OhbStroke *out, int n, int most) {
    static const float colour[3] = { 0.82f, 0.88f, 1.0f };
    for (int step = 0; step < 90 && n < most; step++) {
        const int32_t was[3] = { at[0], at[1], at[2] };
        at[0] = wrap((uint32_t)at[0] + (next(seed) & 0x1FFFF) - ONE), at[2] = wrap((uint32_t)at[2] + (next(seed) & 0x1FFFF) - ONE);
        at[1] -= (int32_t)(next(seed) & 0x3FFFF);
        OhbStroke *s = stroke(&out[n++], 0, 0, 0, width, 1, colour);
        for (int a = 0; a < 3; a++) {
            s->from[a] = (float)(a == 1 ? was[1] - eye[1] : wrap((uint32_t)was[a] - (uint32_t)eye[a])) / 65536.0f;
            s->to[a] = (float)(a == 1 ? at[1] - eye[1] : wrap((uint32_t)at[a] - (uint32_t)eye[a])) / 65536.0f;
        }
        if (at[1] <= ohb_ground_at(h, at[0], at[2]) || (!forks && step > 4)) break;
        if (forks && !(next(seed) & 7)) {
            int32_t side[3] = { at[0], at[1], at[2] };
            n = branch(seed, h, eye, side, 0, width * 0.5f, out, n, most);
        }
    }
    return n;
}

int ohb_weather_strokes(const OhbWeather *w, const OhbLevelFile *level, const OhbPalette *palette, const OhbHeights *h,
                        const int32_t eye[3], const float velocity[3], double seconds, OhbStroke *out) {
    const int32_t clouds = level->clouds * 0x8000;
    const uint8_t *top = palette->colour[240];
    int n = 0;
    if (palette->stars || (eye[1] > clouds && !top[0] && !top[1] && !top[2])) n += stars(palette, palette->stars == OHB_SKY_SPACE, out);
    if (palette->stars || eye[1] < 0 || eye[1] > clouds || ohb_above(h, eye[0], eye[1], eye[2]) != OHB_OPEN) return n;
    if (level->weather & OHB_SNOW) n += drops(1, eye, velocity, seconds, out + n);
    if (level->weather & OHB_RAIN) n += drops(0, eye, velocity, seconds, out + n);
    if (w->flash > FLASH / 4) {
        uint32_t seed = (uint32_t)(seconds * 30.0) * 2654435761u + 1u;
        int32_t at[3] = { w->bolt[0], w->bolt[1], w->bolt[2] };
        n = branch(&seed, h, eye, at, 1, 0.16f, out, n, n + BOLT);
    }
    return n;
}
