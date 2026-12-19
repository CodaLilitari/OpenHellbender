/* Compare the native entries to a local lift on synthetic guest memory.
 * The reference arm forces nested calls through their lifted bodies too.
 * Run with sh tools/test_polygon_guest.sh after setup. */
#include <stdio.h>
#include <stdlib.h>
#include "polygon_queue.h"
#include "scan_guest.h"

uint32_t g_eax, g_ecx, g_edx, g_esp, g_ebx, g_esi, g_edi, g_ebp, g_cur_func;
uint32_t g_icall_trace[ICALL_TRACE_SIZE], g_icall_from[ICALL_TRACE_SIZE];
uint32_t g_icall_trace_idx, g_icall_count;
ptrdiff_t g_mem_base;
static int reference;
int ohb_use_lifted(uint32_t va) { (void)va; return reference; }
recomp_func_t recomp_lookup(uint32_t va) {
    if (va == 0x4580F0) return sub_004580F0;
    abort();
}
recomp_func_t recomp_lookup_manual(uint32_t va) { (void)va; return NULL; }
recomp_func_t recomp_lookup_import(uint32_t va) { (void)va; return NULL; }

enum { STACK = 0x480000, INPUT = 0x520000, OUTPUT = 0x520100,
       SCRATCH = 0x76F140, END = 0x770C80, TESTS = 12000 };
static uint32_t memory[0x780000 / 4];
static uint32_t seed;
static uint32_t scan[7];
enum { EVENT_WORDS = 32 * 40 };
static uint32_t events[EVENT_WORDS], used;

static void record_event(uint32_t value) {
    if (used >= sizeof events / sizeof events[0]) abort();
    events[used++] = value;
}

/* Test only the list sizes used by this fixture. The game goes through
 * 0x47442C. Material binding is observed at its call boundary. */
void sub_00474360(void) {
    uint32_t cmd = ARG(0);
    g_ecx = MEM32(cmd);
    switch (g_ecx) {
    case 1: RETURN(16);
    case 10: RETURN(8);
    case 13: RETURN(24);
    case 24: RETURN(24u + MEM32(cmd+4u) * 12u);
    default: abort();
    }
}

void __wrap_sub_0048A150(void) {
    record_event(ARG(0));
    if (MEM32(ARG(0)) != 13) abort();
    RETURN(ARG(0) + 24u);
}

/* Stop exactly at the software / D3D boundary. Observe the arguments,
 * selected span state, stack position and call count in both runs. */
void __wrap_sub_00437F90(void) {
    record_event(MEM32(0x59D10C));
    record_event(MEM32(OHB_BASE_INDEX));
    record_event(MEM32(OHB_LIGHT));
    record_event(MEM32(OHB_POLY_DATA + 12u));
    ++scan[0];
    scan[1] = ARG(0); scan[2] = ARG(1); scan[3] = g_esp;
    scan[4] = MEM32(0x59D10Cu); scan[5] = MEM32(0x667100u); scan[6] = MEM32(0x6670FCu);
    g_eax = 0xfedcba98u;
    g_ecx = 0xcafef00du;
    RETURN_VOID();
}

/* The scan and device tests call the actual Direct3D branch separately.
 * Leave widescreen off for the generated comparison. The full host
 * compares Hor+ against the previous coordinated wide implementation. */
void __real_sub_00437F90(void);
static int wide;
int ohb_wide_main_3d(void) { return wide; }

/* The real dispatcher spills EAX through EDX before calling the selected
 * drawer. Capture both complete edges and the call frame for every row. */
void __wrap_sub_004A9581(void) {
    record_event(g_eax);
    record_event(g_ebx);
    record_event(g_ecx);
    record_event(g_edx);
    record_event(g_esp);
    record_event(ARG(0));
    for (unsigned i = 1; i <= 2; ++i) {
        uint32_t addr = ARG(i);
        if (addr < OHB_EDGES || addr >= OHB_LAST_ROW) abort();
        record_event(addr);
        for (unsigned offset = 0; offset < OHB_EDGE_SIZE; offset += 4u)
            record_event(MEM32(addr + offset));
    }
    RETURN_VOID();
}

void __wrap_sub_00403EF0(void) {
    record_event(ARG(0));
    record_event(ARG(1));
    record_event(ARG(2));
    record_event(g_esp);
    g_ecx = 0x1c0ffeeu;
    g_edx = 0x20ffeeu;
    RETURN(0x12345678u);
}

