/*
 * test_quake_live.c - the engine's quakes against the original's, in the
 * running game (HELLBENDER_TEST_QUAKES, tools/test_quakes.py). As a level
 * begins, both move its ground, caves and boxes for 1,500 steps of different
 * lengths, from the same memory, with the same shots, objectives and places of
 * the ship, chosen at random; after each step the map, the quakes and the sounds
 * that they have begun must be the same. Then the game's memory is put back, and
 * it goes on as if nothing had been.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/replace/quakes_guest.h"

enum { STEPS = 1500, FROM = 0x4EB000, TO = 0x878360, SOUNDS = 0x655240, SOUND_SIZE = 96 };
static const struct { uint32_t at, size; } k_look[] = {  /* the ground, the boxes, the caves, their boxes, the quakes, the 32 sounds */
    { 0x73BCC0, 6 * 16384 }, { 0x675FA0, 18 * 16384 }, { 0x6BDFB0, 12 * 16384 }, { 0x6EDFC0, 18 * 16384 }, { GROUND_AT, GROUNDS + 4 - GROUND_AT },
    { SOUNDS, 32 * SOUND_SIZE }
};
/* A dword of these. Where a sound was loaded to is another place each time: its number in the game's list instead. */
static uint32_t look(uint32_t a) {
    const uint32_t v = MEM32(a), part = a < SOUNDS || a >= SOUNDS + 32 * SOUND_SIZE ? 1 : (a - SOUNDS) % SOUND_SIZE;
    for (uint32_t i = 0; !part && v && i < 256; i++) if (MEM32(0x674D9Cu + 36u * i) == v) return i + 1;
    return v;
}
enum { LOOKS = sizeof k_look / sizeof *k_look };
static struct { unsigned levels, quakes, steps, shots, moved, bad; } g_n;

void __real_sub_004122A0(void);

static uint64_t g_seed;
static uint32_t rnd(void) {
    g_seed ^= g_seed << 13, g_seed ^= g_seed >> 7, g_seed ^= g_seed << 17;
    return (uint32_t)(g_seed >> 16);
}
static uint64_t digest(void) {
    uint64_t h = 14695981039346656037ull;
    for (int i = 0; i < LOOKS; i++) for (uint32_t k = 0; k < k_look[i].size; k += 4)
        h = (h ^ look(k_look[i].at + k)) * 1099511628211ull;
    return h;
}

/* A box that breaks in the caves leaves nothing with ours, and a lid with the original's (quakes.h, breaks). Here it is taken off. */
static void mend(void) {
    for (uint32_t i = 0; i < MEM32(BOXES); i++) {
        const uint32_t p = (uint32_t)BOX_AT + (uint32_t)BOX_SIZE * i, at = 0x6EDFC0u + 18u * ((MEM32(p + 0x10) & 127) * 128 + (MEM32(p + 0xC) & 127));
        if (MEM32(p + 0xB4) & 2 && !MEM8(p) && MEM8(p + 0x14) != 1 && !MEM32(at)) MEM16(at) = MEM16(at + 2) = (uint16_t)OHB_NO_CAVE_BOX;
    }
}
/* A quake, and a place in it. */
static uint32_t some_quake(int32_t at[3], int *box) {
    const uint32_t grounds = MEM32(GROUNDS), boxes = MEM32(BOXES), n = rnd() % (grounds + boxes);
    *box = n >= grounds;
    const uint32_t p = *box ? (uint32_t)BOX_AT + (uint32_t)BOX_SIZE * (n - grounds) : (uint32_t)GROUND_AT + (uint32_t)GROUND_SIZE * n;
    const uint32_t x = MEM32(p + 0xC), z = MEM32(p + 0x10);
    at[0] = (int32_t)((x & 127) << 19 | rnd() % 0x80000), at[2] = (int32_t)((z & 127) << 19 | rnd() % 0x80000);
    if (*box) {
        const int32_t top = (int32_t)MEM32(p + 0x44), bottom = (int32_t)MEM32(p + 0x48);
        at[1] = (bottom + (int32_t)(rnd() % (uint32_t)(top - bottom + 1 > 0 ? top - bottom + 1 : 1)) + (rnd() % 8 ? 0 : 600)) * 256;
    } else at[1] = MEM32(p + 0x1C) == 1 ? (int32_t)(rnd() % 0x400000) : -(int32_t)(rnd() % 0x800000);
    return p;
}
static void call(void (*what)(void), const uint32_t *argument, int n) {
    const uint32_t esp = g_esp;
    for (int i = n; i--; ) quake_push(argument[i]);
    quake_push(0);
    what();
    g_esp = esp;
}
static void step(int ours, int i) {
    static const int32_t lengths[] = { 0x10000 / 60, 0x10000 / 60, 0x10000 / 30, 0x10000 / 18, 0x10000 / 7, 0x4000, 0 };
    int32_t at[3];
    int box;
    if (i % 100 == 0) {                                  /* the ship is somewhere else now */
        some_quake(at, &box);
        for (uint32_t a = 0; a < 3; a++) MEM32(0x5B3830u + 4u * a) = (uint32_t)at[a];
    }
    if (rnd() % 6 == 0) {
        const uint32_t p = some_quake(at, &box), whom = MEM32(p + (box ? 0x18 : 0x20)), weapon = rnd() % 3 ? whom : rnd() % 24;
        const uint32_t shot[4] = { (uint32_t)at[2], (uint32_t)at[0], (uint32_t)at[1], weapon };
        call(ours ? sub_00410B80 : sub_00410B80_lifted, shot, 4);
        if (!ours) mend();
        g_n.shots += (unsigned)ours;
        if (rnd() % 4 == 0) call(ours ? sub_00410C60 : sub_00410C60_lifted, &whom, 1);
    }
    MEM32(0x59D14Cu) = (uint32_t)lengths[rnd() % (sizeof lengths / sizeof *lengths)];
    call(ours ? __real_sub_004122A0 : sub_004122A0_lifted, NULL, 0);
}
static void fly(int ours, uint64_t seed, int steps, uint64_t *after) {
    g_seed = seed;
    for (int i = 0; i < steps; i++) { step(ours, i); if (after) after[i] = digest(); }
}

