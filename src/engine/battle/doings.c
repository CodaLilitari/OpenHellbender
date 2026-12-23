/* doings.c - see doings.h: the things of a mission, one after the other */
#include "doings.h"
#include "../flight/ship.h"
#include "../math/angle.h"
#include "../math/way.h"

/* How far it is from the eye, and whether that is near enough for its better model. */
void ohb_doing_seen_from(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    a->away = ohb_far(b->eye, a->at);
    a->fine = a->away && (int32_t)((uint32_t)t->radius << 8) / a->away >= 16;
}
void ohb_doing_passes(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    static const char *const by[4] = { "flyby56.wav", "flyby60.wav", "flyby80.wav", "flyby81.wav" };
    const int32_t was = a->away;
    ohb_doing_seen_from(b, a, t);
    const int32_t turned = (a->angle[2] - b->eye_heading) & 0xFFFF;
    if (was > 0x200000 && a->away < 0x200000 && turned > 0x6000 && turned < 0xA000)
        b->host.sound(b->host.who, by[b->host.chance(b->host.who) / 0x2000], OHB_SOUND_PASSES, a->at);
}

/* A pod that rises into the clouds and is gone (kind 17, 0x40A230). */
static void rises(OhbBattle *b, OhbActor *a) {
    if (!a->state) a->state = 400;
    if (a->state != 400) return;
    a->at[1] += mul16(0x40000, b->seconds), a->angle[2] += mul16(0x1000, b->seconds);
    if (a->at[1] > b->clouds * 2) a->toughness = 0;
}
/* A bunker: it stands, or it is a ruin (kind 9). */
static void stands(OhbActor *a) {
    a->fine = a->state != OHB_STATE_RUIN;
    if (a->fine) a->state = OHB_STATE_STANDS;
}

/* What falls out of the clouds, again and again, somewhere near where it fell the last time (kind 18, 0x40A2C0). */
static void drops(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const int32_t low = t->size + ohb_ground_at(&b->ground, a->at[0], a->at[2]);
    if (!a->state) {
        a->state = 500, a->at[1] = b->clouds / 2 + low;
        a->at[0] += mul16(b->host.chance(b->host.who) - 0x4000, 0x400000), a->at[2] += mul16(b->host.chance(b->host.who) - 0x4000, 0x400000);
    }
    a->at[1] -= mul16(0x400000, b->seconds);
    a->angle[0] += mul16(0x10000, b->seconds), a->angle[2] += mul16(0x4000, b->seconds), a->angle[1] += mul16(0x4000, b->seconds);
    if (low >= a->at[1]) {
        const int32_t at[3] = { t->middle[0] + a->at[0], t->middle[1] + low, t->middle[2] + a->at[2] };
        a->state = 0;
        ohb_blast(b, at, t->radius, OHB_BLAST_GROUND, 0);
    }
    const int32_t left = a->toughness;                   /* what it falls on is no more; but not itself */
    a->toughness = 0;
    ohb_actors_hit(b, a->at, 0x7FFFF, OHB_ARM_NONE);
    a->toughness = left;
}
/* What hangs in the air, goes up and down and turns (kind 26, 0x40AB80). */
static void hovers(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    if (!a->state) {
        for (int i = 0; i < 3; i++) a->post[i] = a->at[i];
        a->state = 800;
    }
    a->reload += b->seconds / 8;
    a->at[1] = a->post[1] + mul16(ohb_angle((uint32_t)a->reload).sine, t->radius / 4);
    a->angle[2] += b->seconds / 8;
    if (t->second) ohb_doing_leads(b, a, t), ohb_doing_fires_second(b, a, t);
}

int ohb_actor_step(OhbBattle *b, OhbActor *a) {
    const OhbActorType *t = ohb_actor_type(&b->actors, a);
    if (!ohb_actor_known(t->kind)) return 0;
    if (t->guardian && b->host.chance(b->host.who) > 30000 && t->sound[1][0]) b->host.sound(b->host.who, t->sound[1], OHB_SOUND_NEAR, a->at);
    switch (t->kind) {
    case 0: ohb_doing_seen_from(b, a, t); break;
    case 1: case 3: case 10: case 11: case 14: ohb_doing_turret(b, a, t), ohb_doing_seen_from(b, a, t); break;
    case 7: case 8: ohb_doing_fighter(b, a, t), ohb_doing_passes(b, a, t); break;
    case 9: stands(a); break;
    case 17: rises(b, a); break;
    case 18: drops(b, a, t); break;
    case 26: hovers(b, a, t); break;
    case 35: a->angle[2] += b->seconds / 8, ohb_doing_turret(b, a, t); break;
    case 45: case 59: ohb_doing_lurks(b, a, t, 1); break;
    case 47: case 62: ohb_doing_walks(b, a, t); break;
    case 50: ohb_doing_traveller(b, a, t); break;
    case 51: case 52: ohb_doing_shuttle(b, a, t); break;
    case 53: ohb_doing_fighter(b, a, t); break;
    case 54: ohb_doing_rammer(b, a, t); break;
    case 55: ohb_doing_layer(b, a, t); break;
    case 56: ohb_doing_diver(b, a, t); break;
    case 58: ohb_doing_lurks(b, a, t, 0); break;
    case 60: ohb_doing_swarms(b, a, t); break;
    case 63: ohb_doing_visitor(b, a, t); break;
    case 64: ohb_doing_hider(b, a, t); break;
    default: break;
    }
    ohb_ship_axes(a->axis, a->angle);
    return 1;
}
int ohb_actor_known(int32_t kind) {
    static const uint8_t known[] = { 0, 1, 3, 7, 8, 9, 10, 11, 14, 17, 18, 26, 35, 45, 47, 50, 51, 52, 53, 54, 55, 56, 58, 59, 60, 62, 63, 64 };
    for (size_t i = 0; i < sizeof known; i++) if (known[i] == kind) return 1;
    return 0;
}
