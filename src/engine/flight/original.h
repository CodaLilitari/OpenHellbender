/*
 * original.h - a flight that the original has saved (data/hel.h) goes on here.
 *
 * Our records are the original's to the byte (battle/battle.h), so most of what
 * is in such a file only has to find its place.
 */
#ifndef OHB_ORIGINAL_H
#define OHB_ORIGINAL_H

#include "flight.h"
#include "../data/hel.h"

typedef struct {
    OhbHel  head;
    int32_t difficulty;                                  /* 0 to 3 */
    OhbArms arms;                                        /* what he has. What he came into the mission with is not in it */
} OhbOriginal;

/* 0 when these are not such a file's bytes. */
int ohb_original_read(OhbOriginal *out, const uint8_t *from, size_t size);
/* The flight has just begun in that mission (ohb_flight_begin), and is then where the original's was. 0 when it is another mission's or something in
 * it points at nothing that the level has: nothing can be done with the flight and its world then but to end them. */
int ohb_original_back(OhbFlight *f, const uint8_t *from, size_t size);
/* The other way: this flight in place of the one that is in the file. It has to be the same mission's; what we do not keep stays as it is there. */
int ohb_original_put(const OhbFlight *f, uint8_t *in, size_t size);

#endif
