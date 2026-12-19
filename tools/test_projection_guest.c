/* Compare each adapter to the locally generated body, without launching the
 * game. Two copies of the same synthetic inputs live in ordinary host memory.
 * Inspect all integer registers and flags, vertex fields (including untouched
 * words), matrix gap, point storage, mode state and the transform spill
 * read by the polygon queue. Ignore other dead stack locals.
 * Run with sh tools/test_projection_guest.sh after generating the lift. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "projection_guest.h"

uint32_t g_eax, g_ecx, g_edx, g_esp, g_ebx, g_esi, g_edi, g_ebp, g_cur_func;
ptrdiff_t g_mem_base;

/* No host dispatch is expected in any of these five leaf functions. */
uint32_t g_icall_trace[ICALL_TRACE_SIZE], g_icall_from[ICALL_TRACE_SIZE];
uint32_t g_icall_trace_idx, g_icall_count;
recomp_func_t recomp_lookup(uint32_t va) { (void)va; abort(); }
recomp_func_t recomp_lookup_manual(uint32_t va) { (void)va; abort(); }
recomp_func_t recomp_lookup_import(uint32_t va) { (void)va; abort(); }
int ohb_use_lifted(uint32_t va) { (void)va; return 0; }

static uint32_t memory[0x700000 / 4];
static uint32_t seed;
static uint32_t random_word(void) {
    seed = seed * 1664525u + 1013904223u;
    return seed;
}

enum { STACK = 0x480000, SOURCE = 0x510000, DEST = SOURCE + 16, COUNT = 20000 };
typedef void (*Body)(void);
typedef struct {
    const char *name;
    Body native, reference;
} Case;
#define ROUTINE(va) { #va, sub_##va, sub_##va##_lifted }
static const Case cases[] = {
    ROUTINE(0042A9A0), ROUTINE(0042A8C0), ROUTINE(0042A690),
    ROUTINE(0042A510), ROUTINE(00429F00)
};

static void fill(uint32_t base, unsigned words) {
    for (unsigned i = 0; i < words; ++i) MEM32(base + 4u * i) = random_word();
}

static uint32_t prepare(unsigned which, unsigned i) {
    static const uint32_t modes[][2] = {
        {320,200}, {320,240}, {320,400}, {320,480}, {640,240}, {640,480}, {800,600}
    };
    seed = i * 7919u + 12345u;
    g_esp = STACK;
    MEM32(STACK - 12) = random_word();
    g_eax = g_ecx = g_edx = random_word();
    g_ebx = 12; g_esi = 13; g_edi = 14; g_ebp = 15;
    g_flag_k = FK_NONE;
    g_flag_a = g_flag_b = g_flag_cf = g_cur_func = g_alias_entry = 0;
    unsigned idx = random_word() % 2048;
    uint32_t v = OHB_POOL_BASE + 36u * idx;
    fill(v - 4, 11);
    fill(SOURCE, 8);
    fill(0x5B3674, 12);
    fill(0x5B37D8, 3);
    fill(0x5B3650, 4);
    MEM32(0x5125E8) = i % 3 ? i & 255u : 0;
    MEM32(0x66F1F8) = random_word();
    MEM32(0x512640) = modes[i % 7][0];
    MEM32(0x512644) = modes[i % 7][1];
    MEM32(0x512550) = i % 5 ? 0xc000 : random_word();
    if (i % 11 == 0) MEM32(0x512550) = 0;
    if (i % 13 == 0) MEM32(0x5B3650) = 0;
    if (i % 2) {
        MEM32(0x5B3650) = 319u << 16;
        MEM32(0x5B3654) = 0u - (143u << 16);
        MEM32(0x5B3658) = 320u << 16;
        MEM32(0x5B365C) = 216u << 16;
    }
    if (i % 4 == 0) {
        MEM32(v + 8) = i % 8 ? 0 : 100;
        MEM32(v) = 99 + i % 3;
        MEM32(v + 4) = 0u - (99 + i % 5);
    }
    ARG(0) = idx;
    ARG(1) = SOURCE;
    if (which == 3) ARG(0) = i % 2 ? SOURCE : DEST;
    if (which == 4) {
        for (unsigned j = 0; j < 3; ++j) {
            uint32_t a = random_word();
            if (i % 19 == 0) a = 0xffff;
            ARG(j) = a;
            uint32_t offset = ((a >> 8) & 255u) * 4u;
            fill(0x66F320 + offset, 2);
            fill(0x66F730 + offset, 2);
        }
    }
    /* Include the biased main view, a weapon subview, a shadow pass and
     * an ordinary 4:3 view. Exercise the line path in all four as well. */
    unsigned mode = (i / 11) % 4;
    ohb_wide_set(mode != 0, 854.0, -107.0, 747.0);
    MEM32(0x502268) = 1;
    MEM32(0x5029D4) = (mode == 2);
    MEM32(0x512664) = (mode == 3);
    if (mode) MEM32(0x5B3650) = 428u << 16;
    return v;
}

typedef struct {
    uint32_t regs[13], vertex[11], matrix[12], points[8], mode, queued_word;
} Snapshot;

static void capture(Snapshot *out, uint32_t v) {
    const uint32_t regs[] = { g_eax, g_ecx, g_edx, g_esp, g_ebx, g_esi, g_edi,
        g_ebp, g_flag_k, g_flag_a, g_flag_b, g_flag_cf, g_cur_func };
    memcpy(out->regs, regs, sizeof regs);
    memcpy(out->vertex, (void *)ADDR(v - 4), sizeof out->vertex);
    memcpy(out->matrix, (void *)ADDR(0x5B3674), sizeof out->matrix);
    memcpy(out->points, (void *)ADDR(SOURCE), sizeof out->points);
    out->mode = MEM32(0x66F1F8);
    if (g_cur_func == 0x0042A690u) out->queued_word = MEM32(STACK - 12);
}

int main(void) {
    g_mem_base = (ptrdiff_t)(uintptr_t)memory;
    for (unsigned j = 0; j < sizeof cases / sizeof cases[0]; ++j) {
        for (unsigned i = 0; i < COUNT; ++i) {
            Snapshot expected = {0}, got = {0};
            uint32_t v = prepare(j, i);
            cases[j].reference();
            /* The original has no Hor+ option. Apply only the documented
             * x bias to its visible terrain / model output as the oracle. */
            if ((j == 1 || j == 2) && (i / 11) % 4 == 1) {
                int32_t x = (int32_t)MEM32(v), y = (int32_t)MEM32(v+4), z = (int32_t)MEM32(v+8);
                if (z > 0 && x >= -z && x <= z && y >= -z && y <= z)
                    MEM32(v + 24) += 1024u << 16;
            }
            capture(&expected, v);
            prepare(j, i);
            cases[j].native();
            capture(&got, v);
            if (memcmp(&expected, &got, sizeof got)) {
                fprintf(stderr, "%s case %u differs\n", cases[j].name, i);
                for (unsigned k = 0; k < sizeof got; ++k) {
                    unsigned char a = ((unsigned char *)&expected)[k];
                    unsigned char b = ((unsigned char *)&got)[k];
                    if (a != b) fprintf(stderr, "snapshot byte %u: %02x vs %02x\n", k, a, b);
                }
                return 1;
            }
        }
        printf("%s: %u matching cases\n", cases[j].name, COUNT);
    }
    return 0;
}
