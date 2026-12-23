/* The original's quakes, 144 bytes each at 0x75B0E0 and 184 at 0x763D90, for
 * the engine's (src/engine/world/quakes.h): taken over before a call, and put
 * back after it. */
#ifndef OHB_QUAKES_GUEST_H
#define OHB_QUAKES_GUEST_H

#include <string.h>
#include "replace.h"
#include "../engine/world/quakes.h"

enum { QUAKES = 250, GROUND_AT = 0x75B0E0, GROUND_SIZE = 0x90, BOX_AT = 0x763D90, BOX_SIZE = 0xB8, GROUNDS = 0x76F140, BOXES = 0x763D80 };

typedef struct { OhbQuake ground[QUAKES], box[QUAKES]; OhbQuakes all; OhbEarth earth; } OhbGuestQuakes;

static inline int32_t quake_dword(uint32_t at) { return (int32_t)MEM32(at); }
static inline void quake_names(OhbQuake *q, uint32_t at) {
    for (uint32_t i = 0; i < OHB_QUAKE_SOUNDS; i++) memcpy(q->sound[i], (const void *)ADDR(at + 13u * i), 13), q->sound[i][13] = 0;
}
static inline void quakes_take(OhbGuestQuakes *g) {
    const int32_t grounds = quake_dword(GROUNDS), boxes = quake_dword(BOXES);
    g->all = (OhbQuakes){ g->ground, g->box, grounds < 0 ? 0 : grounds > QUAKES ? QUAKES : grounds, boxes < 0 ? 0 : boxes > QUAKES ? QUAKES : boxes };
    g->earth = (OhbEarth){ (OhbGround (*)[OHB_CELLS])ADDR(0x73BCC0u), (OhbBlock (*)[OHB_CELLS])ADDR(0x675FA0u),
                           (OhbCave (*)[OHB_CELLS])ADDR(0x6BDFB0u), (OhbBlock (*)[OHB_CELLS])ADDR(0x6EDFC0u) };
    for (int i = 0; i < g->all.grounds; i++) {
        const uint32_t p = (uint32_t)GROUND_AT + (uint32_t)GROUND_SIZE * (uint32_t)i, flags = MEM32(p + 0x8C);
        OhbQuake *q = &g->ground[i];
        memset(q, 0, sizeof *q);
        q->on = MEM8(p), q->high = (int16_t)MEM16(p + 2), q->low = (int16_t)MEM16(p + 4), q->state = (OhbQuakeState)MEM8(p + 6), q->number = quake_dword(p + 8);
        q->x = quake_dword(p + 0xC), q->z = quake_dword(p + 0x10), q->x1 = quake_dword(p + 0x14), q->z1 = quake_dword(p + 0x18), q->layer = quake_dword(p + 0x1C);
        for (uint32_t k = 0; k < 3; k++) q->whom[k] = quake_dword(p + 0x20 + 4 * k);
        q->wait = quake_dword(p + 0x2C), q->down_first = MEM8(p + 0x30);
        q->up = quake_dword(p + 0x34), q->top = quake_dword(p + 0x38), q->down = quake_dword(p + 0x3C), q->bottom = quake_dword(p + 0x40);
        q->since = quake_dword(p + 0x44), q->ways = MEM8(p + 0x48), q->often = (int8_t)MEM8(p + 0x49);
        q->at_once = flags & 1, q->both = flags >> 1 & 1, q->by = (OhbQuakeBy)(flags >> 2 & 15);
        quake_names(q, p + 0x4A);
    }
    for (int i = 0; i < g->all.boxes; i++) {
        const uint32_t p = (uint32_t)BOX_AT + (uint32_t)BOX_SIZE * (uint32_t)i, flags = MEM32(p + 0xB4);
        OhbQuake *q = &g->box[i];
        memset(q, 0, sizeof *q);
        q->on = MEM8(p), q->high = (int16_t)MEM16(p + 2), q->low = (int16_t)MEM16(p + 4), q->state = (OhbQuakeState)MEM8(p + 6), q->number = quake_dword(p + 8);
        q->x = q->x1 = quake_dword(p + 0xC), q->z = q->z1 = quake_dword(p + 0x10), q->layer = MEM8(p + 0x14);
        for (uint32_t k = 0; k < 3; k++) q->whom[k] = quake_dword(p + 0x18 + 4 * k);
        q->wait = quake_dword(p + 0x24), q->down_first = MEM8(p + 0x28);
        q->up = quake_dword(p + 0x2C), q->top = quake_dword(p + 0x30), q->down = quake_dword(p + 0x34), q->bottom = quake_dword(p + 0x38);
        q->since = quake_dword(p + 0x3C), q->ways = MEM8(p + 0x40), q->often = (int8_t)MEM8(p + 0x41);
        q->top_now = quake_dword(p + 0x44), q->bottom_now = quake_dword(p + 0x48);
        q->at_once = flags & 1, q->breaks = flags >> 1 & 1, q->both = flags >> 2 & 1, q->by = (OhbQuakeBy)(flags >> 3 & 15);
        q->is_switch = MEM8(p + 0x8D), q->watches = quake_dword(p + 0xB0);
        quake_names(q, p + 0x4C);
    }
}
static inline void quakes_put(const OhbGuestQuakes *g) {
    for (int i = 0; i < g->all.grounds; i++) {
        const uint32_t p = (uint32_t)GROUND_AT + (uint32_t)GROUND_SIZE * (uint32_t)i;
        const OhbQuake *q = &g->ground[i];
        MEM8(p) = (uint8_t)q->on, MEM8(p + 6) = (uint8_t)q->state, MEM32(p + 0x44) = (uint32_t)q->since, MEM8(p + 0x48) = q->ways;
    }
    for (int i = 0; i < g->all.boxes; i++) {
        const uint32_t p = (uint32_t)BOX_AT + (uint32_t)BOX_SIZE * (uint32_t)i;
        const OhbQuake *q = &g->box[i];
        MEM8(p) = (uint8_t)q->on, MEM8(p + 6) = (uint8_t)q->state, MEM32(p + 0x3C) = (uint32_t)q->since, MEM8(p + 0x40) = q->ways;
        MEM32(p + 0x44) = (uint32_t)q->top_now, MEM32(p + 0x48) = (uint32_t)q->bottom_now, MEM32(p + 0xB0) = (uint32_t)q->watches;
    }
}

