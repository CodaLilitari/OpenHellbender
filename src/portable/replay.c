/*
 * replay.c - --replay: the game on a virtual clock, so that two runs of one
 * script are the same run (docs/usage.md, Replays).
 *
 * Two runs of a script drift apart on the real clock: the game asks the
 * time (timeGetTime, once a frame), its sound thread sleeps 50 ms between
 * mixes, the scripted keys arrive from threads of their own, and waveOut
 * hands buffers back as the sound card plays them. With --replay:
 *
 *  - the clock is virtual. It moves --replay-step ms (default 1000/60) each
 *    time a picture reaches the window (a GDI blit, or a Flip in the game's
 *    own full screen, where Direct3D draws), 1 ms each time the game's thread
 *    finds its message queue empty or the runtime waits on it for input
 *    (GetMessage, an open menu), 20 us each time the game's thread reads it
 *    (0x41F510 waits for the clock to move, reading it in a loop), and as long
 *    as the game's thread asks to sleep. timeGetTime, GetTickCount, the date,
 *    and the runtime's own clock (hle_ticks_ms, wrapped at link time: timers,
 *    message times) read it.
 *  - the game's other threads run only when the clock passes the end of
 *    their Sleep, one at a time, while the game's thread waits. The runtime
 *    runs one thread at a time anyway (the machine lock); now the order is
 *    fixed too.
 *  - a waveOut buffer is done as soon as it is written, and nothing plays.
 *  - the scripted keys, shots and the end happen on the game's thread, at
 *    their virtual times.
 *
 * --frame-log FILE writes a line a frame: its number, virtual time, a hash
 * of the window's picture, a hash of the game's data (the exe's .data and
 * .bss), and the dwords --trace-dword asks for (by default three that move
 * with the arrows and the throttle in flight). Two runs give the same file,
 * or tools/trace_compare.py names the first frame they part at and what
 * parted. --state-dump F FILE writes the game's data as it
 * is at frame F, for the tool to compare address by address (docs/traces.md).
 *
 * The game's heap has a fixed place of its own (replay_heap.c), so its
 * pointers are the same from run to run and from build to build. A 32-bit
 * host's own addresses can still reach the game's data: with --replay the
 * host restarts itself without address randomisation (replay_pin_addresses).
 * The comparator reports all dump differences (docs/traces.md names the one
 * that builds can have).
 */
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <ctype.h>
#include <math.h>
#include <pthread.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "win32hle.h"
#include "os.h"
#include "replay.h"
#include "agent.h"
#ifdef RECOMP_TRACE
#include "profile.h"
#endif

#define BASE_MS        0x01000000u    /* the clock at the start: fixed, not the host's uptime */
#define WHDR_DONE      0x00000001u
#define WHDR_INQUEUE   0x00000010u
#define MM_WOM_DONE    0x03BDu
#define CALLBACK_WINDOW 0x00010000u
#define SETTLE_S       5              /* how long the game's thread waits for another to sleep */
#define READ_US        20             /* the clock moves this much each time the game's thread reads it */
#define DATA_LO        0x00500000u    /* HELLBEND.EXE's .data and .bss */
#define DATA_HI        0x00878360u
#define P_JOYGETPOSEX  0x0050C8D8u
#define MAX_WATCH      16

static int g_on;
static double g_step_ms = 1000.0 / 60.0, g_carry_us;
static uint64_t g_now_us;             /* virtual time since the start (written by the game's thread) */
static uint64_t g_end_us = UINT64_MAX;
static uint32_t g_main_tid;
static uint64_t g_frames;
static FILE *g_flog;
static const char *g_log_path;
static const uint32_t *g_screen;
static int g_w, g_h;
static void (*g_key)(uint32_t vk, int down);
static void (*g_shot)(const char *file);
static unsigned long g_empty_peeks, g_getmessages, g_handovers, g_settle_timeouts;
static struct { uint64_t frame; char file[PATH_MAX]; } g_dump[8];
static int g_ndump;
/* Watched dwords; the defaults move in flight with the arrows (0x50CC58,
 * 0x50CC5C) and the throttle (0x5112E8): docs/traces.md. */
static uint32_t g_watch[MAX_WATCH] = { 0x0050CC58u, 0x0050CC5Cu, 0x005112E8u };
static int g_nwatch = 3, g_watch_set;
static uint32_t g_wave_out, g_wave_cb, g_wave_flags;

static recomp_func_t g_hle_peek, g_hle_getmsg, g_hle_sleep, g_hle_thread;

