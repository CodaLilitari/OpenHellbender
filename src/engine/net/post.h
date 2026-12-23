/*
 * post.h - letters between two machines, over packets of which some get lost,
 * come twice or out of order: each letter arrives once, and in its order. It
 * knows nothing of what is in them, nor of how a packet gets there.
 */
#ifndef OHB_POST_H
#define OHB_POST_H

#include "wire.h"

enum { OHB_LETTERS = 64, OHB_LETTER = 960 };             /* as many are under way at once; and the bytes of one, at most */
typedef struct { uint32_t number; int32_t size; int64_t sent; int tries; uint8_t bytes[OHB_LETTER]; } OhbLetter;
typedef struct {
    OhbLetter out[OHB_LETTERS], in[OHB_LETTERS];         /* by their numbers; size 0: there is none */
    uint32_t  first, next;                               /* of those that he has not said yet he has; and the next one's number */
    uint32_t  wanted;                                    /* the next one of his */
    int64_t   wait;                                      /* before one goes again, in microseconds */
    int       owes;                                      /* he has not been told yet what is here */
} OhbPost;

void ohb_post_begin(OhbPost *p);
int  ohb_post_room(const OhbPost *p);                    /* for so many more letters */
int  ohb_post_send(OhbPost *p, const uint8_t *bytes, int size);   /* 0 when there is no room */
/* What goes with a packet: what has come here, and as many letters as there is room for. How many those were. */
int  ohb_post_put(OhbPost *p, OhbWriter *w, int64_t now);
int  ohb_post_due(const OhbPost *p, int64_t now);        /* so many letters are to go now, for the first time or again */
void ohb_post_get(OhbPost *p, OhbReader *r);
/* The next letter, or NULL; it is there until the next call. */
const uint8_t *ohb_post_next(OhbPost *p, int *size);

#endif
