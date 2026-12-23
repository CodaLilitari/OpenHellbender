/* cinema.c - see cinema.h */
#include "cinema.h"

#include <string.h>

enum { UNIT = 0x10000, STEEP = 0x3F00 };
/* The clock's: round the ship till here; then the bang is behind him, the leap, he is gone, and the end. */
enum { UP = 0x10000, BANG = 0x1C000, ROUND = 0x20000, LEAP = 0x22000, GONE = 0x24000, END = 0x2C000 };

int ohb_cinema_begin(OhbCinema *c, OhbFlight *f, OhbCinemaKind kind) {
    const OhbBattle *b = &f->scene->battle;
    const int32_t *at = f->ship.at;
    memset(c, 0, sizeof *c);
    if (at[1] < 0) return 0;
    c->kind = kind, memcpy(c->eye.at, at, sizeof c->eye.at);
    if (kind == OHB_ARRIVES) {
        c->eye.at[1] = ohb_ground_at(&b->ground, at[0], at[2]) + b->clouds / 2, c->eye.down = 0x3FFF;
        if (c->eye.at[1] < at[1] + 2 * UNIT) c->kind = OHB_NO_CINEMA;
    } else c->eye.heading = f->ship.angle[2];
    c->last = c->eye;
    if (c->kind) f->view = OHB_FROM_BEHIND;
    return c->kind != OHB_NO_CINEMA;
}

static int arrives(OhbCinema *c, OhbFlight *f, int32_t seconds) {
    c->eye.heading = c->clock, c->eye.at[1] -= 16 * seconds;
    if (c->eye.at[1] < f->ship.at[1] + 2 * UNIT) return 0;
    f->last = f->ship;
    ohb_world_quakes(f->world, (const int32_t (*)[3])&f->ship.at, 1, seconds), ohb_world_step(f->world, f->ship.at, seconds);
    return 1;
}
static int leaves(OhbCinema *c, OhbFlight *f, int32_t seconds) {
    static const OhbControls none = { { 0 }, 0, 0, 0, 0, 0, 0, 1 };
    static const OhbTriggers no = { 0 };
    OhbBattle *b = &f->scene->battle;
    OhbShip *s = &f->ship;
    if (c->clock > END) return 0;
    const int32_t nose = (int16_t)s->angle[0] > 0 ? 0 : (int16_t)s->angle[0];   /* up, till it climbs straight away from the ground */
    s->angle[0] = nose - seconds / 4 < -STEEP ? -STEEP : nose - seconds / 4, s->angle[1] = 0;
    ohb_attitude(s->attitude, s->angle[0], 0, s->angle[2]);
    s->rate[0] = s->rate[1] = s->rate[2] = s->speed[0] = s->speed[1] = 0, s->throttle = 0xFFFF;
    b->arms.hull = OHB_FULL, b->player.struck = 0;       /* nothing stops him any more */
    ohb_flight_step(f, &none, &no, seconds);
    b->arms.hull = OHB_FULL, b->failed = 0;
    if (c->clock <= ROUND) {
        int32_t *down = &c->eye.down;
        *down += c->clock < UP ? seconds / 8 : -(seconds / 4);
        *down = *down > STEEP ? STEEP : *down < -STEEP ? -STEEP : *down;
        c->eye.heading = s->angle[2] + c->clock, memcpy(c->eye.at, s->at, sizeof c->eye.at);
    } else if (c->clock > LEAP) c->eye.heading += seconds / 4;
    if (c->clock > BANG && !c->banged) c->banged = 1, b->host.sound(b->host.who, "blast4.wav", OHB_SOUND_NEAR, s->at);
    if (c->clock > LEAP && !c->leapt) {                  /* a hit without harm: the shield is what one sees of it */
        const OhbArms has = b->arms;
        c->leapt = 1, ohb_player_hurt(b, 1), b->arms = has;
    }
    b->hidden = c->clock > GONE;
    return 1;
}
int ohb_cinema_step(OhbCinema *c, OhbFlight *f, int32_t seconds) {
    c->last = c->eye, c->clock += seconds / 4;
    if (c->kind && !(c->kind == OHB_ARRIVES ? arrives(c, f, seconds) : leaves(c, f, seconds))) c->kind = OHB_NO_CINEMA;
    return c->kind != OHB_NO_CINEMA;
}
OhbFrame ohb_cinema_eye(const OhbCinema *c, float part) {
    int32_t at[3];
    for (int i = 0; i < 3; i++) at[i] = c->last.at[i] + (int32_t)((float)((int32_t)((uint32_t)(c->eye.at[i] - c->last.at[i]) << 6) >> 6) * part);
    OhbFrame eye = ohb_frame(at, (uint32_t)(c->last.down + (int32_t)((float)(c->eye.down - c->last.down) * part)), 0,
                             (uint32_t)(c->last.heading + (int32_t)((float)(int16_t)(c->eye.heading - c->last.heading) * part)));
    if (c->kind == OHB_LEAVES) for (int i = 0; i < 3; i++) eye.at[i] -= (int32_t)(eye.ahead[i] * 2.0f * UNIT);
    return eye;
}
