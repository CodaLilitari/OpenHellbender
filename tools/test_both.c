/*
 * test_both.c - replacements against the original's functions, in the running
 * game (HELLBENDER_TEST_BOTH, tools/test_both.py). For each call of a function
 * that OHB_BOTH names, the original's runs first, with all that it calls; then
 * the game's memory is put back, ours runs from the same, and every byte of it
 * has to be what the original's left: its data, its heap, and the stack of who
 * called, but for the arguments, which are the function's own: OHB_BOTH names it
 * as 476F90/4 when it has four. The game goes on with ours.
 *
 * OHB_WILD=SEED makes sure that there is something to compare: every now and
 * then the player has another weapon, more or less energy, another target, and
 * is somewhere else, in front of something, or keeps to it for a while; and the
 * objective is a guardian, where there is one, or another, and done; and there
 * is something to pick up. With OHB_WILD_KIND=52 the one he keeps to is always
 * of that kind. OHB_BOTH_FROM=N leaves the missions before number N alone, the
 * first being 1.
 *
 * Where the original itself takes what nobody has written, there is nothing to
 * compare: those calls are only counted.
 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "../src/replace/replace.h"
#include "../src/replace/ground_guest.h"
#include "../src/replace/guest_call.h"
#include "../src/engine/battle/doings.h"
#include "../src/engine/flight/ship.h"

enum { PAGE = 4096, DATA = 0x4EB000, DATA_END = 0x879000, HEAP = 0x40000000, HEAP_ROOM = 0x28000000, STACK = 0x10000, SAID = 40 };
void __gcov_dump(void);
void __gcov_reset(void);
void *replay_heap_used(size_t *size);
size_t replay_heap_lists(void *keep, int back);
uint64_t replay_clock(void);
void replay_clock_back(uint64_t us);
extern int ohb_all_lifted;

/* The game's memory, a page at a time. While a call is compared it may only be read; the first that writes to a page has it kept as it was, and
 * then it may be written. So a call costs what it touches, and not what there is. */
enum { WRITTEN = 1, BY_OURS = 2 };
typedef struct { uint32_t va, pages; uint8_t *was, *left, *how; } Part;       /* of each page: as it was, what the original's left, and who wrote */
static Part g_part[2];
typedef struct { uint8_t part; uint32_t page; } Touched;
static Touched *g_touched;
static volatile uint32_t g_touches;
static volatile int g_by;                                /* WRITTEN: the original's runs, BY_OURS: ours, 0: neither */
static unsigned long g_pages;
static struct sigaction g_others;
static struct { uint32_t va, arguments; unsigned long calls, moved, bad, chance; } g_n[32];
static int g_list, g_said;

