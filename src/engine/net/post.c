/* post.c - see post.h */
#include "post.h"

void ohb_post_begin(OhbPost *p) { memset(p, 0, sizeof *p), p->first = p->next = p->wanted = 1, p->wait = 100000; }
int ohb_post_room(const OhbPost *p) { return OHB_LETTERS - (int)(p->next - p->first); }
int ohb_post_send(OhbPost *p, const uint8_t *bytes, int size) {
    if (!ohb_post_room(p) || size < 1 || size > OHB_LETTER) return 0;
    OhbLetter *l = &p->out[p->next % OHB_LETTERS];
    l->number = p->next++, l->size = size, l->sent = 0, l->tries = 0;
    memcpy(l->bytes, bytes, (size_t)size);
    return 1;
}
static int is_due(const OhbPost *p, const OhbLetter *l, int64_t now) { return l->size && (!l->sent || now - l->sent >= p->wait * (l->tries > 4 ? 4 : l->tries)); }
int ohb_post_due(const OhbPost *p, int64_t now) {
    int due = 0;
    for (uint32_t n = p->first; n != p->next; n++) due += is_due(p, &p->out[n % OHB_LETTERS], now);
    return due;
}
int ohb_post_put(OhbPost *p, OhbWriter *w, int64_t now) {
    uint8_t *many = NULL;
    int letters = 0;
    uint64_t later = 0;                                  /* which have come after the one that is wanted */
    for (uint32_t i = 1; i < OHB_LETTERS; i++) if (p->in[(p->wanted + i) % OHB_LETTERS].size && p->in[(p->wanted + i) % OHB_LETTERS].number == p->wanted + i) later |= 1ull << i;
    ohb_put_some(w, p->wanted), ohb_put_some(w, (uint32_t)later), ohb_put_some(w, (uint32_t)(later >> 32));
    many = w->at, ohb_put(w, 0, 1), p->owes = 0;
    for (uint32_t n = p->first; n != p->next && letters < 255; n++) {
        OhbLetter *l = &p->out[n % OHB_LETTERS];
        if (!is_due(p, l, now)) continue;
        if (w->bad || (size_t)(w->end - w->at) < (size_t)l->size + 8) break;
        ohb_put_some(w, l->number), ohb_put_some(w, (uint32_t)l->size), ohb_put_bytes(w, l->bytes, (size_t)l->size);
        l->sent = now, l->tries++, letters++;
    }
    if (!w->bad) *many = (uint8_t)letters;
    return letters;
}
void ohb_post_get(OhbPost *p, OhbReader *r) {
    const uint32_t wants = ohb_get_some(r);
    uint64_t later = ohb_get_some(r);
    later |= (uint64_t)ohb_get_some(r) << 32;
    const int letters = (int)ohb_get(r, 1);
    if (r->bad || (wants - p->first > p->next - p->first && p->first - wants > 1u << 16)) { r->bad = 1; return; }   /* he cannot want what has not been sent */
    if (wants - p->first <= p->next - p->first) {        /* else others have overtaken this one, and it has nothing new to say of mine */
        for (; p->first != wants; p->first++) p->out[p->first % OHB_LETTERS].size = 0;
        for (uint32_t i = 1; i < OHB_LETTERS && wants + i - p->first < p->next - p->first; i++) if (later >> i & 1) p->out[(wants + i) % OHB_LETTERS].size = 0;
    }
    for (int i = 0; i < letters; i++) {
        const uint32_t number = ohb_get_some(r), size = ohb_get_some(r);
        if (r->bad || !size || size > OHB_LETTER || size > (size_t)(r->end - r->at)) { r->bad = 1; return; }
        p->owes = 1;
        OhbLetter *l = &p->in[number % OHB_LETTERS];
        if (number - p->wanted >= OHB_LETTERS || (l->size && l->number == number)) { r->at += size; continue; }   /* it has been here, or is too early */
        l->number = number, l->size = (int32_t)size, ohb_get_bytes(r, l->bytes, size);
    }
}
const uint8_t *ohb_post_next(OhbPost *p, int *size) {
    OhbLetter *l = &p->in[p->wanted % OHB_LETTERS];
    if (!l->size || l->number != p->wanted) return NULL;
    *size = l->size, l->size = 0, p->wanted++;
    return l->bytes;
}
