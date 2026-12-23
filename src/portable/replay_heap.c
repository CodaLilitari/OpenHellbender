/*
 * replay_heap.c - the game's heap under --replay: blocks of its own, at a
 * fixed place, handed out in the order the game asks for them.
 *
 * The runtime's heap (guest_mem.c, flat) is the host's malloc. Where a block
 * lands then depends on everything the host allocated before, its
 * environment's size among it, and on the host's image, which another build
 * changes; and what a block holds before the game writes it is whatever the
 * host left there, which the game reads now and then. A replay wants none of
 * that: one more environment variable, or a replaced function, moved every
 * pointer in the game's data and parted the traces from the first frame.
 *
 * So under --replay the runtime's heap calls come here (wrapped at link time,
 * CMakeLists.txt): blocks from a reservation at 0x40000000, in size classes
 * of powers of two with last-freed-first-used lists, each zeroed, with the
 * runtime's own header (size, magic) so hle_heap_size and hle_heap_ok still
 * read them. A pointer from before, or from elsewhere, goes back to the
 * runtime. The per-thread scratch the runtime hands to the game comes from
 * here too.
 *
 * Two arenas, one for the game's own thread (the process's first) and one for
 * every other: a thread entering the machine for the first time takes its
 * thread block (host_lite.c's make_tib) before it holds the machine, at a
 * moment that varies from run to run, and with one set of lists that block
 * reordered the game thread's next allocations of its size (seen: three of
 * the nine files 0x431110 loads came back in another order). Each arena keeps
 * its own lists, and a block goes back to the arena it came from.
 */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <string.h>

#include "win32hle.h"
#include "replay.h"

#define GH_BASE  0x40000000u
#define GH_SIZE  0x30000000u          /* 768 MB reserved; pages are taken as they are touched */
#define GH_OTHER 0x28000000u          /* the other threads' arena: its last 128 MB */
#define HDR      16u                  /* [size][magic][class][next free], as guest_mem.c's */
#define MAGIC    0x48454150u          /* 'HEAP' */
#define CLASSES  26                   /* blocks of 32 << k bytes: 32 B to 1 GB */
#define SCRATCH  0x40000u             /* the runtime's per-thread scratch, 256 KB */

static uint8_t *g_base;                  /* the reservation, once made */
typedef struct { uint8_t *top, *end; uint8_t *free[CLASSES]; } arena_t;
static arena_t g_ar[2];                  /* 0: the game's thread; 1: the others */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static int g_failed;

static int on(void) { return replay_on() && !g_failed; }
static int mine(const void *u) {
    return g_base && (const uint8_t *)u >= g_base + HDR && (const uint8_t *)u < g_base + GH_SIZE;
}
static __thread int t_first;             /* the process's first thread, the game's own */
void replay_heap_first_thread(void) { t_first = 1; }
static int arena_of_thread(void) { return !t_first; }
static int arena_of(const void *b) { return (const uint8_t *)b >= g_base + GH_OTHER; }
static uint32_t *hdr(void *u) { return (uint32_t *)((uint8_t *)u - HDR); }

static int reserve(void) {
    if (hle_vm_reserve(GH_BASE, GH_SIZE) != GH_BASE) {
        fprintf(stderr, "[replay] no room for the game's heap at %08X: runs may not repeat\n", GH_BASE);
        g_failed = 1;
        return 0;
    }
    g_base = (uint8_t *)hle_ptr(GH_BASE);
    g_ar[0].top = g_base, g_ar[0].end = g_base + GH_OTHER;
    g_ar[1].top = g_base + GH_OTHER, g_ar[1].end = g_base + GH_SIZE;
    return 1;
}

static void *gh_alloc(uint32_t n) {
    uint32_t total = n + HDR;
    int k = 0;
    while (k < CLASSES - 1 && (32u << k) < total) k++;
    if ((32u << k) < total) return NULL;
    pthread_mutex_lock(&g_mx);
    uint8_t *b = NULL;
    if (g_base || reserve()) {
        arena_t *a = &g_ar[arena_of_thread()];
        b = a->free[k];
        if (b) a->free[k] = (uint8_t *)hle_ptr(((uint32_t *)b)[3]);
        else if ((size_t)(a->end - a->top) >= (32u << k)) b = a->top, a->top += 32u << k;
    }
    pthread_mutex_unlock(&g_mx);
    if (!b) {
        if (hle_on_alloc_fail) hle_on_alloc_fail("heap (replay)", n);
        return NULL;
    }
    uint32_t *h = (uint32_t *)b;
    h[0] = n, h[1] = MAGIC, h[2] = (uint32_t)k, h[3] = 0;
    memset(b + HDR, 0, n);
    return b + HDR;
}

