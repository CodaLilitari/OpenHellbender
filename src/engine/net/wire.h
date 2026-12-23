/*
 * wire.h - numbers as bytes, the lowest first, and back. Neither writes nor
 * reads past an end: from there on it is bad, and everything read is 0.
 */
#ifndef OHB_WIRE_H
#define OHB_WIRE_H

#include <stdint.h>
#include <string.h>

typedef struct { uint8_t *at, *end; int bad; } OhbWriter;
typedef struct { const uint8_t *at, *end; int bad; } OhbReader;

static inline void ohb_put_bytes(OhbWriter *w, const void *bytes, size_t size) {
    if (w->bad || size > (size_t)(w->end - w->at)) { w->bad = 1; return; }
    if (size) memcpy(w->at, bytes, size);
    w->at += size;
}
static inline void ohb_put(OhbWriter *w, uint32_t v, int bytes) {
    uint8_t b[4];
    for (int i = 0; i < bytes; i++) b[i] = (uint8_t)(v >> 8 * i);
    ohb_put_bytes(w, b, (size_t)bytes);
}
static inline void ohb_put_some(OhbWriter *w, uint32_t v) {   /* small ones in few bytes: seven bits in each */
    uint8_t b[5];
    int n = 0;
    do b[n++] = (uint8_t)((v & 127) | (v > 127 ? 128 : 0)), v >>= 7; while (v);
    ohb_put_bytes(w, b, (size_t)n);
}
static inline void ohb_put_near(OhbWriter *w, int32_t v) { ohb_put_some(w, (uint32_t)v << 1 ^ (uint32_t)(v >> 31)); }   /* near 0, on either side */
static inline void ohb_put_text(OhbWriter *w, const char *text) {
    const size_t n = strlen(text) < 255 ? strlen(text) : 255;
    ohb_put(w, (uint32_t)n, 1), ohb_put_bytes(w, text, n);
}

static inline void ohb_get_bytes(OhbReader *r, void *bytes, size_t size) {
    if (r->bad || size > (size_t)(r->end - r->at)) { r->bad = 1, memset(bytes, 0, size); return; }
    if (size) memcpy(bytes, r->at, size);
    r->at += size;
}
static inline uint32_t ohb_get(OhbReader *r, int bytes) {
    uint8_t b[4] = { 0 };
    uint32_t v = 0;
    ohb_get_bytes(r, b, (size_t)bytes);
    for (int i = 0; i < bytes; i++) v |= (uint32_t)b[i] << 8 * i;
    return v;
}
static inline uint32_t ohb_get_some(OhbReader *r) {
    uint32_t v = 0;
    for (int i = 0; i < 5; i++) {
        const uint32_t b = ohb_get(r, 1);
        v |= (b & 127) << 7 * i;
        if (!(b & 128)) return r->bad ? 0 : v;
    }
    r->bad = 1;
    return 0;
}
static inline int32_t ohb_get_near(OhbReader *r) { const uint32_t v = ohb_get_some(r); return (int32_t)(v >> 1 ^ (0u - (v & 1))); }
/* A name or a line: what has no picture in the letters that we have, comes as a blank. */
static inline void ohb_get_text(OhbReader *r, char *text, size_t room) {
    char all[256];
    const size_t n = ohb_get(r, 1);
    ohb_get_bytes(r, all, n);
    const size_t takes = r->bad ? 0 : n < room - 1 ? n : room - 1;
    for (size_t i = 0; i < takes; i++) text[i] = (unsigned char)all[i] < ' ' || all[i] == 127 ? ' ' : all[i];
    memset(text + takes, 0, room - takes);
}

#endif