static uint32_t rnd(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static void fill(uint32_t addr, unsigned n) {
    for (unsigned i = 0; i < n; ++i) MEM32(addr + i * 4) = rnd();
}

typedef struct {
    const char *name;
    uint32_t va;
    void (*native)(void), (*lifted)(void);
    int software;
} Entry;
#define ENTRY(addr) { #addr, 0x##addr##u, sub_##addr, sub_##addr##_lifted, 0 }
static const Entry entries[] = {
    ENTRY(0040EE30), ENTRY(0040EF80), ENTRY(0040F0D0), ENTRY(0040F220),
    ENTRY(0040F370), ENTRY(0040F460), ENTRY(0040F560), ENTRY(0040F650),
    ENTRY(0040F750), ENTRY(004580F0), ENTRY(0040F7B0), ENTRY(0040F8E0),
    ENTRY(0048A310), ENTRY(004597D0), ENTRY(0048A6A0),
    ENTRY(00457AE0), ENTRY(00458500), ENTRY(00458140), ENTRY(00458280),
    ENTRY(004261F0), ENTRY(00437B20), ENTRY(00437E10),
    {"00437F90 (D3D)", 0x437F90, __real_sub_00437F90, sub_00437F90_lifted, 0},
    {"00437F90 (software)", 0x437F90, __real_sub_00437F90, sub_00437F90_lifted, 1}
};

static void texture_setup(unsigned i) {
    static const unsigned sizes[] = {16,32,64,128,0,17,144,256};
    MEM32(0x5D29E0) = i % 5 ? sizes[(i / 5) % 8] : (i / 5) % 140;
    MEM32(0x5B37E8) = rnd();
    MEM32(0x5B3A0C) = rnd();
}

static void setup_command(uint32_t va, unsigned i) {
    int count = (int)(i % 12) - 1;
    uint32_t indices = INPUT + 24u;
    texture_setup(i);
    fill(0x5B37D8, 3);
    fill(0x50C440, 1);
    fill(0x59D10C, 1);
    fill(0x6670FC, 2);
    MEM32(INPUT) = 37;
    MEM32(INPUT + 4) = (uint32_t)count;
    if (i % 7 == 0) memset((void *)ADDR(INPUT + 8), 0, 16);
    if (i % 7 == 1) {
        MEM32(INPUT + 8) = 1;
        MEM32(INPUT + 12) = MEM32(INPUT + 16) = 0;
        MEM32(INPUT + 20) = MEM32(0x5B37D8);
    }
    for (int k = 0; k < count; ++k) {
        uint32_t index = rnd() % 20;
        uint32_t addr = OHB_POOL_BASE + 36u * index;
        MEM32(indices + 4u * k) = index;
        fill(addr, 9);
        switch ((i / 12) % 5) {
        case 0: MEM32(addr + 24) &= INT32_MAX; break;
        case 1: MEM32(addr + 24) |= 0x80000008u; break;
        case 2: MEM32(addr + 24) = 0x80000000u | (1u << (k % 5)); break;
        case 3: MEM32(addr + 24) = 0x80000100u; break;
        }
    }
    ARG(0) = va == 0x4597D0 ? INPUT : (uint32_t)count;
    ARG(1) = indices;
}

static void setup_corners(unsigned i) {
    unsigned n = i % 15;
    uint32_t base = rnd() % 4;
    MEM32(OHB_BASE_INDEX) = base;
    MEM32(OHB_SHADOW) = (i / 15) % 4 == 0;
    MEM32(0x5126E4u) = (i / 15) % 4 >= 2;
    MEM32(0x5B3888u) = (i / 60) % 2 ? rnd() % 16 : 0u - 1u - rnd() % 255;
    fill(0x50C4E8, 32);
    fill(0x5B3A18, 1);
    fill(0x59D100, 1);
    fill(0x51138C, 1);
    fill(OHB_LIGHT, 3);
    fill(OHB_INDICES, 32);
    fill(OHB_POOL_BASE, 32*9);
    MEM32(INPUT) = 24;
    MEM32(INPUT + 4) = n;
    for (unsigned k = 0; k < n; ++k) {
        uint32_t idx = rnd() % 13;
        uint32_t p = INPUT + 24 + k * 12;
        MEM32(p) = idx;
        fill(p + 4, 2);
        if ((i / 15) % 3 == 0)
            MEM32(OHB_POOL_BASE + (base + idx) * 36 + 24) &= INT32_MAX;
    }
    ARG(0) = INPUT;
}

static uint32_t add_face(uint32_t cmd, int cull) {
    unsigned count = 3 + rnd() % 4;
    MEM32(cmd) = 24;
    MEM32(cmd + 4) = count;
    memset((void *)ADDR(cmd+8), 0, 16);
    if (cull) MEM32(cmd + 20) = 1;
    for (unsigned j = 0; j < count; ++j) {
        MEM32(cmd+24+12*j) = rnd() % 13;
        fill(cmd+28+12*j, 2);
    }
    return cmd + 24 + 12 * count;
}

static void setup_queue(uint32_t va, unsigned i) {
    setup_command(va, i);
    setup_corners(i);
    memset((void *)ADDR(OHB_QUEUE_COUNT), 0x99, OHB_INDICES - OHB_QUEUE_COUNT);
    uint32_t previous = i % 4;
    if (va == 0x458140) {
        MEM32(OHB_QUEUE_COUNT) = i % 6 == 0 ? 500 : i % 6 == 1 ? 499 : previous;
        ARG(1) = rnd();
        ARG(2) = rnd();
        return;
    }
    unsigned mode = i % 3;  /* collect only, ordinary, shadow */
    MEM32(0x50C43C) = mode != 0;
    MEM32(OHB_SHADOW) = mode == 2;
    MEM32(STACK - 16u) = rnd();
    for (unsigned j = 0; j < 32; ++j)
        MEM32(OHB_POOL_BASE + 36u*j + 24) &= INT32_MAX;
    uint32_t pos = 0x53A000u;
    MEM32(0x53B000u) = 13;
    for (uint32_t j = 0; j < previous; ++j) {
        uint32_t row = OHB_QUEUE_DATA + 32*j;
        MEM32(OHB_QUEUE_ORDER + 4*j) = row;
        MEM32(row) = pos;
        MEM32(row+4) = j ? 0x53B000u : 0;
        MEM32(row+8) = 0xfeed0ff0u;
        MEM32(row+12) = 100;
        MEM32(row+16) = j;
        fill(row+20, 3);
        pos = add_face(pos, 0);
    }
    MEM32(OHB_QUEUE_COUNT) = mode ? previous : (i % 5 == 0 ? 499 : previous);
    ARG(0) = i % 7 ? 0x530000u : 0;
    pos = ARG(0) ? ARG(0) : 0x50C568u;
    for (unsigned j = 0; j < (i / 3) % 10; ++j) {
        if (j == 1) { MEM32(pos) = 1; pos += 16; }
        if ((j + i) % 4 == 0) { MEM32(pos) = 10; pos += 8; }
        if ((j + i) % 3 == 0) { MEM32(pos) = 13; pos += 24; }
        pos = add_face(pos, (j + i) % 7 == 0);
    }
    MEM32(pos) = 0;
}

static void setup_scan(unsigned i) {
    MEM32(0x502268) = 0;
    MEM32(0x6670FC) = (i / 18) % 7;
    MEM32(0x504280) = rnd();
    MEM32(0x512644) = i % 11 ? 480 : 0;
    MEM32(0x5B3654) = 0u - (8u << 16);
    MEM32(0x5B365C) = 8u << 16;
    ARG(1) = i % 18 - 1u;
    for (unsigned j = 0; j < OHB_EDGE_SLOTS; ++j) {
        uint32_t addr = OHB_POLY_DATA + j * OHB_VERTEX_SIZE;
        MEM32(addr + 24) &= INT32_MAX;
        MEM32(addr + 28) = i % 13 ? rnd() % (20u << 16) : rnd() & 65535u;
        if (i % 7 == 0) MEM32(addr + 28) -= 8u << 16;
        if (j % 4 == 1 && i % 3 == 0) {
            MEM32(addr + 24) = UINT32_MAX;
            MEM32(addr + 8) = (rnd() % 65536u) + 1u;
            MEM32(addr + 4) = rnd() % MEM32(addr + 8);
        }
        if (j % 5 == 2) MEM32(addr + 8) = rnd() % 513u;
    }
}

static void prepare(uint32_t va, unsigned i, int software) {
    seed = (i + 1) ^ va;
    g_eax = rnd(); g_ebx = rnd(); g_ecx = rnd(); g_edx = rnd();
    g_esi = rnd(); g_edi = rnd(); g_ebp = rnd(); g_esp = STACK;
    g_flag_k = FK_NONE;
    g_flag_a = g_flag_b = g_flag_cf = g_cur_func = g_alias_entry = 0;
    /* Clear the saved queue registers as well as the math operands.
     * An omitted native write must not inherit the reference result. */
    memset((void *)ADDR(STACK - 56u), 0x7a, 56);
    memset((void *)ADDR(SCRATCH), 0x6b, END - SCRATCH);
    memset(scan, 0, sizeof scan);
    used = 0;
    memset(events, 0, sizeof events);
    fill(OUTPUT - 4, 11);
    fill(INPUT, 18);
    ARG(0) = INPUT;
    ARG(1) = INPUT + 36;
    ARG(2) = OUTPUT;
    if (va == 0x437B20 || va == 0x437F90)
        fill(OHB_EDGES, (OHB_EDGE_COUNT + 4 - OHB_EDGES) / 4);
    if (va == 0x437B20) {
        MEM32(OHB_EDGE_COUNT) = rnd() % OHB_EDGE_SLOTS;
        if (i % 4 == 0) MEM32(INPUT + 64) = MEM32(INPUT + 28) ^ (rnd() & 65535u);
        if (i % 4 == 1) MEM32(INPUT + 64) = MEM32(INPUT + 28) + (rnd() & 65535u);
    } else if (va == 0x4261F0 || va == 0x437F90 || va == 0x437E10) {
        MEM32(0x502268) = 1;
        MEM32(0x500224) = (i / 34) % 2;
        MEM32(0x6670F4) = rnd();
        MEM32(0x667100) = rnd();
        fill(0x5B3650, 4);
        fill(OHB_POLY_DATA, 32 * 9);
        if (i % 4 == 0) MEM32(OHB_POLY_DATA + 8u) = 0;
        ARG(0) = OHB_POLY_DATA;
        ARG(1) = (i % 34) - 1u;
        ARG(2) = rnd();
        if (software) setup_scan(i);
    } else if (va == 0x458140 || va == 0x458280) {
        setup_queue(va, i);
    } else if (va == 0x48A6A0) {
        fill(STACK + 4, 3);
        fill(OHB_LIGHT, 3);
        MEM32(STACK - 20u) = ~MEM32(OHB_LIGHT + 8u);
        MEM32(0x51138C) = (i % 2) ? rnd() & 65535u : rnd();
    } else if (va == 0x457AE0 || va == 0x458500) {
        setup_command(va, i);
        setup_corners(i);
    } else if (va == 0x40F7B0 || va == 0x4597D0) {
        setup_command(va, i);
    } else if (va == 0x40F8E0 || va == 0x48A310) {
        int count = (int)(i % 34) - 1;
        MEM32(OHB_POLY_COUNT) = (uint32_t)count;
        texture_setup(i);
        fill(OHB_POLY_DATA, 32 * 9);
    } else if (va == 0x4580F0) {
        ARG(0) = INPUT + 80;
        ARG(1) = INPUT + 84;
        MEM32(INPUT + 80) = INPUT;
        MEM32(INPUT + 84) = INPUT + 32;
        if (!(i % 4)) MEM32(INPUT + 44) = MEM32(INPUT + 12);
    } else if (va >= 0x40F370 && va <= 0x40F650) {
        unsigned plane = va == 0x40F370 ? 0 : va == 0x40F460 ? 1 : va == 0x40F560 ? 2 : 3;
        GuestBuffer src = polygon_buffers[plane], dst = polygon_buffers[plane + 1];
        int count = (int)(i % 22) - 1;
        MEM32(src.count) = (uint32_t)count;
        MEM32(dst.count) = rnd() % 3;
        for (int k = 0; k < count; ++k) {
            uint32_t v = src.data + k * 36u;
            fill(v, 9);
            if ((i + k) % 4 == 0) {
                uint32_t z = MEM32(v+8);
                MEM32(v + (plane < 2 ? 0u : 4u)) = (plane & 1) ? 0u - z : z;
            }
        }
    } else if (va == 0x40F750) {
        int count = (int)(i % 34) - 1;
        MEM32(OHB_POLY_COUNT) = (uint32_t)count;
        for (int k = 0; k < count; ++k) {
            uint32_t v = OHB_POLY_DATA + k * 36u;
            fill(v, 9);
            if ((i + k) % 7 == 0) MEM32(v+8) = 0;
        }
    } else if (i % 3) {
        unsigned axis = va >= 0x40F0D0 ? 4u : 0u;
        unsigned positive = va == 0x40EE30 || va == 0x40F0D0;
        uint32_t z = (rnd() & 0xffffff) + 1;
        MEM32(INPUT + 8) = z;
        MEM32(INPUT + axis) = rnd() % z;
        z = (rnd() & 0xffffff) + 1;
        MEM32(INPUT + 44) = z;
        if (i % 3 == 1) z += rnd() & 0xffffff;
        MEM32(INPUT + 36 + axis) = positive ? z : 0u - z;
    }
}

typedef struct {
    uint32_t regs[13], dest[11];
    uint32_t globals[7], args[7], operands[8];
    uint32_t indices[32], pool[32 * 9];
    uint32_t queue[(OHB_INDICES-OHB_QUEUE_COUNT)/4], light[3], base;
    uint32_t edges[(OHB_EDGE_COUNT + 4 - OHB_EDGES)/4], event_count, events[EVENT_WORDS];
    uint32_t scratch[(END - SCRATCH)/4];
} State;

static void read_state(State *s, uint32_t va) {
    uint32_t regs[] = {g_eax,g_ebx,g_ecx,g_edx,g_esi,g_edi,g_ebp,g_esp,
                       g_flag_k,g_flag_a,g_flag_b,g_flag_cf,g_cur_func};
    memcpy(s->regs, regs, sizeof regs);
    memcpy(s->dest, (const void *)ADDR(OUTPUT-4), sizeof s->dest);
    s->globals[0] = MEM32(0x50C440);
    s->globals[1] = MEM32(0x59D10C);
    s->globals[2] = MEM32(0x667100);
    s->globals[3] = MEM32(0x6670FC);
    s->globals[4] = MEM32(0x59D100);
    s->globals[5] = MEM32(0x5B3A18);
    s->globals[6] = MEM32(0x6670F4);
    if (va == 0x48A6A0)
        memcpy(s->operands, (const void *)ADDR(STACK - 32u), 32);
    if (va == 0x437F90)
        memcpy(s->operands, (const void *)ADDR(STACK - 24u), 24);
    /* Last sorted draw's saved EBP, EDI, ESI and EBX. */
    if (va == 0x458280 && MEM32(0x50C43C) && !MEM32(OHB_SHADOW) && MEM32(OHB_QUEUE_COUNT))
        memcpy(s->operands, (const void *)ADDR(STACK - 56u), 16);
    memcpy(s->indices, (const void *)ADDR(OHB_INDICES), sizeof s->indices);
    memcpy(s->pool, (const void *)ADDR(OHB_POOL_BASE), sizeof s->pool);
    memcpy(s->queue, (const void *)ADDR(OHB_QUEUE_COUNT), sizeof s->queue);
    memcpy(s->light, (const void *)ADDR(OHB_LIGHT), sizeof s->light);
    s->base = MEM32(OHB_BASE_INDEX);
    memcpy(s->edges, (const void *)ADDR(OHB_EDGES), sizeof s->edges);
    s->event_count = used;
    memcpy(s->events, events, sizeof events);
    memcpy(s->args, scan, sizeof scan);
    memcpy(s->scratch, (const void *)ADDR(SCRATCH), sizeof s->scratch);
}

/* Feed the same command to the host-independent API. The generated
 * reference stops at the scan boundary, before screen projection. */
static int compare_prepared(const State *expected, unsigned i) {
    prepare(0x4597D0u, i, 0);
    unsigned count = MEM32(INPUT + 4u);
    if (ohb_signed32(count) < 0) return 0; /* invalid signed guest count */
    OhbVertex pool[20];
    uint32_t indices[OHB_GATHER_SLOTS];
    OhbClipWorkspace work;
    memcpy(pool, (const void *)ADDR(OHB_POOL_BASE), sizeof pool);
    memcpy(indices, (const void *)ADDR(INPUT+24u), count * sizeof *indices);
    for (unsigned p = 0; p < 4; ++p)
        memcpy(work.side[p], (const void *)ADDR(polygon_buffers[p+1].data), sizeof work.side[p]);
    OhbIndexedFace face = {
        {guest_vec(INPUT+8u), ohb_signed32(MEM32(INPUT+20u))}, indices, count
    };
    OhbTextureMapping mapping = {
        MEM32(0x5D29E0), ohb_signed32(MEM32(0x5B37E8)), ohb_signed32(MEM32(0x5B3A0C))
    };
    int n = ohb_prepare_textured(&work, pool, 20, &face, guest_vec(0x5B37D8), mapping);
    unsigned submitted = expected->args[0] ? expected->args[2] : 0;
    const uint32_t *output = expected->scratch + (OHB_POLY_DATA - SCRATCH) / 4;
    if (n < 0 || (unsigned)n != submitted ||
        memcmp(work.side[OHB_BOTTOM], output, submitted * sizeof *pool)) {
        fprintf(stderr, "portable case %u: expected %u vertices, got %d\n", i, submitted, n);
        return 1;
    }
    return 0;
}

/* The coordinated Hor+ hook at 1492067 deliberately has a shorter
 * stack frame than the ordinary generated routine. Test it separately. */
static int wide_submit(void) {
    prepare(0x437F90u, 4, 0);
    MEM32(0x500224) = 1;
    for (unsigned i = 0; i < 3; ++i)
        MEM32(OHB_POLY_DATA + i * OHB_VERTEX_SIZE + 24u) = OHB_WIDE_SX_BIAS + i - 1u;
    wide = 1;
    __real_sub_00437F90();
    wide = 0;
    return g_esp != STACK + 4u || used != 4 || events[0] != OHB_POLY_DATA ||
           events[1] != 3 || events[2] != MEM32(0x667100u) || events[3] != STACK - 32u ||
           MEM32(STACK - 16u) != RECOMP_RETADDR || MEM32(OHB_POLY_DATA + 24u) != UINT32_MAX;
}

int main(void) {
    g_mem_base = (ptrdiff_t)(uintptr_t)memory;
    /* Synthetic switch for the lifted fixup. The four targets are at
     * 0x48A448 and the 113 selectors start at 0x48A45C. */
    static const uint32_t labels[] = {0x48A342,0x48A387,0x48A3CC,0x48A40D,0x48A442};
    memcpy((void *)ADDR(0x48A448), labels, sizeof labels);
    static const uint32_t modes[] = {0x43805C,0x43809B,0x4380AE,0x43812A,0x438173};
    memcpy((void *)ADDR(0x438398), modes, sizeof modes);
    memset((void *)ADDR(0x48A45C), 4, 113);
    for (unsigned i = 0; i < 4; ++i)
        MEM8(0x48A45C + (16u << i) - 16u) = (uint8_t)i;
    for (unsigned j = 0; j < sizeof entries / sizeof entries[0]; ++j) {
        const Entry *entry = &entries[j];
        for (unsigned i = 0; i < TESTS; ++i) {
            State expected = {0}, got = {0};
            prepare(entry->va, i, entry->software);
            reference = 1;
            entry->lifted();
            read_state(&expected, entry->va);
            if (entry->va == 0x4597D0 && compare_prepared(&expected, i)) return 1;
            prepare(entry->va, i, entry->software);
            reference = 0;
            entry->native();
            read_state(&got, entry->va);
            if (memcmp(&expected, &got, sizeof got)) {
                fprintf(stderr, "%s case %u differs\n", entry->name, i);
                unsigned shown = 0;
                for (unsigned k = 0; k < sizeof got && shown < 10; k += 4) {
                    uint32_t a, b;
                    memcpy(&a, (char *)&expected + k, 4);
                    memcpy(&b, (char *)&got + k, 4);
                    if (a != b) {
                        ++shown;
                        fprintf(stderr, "word %u: %08x vs %08x\n", k/4, a, b);
                    }
                }
                return 1;
            }
        }
        printf("%s: %u matching cases\n", entry->name, TESTS);
    }
    if (wide_submit()) {
        fprintf(stderr, "Hor+ submission frame differs\n");
        return 1;
    }
    return 0;
}
