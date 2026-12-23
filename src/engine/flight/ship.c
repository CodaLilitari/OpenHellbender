/* ship.c - see ship.h */
#include "ship.h"
#include "../math/angle.h"
#include "../math/fixed.h"
#include "../math/trig.h"

#include <math.h>
#include <string.h>

enum {
    TURN = 9362,                                         /* 1/7 of a turn in a second, from each of a control's steps */
    LEVEL = 3120,                                        /* the most that levelling does */
    INTO_BANK = 48000                                    /* 0.73: how much of a turn it banks with */
};

int32_t ohb_key_way(int32_t way, int down, int32_t seconds) {
    way += down ? seconds * 2 : -seconds * 4;
    return way < 0 ? 0 : way > OHB_FULL ? OHB_FULL : way;
}

/* ---- the attitude. The products and the order they are added up in are the
 * original's (0x4631F0, 0x4632F0), so that they round as its do. */
void ohb_attitude(double out[9], int32_t pitch, int32_t bank, int32_t heading) {
    const double step = 9.58737992401123e-05;            /* 2 pi / 65536, as near as the original has it (0x4EE988) */
    const double p = pitch * step, b = bank * step, h = heading * step;
    const double sp = ohb_fsin(p), cp = ohb_fcos(p), sb = ohb_fsin(b), cb = ohb_fcos(b), sh = ohb_fsin(h), ch = ohb_fcos(h);
    const double spsb = sb * sp, spcb = cb * sp;
    out[0] = cb * ch + spsb * sh, out[1] = spcb * sh - sb * ch, out[2] = sh * cp;
    out[3] = sb * cp, out[4] = cb * cp, out[5] = -sp;
    out[6] = spsb * ch - cb * sh, out[7] = spcb * ch + sb * sh, out[8] = ch * cp;
}
void ohb_attitude_turn(double out[9], const double a[9], const double b[9]) {
    double c[9];
    c[0] = b[6] * a[2] + b[0] * a[0] + b[3] * a[1];
    c[1] = b[7] * a[2] + b[4] * a[1] + b[1] * a[0];
    c[2] = b[8] * a[2] + b[2] * a[0] + b[5] * a[1];
    c[3] = b[6] * a[5] + b[3] * a[4] + b[0] * a[3];
    c[4] = b[4] * a[4] + b[7] * a[5] + b[1] * a[3];
    c[5] = b[8] * a[5] + b[5] * a[4] + b[2] * a[3];
    c[6] = b[6] * a[8] + b[0] * a[6] + b[3] * a[7];
    c[7] = b[4] * a[7] + b[1] * a[6] + b[7] * a[8];
    c[8] = b[8] * a[8] + b[2] * a[6] + b[5] * a[7];
    memcpy(out, c, sizeof c);
}

/* The C library's of the original (0x4AD822 and 0x4AD82C). */
static double side(double x) { return sqrt((1.0 - x) * (x + 1.0)); }
static double arcsine(double x) {
    const double a = fabs(x), r = ohb_fpatan(a, side(a));
    return x < 0 ? -r : r;
}
static double arccosine(double x) {
    const double a = fabs(x), r = ohb_fpatan(side(a), a);
    return x < 0 ? 3.14159265358979323846 - r : r;
}
static double clamp1(double x) { return x > 1.0 ? 1.0 : x < -1.0 ? -1.0 : x; }
static double direction(double sine, double cosine) {    /* of the two, the one that tells more */
    cosine = clamp1(cosine);
    if (sine < 0.707 && sine > -0.707) {
        const double a = arcsine(sine);
        return 0.0 > cosine ? 3.1415926535 - a : a;
    }
    const double a = arccosine(cosine);
    return 0.0 > sine ? -a : a;
}
void ohb_attitude_angles(int32_t angle[3], const double m[9]) {
    const double sine = -m[5], cosine = sqrt(1.0 - sine * sine);
    /* Straight up or down it has these numbers, not a quarter turn: whatever
     * comes of them is what the original flies on with. */
    const double pitch = sine > -1.0 && 1.0 > sine ? arcsine(sine) : sine <= -1.0 ? -16383.0 : 16383.0;
    const double heading = direction(m[2] / cosine, m[8] / cosine);
    const double bank = direction(m[3] / cosine, m[4] / cosine);
    angle[0] = (int16_t)(uint16_t)(int64_t)(pitch * 10430.378350768575);
    angle[1] = (int32_t)((int64_t)(bank * 10430.378350768575) & 0xFFFF);
    angle[2] = (int32_t)((int64_t)(heading * 10430.060040882381) & 0xFFFF);
}
void ohb_ship_axes(int32_t axis[3][3], const int32_t angle[3]) {
    const OhbMatrix m = ohb_axes((uint32_t)angle[0], (uint32_t)angle[1], (uint32_t)angle[2]);
    const OhbVec3 *const row[3] = { &m.x, &m.y, &m.z };
    for (int k = 0; k < 3; k++) axis[0][k] = row[k]->x, axis[1][k] = row[k]->y, axis[2][k] = row[k]->z;
}