/* What of all that is not the same now: at which place, and how it was. */
static void say(const uint32_t *theirs) {
    int n = 0;
    for (int i = 0; i < LOOKS; i++) for (uint32_t a = k_look[i].at; a < k_look[i].at + k_look[i].size; a += 4, theirs++) {
        const uint32_t is = look(a);
        if (is == *theirs || n++ >= 12) continue;
        const int box = a >= (uint32_t)BOX_AT, quake = i == 4;
        const uint32_t from = (uint32_t)(box ? BOX_AT : GROUND_AT), size = (uint32_t)(box ? BOX_SIZE : GROUND_SIZE);
        fprintf(stderr, "    %06X: %08X, the original %08X", a, is, *theirs);
        if (quake) fprintf(stderr, "  (%s %u, +%X)", box ? "box" : "ground", (a - from) / size, (a - from) % size);
        fputc('\n', stderr);
    }
}

static void compare(uint64_t seed) {
    static uint64_t theirs[STEPS], ours[STEPS];
    void *was = malloc(TO - FROM);
    if (!was) return;
    call(sub_004AE090, NULL, 0);                         /* the C library's data for this thread, on the heap: its random numbers' seed, for an explosion's sound */
    const uint32_t random_at = g_eax + 0x14u, random = MEM32(random_at);
    #define BACK() (memcpy((void *)ADDR(FROM), was, TO - FROM), MEM32(random_at) = random)
    memcpy(was, (const void *)ADDR(FROM), TO - FROM);
    const uint64_t first = digest();
    fly(0, seed, STEPS, theirs), BACK(), fly(1, seed, STEPS, ours), BACK();
    int k = 0;
    while (k < STEPS && theirs[k] == ours[k]) k++;
    for (int i = 0; i < STEPS; i++) g_n.moved += theirs[i] != (i ? theirs[i - 1] : first);
    g_n.levels++, g_n.steps += STEPS, g_n.quakes += MEM32(GROUNDS) + MEM32(BOXES);
    if (k < STEPS) {
        uint32_t *all = (uint32_t *)malloc(TO - FROM), *next = all;
        g_n.bad++;
        fly(0, seed, k + 1, NULL);
        for (int i = 0; i < LOOKS && all; i++) for (uint32_t a = 0; a < k_look[i].size; a += 4) *next++ = look(k_look[i].at + a);
        BACK(), fly(1, seed, k + 1, NULL);
        fprintf(stderr, "[probe] different after step %d:\n", k);
        if (all) say(all);
        free(all), BACK();
    }
    free(was);
}

void __wrap_sub_004122A0(void) {
    static uint32_t level;
    static int busy;
    const uint32_t is = MEM32(0x666CDCu) ^ MEM32(0x666CE0u) * 3u ^ MEM32(0x666CE4u) * 7u;   /* its heights' file */
    if (is != level && !busy && MEM32(GROUNDS) + MEM32(BOXES)) {
        level = is, busy = 1;
        for (uint64_t seed = 1; seed <= 3; seed++) compare(seed * 88172645463325252ull);
        busy = 0;
        fprintf(stderr, "[probe] %u levels three times, %u quakes, %u steps in %u of which something moved, %u shots, %u BAD\n", g_n.levels / 3, g_n.quakes / 3,
                g_n.steps, g_n.moved, g_n.shots, g_n.bad);
    }
    __real_sub_004122A0();
}
