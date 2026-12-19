/* Test-only GNU ld wrappers. Run each span twice from the same inputs.
 * Leave the candidate's actual output in the running game. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "replace.h"

void __real_sub_004A7C18(void);
void __real_sub_004A7C18_lifted(void);

typedef unsigned long long Counter;
static Counter calls, pixels, paths[4], fallbacks, tails[16], negative_light;
#ifndef OHB_SPAN_FIXTURE
void span_sample(uint32_t a, uint32_t b, uint32_t row, unsigned width, unsigned path,
                 const uint8_t *original, const uint8_t *expected);
#endif

#ifdef RECOMP_TRACE
static int shadow;
void __real_recomp_trace_enter(uint32_t va);
void __wrap_recomp_trace_enter(uint32_t va) {
    if (!shadow) __real_recomp_trace_enter(va);
}
#endif

void __wrap_sub_004A7C18_lifted(void) {
    ++fallbacks;
    __real_sub_004A7C18_lifted();
}

enum { MAX_ROW = 4096, TMP = 0x5132B0, LIGHT = 0x513738 };
typedef struct {
    uint32_t eax, ebx, ecx, edx, esi, edi, ebp, esp, func, kind, a, b, cf;
    uint8_t scratch[0x68], color[12], stack[24];
} State;

static void save(State *s, uint32_t stack) {
    s->eax = g_eax; s->ebx = g_ebx; s->ecx = g_ecx; s->edx = g_edx;
    s->esi = g_esi; s->edi = g_edi; s->ebp = g_ebp; s->esp = g_esp;
    s->func = g_cur_func; s->kind = g_flag_k; s->a = g_flag_a; s->b = g_flag_b;
    s->cf = g_flag_cf;
    memcpy(s->scratch, (const void *)ADDR(TMP), sizeof s->scratch);
    memcpy(s->color, (const void *)ADDR(LIGHT), sizeof s->color);
    memcpy(s->stack, (const void *)ADDR(stack), sizeof s->stack);
}

static void restore(const State *s) {
    g_eax = s->eax; g_ebx = s->ebx; g_ecx = s->ecx; g_edx = s->edx;
    g_esi = s->esi; g_edi = s->edi; g_ebp = s->ebp; g_esp = s->esp;
    g_cur_func = s->func; g_flag_k = s->kind; g_flag_a = s->a; g_flag_b = s->b;
    g_flag_cf = s->cf;
    memcpy((void *)ADDR(TMP), s->scratch, sizeof s->scratch);
    memcpy((void *)ADDR(LIGHT), s->color, sizeof s->color);
    memcpy((void *)ADDR(s->esp - 20u), s->stack, sizeof s->stack);
}

static void compare(const char *name, const void *expected, const void *actual,
                    unsigned size, const State *in) {
    if (!memcmp(expected, actual, size)) return;
    const uint8_t *a = expected, *b = actual;
    unsigned i = 0;
    while (i < size && a[i] == b[i]) ++i;
    fprintf(stderr, "span %llu row=%u X=%08x,%08x extra=%08x,%08x "
            "%s byte %u lifted=%02x candidate=%02x\n", calls, in->ebx,
            MEM32(in->esi + 8), MEM32(in->edi + 8), MEM32(in->esi + 48),
            MEM32(in->edi + 48), name, i, a[i], b[i]);
    exit(1);
}

void __wrap_sub_004A7C18(void) {
    uint32_t width = MEM32(0x512640u);
    if (!width || width > MAX_ROW || g_ebx >= MEM32(0x512644u) || g_alias_entry) {
        fprintf(stderr, "unsupported comparison viewport or entry\n");
        exit(1);
    }
    uint32_t base = MEM32(0x5F1D70u + 4u * g_ebx);
    uint8_t *row = (uint8_t *)ADDR(base);
    uint32_t x = MEM32(g_esi + 8) >> 16, y = MEM32(g_edi + 8) >> 16;
    uint32_t n = x < y ? y - x : x - y;
    uint32_t e = MEM32(g_esi + 48), f = MEM32(g_edi + 48);
    unsigned path = !n ? 0 : !(e | f) ? 1 : (e >> 4) == 4095 && (f >> 4) == 4095 ? 3 : 2;
    ++calls;
    ++paths[path];
    pixels += n;
    if (n) ++tails[n % 16];
    if (x > width || y > width) {
        fprintf(stderr, "out of row at span %llu\n", calls);
        exit(1);
    }

    State before, reference, actual;
    uint8_t original[MAX_ROW], expected[MAX_ROW];
    uint32_t stack = g_esp - 20u;
    save(&before, stack);
    memcpy(original, row, width);
#ifdef RECOMP_TRACE
    shadow = 1;
#endif
    __real_sub_004A7C18_lifted();
#ifdef RECOMP_TRACE
    shadow = 0;
#endif
    save(&reference, stack);
    memcpy(expected, row, width);
    restore(&before);
    memcpy(row, original, width);
    __real_sub_004A7C18();
    save(&actual, stack);
    compare("row", expected, row, width, &before);
    compare("state", &reference, &actual, sizeof reference, &before);
    /* Scratch advances only after complete blocks. A zero remainder
     * puts the last sample one increment behind the saved light. */
    int negative = (path == 1 || path == 2) &&
        ((MEM32(LIGHT) + (n % 16u - 1u) * MEM32(LIGHT + 4)) >> 31);
    if (negative) ++negative_light;
#ifndef OHB_SPAN_FIXTURE
    if (negative || paths[path] <= 16 || !(calls % 4096u))
        span_sample(before.esi, before.edi, base, width, path, original, expected);
#endif
}

static void report(void) {
    fprintf(stderr, "PIXELS spans=%llu writes=%llu empty=%llu single=%llu "
            "double=%llu fill=%llu fallback=%llu negative_final_light=%llu\n",
            calls, pixels, paths[0], paths[1], paths[2], paths[3], fallbacks, negative_light);
    fprintf(stderr, "PIXELS nonempty n%%16");
    for (unsigned i = 0; i < 16; ++i) fprintf(stderr, " %llu", tails[i]);
    fprintf(stderr, "\n");
}

#ifdef OHB_SPAN_FIXTURE
int span_results(unsigned expected_fallbacks) {
    report();
    if (fallbacks != expected_fallbacks) return 1;
    for (unsigned i = 0; i < 4; ++i) if (!paths[i]) return 1;
    for (unsigned i = 0; i < 16; ++i) if (!tails[i]) return 1;
    return 0;
}
#else
void __real_hle_exit(int code);
void __wrap_hle_exit(int code) {
    report();
    __real_hle_exit(fallbacks ? 1 : code);
}
#endif
