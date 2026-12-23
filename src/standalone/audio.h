/*
 * audio.h - what one hears of the flight: the sounds that each step has made
 * (engine/battle/scene.h, engine/world/world.h), E.V.E., the warnings and the
 * level's tune, mixed by engine/sound and played through SDL. Any of these may
 * be called with NULL, which is a machine without sound.
 */
#ifndef OHB_AUDIO_H
#define OHB_AUDIO_H

#include "flight.h"

typedef struct OhbAudio OhbAudio;

/* The archives are the caller's, and stay open; folder: where they were found, and HELLBEND.EXE may be, for E.V.E.'s words. file: where to write
 * what would be heard, and no device then; or NULL. */
OhbAudio *ohb_audio_open(const OhbPod *game, const OhbPod *startup, const char *folder, const char *file);
void ohb_audio_close(OhbAudio *a);
void ohb_audio_set(OhbAudio *a, float sounds, float music, int speaks);   /* how loud, 0 to 1; whether E.V.E. is heard */
void ohb_audio_title(OhbAudio *a);                       /* the title's tune, and nothing else */
void ohb_audio_level(OhbAudio *a, const OhbWorld *w);    /* a level's, from its beginning */
void ohb_audio_step(OhbAudio *a, const OhbFlight *f);    /* after each step of the flight */
void ohb_audio_hear(OhbAudio *a, const OhbFrame *eye);   /* where the ear is, for each picture */
void ohb_audio_over(OhbAudio *a);                        /* the mission is over: only the tune goes on */
void ohb_audio_pause(OhbAudio *a, int on);               /* the flight stands still, and so does what is heard of it; the tune goes on */
void ohb_audio_away(OhbAudio *a, int on);                /* somebody else has the keyboard: nothing is heard at all */
void ohb_audio_play(OhbAudio *a, const char *name, int menu);   /* a sound in the cockpit, or one of the menus' */
/* What E.V.E. has just said, or NULL. */
const char *ohb_audio_words(const OhbAudio *a);

#endif
