/*
 * cinema.h - the two scenes in which nobody has the stick. Before a mission the
 * eye comes down on the ship, turning, from half the clouds' height above the
 * ground (0x45A740). When he has got to the jump zone it goes twice round the
 * ship as that climbs into space, stays behind, and sees it leap (0x45A2A0).
 */
#ifndef OHB_CINEMA_H
#define OHB_CINEMA_H

#include "flight.h"

typedef enum { OHB_NO_CINEMA, OHB_ARRIVES, OHB_LEAVES } OhbCinemaKind;
typedef struct { int32_t at[3], down, heading; } OhbLook; /* an eye: where it is, how far down it looks, and which way; 65536 a turn */
typedef struct {
    OhbCinemaKind kind;                                  /* none: it is over, or there is none here */
    int32_t clock;                                       /* 0x10000 for four seconds, and for a turn round the ship */
    OhbLook eye, last;                                   /* now, and a step ago; round the ship at is the ship's place */
    int     banged, leapt;                               /* what is to happen once has happened */
} OhbCinema;

/* 0 where there is nothing of it to see: in a cave, or already down there. The flight's view is another one from then on. */
int      ohb_cinema_begin(OhbCinema *c, OhbFlight *f, OhbCinemaKind kind);
/* The world goes on, and when he leaves the battle and the ship as well. 0 when it is over. */
int      ohb_cinema_step(OhbCinema *c, OhbFlight *f, int32_t seconds);
OhbFrame ohb_cinema_eye(const OhbCinema *c, float part); /* so much of the way from the last step to this one */

#endif
