/*
 * wave.h - SOUND\*.WAV: sounds, and what E.V.E. says (the original's loader is
 * 0x41ECA0). The game's have 8 bits, one channel and mostly 11,025 samples a
 * second; any other plain RIFF file with 8 or 16 bits will do as well.
 */
#ifndef OHB_WAVE_H
#define OHB_WAVE_H

#include "pod.h"

enum { OHB_HD_RATE = 48000 };
typedef struct {
    int16_t *sample;
    int samples, rate;
    int16_t *hd;                                         /* optional 48 kHz version of this same sound */
    int hd_samples;
} OhbWave;                                               /* one channel */

int  ohb_wave_read(OhbWave *w, const uint8_t *file, size_t size);             /* 0 for what is none, or without memory */
int  ohb_wave_load(OhbWave *w, const OhbPod *pod, const char *name);          /* "exp1.wav"; 0 when it is not there */
/* A matching entry in the optional sound pack. The original stays in place. */
int  ohb_wave_detail(OhbWave *w, const OhbPod *pack, const char *name);
void ohb_wave_free(OhbWave *w);

#endif
