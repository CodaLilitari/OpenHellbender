/*
 * hel.h - DATA\*.HEL, the flights that the original has saved: where everything
 * is in such a file.
 *
 * After a head it is the original's memory as it was: the lists and the numbers
 * that its 0x41E420 names, one after the other, and the heights of the ground
 * and the caves. 0x41EA80 writes it, and 0x41E9E0 reads it into a mission that
 * has just begun. What is in it is for flight/original.h.
 */
#ifndef OHB_HEL_H
#define OHB_HEL_H

#include <stddef.h>
#include <stdint.h>

enum { OHB_HEL_HEAD = 112, OHB_HEL_HEIGHTS = 1244312, OHB_HEL_SIZE = 1342616 };   /* bytes; the heights begin there, and all of the files are as long */
typedef struct {
    char    pilot[20], callsign[20], voice[40];          /* the player's names, and the file with E.V.E.'s sentences */
    int32_t mission;                                     /* 0 to 22, as they are in the campaign */
    int32_t place, part;                                 /* from 1: which world that is, and which of its missions */
} OhbHel;

/* 0 when it is not the head of one. */
int    ohb_hel_read(OhbHel *out, const uint8_t head[OHB_HEL_HEAD]);
/* Where that many bytes of the original's memory, from that address on, are in the file; or 0: it does not save them. Not in it are, among
 * others, how fast the ship was, when its next shot was due, and the mines that others had laid. */
size_t ohb_hel_at(uint32_t address, size_t size);
/* What there is, in the file's order: from which address on, and how many bytes; 0 past the last. */
size_t ohb_hel_part(int part, uint32_t *address);

#endif
