/*
 * angle.h - the game's angles: 65536 to a turn, their sines from a table of 257
 * (0x429E30 makes it, 0x66F320 and 0x66F730) and between its steps in a
 * straight line.
 */
#ifndef OHB_ANGLE_H
#define OHB_ANGLE_H

#include "projection.h"

OhbSinCos ohb_angle(uint32_t angle);                     /* the low 16 bits count */

/* The axes of something turned so, as rows: right, up, ahead (0x429F00
 * without its aspect and zoom). Heading 0 looks along z, a quarter turn along
 * x; a pitch above 0 is nose down. */
OhbMatrix ohb_axes(uint32_t pitch, uint32_t bank, uint32_t heading);

/* A place, 16.16, and the way something there is turned: its axes, each 1 long. */
typedef struct { int32_t at[3]; float right[3], up[3], ahead[3]; } OhbFrame;
OhbFrame ohb_frame(const int32_t at[3], uint32_t pitch, uint32_t bank, uint32_t heading);

#endif
