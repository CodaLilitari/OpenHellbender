/*
 * pack.h - bytes made fewer, by leaving out what has been there before (LZ77).
 * A flight's state (../flight/match.h) comes to a fifth or less of its size.
 */
#ifndef OHB_PACK_H
#define OHB_PACK_H

#include <stddef.h>
#include <stdint.h>

/* How many bytes it has become, or 0 when there is not enough room for them. ohb_pack_most is always enough. */
size_t ohb_pack(const uint8_t *in, size_t size, uint8_t *out, size_t room);
static inline size_t ohb_pack_most(size_t size) { return size + size / 64 + 32; }
/* ... and what they were; 0 when they are damaged, or there is not enough room. */
size_t ohb_unpack(const uint8_t *in, size_t size, uint8_t *out, size_t room);

#endif
