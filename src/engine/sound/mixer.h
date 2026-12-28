/*
 * mixer.h - what one hears: up to 32 sounds at once, each as loud as it is near
 * and as far to a side as it is, what E.V.E. says, and a tune (the original's
 * 0x41F0B0, 0x452580 and 0x4532E0). It knows no device: who has one asks for
 * the next samples. What is told to it and what is asked of it may not happen at
 * the same time.
 */
#ifndef OHB_MIXER_H
#define OHB_MIXER_H

#include "tune.h"
#include "../battle/battle.h"
#include "../data/wave.h"
#include "../math/angle.h"

/* Beside the kinds of an OhbSoundOf: what E.V.E. says, twice as loud as it is in her files, while all others are half as loud; a warning that goes round; what the menus sound like; and a film's, as loud as it is. */
enum { OHB_VOICES = 32, OHB_SOUND_SPEECH = 32, OHB_SOUND_WARNING, OHB_SOUND_MENU, OHB_SOUND_FILM };
typedef struct {
    const OhbWave *wave;                                 /* somebody else's, or NULL: nothing is heard here */
    double   at, step;                                   /* where in it, and how far with each of ours */
    int      of, loops;                                  /* an OhbSoundOf; round and round, till it is told to stop */
    int      placed;                                     /* it comes from a place, and not from the cockpit */
    int32_t  place[3];
    float    left, right, l, r;                          /* how loud it should be, 0 to 1, and how loud it is on its way there */
    int      begun, ends;                                /* it is heard already; it dies away */
} OhbVoice;
typedef struct {
    OhbVoice voice[OHB_VOICES];
    OhbQuality quality;                                  /* optional, its filter belongs to the caller */
    OhbTune *tune;                                       /* the caller's, or NULL */
    OhbFrame ear;                                        /* where it was last */
    int      rate;                                       /* samples a second that are asked for */
    float    sounds, music;                              /* how loud, 0 to 1 */
    float    ducked;                                     /* how much of the others is left beside E.V.E. just now */
    int      mono, swapped;                              /* the same on both sides; left is right */
    int      held;                                       /* the flight stands still: only the menus' sounds and the tune go on */
} OhbMixer;

void ohb_mixer_begin(OhbMixer *m, int rate);
/* Begins a sound, at a place or in the cockpit (NULL): which voice, or -1 when there is none left. One that is heard in the cockpit already
 * begins again, and of his own shots, and of the others', there is only ever one. */
int  ohb_mixer_play(OhbMixer *m, const OhbWave *w, int of, const int32_t place[3]);
void ohb_mixer_stop(OhbMixer *m, int of);                /* all of this kind die away; -1: all there are */
int  ohb_mixer_has(const OhbMixer *m, int of);           /* one of this kind is heard */
/* Where the ear is, once for each picture or step: what is within 64 units is heard. */
void ohb_mixer_hear(OhbMixer *m, const OhbFrame *ear);
/* The next so many samples of left and right in turn, -1 to 1. */
void ohb_mixer_mix(OhbMixer *m, float *out, int frames);

#endif
