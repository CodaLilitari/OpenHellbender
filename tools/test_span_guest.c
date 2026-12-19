/* Synthetic inputs for the same two-arm comparison used by the live host. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "replace.h"

uint32_t g_eax, g_ecx, g_edx, g_esp, g_ebx, g_esi, g_edi, g_ebp, g_cur_func;
ptrdiff_t g_mem_base;
static uint32_t memory[0x700000 / 4];
static int force;
int ohb_use_lifted(uint32_t va) { (void)va; return force; }
int span_results(unsigned expected_fallbacks);

enum { STACK = 0x480000, A = 0x520000, B = A + 56, PAGE = 0x640000,
       ROW = 0x680000, WIDTH = 1100, Y = 103 };
static uint32_t seed = 0x4a7c18u;
static uint32_t rnd(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static void noise(unsigned addr, unsigned n) {
    for (unsigned i = 0; i < n; i += 4) MEM32(addr + i) = rnd();
}

static void run(unsigned n, unsigned path, unsigned phase, unsigned i) {
    unsigned start = 4u + rnd() % 60u;
    uint32_t row = ROW + ((phase - start) & 3u);
    MEM32(0x5F1D70u + 4u * Y) = row;
    MEM32(0x606370u) = rnd();
    MEM32(0x5B334Cu) = PAGE | (rnd() & 65535u);
    noise(STACK - 24, 32);
    noise(0x5132B0u, 104);
    noise(0x513738u, 12);
    noise(A, 112);
    MEM32(A + 8) = (start << 16) | (rnd() & 65535u);
    MEM32(B + 8) = ((start + n) << 16) | (rnd() & 65535u);
    MEM32(A + 16) = rnd() % 0x11ff00u;
    MEM32(B + 16) = rnd() % 0x11ff00u;
    if (!(i % 7)) MEM32(A + 40) = 0;
    if (!(i % 11)) MEM32(B + 40) = 1;
    if (!(i % 13)) MEM32(A + 40) = 0xffffffffu;
    if (!(i % 17)) MEM32(A + 24) = 0x80000000u;
    if (path == 1) {
        MEM32(A + 48) = MEM32(B + 48) = 0;
    } else if (path == 2) {
        MEM32(A + 48) = i % 5 ? rnd() % 0x10fffu : 0xffffffffu;
        MEM32(B + 48) = 1 + rnd() % 0x10fffu;
    } else {
        MEM32(A + 48) = 0xfff0u | (rnd() & 15u);
        MEM32(B + 48) = 0xfff0u | (rnd() & 15u);
    }
    if (path == 4) {
        MEM32(A + 16) = MEM32(B + 16) = 0x120000u;
        MEM32(A + 48) = MEM32(B + 48) = 0;
    }
    if (path == 5) MEM32(A + 48) = MEM32(B + 48) = 0x11000u;
    g_eax = rnd(); g_ecx = rnd(); g_edx = rnd(); g_ebp = rnd();
    g_esp = STACK; g_ebx = Y;
    g_esi = i & 1 ? B : A;
    g_edi = i & 1 ? A : B;
    g_flag_cf = i & 1;
    g_flag_a = rnd(); g_flag_b = rnd(); g_flag_k = FK_CMP;
    uint8_t edges[112];
    memcpy(edges, (const void *)ADDR(A), sizeof edges);
    sub_004A7C18();
    if (g_esp != STACK + 4 || memcmp(edges, (const void *)ADDR(A), sizeof edges)) abort();
}

int main(void) {
    g_mem_base = (ptrdiff_t)(uintptr_t)memory;
    MEM32(0x512640u) = WIDTH;
    MEM32(0x512644u) = 480;
    noise(PAGE, 65536);
    noise(ROW, WIDTH + 8);
    noise(0x604070u, 0x4000);
    for (unsigned n = 1; n < 1024; ++n) MEM32(0x603070u + 4u * n) = UINT32_MAX / n;
    unsigned i = 0;
    for (unsigned n = 0; n <= 1022; ++n)
        for (unsigned path = 1; path <= 3; ++path)
            for (unsigned phase = 0; phase < 4; ++phase)
                for (unsigned order = 0; order < 2; ++order) run(n, path, phase, i++);
    for (unsigned j = 0; j < 30000; ++j) {
        unsigned n = rnd() % 65u;
        run(n, 1 + j % 2, j % 4, i++);
    }
    /* The adapter must read the installed multipliers, including a tail. */
    MEM32(0x603070u + 4u * 24) = 1234567;
    MEM32(0x603070u + 4u * 7) = 123456;
    run(23, 2, 3, i++);
    /* Deliberate fallbacks with mapped backing memory just beyond the tables. */
    run(1023, 1, 1, i++);
    run(17, 4, 2, i++);
    run(17, 5, 3, i++);
    force = 1;
    run(32, 2, 0, i++);
    if (span_results(4)) return 1;
    printf("span guest comparison passed (%u-bit, %u runs)\n", (unsigned)sizeof(void *) * 8u, i);
    return 0;
}
