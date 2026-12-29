/*
 * keep.h - a flight as it is just now, in a row of bytes, and a flight that
 * goes on from there: what a saved game has of it.
 *
 * Only what has changed since the mission began is in it, so it needs the
 * level's files again. And it needs a program with the same records: each part
 * has its name and its size before it. The numbers in them are as the machine
 * has them, which is little endian wherever this runs.
 */
#ifndef OHB_KEEP_H
#define OHB_KEEP_H

#include "flight.h"

/* How many bytes they are; out may be NULL, and no more than room are written. */
size_t ohb_keep(const OhbFlight *f, uint8_t *out, size_t room);
/* The flight has just begun in the same level (ohb_flight_begin), and is then as far as that one was. 0 when these are not such bytes,
 * something is missing, or a number in them points at nothing that the level has: nothing can be done with the flight and its world then
 * but to end them. */
int    ohb_keep_back(OhbFlight *f, const uint8_t *bytes, size_t size);
/* Every number in it by which something is looked up points at something that is there: for a flight that comes out of a file. */
int    ohb_flight_sound(const OhbFlight *f);

#endif