static uint64_t now_us(void) { return __atomic_load_n(&g_now_us, __ATOMIC_ACQUIRE); }

static uint64_t fnv64(const uint32_t *p, size_t n) {
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}
/* The same over bytes, a 32-bit word at a time where whole. */
static uint64_t fnv64_bytes(uint64_t h, const uint8_t *p, size_t n) {
    size_t i = 0;
    for (; i + 4 <= n; i += 4) { uint32_t v; memcpy(&v, p + i, 4); h = (h ^ v) * 1099511628211ull; }
    for (; i < n; i++) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

/* The game's data, as it is, pointers included: every run and every build
 * lays the game's memory out the same (docs/traces.md). Without one word, the
 * address GetProcAddress gave the game for joyGetPosEx: it is the runtime's
 * own, and moves when the runtime learns another function. */
static uint64_t data_hash(void) {
    const uint32_t *p = (const uint32_t *)hle_ptr(DATA_LO);
    size_t n = (DATA_HI - DATA_LO) / 4u, skip = (P_JOYGETPOSEX - DATA_LO) / 4u;
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; i++) if (i != skip) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}
static uint32_t now_ms(void) { return BASE_MS + (uint32_t)(now_us() / 1000u); }

/* The runtime's own clock, wrapped at link time (CMakeLists.txt). */
uint32_t __real_hle_ticks_ms(void);
uint32_t __wrap_hle_ticks_ms(void) { return g_on ? now_ms() : __real_hle_ticks_ms(); }
uint64_t __real_hle_mono_ns(void);
uint64_t __wrap_hle_mono_ns(void) { return g_on ? (uint64_t)BASE_MS * 1000000u + now_us() * 1000u : __real_hle_mono_ns(); }

/* The game's heap, under --replay: replay_heap.c. */

/* ---- the script: keys, shots, at virtual times ---------------------------- */

enum { ACT_DOWN, ACT_UP, ACT_SHOT };
typedef struct { uint64_t at; unsigned seq; int kind; uint32_t vk; char *file; } act_t;
static act_t *g_act;
static int g_nact, g_cap, g_next;

static void add(uint64_t at, int kind, uint32_t vk, const char *file) {
    if (g_nact == g_cap) {
        g_cap = g_cap ? 2 * g_cap : 64;
        g_act = realloc(g_act, (size_t)g_cap * sizeof *g_act);
        if (!g_act) { fprintf(stderr, "[replay] out of memory\n"); exit(1); }
    }
    g_act[g_nact] = (act_t){ at, (unsigned)g_nact, kind, vk, file ? strdup(file) : NULL };
    g_nact++;
}
static uint64_t us_of(double s) { return s <= 0 ? 0 : (uint64_t)(s * 1e6 + 0.5); }
void replay_add_key(uint32_t vk, double at_s, uint32_t hold_ms) {
    add(us_of(at_s), ACT_DOWN, vk, NULL);
    add(us_of(at_s) + (uint64_t)hold_ms * 1000u, ACT_UP, vk, NULL);
}
void replay_add_text(const char *text, double at_s) {   /* as the real-time script types: 120 ms down, 180 up */
    uint64_t t = us_of(at_s);
    for (const char *c = text; *c; c++, t += 300000u) {
        uint32_t vk = (uint32_t)(*c >= 'a' && *c <= 'z' ? *c - 32 : *c);
        add(t, ACT_DOWN, vk, NULL);
        add(t + 120000u, ACT_UP, vk, NULL);
    }
}
void replay_add_shot(double at_s, const char *file) { add(us_of(at_s), ACT_SHOT, 0, file); }
void replay_end_at(double at_s) { if (at_s > 0) g_end_us = us_of(at_s); }
void replay_hooks(void (*key)(uint32_t, int), void (*shot)(const char *)) { g_key = key, g_shot = shot; }

static int by_time(const void *a, const void *b) {
    const act_t *x = a, *y = b;
    return x->at != y->at ? (x->at < y->at ? -1 : 1) : (x->seq < y->seq ? -1 : 1);
}
static void run_actions(void) {
    for (; g_next < g_nact && g_act[g_next].at <= now_us(); g_next++) {
        act_t *a = &g_act[g_next];
        if (a->kind == ACT_SHOT) { if (g_shot) g_shot(a->file); }
        else if (g_key) g_key(a->vk, a->kind == ACT_DOWN);
    }
}

/* ---- the game's other threads ---------------------------------------------- */

