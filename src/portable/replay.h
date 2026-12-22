/*
 * replay.c - --replay: the game on a virtual clock, so that two runs of one
 * script are the same run, frame for frame (docs/usage.md, Replays).
 */
#ifndef OPENHELLBENDER_REPLAY_H
#define OPENHELLBENDER_REPLAY_H
#include <stdint.h>

void replay_pin_addresses(int argc, char **argv); /* first in main: restart without address randomisation */
void replay_heap_first_thread(void);              /* in main: this thread is the game's own */
int  replay_heap_holds(uint32_t va, uint32_t n);  /* are these bytes the game's heap's? */
int  replay_arg(int argc, char **argv, int *i);   /* 1 consumed, 0 unrelated, -1 invalid */
int  replay_on(void);
int  replay_open_outputs(void);                    /* before chdir, 0 on error */
void replay_register(void);                       /* its answers, registered before the runtime's */
void replay_hooks(void (*key)(uint32_t vk, int down), void (*shot)(const char *file));
void replay_add_key(uint32_t vk, double at_s, uint32_t hold_ms);
void replay_add_text(const char *text, double at_s);
void replay_add_shot(double at_s, const char *file);
void replay_end_at(double at_s);                  /* the run ends there, exit code 4 */
void replay_start(const uint32_t *screen, int w, int h);  /* on the game's thread, before its entry */
void replay_frame(void);                          /* a picture reached the window */
int  replay_still(void);                          /* and none has for a quarter of a second: a menu, a title */
int  replay_wave_done(uint32_t hwo, uint32_t hdr);/* waveOutWrite: 1 when replay took the buffer */
void replay_wave_open(uint32_t hwo, uint32_t callback, uint32_t flags);
void replay_close(void);
void replay_help(void);

#endif
