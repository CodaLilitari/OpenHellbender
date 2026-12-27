/*
 * tune.h - MUSIC\*.MOD: the game's tunes, notes and the samples that play them
 * (the original's loader is 0x451840 and its player 0x451E30). They have six
 * channels; the volume, the tempo and where to go on are all that their notes
 * ask for besides, and nothing in them is played round and round.
 */
#ifndef OHB_TUNE_H
#define OHB_TUNE_H

#include "resample.h"
#include <stddef.h>
#include <stdint.h>

enum { OHB_TUNE_SAMPLES = 32, OHB_TUNE_CHANNELS = 8, OHB_TUNE_ROWS = 64 };
typedef struct {
    int    sample, period;                               /* 1 to 31, or 0: it is still; and the note */
    double at, step;                                     /* where in it, and how far with each of ours */
    int    volume;                                       /* 0 to 64 */
    float  left, right;                                  /* how loud it is just now, on its way there */
    int    begins, wrapped;
    float  last[2], rest[2];                             /* what it gave last; and what is left of a note that was cut off, so that it does not click */
} OhbTuneChannel;
typedef struct {
    uint8_t *file;                                       /* its own copy */
    struct { const int8_t *data; int samples, volume, again, round; } sample[OHB_TUNE_SAMPLES];   /* round: how long the part is that goes round, from again on */
    const uint8_t *order, *pattern;
    int      orders, patterns, channels;
    OhbTuneChannel channel[OHB_TUNE_CHANNELS];
    int      place, row, tick;                           /* where in the order; a row is so many ticks */
    int      speed, tempo;                               /* ticks in a row, and beats in a minute */
    double   left;                                       /* of this tick, in our samples */
} OhbTune;

int  ohb_tune_read(OhbTune *t, const void *file, size_t size);   /* 0 for what is none, or without memory */
void ohb_tune_free(OhbTune *t);
void ohb_tune_begin(OhbTune *t);                         /* from its first note again */
/* Adds so much of it to left and right in turn, at that rate; 1 is as loud as it gets. It goes on for ever. */
void ohb_tune_mix(OhbTune *t, float *out, int frames, int rate, float volume);
void ohb_tune_mix_quality(OhbTune *t, float *out, int frames, int rate, float volume, const OhbQuality *quality);

#endif
