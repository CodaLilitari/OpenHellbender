/*
 * --profile FILE: how often the game enters each lifted function, interval
 * by interval (docs/usage.md, Profiles; tools/profile.py reads the file).
 * It hangs off pcrecomp's tracer, so it is in the build with
 * -DHELLBENDER_TRACE=ON. Linux host for now.
 */
#ifndef OPENHELLBENDER_PROFILE_H
#define OPENHELLBENDER_PROFILE_H
#include <stdint.h>

int  profile_arg(int argc, char **argv, int i);  /* the options it took at argv[i], or 0 */
void profile_start(uint32_t t0_ms, int replay);
void profile_replay_tick(uint64_t elapsed_ms);   /* called by the virtual clock */
void profile_stop(void);                         /* the last interval, then the file closes */
void profile_help(void);

#endif
