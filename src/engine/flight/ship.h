/*
 * ship.h - how the player's ship flies: the original's 0x463AA0, to the last
 * bit, and the ramps of its turn keys (0x4649F0).
 *
 * Six rates: the speeds along the ship's own axes and how fast it turns about
 * them. A step halves them all, then adds what the controls ask for, so they
 * come to twice that, 16 units a second and 103 degrees a second at the most,
 * and sooner the shorter the steps are. The ship's attitude is a matrix of
 * doubles that small turns are multiplied onto; its angles, 65536 a turn, are
 * read back out of it.
 */
#ifndef OHB_SHIP_H
#define OHB_SHIP_H

#include <stdint.h>

enum { OHB_FULL = 0x10000 };                             /* 1 in 16.16: a control's whole way */

typedef enum { OHB_SHIP_LEFT, OHB_SHIP_RIGHT, OHB_SHIP_DOWN, OHB_SHIP_UP, OHB_SHIP_ROLL_LEFT, OHB_SHIP_ROLL_RIGHT, OHB_TURN_KEYS } OhbTurnKey;

typedef struct {
    int32_t held[OHB_TURN_KEYS];                         /* how far each turn key has come, 0 to OHB_FULL */
    int32_t turn, nose_up, roll;                         /* a stick's or a mouse's, -OHB_FULL to OHB_FULL, on top of the keys: right, up, right */
    int     faster, slower;                              /* the throttle's keys */
    int     level;                                       /* it levels itself when it is let alone ([Control] autoLevel) */
    int     boost;                                       /* 1, or 3 and 9 with the turbo: times full throttle, whatever it is set to */
} OhbControls;

typedef struct {
    int32_t at[3];                                       /* 16.16 */
    int32_t angle[3];                                    /* pitch (above 0: nose down), bank (above 0: to the left), heading */
    int32_t axis[3][3];                                  /* x, y and z of its right, up and ahead: axis[x][right] ... 16.16 */
    int32_t speed[3];                                    /* along them, in units a second, 16.16 */
    int32_t rate[3];                                     /* pitch, bank and heading in a second */
    int32_t velocity[3];                                 /* in the world, in a second */
    int32_t throttle;                                    /* 0 to OHB_FULL */
    double  attitude[9];                                 /* the axes again: attitude[3 * x + right] ... */
} OhbShip;

/* A ship at rest there, turned so. */
void ohb_ship_place(OhbShip *s, const int32_t at[3], const int32_t angle[3]);
/* A turn key's way after so long: there in half a second, back in a quarter. */
int32_t ohb_key_way(int32_t way, int down, int32_t seconds);
/* What the controls ask of the turning, the nose (down) and the roll (right) in a step. */
void ohb_controls_ask(const OhbControls *c, int32_t *turn, int32_t *down, int32_t *roll);
/* A step of at most a quarter of a second, 16.16. */
void ohb_ship_step(OhbShip *s, const OhbControls *c, int32_t seconds);

/* The attitude's matrix of three angles; two after another; and its angles. */
void ohb_attitude(double out[9], int32_t pitch, int32_t bank, int32_t heading);
void ohb_attitude_turn(double out[9], const double a[9], const double b[9]);
void ohb_attitude_angles(int32_t angle[3], const double m[9]);
/* The 16.16 axes of three angles (0x4637F0). */
void ohb_ship_axes(int32_t axis[3][3], const int32_t angle[3]);

#endif
