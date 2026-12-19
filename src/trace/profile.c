/*
 * --profile FILE [--profile-every MS]: how often the game enters each lifted
 * function, interval by interval (default a second), counted apart for the
 * game's first thread and the others. tools/profile.py reads the file.
 *
 * A --calltrace answers the same question at 17 million lines for 26
 * seconds into a mission, with no clock in it. Here each entry is one
 * increment (pcrecomp's tracer calls recomp_trace_extra on every entry).
 * Real-time runs use a ticker thread. During replay, the virtual clock
 * writes each interval on the game thread. Starting a separate ticker
 * shifts the initial guest state and samples at wall-clock intervals.
 *
 * The file: a comment line, then one block an interval:
 *
 *   t 1.000                 the interval ends 1.000 s after the start
 *   004ADD30 1 0            entered 1 time on the first thread, 0 on others
 *
 * A block lists only the functions entered in that interval. The counts
 * are not atomic: two threads entering one function at the same moment can
 * lose one, which a profile can live with.
 */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "win32hle.h"       /* hle_ticks_ms, hle_thread_id */
#include "recomp_trace.h"   /* recomp_trace_extra */
#include "profile.h"

/* HELLBEND.EXE's .text: every lifted function's address is in it. */
#define TEXT_LO 0x00401000u
#define TEXT_HI 0x004EB000u
#define SLOTS   (TEXT_HI - TEXT_LO)

/* [0] the first thread, [1] the others. Static, not from the heap: 15 MB of
 * calloc would come from mmap and move every later mapping, the game's
 * memory among them, and a replay's data hash with it (docs/traces.md). */
static uint32_t g_count[2][SLOTS], g_said[2][SLOTS];
static uint32_t g_first_tid, g_outside;
static FILE *g_out;
static unsigned g_every_ms = 1000;
static uint32_t g_t0;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_started;

static void on_enter(uint32_t va) {
    uint32_t i = va - TEXT_LO;
    if (i >= SLOTS) { g_outside++; return; }
    uint32_t tid = hle_thread_id();
    if (!g_first_tid) g_first_tid = tid;   /* the entry point's thread */
    g_count[tid != g_first_tid][i]++;
}

/* What changed since the last block, as a block ending at `now`. */
static void write_block(uint32_t now) {
    pthread_mutex_lock(&g_lock);
    if (g_out) {
        fprintf(g_out, "t %.3f\n", (double)(now - g_t0) / 1000.0);
        for (uint32_t i = 0; i < SLOTS; i++) {
            uint32_t a = g_count[0][i], b = g_count[1][i];
            if (a == g_said[0][i] && b == g_said[1][i]) continue;
            fprintf(g_out, "%08X %u %u\n", TEXT_LO + i, a - g_said[0][i], b - g_said[1][i]);
            g_said[0][i] = a, g_said[1][i] = b;
        }
        fflush(g_out);
    }
    pthread_mutex_unlock(&g_lock);
}

static void *ticker(void *unused) {
    (void)unused;
    for (uint32_t k = 1;; k++) {
        uint32_t at = g_t0 + k * g_every_ms, now;
        while ((int32_t)(at - (now = hle_ticks_ms())) > 0)
            usleep((at - now) * 1000u);
        write_block(at);
    }
    return NULL;
}

int profile_arg(int argc, char **argv, int i) {
    if (!strcmp(argv[i], "--profile-every") && i + 1 < argc) {
        g_every_ms = (unsigned)strtoul(argv[i + 1], NULL, 0);
        if (g_every_ms < 10) g_every_ms = 10;
        return 2;
    }
    if (strcmp(argv[i], "--profile") || i + 1 >= argc) return 0;
    g_out = fopen(argv[i + 1], "w");
    if (!g_out) { fprintf(stderr, "[profile] cannot write %s\n", argv[i + 1]); return 2; }
    fprintf(g_out, "# OpenHellbender profile 1: lifted-function entries an interval;"
                   " 't SECONDS' ends an interval, then 'VA FIRST-THREAD OTHERS'\n");
    recomp_trace_extra = on_enter;
    return 2;
}

static uint64_t g_next_ms;

void profile_replay_tick(uint64_t elapsed_ms) {
    if (!g_next_ms || elapsed_ms < g_next_ms) return;
    /* A single virtual sleep can span several intervals without game calls. */
    write_block(g_t0 + (uint32_t)g_next_ms);
    g_next_ms = (elapsed_ms / g_every_ms + 1) * g_every_ms;
}

void profile_start(uint32_t t0_ms, int replay) {
    if (!g_out || g_started) return;
    g_started = 1;
    g_t0 = t0_ms;
    if (replay) { g_next_ms = g_every_ms; return; }
    pthread_t t;
    if (pthread_create(&t, NULL, ticker, NULL) == 0) pthread_detach(t);
}

void profile_stop(void) {
    if (!g_out) return;
    write_block(g_started ? hle_ticks_ms() : g_t0);
    pthread_mutex_lock(&g_lock);
    if (g_outside) fprintf(g_out, "# %u entries outside the exe's code\n", g_outside);
    fclose(g_out);
    g_out = NULL;
    pthread_mutex_unlock(&g_lock);
}

void profile_help(void) {
    fprintf(stderr,
        "  --profile FILE        entries to each lifted function, an interval at a time\n"
        "  --profile-every MS    the interval (default 1000)\n");
}