void ohb_ship_place(OhbShip *s, const int32_t at[3], const int32_t angle[3]) {
    memset(s, 0, sizeof *s);
    memcpy(s->at, at, sizeof s->at), memcpy(s->angle, angle, sizeof s->angle);
    ohb_attitude(s->attitude, angle[0], angle[1], angle[2]);
    ohb_ship_axes(s->axis, s->angle);
}

/* What levelling takes from the bank, the less the more the nose is up or
 * down; upside down it goes on over to the other side's level. */
static int32_t levelling(const OhbShip *s, int32_t seconds) {
    const int32_t sine = ohb_angle((uint32_t)s->angle[0]).sine, flat = 0x10000 - mul16(sine, sine), bank = (int16_t)(uint16_t)s->angle[1];
    int32_t off = bank > -0x4000 && bank < 0x4000 ? bank : s->angle[1] - 0x8000;
    off = (int32_t)((int64_t)off * TURN / seconds);
    off = off > LEVEL ? LEVEL : off < -LEVEL ? -LEVEL : off;
    return mul16(flat, off);
}

void ohb_controls_ask(const OhbControls *c, int32_t *turn, int32_t *down, int32_t *roll) {
    *turn = mul16(TURN, c->held[OHB_SHIP_RIGHT]) - mul16(TURN, c->held[OHB_SHIP_LEFT]) + mul16(TURN, c->turn);
    *down = mul16(TURN, c->held[OHB_SHIP_DOWN]) - mul16(TURN, c->held[OHB_SHIP_UP]) - mul16(TURN, c->nose_up);
    *roll = mul16(TURN, c->held[OHB_SHIP_ROLL_RIGHT]) - mul16(TURN, c->held[OHB_SHIP_ROLL_LEFT]) + mul16(TURN, c->roll);
}

void ohb_ship_step(OhbShip *s, const OhbControls *c, int32_t seconds) {
    int32_t turn, down, roll;
    if (!seconds) return;
    for (int i = 0; i < 3; i++) s->speed[i] >>= 1, s->rate[i] >>= 1;
    ohb_controls_ask(c, &turn, &down, &roll);
    s->rate[2] += turn, s->rate[0] += down;
    s->rate[1] -= mul16(INTO_BANK, turn) + roll;
    if (c->level) s->rate[1] -= levelling(s, seconds);
    s->throttle += c->faster ? seconds : 0, s->throttle -= c->slower ? seconds : 0;
    s->throttle = s->throttle < 0 ? 0 : s->throttle > 0xFFFF ? 0xFFFF : s->throttle;
    s->speed[2] += c->boost > 2 ? c->boost * 0x80000 : mul16(0x80000, s->throttle);

    double small[9];
    ohb_attitude(small, mul16(s->rate[0], seconds), mul16(s->rate[1], seconds), mul16(s->rate[2], seconds));
    ohb_attitude_turn(s->attitude, s->attitude, small);
    ohb_attitude_angles(s->angle, s->attitude);
    ohb_ship_axes(s->axis, s->angle);
    for (int i = 0; i < 3; i++) {
        const int32_t *a = s->axis[i];
        s->velocity[i] = mul16(a[2], s->speed[2]) + mul16(a[1], s->speed[1]) + mul16(a[0], s->speed[0]);
    }
    for (int i = 0; i < 3; i++) s->at[i] += mul16(s->velocity[i], seconds);
}