typedef struct { uint32_t tid; uint64_t wake; int parked, go; pthread_cond_t cv; } sleeper_t;
static sleeper_t g_sl[32];
static int g_nsl;
static int g_running;                 /* other threads on their way to a Sleep: just started, or handed the turn */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_parked = PTHREAD_COND_INITIALIZER;

static int is_main(void) { return g_main_tid && hle_thread_id() == g_main_tid; }

/* The game's thread, holding the machine: until every other thread sleeps,
 * hand the turn to those whose Sleep has run out, earliest first. */
static void run_others(void) {
    pthread_mutex_lock(&g_mx);
    for (;;) {
        if (!g_running) {
            sleeper_t *s = NULL;
            uint64_t now = now_us();
            for (int k = 0; k < g_nsl; k++)
                if (g_sl[k].parked && g_sl[k].wake <= now &&
                    (!s || g_sl[k].wake < s->wake || (g_sl[k].wake == s->wake && g_sl[k].tid < s->tid)))
                    s = &g_sl[k];
            if (!s) break;
            s->parked = 0, s->go = 1, g_running++, g_handovers++;
            pthread_cond_signal(&s->cv);
        }
        pthread_mutex_unlock(&g_mx);
        hle_block_begin();                       /* give the machine up while they run */
        pthread_mutex_lock(&g_mx);
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec += SETTLE_S;
        while (g_running)
            if (pthread_cond_timedwait(&g_parked, &g_mx, &ts) == ETIMEDOUT) {
                if (!g_settle_timeouts++)
                    fprintf(stderr, "[replay] a thread ran %d s without sleeping: given up on, "
                                    "the run may not repeat\n", SETTLE_S);
                g_running = 0;
            }
        pthread_mutex_unlock(&g_mx);
        hle_block_end();
        pthread_mutex_lock(&g_mx);
    }
    pthread_mutex_unlock(&g_mx);
}

/* Another thread's Sleep: wait, machine given up, for the game's thread to
 * hand over the turn once the clock has passed the end of the sleep. */
static void park(uint32_t ms) {
    uint32_t tid = hle_thread_id();
    hle_block_begin();
    pthread_mutex_lock(&g_mx);
    sleeper_t *s = NULL;
    for (int k = 0; k < g_nsl; k++) if (g_sl[k].tid == tid) s = &g_sl[k];
    if (!s && g_nsl < (int)(sizeof g_sl / sizeof *g_sl)) {
        s = &g_sl[g_nsl++];
        s->tid = tid;
        pthread_cond_init(&s->cv, NULL);
    }
    if (s) {
        s->wake = now_us() + (uint64_t)(ms ? ms : 1) * 1000u;
        s->parked = 1;
        if (g_running) g_running--;
        pthread_cond_broadcast(&g_parked);
        while (!s->go) pthread_cond_wait(&s->cv, &g_mx);
        s->go = 0;
    }
    pthread_mutex_unlock(&g_mx);
    hle_block_end();
}

#ifdef OHB_TEST_BOTH                                     /* tools/test_both.c: both runs of a call begin at the same time */
uint64_t replay_clock(void) { return g_now_us; }
void replay_clock_back(uint64_t us) { __atomic_store_n(&g_now_us, us, __ATOMIC_RELEASE); }
#endif

/* ---- the clock moves -------------------------------------------------------- */

static uint64_t picture_hash(void);
static void advance(uint64_t us) {
    __atomic_store_n(&g_now_us, g_now_us + us, __ATOMIC_RELEASE);
#ifdef RECOMP_TRACE
    profile_replay_tick(g_now_us / 1000u);
#endif
    run_actions();
    run_others();
    if (g_now_us >= g_end_us) {
        uint64_t state = data_hash();
        fprintf(stderr, "\n[replay] the end, at %.3f s: %llu frames, the game's data %016llx\n",
                g_now_us / 1e6, (unsigned long long)g_frames, (unsigned long long)state);
        for (int k = 0; k < g_ndump; k++) {
            if (g_dump[k].frame > g_frames) {
                fprintf(stderr, "[replay] frame %llu never reached, did not write %s\n",
                        (unsigned long long)g_dump[k].frame, g_dump[k].file);
                hle_exit(1);
                return;
            }
        }
        if (g_flog) {
            fprintf(g_flog, "# the end at %.3f ms: the game's data %016llx\n", g_now_us / 1000.0,
                    (unsigned long long)state);
            int failed = ferror(g_flog);
            if (fclose(g_flog)) failed = 1;
            g_flog = NULL;
            if (failed) {
                fprintf(stderr, "[replay] cannot finish writing %s\n", g_log_path);
                hle_exit(1);
                return;
            }
        }
        hle_exit(4);
    }
    /* Quiescent point, after the scripted actions and other threads. Empty
     * message queues also get here, so a menu need not present a frame. */
    if (agent_active())
        agent_tick(g_now_us, g_frames, picture_hash, data_hash, g_key);
}

