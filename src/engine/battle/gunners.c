/* gunners.c - see doings.h: things that turn, aim and shoot */
#include "doings.h"
#include "../flight/ship.h"
#include "../math/way.h"

/* So much of the way from where something is, and how it is turned, to its goal: its own, or its gun's (0x408EE0). */
static void goes(OhbBattle *b, OhbActor *a, int32_t at[3], int32_t angle[3], int32_t move, int32_t turn) {
    const int32_t by = mul16(b->seconds, move), round = mul16(b->seconds, turn);
    a->goal[0] = ohb_less(a->goal[0], 0), a->goal[2] = ohb_less(a->goal[2], 0);
    a->goal_angle[1] &= 0xFFFF, a->goal_angle[2] &= 0xFFFF;
    const int32_t pitch = a->goal_angle[0] - angle[0], bank = a->goal_angle[1] - angle[1];
    int32_t heading = a->goal_angle[2] - angle[2];
    if (heading > 0x8000) heading |= ~0xFFFF; else if (heading < -0x8000) heading &= 0xFFFF;   /* the short way round */
    for (int i = 0; i < 3; i++) at[i] = ohb_less(ohb_add(at[i], mul16(ohb_less(a->goal[i], at[i]), by)), 0);
    angle[0] += mul16(pitch, round);
    angle[1] = (angle[1] + mul16(bank, round)) & 0xFFFF;
    angle[2] = (angle[2] + mul16(heading, round)) & 0xFFFF;
}
void ohb_doing_goes(OhbBattle *b, OhbActor *a, int32_t move, int32_t turn) { goes(b, a, a->at, a->angle, move, turn); }

void ohb_doing_leads(const OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const double seconds = (double)b->seconds * (1.0 / 65536.0), turn = 10430.378350768575;
    const int32_t *him = b->quarry->at;
    double then[3];                                      /* where he will be after this step, from here */
    float now[3];
    for (int i = 0; i < 3; i++) then[i] = ohb_less(ohb_whole((double)b->velocity[i] * seconds + him[i]), a->at[i]);
    const double later = sqrt(then[0] * then[0] + then[2] * then[2] + then[1] * then[1]);
    for (int i = 0; i < 3; i++) now[i] = (float)ohb_less(him[i], a->at[i]);
    const double z = ohb_less(him[2], a->at[2]);
    const float far = (float)sqrt(z * now[2] + (double)now[0] * now[0] + (double)now[1] * now[1]);
    const float opens = (float)((later - far) / seconds), bolt = (float)t->bolt;
    const float when = bolt == 0.0f ? 0.0f : (float)(far / ((double)bolt - opens));
    double to[3];
    for (int i = 0; i < 3; i++) to[i] = (double)when * (float)b->velocity[i] + now[i];
    int32_t heading = ohb_whole(ohb_fpatan(to[0], to[2]) * turn);
    int32_t pitch = ohb_whole(ohb_fpatan(to[1], sqrt(to[0] * to[0] + to[2] * to[2])) * -turn);
    if (pitch > 0x4000) heading += 0x8000, pitch = 0x8000 - pitch;
    if (pitch < -0x4000) pitch += 0x8000, heading += 0x8000;
    a->lead[0] = pitch, a->lead[2] = heading & 0xFFFF;
}

/* Where one of its guns is, by chance; 0 when that is not a place. */
static int muzzle(OhbBattle *b, const OhbActor *a, const OhbActorType *t, int32_t at[3]) {
    int32_t c[3];
    for (int i = 0; i < 3; i++) at[i] = a->at[i];
    if (!t->muzzles) return 1;
    b->host.corner(b->host.who, t, t->muzzle[t->muzzles * b->host.chance(b->host.who) / 0x8000], c);
    if (!c[0] && !c[1] && !c[2]) return 0;
    for (int i = 0; i < 3; i++) at[i] = ohb_add(at[i], mul16(c[2], a->axis[i][2]) + mul16(c[1], a->axis[i][1]) + mul16(c[0], a->axis[i][0]));
    return 1;
}
static void heard(OhbBattle *b, const OhbActor *a, const char *name) { if (name[0]) b->host.sound(b->host.who, name, OHB_SOUND_NEAR, a->at); }

