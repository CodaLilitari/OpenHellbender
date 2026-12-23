/*
 * weather.h - rain, snow, lightning and the stars: what is drawn as lines and
 * points about the eye (0x49C9B0, 0x49CE80, 0x49D290, 0x450500, 0x4506E0).
 */
#ifndef OHB_WEATHER_H
#define OHB_WEATHER_H

#include "art.h"
#include "ground.h"
#include "level.h"

enum { OHB_SNOW = 1, OHB_RAIN = 2, OHB_LIGHTNING = 4 };  /* OhbLevelFile.weather */

typedef struct {
    int32_t next;                                        /* till the lightning strikes again, 16.16 seconds */
    int32_t flash;                                       /* how long it still lights everything */
    int32_t bolt[3];                                     /* where it comes out of the clouds */
    int32_t thunder;                                     /* till it is heard, or 0 */
    uint32_t seed;
} OhbWeather;

/* A line, or a point where both ends are one place; in units, from the eye. */
typedef struct {
    float from[3], width;                                /* never thinner than about a pixel */
    float to[3], alpha;
    float colour[4];
} OhbStroke;
enum { OHB_WEATHER_STROKES = 3200 };                     /* the most of them there can be */

/* 1 when lightning strikes in this step, and 2 when its thunder begins. */
int   ohb_weather_step(OhbWeather *w, const OhbLevelFile *level, const int32_t eye[3], int32_t seconds);
/* How much of all light the lightning gives now, 0 to 1. */
float ohb_weather_flash(const OhbWeather *w);
/* As seen from an eye that moves so fast (units a second), so long after the flight began. */
int   ohb_weather_strokes(const OhbWeather *w, const OhbLevelFile *level, const OhbPalette *palette, const OhbHeights *h,
                          const int32_t eye[3], const float velocity[3], double seconds, OhbStroke *out);

#endif