static void dump_data(const char *file) {
    FILE *f = fopen(file, "wb");
    size_t written = f ? fwrite(hle_ptr(DATA_LO), 1, DATA_HI - DATA_LO, f) : 0;
    if (!f || fclose(f) || written != DATA_HI - DATA_LO) {
        fprintf(stderr, "[replay] cannot write complete state dump %s\n", file);
        hle_exit(1);
        return;
    }
    fprintf(stderr, "[replay] the game's data at frame %llu -> %s\n", (unsigned long long)g_frames, file);
}

/* What the player sees: the game's own full screen when it has one (a
 * DirectDraw primary: the Direct3D renderer's), else the window. */
static uint64_t picture_hash(void) {
    const uint8_t *px;
    const uint32_t *pal;
    int w, h, pitch, bpp;
    if (hle_dd_frame(&px, &w, &h, &pitch, &bpp, &pal, NULL)) {
        uint64_t x = 1469598103934665603ull;
        for (int y = 0; y < h; y++) x = fnv64_bytes(x, px + (size_t)y * (size_t)pitch, (size_t)w * (size_t)(bpp / 8));
        if (bpp == 8 && pal) x = fnv64_bytes(x, (const uint8_t *)pal, 256u * 4u);
        return x;
    }
    return fnv64(g_screen, (size_t)g_w * (size_t)g_h);
}

static uint64_t g_frame_us;
int replay_still(void) { return g_now_us - g_frame_us > 250000u; }
void replay_frame(void) {
    if (!g_on || !is_main()) return;
    g_frames++, g_frame_us = g_now_us;
    if (g_flog && g_screen) {
        fprintf(g_flog, "%llu %.3f %016llx %016llx", (unsigned long long)g_frames, g_now_us / 1000.0,
                (unsigned long long)picture_hash(),
                (unsigned long long)data_hash());
        for (int k = 0; k < g_nwatch; k++) fprintf(g_flog, " %d", (int32_t)MEM32(g_watch[k]));
        fputc('\n', g_flog);
        fflush(g_flog);                  /* a line at a time: Windows has no line buffering */
    }
    for (int k = 0; k < g_ndump; k++)
        if (g_dump[k].frame == g_frames) dump_data(g_dump[k].file);
    g_carry_us += g_step_ms * 1000.0;
    uint64_t us = (uint64_t)g_carry_us;
    g_carry_us -= (double)us;
    advance(us);
}

/* ---- the answers -------------------------------------------------------------- */

static void r_timeGetTime(void) { if (is_main()) advance(READ_US); RET(now_ms(), 0); }
static void r_GetTickCount(void) { if (is_main()) advance(READ_US); RET(now_ms(), 0); }

static void r_Sleep(void) {                                /* (ms) */
    uint32_t ms = A32(0);
    if (!g_main_tid) { g_hle_sleep(); return; }
    if (is_main()) advance((uint64_t)(ms ? ms : 1) * 1000u);
    else park(ms);
    RETV(1);
}

static int g_debug = -1;                                   /* OHB_REPLAY_LOG=1: every message the game's thread takes */
static void r_PeekMessageA(void) {                         /* (&msg, hwnd, min, max, remove) */
    int mine = is_main();
    uint32_t msg = A32(0), remove = A32(4);
    g_hle_peek();
    if (mine && !g_eax) { g_empty_peeks++; advance(1000); return; }
    if (g_debug < 0) g_debug = getenv("OHB_REPLAY_LOG") != NULL;
    if (mine && g_debug && (remove & 1) && msg)
        fprintf(stderr, "[replay] %.3f ms: message %04X to %08X (%08X, %08X)\n", g_now_us / 1000.0,
                MEM32(msg + 4), MEM32(msg), MEM32(msg + 8), MEM32(msg + 12));
}
/* Where the runtime itself waits for input on the game's thread, in GetMessage
 * and with a list of the menu bar open, it asks for some at every turn: that
 * moves the clock, or nothing on it (a key, an agent's step) would ever come. */