static void gh_free(void *u) {
    uint32_t *h = hdr(u);
    if (h[1] != MAGIC) { fprintf(stderr, "[replay] free of a block not handed out: %p\n", u); return; }
    pthread_mutex_lock(&g_mx);
    arena_t *a = &g_ar[arena_of(h)];
    h[1] = 0;
    h[3] = hle_va(a->free[h[2]]);
    a->free[h[2]] = (uint8_t *)h;
    pthread_mutex_unlock(&g_mx);
}

static void *gh_realloc(void *u, uint32_t n) {
    uint32_t *h = hdr(u), old = h[0], room = (32u << h[2]) - HDR;
    if (n <= room) {
        if (n > old) memset((uint8_t *)u + old, 0, n - old);
        h[0] = n;
        return u;
    }
    void *v = gh_alloc(n);
    if (!v) return NULL;
    memcpy(v, u, old < n ? old : n);
    gh_free(u);
    return v;
}

/* ---- the runtime's calls (--wrap) ------------------------------------------ */

void *__real_hle_heap_alloc(uint32_t n, int zero);
void *__real_hle_heap_realloc(void *u, uint32_t n, int zero);
void  __real_hle_heap_free(void *u);
void *__real_hle_alloc(uint32_t n);
void  __real_hle_free(void *p);
uint32_t __real_hle_guest_strdup(const char *s);
/* What has been handed out so far, freed blocks too (agent.c reads it). */
int replay_heap_holds(uint32_t va, uint32_t n) {
    for (int a = 0; g_base && a < 2; a++) {
        uint32_t lo = hle_va(g_base) + (a ? GH_OTHER : 0u), top = g_ar[a].top ? hle_va(g_ar[a].top) : lo;
        if (va >= lo && va <= top && n <= top - va) return 1;
    }
    return 0;
}

#ifdef OHB_TEST_BOTH                                     /* tools/test_both.c: what the game's own thread has, and to go back to how it was */
void *replay_heap_used(size_t *size) { return *size = g_base ? (size_t)(g_ar[0].top - g_base) : 0, g_base; }
size_t replay_heap_lists(void *keep, int back) {
    if (keep && back) memcpy(&g_ar[0], keep, sizeof g_ar[0]);
    else if (keep) memcpy(keep, &g_ar[0], sizeof g_ar[0]);
    return sizeof g_ar[0];
}
#endif

uint32_t __real_hle_scratch(uint32_t n);
uint32_t __real_hle_scratch_copy(const void *src, uint32_t n);
uint32_t __real_hle_scratch_mark(void);
void __real_hle_scratch_release(uint32_t mark);

void *__wrap_hle_heap_alloc(uint32_t n, int zero) { return on() ? gh_alloc(n) : __real_hle_heap_alloc(n, zero); }
void *__wrap_hle_alloc(uint32_t n) { return on() ? gh_alloc(n) : __real_hle_alloc(n); }
void *__wrap_hle_heap_realloc(void *u, uint32_t n, int zero) {
    if (!on()) return __real_hle_heap_realloc(u, n, zero);
    if (!u) return gh_alloc(n);
    return mine(u) ? gh_realloc(u, n) : __real_hle_heap_realloc(u, n, 1);
}
void __wrap_hle_heap_free(void *u) { if (u && mine(u)) gh_free(u); else __real_hle_heap_free(u); }
void __wrap_hle_free(void *p) { if (p && mine(p)) gh_free(p); else __real_hle_free(p); }
uint32_t __wrap_hle_guest_strdup(const char *s) {
    if (!on()) return __real_hle_guest_strdup(s);
    if (!s) return 0;
    size_t n = strlen(s) + 1;
    char *p = gh_alloc((uint32_t)n);
    if (!p) return 0;
    memcpy(p, s, n);
    return hle_va(p);
}

/* The per-thread scratch: as guest_mem.c's, its block from here. */
static __thread uint32_t t_lo, t_top;
uint32_t __wrap_hle_scratch(uint32_t n) {
    if (!on()) return __real_hle_scratch(n);
    if (!t_lo) {
        void *p = gh_alloc(SCRATCH);
        if (!p) hle_fatal("no guest memory for scratch");
        t_lo = t_top = hle_va(p);
    }
    uint32_t va = (t_top + 15u) & ~15u;
    if (va + n > t_lo + SCRATCH) hle_fatal("guest scratch exhausted (%u bytes)", n);
    t_top = va + n;
    memset(hle_ptr(va), 0, n);
    return va;
}
uint32_t __wrap_hle_scratch_copy(const void *src, uint32_t n) {
    if (!on()) return __real_hle_scratch_copy(src, n);
    uint32_t va = __wrap_hle_scratch(n);
    memcpy(hle_ptr(va), src, n);
    return va;
}
uint32_t __wrap_hle_scratch_mark(void) { return on() ? t_top : __real_hle_scratch_mark(); }
void __wrap_hle_scratch_release(uint32_t mark) {
    if (!on()) { __real_hle_scratch_release(mark); return; }
    if (t_lo) t_top = mark ? mark : t_lo;
}