void ohb_doing_shoots(OhbBattle *b, OhbActor *a, const OhbActorType *t, int32_t bolt) {
    static const int16_t aside[5][2] = { { 0, 0 }, { -2048, 0 }, { 0, -2048 }, { 2048, 0 }, { 0, 2048 } };   /* pitch and heading (0x500760, 0x500778) */
    const int16_t *off = aside[a->volley];
    if (t->spread >= 0 && t->spread <= 2) a->volley = a->volley + 1 > 2 * t->spread ? 0 : a->volley + 1;
    const int32_t angle[3] = { a->angle[0] + off[0], a->angle[1], a->angle[2] + off[1] };
    int32_t axis[3][3], at[3], ahead = 0;
    ohb_ship_axes(axis, angle);
    for (int i = 0; i < 3; i++) ahead += mul16(ohb_less(a->at[i], b->quarry->at[i]), axis[i][2]);
    if (ahead > 0 || !muzzle(b, a, t, at)) return;
    heard(b, a, t->sound[0]);
    ohb_shot(b, at, a->angle, (const int32_t (*)[3])axis, t->damage, bolt, t->guardian ? 2 : 1, t->weapon);
}
void ohb_doing_launches(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const int32_t angle[3] = { a->angle[0], 0, a->angle[2] };
    int32_t at[3];
    if (!muzzle(b, a, t, at)) return;
    ohb_missile(b, at, angle, b->pilot ? b->me : 0, 0x4000, 0x400000, 1, a->quick[0] + t->speed + 1, OHB_ARM_VIPER, 0x40000);
    heard(b, a, t->sound[0]);
}
void ohb_doing_fires(OhbBattle *b, OhbActor *a, const OhbActorType *t, int32_t away, int32_t bolt) {
    a->reload += b->seconds;
    if (a->reload <= t->reload) return;
    a->reload -= t->reload;
    if (away >= 0x280000) return;
    if (t->weapon == OHB_ARM_VIPER) ohb_doing_launches(b, a, t); else ohb_doing_shoots(b, a, t, bolt);
}
void ohb_doing_fires_second(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    a->reload_second += b->seconds;
    if (t->reload > a->reload_second) return;
    a->reload_second -= t->reload;
    const int32_t angle[3] = { a->lead[0], 0, a->lead[2] };
    int32_t axis[3][3];
    ohb_ship_axes(axis, angle);
    ohb_shot(b, a->at, angle, (const int32_t (*)[3])axis, t->damage, t->bolt, 1, t->second);
}

/* ---- guns that stay where they are --------------------------------------
 * 1 turns all ways, 11 only up and down and 10 only round, to where he will be when a bolt gets there; 3 to where he is, and it shoots
 * within 40 units; 14 and 35 are something with a gun on it, which turns as 1 does. Sums are in the original's order. */
void ohb_doing_turret(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const double turn = 10430.378350768575;
    const int on_top = t->kind == 14 || t->kind == 35;
    int32_t from[3], heading = 0, pitch = 0;
    double to[3], away = 0;
    for (int i = 0; i < 3; i++) a->goal[i] = from[i] = a->at[i];
    a->goal_angle[1] = 0;
    if (on_top) {
        for (int i = 0; i < 3; i++) a->post[i] = a->at[i];
        if (t->muzzles) ohb_actor_corner(b, a, t, t->muzzle[0], from);
    }
    for (int i = 0; i < 3; i++) to[i] = ohb_less(b->quarry->at[i], from[i]);
    if (t->kind != 3) {
        const double flat = to[1] * to[1] + (t->kind == 11 ? to[0] * to[0] : to[2] * to[2]);
        const double when = sqrt(flat + (t->kind == 11 ? to[2] * to[2] : to[0] * to[0])) / t->bolt;
        to[0] = b->velocity[0] * when + to[0], to[1] = (float)(when * b->velocity[1] + to[1]), to[2] = when * b->velocity[2] + to[2];
    }
    if (t->kind != 11) heading = ohb_whole(ohb_fpatan(to[0], to[2]) * turn);
    if (t->kind != 10) pitch = ohb_whole(ohb_fpatan(to[1], away = sqrt(to[0] * to[0] + to[2] * to[2])) * -turn);
    if (pitch > 0x4000) heading += 0x8000, pitch = 0x8000 - pitch;
    if (pitch < -0x4000) heading += 0x8000, pitch += 0x8000;
    a->goal_angle[0] = pitch, a->goal_angle[2] = heading;
    goes(b, a, on_top ? a->post : a->at, on_top ? a->lead : a->angle, t->speed + a->quick[0], t->turn + a->quick[1]);
    a->reload += b->seconds;
    if (a->reload <= t->reload) return;
    a->reload -= t->reload;
    if (t->kind == 3 && ohb_whole(away) >= 0x280000) return;
    if (t->weapon == OHB_ARM_VIPER) ohb_doing_launches(b, a, t); else ohb_doing_shoots(b, a, t, t->bolt);
}