static int g_waits;
static void replay_pump(void) {
    hle_screen_pump();
    if (is_main() && (g_waits || hle_ui_paint_menu_owner())) advance(1000);
}
static void r_GetMessageA(void) {
    int mine = is_main();
    g_getmessages += (unsigned long)mine, g_waits += mine;
    g_hle_getmsg();
    g_waits -= mine;
}

static void r_CreateThread(void) {
    g_hle_thread();
    if (g_eax && g_main_tid) {
        pthread_mutex_lock(&g_mx);
        g_running++;                 /* it runs as soon as the game's thread gives up the machine */
        pthread_mutex_unlock(&g_mx);
    }
}

/* SYSTEMTIME of 1 November 1996, 12:00, plus the virtual time. */
static void put_date(uint32_t st) {
    if (!st) return;
    uint64_t ms = now_us() / 1000u;
    uint32_t s = (uint32_t)(ms / 1000u), day = 1 + s / 86400u;          /* November has 30 days */
    uint16_t v[8] = { 1996, 11, (uint16_t)((5 + day - 1) % 7), (uint16_t)(day > 30 ? 30 : day),
                      (uint16_t)(12 + s % 86400u / 3600u) % 24, (uint16_t)(s % 3600u / 60u),
                      (uint16_t)(s % 60u), (uint16_t)(ms % 1000u) };
    for (int k = 0; k < 8; k++) MEM16(st + 2u * (uint32_t)k) = v[k];
}
static void r_GetSystemTime(void) { put_date(A32(0)); RETV(1); }
static void r_GetLocalTime(void) { put_date(A32(0)); RETV(1); }

void replay_wave_open(uint32_t hwo, uint32_t cb, uint32_t flags) { g_wave_out = hwo, g_wave_cb = cb, g_wave_flags = flags; }
int replay_wave_done(uint32_t hwo, uint32_t hdr) {
    if (!g_on || !hdr) return 0;
    MEM32(hdr + 16) = (MEM32(hdr + 16) | WHDR_DONE) & ~WHDR_INQUEUE;
    if ((g_wave_flags & 0x00070000u) == CALLBACK_WINDOW && g_wave_cb && hwo == g_wave_out)
        hle_post_message(g_wave_cb, MM_WOM_DONE, hwo, hdr);
    return 1;
}

static recomp_func_t find(const win32hle_shim *t, const char *name) {
    for (; t->name; t++) if (!strcmp(t->name, name)) return t->fn;
    fprintf(stderr, "[replay] the runtime has no %s\n", name);
    exit(1);
}

void replay_register(void) {
    static const win32hle_shim shims[] = {
        { "timeGetTime", r_timeGetTime }, { "GetTickCount", r_GetTickCount },
        { "Sleep", r_Sleep }, { "PeekMessageA", r_PeekMessageA }, { "GetMessageA", r_GetMessageA },
        { "CreateThread", r_CreateThread },
        { "GetSystemTime", r_GetSystemTime }, { "GetLocalTime", r_GetLocalTime },
        { 0, 0 }
    };
    if (!g_on) return;
    g_hle_peek   = find(win32hle_user32, "PeekMessageA");
    g_hle_getmsg = find(win32hle_user32, "GetMessageA");
    g_hle_sleep  = find(win32hle_kernel32, "Sleep");
    g_hle_thread = find(win32hle_kernel32_crt, "CreateThread");
    win32hle_register(shims);
}

/* ---- the run ------------------------------------------------------------------- */

