/* resample.h - optional band-limited interpolation for the standalone mixer.
 * One table per device. Build it before asking for any sound. */
#ifndef OHB_RESAMPLE_H
#define OHB_RESAMPLE_H

#include <stdint.h>

enum { OHB_TAPS = 48, OHB_PHASES = 256, OHB_FADE = 384 /* 8 ms at 48 kHz */ };

typedef struct { float tap[OHB_PHASES + 1][OHB_TAPS]; } OhbFilter;
typedef struct {
    const OhbFilter *filter;
    int on, blend;                                       /* target, and frames into the change from original to HD */
} OhbQuality;

void ohb_filter_begin(OhbFilter *f);
/* Supply one of wave or note. A repeating part of length loop ends at n.
 * wrapped means even the samples before this pass come from that part. */
float ohb_filtered(const OhbFilter *f, const int16_t *wave, const int8_t *note, double at, int n, int loop, int wrapped);

/* The same transition for all voices, regardless of callback or tick size. */
static inline int ohb_blend(const OhbQuality *q, int frame) {
    if (q->on) return frame >= OHB_FADE - q->blend ? OHB_FADE : q->blend + frame;
    return frame >= q->blend ? 0 : q->blend - frame;
}

#endif
