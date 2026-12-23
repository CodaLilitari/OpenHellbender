/* wave_at.h - what a sound is between two of its samples: a curve through the four about the place, part of the way from the second to the third. */
#ifndef OHB_WAVE_AT_H
#define OHB_WAVE_AT_H

static inline float ohb_between(const float s[4], float part) {
    const float a = (s[2] - s[0]) * 0.5f, b = s[0] - 2.5f * s[1] + 2.0f * s[2] - 0.5f * s[3], c = (s[3] - s[0]) * 0.5f + 1.5f * (s[1] - s[2]);
    return ((c * part + b) * part + a) * part + s[1];
}

#endif