/* Calls of the original's functions, with a place of theirs on the stack. */
static inline uint32_t quake_place(const int32_t at[3]) {
    g_esp -= 12u;
    memcpy((void *)ADDR(g_esp), at, 12);
    return g_esp;
}
#define QUAKE_PUSH(v) do { const uint32_t pushed = (uint32_t)(v); g_esp -= 4u; MEM32(g_esp) = pushed; } while (0)

/* 0x41F0B0(name, 4, place) */
static inline void quake_sound(void *who, const char *name, const int32_t at[3]) {
    const OhbGuestQuakes *g = (const OhbGuestQuakes *)who;
    const uint32_t esp = g_esp;
    const int box = name >= (const char *)g->box && name < (const char *)(g->box + QUAKES);
    const OhbQuake *first = box ? g->box : g->ground;
    const size_t i = (size_t)(name - (const char *)first) / sizeof *first, k = (size_t)(name - first[i].sound[0]) / sizeof first[i].sound[0];
    const uint32_t guest = (box ? (uint32_t)BOX_AT + 0x4Cu : (uint32_t)GROUND_AT + 0x4Au) + (uint32_t)i * (uint32_t)(box ? BOX_SIZE : GROUND_SIZE) + 13u * (uint32_t)k;
    const uint32_t place = quake_place(at);
    QUAKE_PUSH(place), QUAKE_PUSH(4), QUAKE_PUSH(guest), QUAKE_PUSH(0);
    sub_0041F0B0();
    g_esp = esp;
}
/* 0x412A50(quake, on) */
static inline void quake_face(void *who, OhbQuake *box, int on) {
    const uint32_t esp = g_esp;
    if (on < 0) return;
    QUAKE_PUSH(on), QUAKE_PUSH((uint32_t)BOX_AT + (uint32_t)BOX_SIZE * (uint32_t)(box - ((const OhbGuestQuakes *)who)->box)), QUAKE_PUSH(0);
    sub_00412A50();
    g_esp = esp;
}
/* 0x476F90(place, 0x10000, 0, 1) */
static inline void quake_burst(void *who, const int32_t at[3]) {
    const uint32_t esp = g_esp, place = quake_place(at);
    (void)who;
    QUAKE_PUSH(1), QUAKE_PUSH(0), QUAKE_PUSH(0x10000), QUAKE_PUSH(place), QUAKE_PUSH(0);
    sub_00476F90();
    g_esp = esp;
}
static inline OhbQuakeHost quake_host(OhbGuestQuakes *g) { return (OhbQuakeHost){ g, quake_sound, quake_face, quake_burst }; }

#endif