static uint8_t *at(uint32_t va) { return (uint8_t *)ADDR(va); }
static void *need(void *p) {
    if (!p) fprintf(stderr, "[both] no memory\n"), exit(1);
    return p;
}
static void on_write(int sig, siginfo_t *what, void *context) {
    const uint8_t *a = (const uint8_t *)what->si_addr;
    for (int i = 0; g_by && i < 2; i++) {
        const Part *p = &g_part[i];
        if (a < at(p->va) || a >= at(p->va) + (size_t)p->pages * PAGE) continue;
        const uint32_t k = (uint32_t)((size_t)(a - at(p->va)) / PAGE);
        if (p->how[k]) break;                            /* it may be written already: something else is wrong */
        uint8_t *now = at(p->va) + (size_t)k * PAGE;
        memcpy(p->was + (size_t)k * PAGE, now, PAGE);
        p->how[k] = (uint8_t)g_by, g_touched[g_touches++] = (Touched){ (uint8_t)i, k };
        if (!mprotect(now, PAGE, PROT_READ | PROT_WRITE)) return;
    }
    (void)context;
    sigaction(sig, &g_others, NULL);                     /* not ours: whoever had it before gets it again */
}
static void may_write(int may) {
    for (int i = 0; i < 2; i++) if (g_part[i].pages && mprotect(at(g_part[i].va), (size_t)g_part[i].pages * PAGE, may ? PROT_READ | PROT_WRITE : PROT_READ))
        fprintf(stderr, "[both] mprotect failed\n"), exit(1);
}
static void take(void) {
    size_t used;
    if (!replay_heap_used(&used)) used = 0;
    if (!g_touched) {
        const uint32_t data = (DATA_END - DATA) / PAGE, heap = HEAP_ROOM / PAGE;
        for (int i = 0; i < 2; i++) {                    /* what is not used of it takes no memory */
            const size_t pages = i ? heap : data;
            uint8_t *room = mmap(NULL, pages * (2 * PAGE + 1), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
            if (room == MAP_FAILED) need(NULL);
            g_part[i] = (Part){ i ? HEAP : DATA, i ? 0 : data, room, room + pages * PAGE, room + 2 * pages * PAGE };
        }
        g_touched = need(calloc(data + heap, sizeof *g_touched));
        struct sigaction mine;
        memset(&mine, 0, sizeof mine), mine.sa_sigaction = on_write, mine.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER;
        sigaction(SIGSEGV, &mine, &g_others);
    }
    g_part[1].pages = (uint32_t)((used + PAGE - 1) / PAGE);
    g_touches = 0;
    may_write(0), g_by = WRITTEN;
}
/* What the original's made of it, kept; and all of it back as it was. How many pages it changed. */
static unsigned keep_and_put_back(void) {
    unsigned moved = 0;
    for (uint32_t n = 0; n < g_touches; n++) {
        const Part *p = &g_part[g_touched[n].part];
        const size_t k = (size_t)g_touched[n].page * PAGE;
        uint8_t *now = at(p->va) + k;
        memcpy(p->left + k, now, PAGE);
        if (memcmp(now, p->was + k, PAGE)) moved++, memcpy(now, p->was + k, PAGE);
    }
    g_by = BY_OURS;
    return moved;
}
/* The ship's attitude begins with a number that means nothing: what the stack held where it was reckoned (docs/replacements.md, 0x463AA0). */
static int may_differ(uint32_t va) { return va == 0x62D5E4u; }
static unsigned compare(uint32_t who) {
    unsigned bad = 0;
    g_by = 0, may_write(1), g_pages += g_touches;
    for (uint32_t n = 0; n < g_touches; n++) {
        const Part *p = &g_part[g_touched[n].part];
        const size_t k = (size_t)g_touched[n].page * PAGE;
        const uint32_t va = p->va + (uint32_t)k;
        const uint8_t *now = at(va), *was = p->was + k, *left = p->how[g_touched[n].page] == WRITTEN ? p->left + k : was;
        p->how[g_touched[n].page] = 0;
        if (!memcmp(now, left, PAGE)) continue;
        for (uint32_t b = 0; b < PAGE; b += 4) {
            uint32_t is, theirs, before;
            memcpy(&is, now + b, 4), memcpy(&theirs, left + b, 4), memcpy(&before, was + b, 4);
            if (is == theirs || may_differ(va + b)) continue;
            if (!bad++) fprintf(stderr, "[both] %06X, call %lu:\n", who, g_n[g_list].calls);
            if (bad <= 16 && g_said < SAID * 16) g_said++, fprintf(stderr, "    %08X: %08X, the original %08X, before %08X\n", va + b, is, theirs, before);
        }
    }
    return bad;
}

typedef struct { uint32_t a, c, d, b, si, di, bp, sp; int fp; uint16_t cw; } Registers;
static Registers registers(void) { return (Registers){ g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi, g_ebp, g_esp, g_fp_top, g_fpu_cw }; }
static void set(Registers r) {
    g_eax = r.a, g_ecx = r.c, g_edx = r.d, g_ebx = r.b, g_esi = r.si, g_edi = r.di, g_ebp = r.bp, g_esp = r.sp, g_fp_top = r.fp, g_fpu_cw = r.cw;
}

static int listed(uint32_t va) {
    static int n = -1;
    if (n < 0) {
        const char *s = getenv("OHB_BOTH");
        char *e;
        for (n = 0; s && *s && n < (int)(sizeof g_n / sizeof *g_n); s = *e == ',' ? e + 1 : e) {
            g_n[n].va = (uint32_t)strtoul(s, &e, 16);
            if (e == s) break;
            if (*e == '/') g_n[n].arguments = (uint32_t)strtoul(e + 1, &e, 10);
            n++;
        }
    }
    for (int i = 0; i < n; i++) if (g_n[i].va == va) return i;
    return -1;
}

static int there(void) {                                 /* in a mission that counts */
    static uint32_t from = ~0u;
    if (from == ~0u) from = getenv("OHB_BOTH_FROM") ? (uint32_t)atoi(getenv("OHB_BOTH_FROM")) : 0u;
    return MEM32(0x611C18u) + 1u >= from;
}

/* Things of kinds 56, 58 and 59 that have come too close to turn, and one of 58 that is not as close as it means to be: where it flies then,
 * or how, the original leaves to what is on the stack (docs/replacements.md, 0x40BB00). */
static int left_to_chance(uint32_t va) {
    if (va != 0x40BB00u && va != 0x497050u && va != 0x4976D0u) return 0;
    const OhbActor *a = (const OhbActor *)ADDR(MEM32(g_esp + 4u));
    const OhbActorType *t = (const OhbActorType *)ADDR(MEM32(0x500748u) + (uint32_t)sizeof(OhbActorType) * (uint32_t)a->type);
    if (t->kind != 56 && t->kind != 58 && t->kind != 59) return 0;
    if (a->state == 2000 || (a->state == 200 && ohb_doing_too_tight(a, t, t->turn))) return 1;
    return t->kind == 58 && a->state == 2002 && (a->least != a->state || (int32_t)((uint32_t)t->turns_at << 16) <= a->far);
}

int ohb_both(uint32_t va, void (*lifted)(void)) {
    static int inside;
    static uint8_t stack[STACK], left[STACK];
    unsigned char lists[1024];
    const int who = inside || !there() ? -1 : listed(va);
    if (who < 0 || !recomp_lookup(va)) return 0;
    if (replay_heap_lists(NULL, 0) > sizeof lists) return 0;
    if (left_to_chance(va)) { g_n[who].chance++; return 0; }
    inside = 1, g_list = who;
    char what[96] = "";                                  /* which of the things it is */
    if (va == 0x40BB00u) {
        const OhbActor *a = (const OhbActor *)ADDR(MEM32(g_esp + 4u));
        snprintf(what, sizeof what, ", kind %d in state %d, timer %d, point %d, onward %d", MEM32(MEM32(0x500748u) + (uint32_t)sizeof(OhbActorType) * (uint32_t)a->type + 0xCu), a->state, a->timer, a->point, a->onward);
    }
    const Registers before = registers();
    const uint32_t above = before.sp + 4u, own = 4u * g_n[who].arguments;
    const uint64_t clock = replay_clock();
    g_n[who].calls++;
    replay_heap_lists(lists, 0), memcpy(stack, at(above), STACK), take();
    ohb_all_lifted = 1, lifted(), ohb_all_lifted = 0;
    const Registers theirs = registers();
    memcpy(left, at(above), STACK);
    const unsigned moved = keep_and_put_back();
    replay_heap_lists(lists, 1), memcpy(at(above), stack, STACK), set(before), replay_clock_back(clock);
    recomp_lookup(va)();
    const Registers ours = registers();
    unsigned bad = compare(va);
    if (ours.b != theirs.b || ours.si != theirs.si || ours.di != theirs.di || ours.bp != theirs.bp || ours.sp != theirs.sp || ours.fp != theirs.fp)
        bad++, fprintf(stderr, "[both] %06X, call %lu: the registers\n", va, g_n[who].calls);
    if (getenv("OHB_BOTH_EAX") && ours.a != theirs.a) bad++, fprintf(stderr, "[both] %06X, call %lu: it answers %08X, the original %08X\n", va, g_n[who].calls, ours.a, theirs.a);
    if (memcmp(left + own, at(above) + own, STACK - own)) {
        bad++, fprintf(stderr, "[both] %06X, call %lu: the stack above it\n", va, g_n[who].calls);
        for (uint32_t k = own, said = 0; k < STACK && said < 8; k += 4) {
            uint32_t is, was, then;
            memcpy(&is, at(above) + k, 4), memcpy(&was, left + k, 4), memcpy(&then, stack + k, 4);
            if (is != was) said++, fprintf(stderr, "    0 esp+%X: %08X, the original %08X, before %08X\n", k + 4u, is, was, then);
        }
    }
    if (bad && what[0]) fprintf(stderr, "[both] %06X, call %lu%s\n", va, g_n[who].calls, what);
    g_n[who].bad += bad != 0, g_n[who].moved += moved != 0;
    const unsigned long n = g_n[who].calls;
    if (n % 2000 == 0) __gcov_dump(), __gcov_reset();      /* which lines of ours have run, in a build with --coverage */
    if (n % 500 == 0 || n == 1 || n == 10 || n == 50 || n == 100 || n == 200 || (bad && g_n[who].bad <= 20))
        fprintf(stderr, "[both] %06X: %lu calls, %lu that did something, %lu BAD, %lu left to chance\n", va, g_n[who].calls, g_n[who].moved, g_n[who].bad, g_n[who].chance);
    inside = 0;
    return 1;
}

/* ---- something to compare --------------------------------------------- */

static uint64_t g_seed;
static uint32_t rnd(void) {
    g_seed ^= g_seed << 13, g_seed ^= g_seed >> 7, g_seed ^= g_seed << 17;
    return (uint32_t)(g_seed >> 16);
}
static int32_t about(int32_t most) { return (int32_t)(rnd() % (2u * (uint32_t)most + 1u)) - most; }

static uint32_t thing(uint32_t i) { return MEM32(0x50074Cu) + 0x194u * i; }
static uint32_t kind(uint32_t i) { return MEM32(MEM32(0x500748u) + 0x298u * MEM32(thing(i) + 0x18u) + 0xCu); }
/* One of those that are left. Half of the time every kind is as likely as another, so that one meets the few of a kind too. With OHB_WILD_KIND
 * it is always one of that kind, and it is there again when the last of them has gone. */
static uint32_t only(void) {
    static uint32_t one = 1000;
    if (one == 1000) one = getenv("OHB_WILD_KIND") ? (uint32_t)atoi(getenv("OHB_WILD_KIND")) : 999u;
    return one;
}
static uint32_t somebody(void) {
    const uint32_t n = MEM32(0x781848u);
    uint32_t i = 0, kinds = 0;
    uint8_t there_is[256] = { 0 };
    if (only() < 999) {
        uint32_t gone = n;
        for (uint32_t k = 0, from = rnd() % n; k < n; k++) if (kind(i = (from + k) % n) == only()) { if ((int32_t)MEM32(thing(i) + 0x1Cu) > 0) return i; gone = i; }
        if (gone < n) { OhbActor *a = (OhbActor *)ADDR(thing(gone)); a->toughness = a->whole, a->state = 0; return gone; }
    }
    for (int k = 0; k < 40; k++) if ((int32_t)MEM32(thing(i = rnd() % n) + 0x1Cu) > 0) break;
    if (rnd() % 2) return i;
    for (uint32_t k = 0; k < n; k++) if ((int32_t)MEM32(thing(k) + 0x1Cu) > 0 && kind(k) < 256 && !there_is[kind(k)]) there_is[kind(k)] = 1, kinds++;
    if (!kinds) return i;
    uint32_t one = 0;
    for (uint32_t k = rnd() % kinds; ; one++) if (there_is[one] && !k--) break;
    for (int k = 0; k < 4000; k++) if (kind(i = rnd() % n) == one && (int32_t)MEM32(thing(i) + 0x1Cu) > 0) break;
    return i;
}
static void elsewhere(uint32_t to) {
    const uint32_t t = thing(to);
    static const int32_t near[] = { 0x18000, 0x40000, 0x80000, 0x100000, 0x200000 };
    const OhbHeights h = guest_heights();
    const int under = (int32_t)MEM32(t + 4u) < 0;        /* in the caves, where the rock is not far, and he has to have room */
    OhbShip s;
    for (int k = 0; k < 20; k++) {
        const int32_t far = near[rnd() % 5], angle[3] = { under ? about(0x400) : about(0x1800), rnd() % 3 ? 0 : about(0x8000), about(0x8000) };
        ohb_ship_place(&s, (const int32_t *)ADDR(t), angle);
        for (int i = 0; i < 3; i++) s.at[i] = (int32_t)MEM32(t + 4u * (uint32_t)i) - (int32_t)((int64_t)s.axis[i][2] * far >> 16);
        if (rnd() % 3 == 0) for (int i = 0; i < 3; i++) s.at[i] += about(0x20000);
        if (!under) { if (s.at[1] < 0x20000) s.at[1] = 0x20000 + (int32_t)(rnd() % 0x80000); break; }
        const int32_t low = ohb_below(&h, s.at[0], s.at[1], s.at[2]) + 0x18000, high = ohb_above(&h, s.at[0], s.at[1], s.at[2]) - 0x18000;
        if (low > high || low > -0x18000) continue;
        if (s.at[1] < low) s.at[1] = low;
        if (s.at[1] > high) s.at[1] = high;
        if (s.at[1] > -0x18000) s.at[1] = -0x18000;
        break;
    }
    memcpy((void *)ADDR(0x5B3830u), s.at, sizeof s.at + sizeof s.angle);
    memcpy((void *)ADDR(0x5B384Cu), s.axis, sizeof s.axis);
    memcpy((void *)ADDR(0x62D5E8u), s.attitude, sizeof s.attitude);
}
/* What there is to do: he is where it is, or it is done, or something else is to be done. */
static void goals(void) {
    const uint32_t n = MEM32(0x6283ACu), now = 0x625140u + 0x100u * MEM32(0x6283BCu), aim = MEM32(now + 0xCu);
    if (!n || n > 50) return;
    if (rnd() % 400 == 0) {
        MEM32(0x6283BCu) = rnd() % n;
        for (uint32_t i = 1; i < n; i++) MEM32(0x625140u + 0x100u * i + 0x68u) = rnd() % 2, MEM32(0x625140u + 0x100u * i + 0x60u) = rnd() % 6 == 0;
        return;
    }
    if (rnd() % 60 == 0) guest_call(rnd() % 2 ? sub_00471BA0 : sub_00471770, 0, NULL);
    if (rnd() % 700 == 0) MEM32(now + 0x64u) = 0x150000u;
    if (rnd() % 200) return;
    uint32_t to = now;
    if (aim == 12 || aim == 14 || aim == 5) to = thing(MEM32(now + 0xBCu)), MEM32(to + 0x1Cu) = rnd() % 2 ? 1 : 0;
    if (aim == 0) for (uint32_t i = 1; i <= MEM32(now + 0xBCu); i++) MEM32(thing(MEM32(now + 0xBCu + 4u * i)) + 0x1Cu) = i == 1 && rnd() % 2 ? 1 : 0;
    if (aim == 13) to = 0x66FD60u + 24u * MEM32(now + 0xBCu);
    if (aim == 0) return;
    memcpy((void *)ADDR(0x5B3830u), (const void *)ADDR(to), 12);
    MEM32(0x5B3834u) = aim == 1 ? -0x20000u : MEM32(0x5B3834u) + (rnd() % 0x100000u);
}
/* Something to pick up, right ahead: not a message, which only one mission waits for. */
static void gift(void) {
    const uint32_t n = MEM32(0x671980u), which = n < 299 ? n : rnd() % n, g = 0x66FD60u + 24u * which;
    uint32_t kind = rnd() % 32;
    if (kind == 22) kind = 21;
    for (uint32_t i = 0; i < 3; i++) MEM32(g + 4u * i) = MEM32(0x5B3830u + 4u * i) + (uint32_t)((int32_t)MEM32(0x5B384Cu + 12u * i + 8u) * (int32_t)(rnd() % 6));
    if (which >= 40) MEM32(g) += 0x1000000u;             /* the game gives up when there are more than 256 of all things in sight */
    MEM32(g + 12u) = kind == 31 ? 0x80000000u : kind, MEM32(g + 16u) = 0x8000u + rnd() % 0x18000u, MEM32(g + 20u) = 0;
    if (n < 299) MEM32(0x671980u) = n + 1;
    if (rnd() % 50 == 0) {
        for (uint32_t i = 40; i < 299; i++) MEM32(0x66FD60u + 24u * i) = MEM32(0x5B3830u) + 0x1000000u;
        MEM32(0x671980u) = rnd() % 2 ? 299 : 20;
    }
}
/* What it does just now, by its kind: some of that takes long to come by itself. */
static void does_something_else(uint32_t i) {
    static const struct { uint8_t kind, states; int16_t state[9]; } can[] = {
        { 47, 3, { 0, 2, 3 } }, { 50, 3, { 0, 2, 3 } }, { 51, 7, { 0, 400, 2, 3, 1001, 1000, 2000 } }, { 52, 9, { 0, 400, 2, 3, 1001, 1000, 2000, 2001, 3000 } }, { 62, 3, { 0, 2, 3 } },
        { 7, 5, { 200, 201, 2000, 2008, 2007 } }, { 53, 5, { 200, 201, 2000, 2009, 2011 } }, { 54, 4, { 200, 201, 2000, 2002 } }, { 55, 4, { 200, 201, 2000, 2002 } },
        { 63, 3, { 200, 201, 3000 } }, { 64, 3, { 200, 201, 2000 } }, { 60, 1, { 2007 } } };
    OhbActor *a = (OhbActor *)ADDR(thing(i));
    const OhbActorType *t = (const OhbActorType *)ADDR(MEM32(0x500748u) + (uint32_t)sizeof *t * (uint32_t)a->type);
    if (!a->state) return;                               /* it has not begun yet, and a fighter notes then how fast its bolts are */
    for (size_t k = 0; k < sizeof can / sizeof *can; k++) if (can[k].kind == t->kind) a->state = can[k].state[rnd() % can[k].states];
    a->timer = (int32_t)(rnd() % 3 ? rnd() % 0x48000u : 0x1E0000u - rnd() % 0x8000u);
    if (rnd() % 4 == 0) a->least = a->toughness + 1;
    if (t->path >= 0 && t->path < OHB_PATHS && (t->kind == 47 || t->kind == 62 || (t->kind >= 50 && t->kind <= 52))) {
        const OhbPath *p = (const OhbPath *)ADDR(0x5B3A20u) + t->path;
        if (p->points <= 0) return;
        a->point = rnd() % 2 ? p->points - 1 : (int32_t)(rnd() % (uint32_t)p->points), a->onward = rnd() % 3 ? 1 : -1;
        if (rnd() % 3) for (int k = 0; k < 3; k++) a->at[k] = p->point[a->point][k] + about(k == 1 ? 0x10000 : 0x100000);
    }
    if (a->state == 3000 && rnd() % 2) a->at[1] = (int32_t)MEM32(0x5055D4u) - (int32_t)(rnd() % 0x40000u);
    if (t->kind == 60 && rnd() % 2) for (int k = 0; k < 3; k++) a->at[k] = (int32_t)MEM32(0x59D160u + 4u * (uint32_t)k) + about(0x18000);
    if (t->kind == 64) a->hidden = (int32_t)(rnd() % 2), a->hidden_for = (int32_t)(rnd() % 0x50000u);
    OhbMissile *m = (OhbMissile *)ADDR(0x613700u) + 15;  /* and one is after it */
    if (rnd() % 3) return;
    memset(m, 0, sizeof *m), m->damage = 100, m->life = 0x80000, m->speed = m->full = 0x100000, m->target = (int32_t)i, m->weapon = OHB_ARM_VIPER, m->agility = 0x40000, m->age = 0x18000;
    for (int k = 0; k < 3; k++) m->at[k] = m->was[k] = m->puff_at[k] = a->at[k] + about(0x200000);
}
static void wild(void) {
    static const uint8_t weapons[] = { 23, 1, 2, 3, 18, 19, 24, 25, 26, 27, 28, 30, 22, 29 };
    static const uint32_t energies[] = { 0, 0x4000, 0x8000, 0xC000, 0x10000 };
    static int on = -1;
    if (on < 0) {
        const char *s = getenv("OHB_WILD");
        on = s && *s, g_seed = (s ? strtoull(s, NULL, 0) : 0) * 88172645463325252ull + 1;
    }
    if (!on || !there()) return;
    MEM32(0x5125C8u) = MEM32(0x5125CCu) = MEM32(0x512720u) = 0;   /* nothing ends the mission: neither won nor failed */
    static uint32_t with, stays;                         /* now and then he keeps to one of the things for some time */
    static int mortal;                                   /* mostly nothing can happen to him, but now and then he has hardly anything left */
    if (mortal && (int32_t)MEM32(0x512618u) < 0x10000) mortal--;
    else MEM32(0x5B39ECu) = 0x10000, mortal = 0;         /* and a second after he has lost his ship he has it again */
    if (rnd() % 600 == 0) mortal = 200, MEM32(0x5B39ECu) = 1u + rnd() % 0x2000u;
    if (rnd() % 12 == 0) {
        const uint32_t w = weapons[rnd() % (rnd() % 4 ? 12 : 14)];
        MEM32(0x61BCE0u + 8u * w) = rnd() % 4 ? 1u + rnd() % 40u : 1u, MEM32(0x61BCE4u + 8u * w) = 0, MEM32(0x612220u) = w;
    }
    if (rnd() % 20 == 0) MEM32(0x62D678u) = energies[rnd() % 5];
    if (rnd() % 20 == 0) MEM32(0x62D63Cu) = energies[rnd() % 5];
    if (rnd() % 16 == 0 && MEM32(0x781848u)) MEM32(0x50E6FCu) = rnd() % 5 ? rnd() % MEM32(0x781848u) : 0xFFFFFFFFu;
    if (MEM32(0x50074Cu) && MEM32(0x781848u)) {
        if (rnd() % 1000 == 0 || (!stays && only() < 999)) with = somebody(), stays = 1200;
        if (with >= MEM32(0x781848u) || (int32_t)MEM32(thing(with) + 0x1Cu) <= 0) stays = 0;
        if (stays) {
            if (stays-- % 64 == 0) elsewhere(with);
            if (only() < 999) for (uint32_t i = 0; i < MEM32(0x6283ACu); i++)   /* and a guardian is there */
                if (MEM32(0x62514Cu + 0x100u * i) == 5u && MEM32(0x6251FCu + 0x100u * i) == with) MEM32(0x6283BCu) = i, MEM32(0x6251A8u + 0x100u * i) = 0;
            if (rnd() % (only() < 999 ? 60 : 150) == 0) does_something_else(with);
        }
        else if (rnd() % 90 == 0) elsewhere(somebody());
    }
    if (MEM32(0x5125E4u) != 1u && MEM32(0x50074Cu)) goals();
    if (rnd() % 30 == 0) gift();
    if (rnd() % 1000 == 0) for (uint32_t i = 0; i < MEM32(0x6283ACu); i++) if (MEM32(0x62514Cu + 0x100u * i) == 5u) { MEM32(0x6283BCu) = i; break; }   /* the guardians come only then */
    if (rnd() % 300 == 0) for (uint32_t m = 0x61BDE0u; m < 0x61D0A0u; m += 48u) if (MEM32(m)) {   /* back to a mine, or it is an old one */
        if (rnd() % 2) MEM32(m + 0x28u) = MEM32(m + 0x24u) - 1000u;
        else memcpy((void *)ADDR(0x5B3830u), (const void *)ADDR(m + 4u), 12), MEM32(m + 0x2Cu) = 1;
        break;
    }
}

void __real_sub_0040E700(void);
void __wrap_sub_0040E700(void) { wild(), __real_sub_0040E700(); }