int replay_arg(int argc, char **argv, int *i) {
    const char *a = argv[*i];
    if (!strcmp(a, "--replay")) { g_on = 1; return 1; }
    if (!strcmp(a, "--replay-step") && *i + 1 < argc) {
        char *end;
        const char *value = argv[++*i];
        g_step_ms = strtod(value, &end);
        if (end == value || *end || !isfinite(g_step_ms) || g_step_ms <= 0 || g_step_ms > UINT32_MAX) {
            fprintf(stderr, "[replay] invalid frame step: %s\n", value);
            return -1;
        }
        if (g_step_ms < 0.1) g_step_ms = 0.1;
        return 1;
    }
    if (!strcmp(a, "--trace-dword") && *i + 1 < argc) {
        char *end;
        const char *value = argv[++*i];
        errno = 0;
        unsigned long va = strtoul(value, &end, 16);
        if (!g_watch_set) g_nwatch = 0, g_watch_set = 1;
        if (errno || end == value || *end || va < DATA_LO || va > DATA_HI - 4 || g_nwatch >= MAX_WATCH) {
            fprintf(stderr, "[replay] expected up to %d dwords in %08X..%08X\n", MAX_WATCH, DATA_LO, DATA_HI - 4);
            return -1;
        }
        g_watch[g_nwatch++] = (uint32_t)va;
        return 1;
    }
    if (!strcmp(a, "--state-dump") && *i + 2 < argc) {
        const char *value = argv[*i + 1], *path = argv[*i + 2];
        char *end, cwd[PATH_MAX];
        errno = 0;
        uint64_t frame = strtoull(value, &end, 0);
        if (errno || !isdigit((unsigned char)*value) || *end || !frame || !*path ||
            g_ndump >= (int)(sizeof g_dump / sizeof *g_dump)) {
            fprintf(stderr, "[replay] expected up to eight --state-dump FRAME FILE pairs, starting at frame 1\n");
            return -1;
        }
        /* The host changes to game/ before the first frame. */
        char *file = g_dump[g_ndump].file;
        int n = os_absolute(path) ? snprintf(file, PATH_MAX, "%s", path)
              : getcwd(cwd, sizeof cwd) ? snprintf(file, PATH_MAX, "%s/%s", cwd, path) : -1;
        if (n < 0 || n >= PATH_MAX) {
            fprintf(stderr, "[replay] cannot resolve %s\n", path);
            return -1;
        }
        g_dump[g_ndump++].frame = frame;
        *i += 2;
        return 1;
    }
    if (!strcmp(a, "--frame-log") && *i + 1 < argc) {
        if (g_log_path) {
            fprintf(stderr, "[replay] expected only one --frame-log FILE\n");
            return -1;
        }
        g_log_path = argv[++*i];
        return 1;
    }
    return 0;
}

/* Only truncate the log after argument validation and the dry-run exit,
 * while paths still resolve from the launch directory. */
int replay_open_outputs(void) {
    if (!g_on && (g_log_path || g_ndump || g_watch_set)) {
        fprintf(stderr, "[replay] --frame-log, --state-dump and --trace-dword require --replay\n");
        return 0;
    }
    if (g_log_path) {
        g_flog = fopen(g_log_path, "w");
        if (!g_flog) {
            fprintf(stderr, "[replay] cannot write %s\n", g_log_path);
            return 0;
        }
    }
    return 1;
}

int replay_on(void) { return g_on; }

/* First thing in main, before the options are read. */
void replay_pin_addresses(int argc, char **argv) {
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--replay")) { os_pin_addresses(argv); return; }
}

void replay_start(const uint32_t *screen, int w, int h) {
    if (!g_on) return;
    g_screen = screen, g_w = w, g_h = h;
    g_main_tid = hle_thread_id();
    hle_set_pump_hook(replay_pump);
    qsort(g_act, (size_t)g_nact, sizeof *g_act, by_time);
    if (g_flog) {
        fprintf(g_flog, "# OpenHellbender frame log 3: frame, virtual ms, picture hash, data hash (FNV-1a 64), watched:");
        for (int k = 0; k < g_nwatch; k++) fprintf(g_flog, " %08X", g_watch[k]);
        fputc('\n', g_flog);
        fflush(g_flog);
    }
    fprintf(stderr, "[replay] a virtual clock: %.3f ms a frame, 1 ms an empty message queue; %d scripted actions\n",
            g_step_ms, g_nact);
}

void replay_close(void) {
    if (!g_on) return;
    fprintf(stderr, "[replay] %llu frames in %.3f virtual s; %lu empty message queues, %lu GetMessageA, "
                    "%lu turns handed to other threads, %lu given up on\n",
            (unsigned long long)g_frames, g_now_us / 1e6, g_empty_peeks, g_getmessages, g_handovers,
            g_settle_timeouts);
    if (g_flog) { fclose(g_flog); g_flog = NULL; }
}

void replay_help(void) {
    printf("  --replay              a virtual clock: two runs of one script repeat exactly (--watchdog,\n"
           "                        --key, --type and --shot times are then virtual seconds)\n"
           "  --replay-step MS      the clock's step a frame (default 16.667)\n"
           "  --frame-log FILE      a line a frame: virtual time, picture and data hashes, watched dwords\n"
           "  --trace-dword ADDR    a dword to watch in the frame log (hex 500000..87835C, up to 16; default 50CC58 50CC5C 5112E8)\n"
           "  --state-dump F FILE   the game's data (.data and .bss) at frame F (up to 8)\n");
}
