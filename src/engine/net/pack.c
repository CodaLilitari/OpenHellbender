/* pack.c - see pack.h */
#include "pack.h"
#include "wire.h"

/*
 * One after the other: a byte with how many bytes come as they are (its high
 * four bits) and how many more than LEAST are the same as before (the low
 * ones), 15 in either for 15 and as many more as the next number says; those
 * bytes; and how far back the same ones are, 0 at the end.
 */
enum { LEAST = 4, BITS = 14 };

static void a_part(OhbWriter *w, const uint8_t *plain, size_t many, size_t same, size_t back) {
    const size_t more = same ? same - LEAST : 0;
    ohb_put(w, (uint32_t)((many < 15 ? many : 15) << 4 | (more < 15 ? more : 15)), 1);
    if (many >= 15) ohb_put_some(w, (uint32_t)(many - 15));
    if (more >= 15) ohb_put_some(w, (uint32_t)(more - 15));
    ohb_put_bytes(w, plain, many), ohb_put_some(w, (uint32_t)back);
}
static uint32_t four(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }

size_t ohb_pack(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
    uint32_t seen[1 << BITS];                            /* where bytes like these were last, and 1 */
    OhbWriter w = { out, out + room, 0 };
    size_t at = 0, from = 0;
    memset(seen, 0, sizeof seen);
    while (at + LEAST <= size) {
        const uint32_t now = four(in + at), place = now * 2654435761u >> (32 - BITS);
        const size_t was = seen[place];
        seen[place] = (uint32_t)at + 1;
        if (!was || four(in + was - 1) != now) { at++; continue; }
        size_t same = LEAST;
        while (at + same < size && in[was - 1 + same] == in[at + same]) same++;
        a_part(&w, in + from, at - from, same, at - (was - 1));
        at += same, from = at;
    }
    a_part(&w, in + from, size - from, 0, 0);
    return w.bad ? 0 : (size_t)(w.at - out);
}
size_t ohb_unpack(const uint8_t *in, size_t size, uint8_t *out, size_t room) {
    OhbReader r = { in, in + size, 0 };
    size_t at = 0;
    for (;;) {
        const uint32_t how = ohb_get(&r, 1);
        size_t many = how >> 4, same = how & 15;
        if (many == 15) many += ohb_get_some(&r);
        if (same == 15) same += ohb_get_some(&r);
        if (r.bad || many > room - at) return 0;
        ohb_get_bytes(&r, out + at, many), at += many;
        const size_t back = ohb_get_some(&r);
        if (r.bad) return 0;
        if (!back) return r.at == r.end ? at : 0;
        same += LEAST;
        if (back > at || same > room - at) return 0;
        for (size_t i = 0; i < same; i++, at++) out[at] = out[at - back];   /* they may overlap */
    }
}
