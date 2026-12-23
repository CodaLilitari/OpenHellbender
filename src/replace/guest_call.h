/* Calls of the original's functions from a replacement: cdecl, on the guest's
 * stack, which is put back afterwards. */
#ifndef OHB_GUEST_CALL_H
#define OHB_GUEST_CALL_H

#include <stdint.h>
#include <string.h>
#include "replace.h"

/* The guest's address of something in its memory. */
static inline uint32_t guest_va(const void *p) { return p ? (uint32_t)((uintptr_t)p - (uintptr_t)ADDR(0u)) : 0u; }
/* So many bytes on the guest's stack, for as long as the caller likes; g_esp has to be put back by him. */
static inline uint32_t guest_put(const void *p, uint32_t size) {
    g_esp -= (size + 3u) & ~3u;
    memcpy((void *)ADDR(g_esp), p, size);
    return g_esp;
}
static inline uint32_t guest_call(void (*function)(void), int n, const uint32_t *argument) {
    const uint32_t esp = g_esp;
    while (n--) g_esp -= 4u, MEM32(g_esp) = argument[n];
    g_esp -= 4u, MEM32(g_esp) = 0;
    function();
    g_esp = esp;
    return g_eax;
}
#define GUEST(function, ...) guest_call(function, (int)(sizeof((uint32_t[]){ __VA_ARGS__ }) / 4), (uint32_t[]){ __VA_ARGS__ })

#endif
