/* player.c - see battle.h: the player's ship among all that */
#include "battle.h"
#include "../flight/ship.h"
#include "../math/way.h"

static int32_t chance(const OhbBattle *b) { return b->host.chance(b->host.who); }

void ohb_player_begin(OhbBattle *b) {
    OhbArms *a = &b->arms;
    b->hidden = 0, b->player.safe = 0;
    for (int i = 0; i < 32; i++) a->ammunition[i][0] = 0;
    a->weapon = OHB_ARM_VALKYRIE;
    a->ammunition[OHB_ARM_VALKYRIE][0] = a->ammunition[OHB_ARM_SERVO_KINETIC][0] = -1;
    if (b->pilot && b->sides != OHB_TOGETHER) {          /* against each other: the more, the more missiles */
        int32_t all = 0;
        for (int i = 0; i < OHB_PILOTS; i++) all += b->pilot[i].here != 0;
        a->ammunition[OHB_ARM_DEAD_ON][0] = 5 * all, a->ammunition[OHB_ARM_VIPER][0] = all, a->ammunition[OHB_ARM_MINE][0] = 10, a->ammunition[OHB_ARM_TURBO][0] = 0x7FFF;
        a->energy = 0x8000, a->weapon_energy = a->shield = 0x4000;
        return;
    }
    a->ammunition[OHB_ARM_DEAD_ON][0] = 20, a->ammunition[OHB_ARM_CRUISE][0] = 2, a->ammunition[OHB_ARM_VIPER][0] = 5;
    a->ammunition[OHB_ARM_TURBO][0] = OHB_FULL;
    a->energy = a->weapon_energy = a->shield = 0x8000;
}

void ohb_player_goes_on(OhbBattle *b, const OhbArms *with) {
    b->arms = *with, b->hidden = 0, b->player.safe = 0;
    b->arms.hull = OHB_FULL, b->arms.target = -1, b->arms.charge = b->arms.cloak_costs = 0;
    if (b->arms.weapon == OHB_ARM_TURBO) b->arms.weapon = b->arms.weapon_before;
}

void ohb_player_hurt(OhbBattle *b, int32_t damage) {
    OhbPlayer *p = &b->player;
    OhbArms *a = &b->arms;
    if (p->safe) return;
    b->host.shaken(b->host.who);
    if (p->easy) damage = damage / 2 + 1;
    const int32_t harm = mul16(0x10000 - a->shield / 2, damage), hull = a->hull;
    if (p->unhurt) return;
    ohb_blast_noise(b, b->ship.at);
    if (hull - harm < 6553 && hull > 6553) b->host.say(b->host.who, hull & 1 ? 82 : 81);
    if (a->shield - 0x800 < 6554 && a->shield > 6554) b->host.say(b->host.who, 80);
    a->shield -= 0x800;
    if (a->shield > OHB_FULL) a->shield = OHB_FULL;
    if (a->shield < 0) a->shield = 0;
    a->hull = hull - harm;
    if (a->hull <= 0) {
        a->hull = 0, p->gone = 0;
        if (b->pilot) ohb_pilot_lost(b);
        const int32_t high = b->ship.at[1] - ohb_below(&b->ground, b->ship.at[0], b->ship.at[1], b->ship.at[2]);
        if (chance(b) > 0x4000 && b->clouds / 2 > high && !b->pilot) { p->falls = 1; return; }
        p->falls = p->look[0] = p->look[1] = 0;
        ohb_blast_cloud(b, b->ship.at, 0x20000, 10);
        ohb_player_begin(b);
    }
    p->struck = 0x10000;
    int32_t jolt[3];                                     /* heading, pitch, bank */
    for (int i = 0; i < 3; i++) jolt[i] = (int32_t)((int64_t)(chance(b) * 2 - 0x8000) * 0x2000 / (b->seconds + 1));
    p->rate[0] = ohb_add(p->rate[0], jolt[1]), p->rate[1] = ohb_add(p->rate[1], jolt[2]), p->rate[2] = ohb_add(p->rate[2], jolt[0]);
}
int ohb_player_at(OhbBattle *b, const int32_t at[3], int32_t damage) {
    if (b->player.struck || b->player.gone || b->player.unhurt || !ohb_within(b->ship.at, at, 0x20000)) return 0;
    ohb_player_hurt(b, damage);
    return 1;
}
void ohb_player_meets(OhbBattle *b, int32_t to_it, int32_t to_him) {
    for (int i = 0; i < b->actors.nears; i++) {
        OhbActor *a = ohb_actor_near(&b->actors, i);
        const int32_t kind = ohb_actor_type(&b->actors, a)->kind;
        if (a->toughness <= 0 || !a->near || !kind || kind == 9 || !ohb_actor_at(b, a, b->ship.at, 0)) continue;
        const int32_t by = b->by;
        if (b->sides == OHB_TOGETHER) b->by = b->me;
        ohb_actor_hurt(b, a, to_it, OHB_ARM_NONE, b->ship.at);
        b->by = by;
        if (!b->player.struck) ohb_player_hurt(b, to_him);
        return;
    }
}

static void cloak_step(OhbBattle *b, int held) {         /* 0x47F820: only as long as he holds the key, and has energy for it */
    if (!b->hidden) return;
    b->arms.cloak_costs = -mul16(0x800, b->seconds);
    ohb_ship_energy(b, b->arms.cloak_costs);
    if (b->arms.energy > 0 && held) return;
    b->hidden = 0;
    b->host.sound(b->host.who, "uncloak2.wav", OHB_SOUND_NEAR, NULL);
    b->host.show(b->host.who, "Uncloaking", 0x10000);
}
static void fuel_step(OhbBattle *b) {                    /* the weapons' energy makes the turbo's fuel */
    int32_t *fuel = &b->arms.ammunition[OHB_ARM_TURBO][0];
    if (!*fuel) {
        b->player.dry += b->seconds;
        if (b->player.dry > 0x50000) *fuel = 0x800;
        return;
    }
    if (*fuel >= 0xFFFF) *fuel = 0xFFFF;
    else if (b->arms.weapon_energy > 0) {
        *fuel += mul16(0x800, b->seconds);
        ohb_weapon_energy(b, -mul16(218, b->seconds));
    }
    b->player.dry = 0;
}
void ohb_player_step(OhbBattle *b, int cloak) {
    OhbPlayer *p = &b->player;
    ohb_ship_energy(b, mul16(72, b->seconds));
    b->arms.hull += mul16(72, b->seconds);
    if (b->arms.hull > OHB_FULL) b->arms.hull = OHB_FULL;
    fuel_step(b);
    for (int i = 0; i < 3; i++) b->ship.at[i] = ohb_less(b->ship.at[i], 0);
    if (b->outside) ohb_player_exhaust(b);
    ohb_player_meets(b, mul16(0x2000, b->seconds), 0x1000);
    if (b->pilot) ohb_rival_at(b, b->ship.at, 0x444, b->me);   /* he flies through another one */
    cloak_step(b, cloak);
    if (p->safe) p->safe = p->safe < b->seconds ? 0 : p->safe - b->seconds;
}
void ohb_player_exhaust(OhbBattle *b) {
    int32_t at[3], way[3];
    if (b->ship.at[1] + 0x20000 > OHB_OPEN) return;
    for (int i = 0; i < 3; i++) at[i] = b->ship.at[i] - b->ship.axis[i][2] / 2, way[i] = -b->ship.axis[i][2];
    const int32_t sparks = mul16(30, (int32_t)((int64_t)b->ahead * 0x10000 / 600000)), fast = b->ahead * 5;
    ohb_burst(b, at, way, sparks, fast > 600000 ? 600000 : fast, 0x8000, 0);
}
int ohb_player_falls(OhbBattle *b) {
    OhbBody *s = &b->ship;
    s->angle[0] += b->seconds / 4;
    if (s->angle[0] > 0x1FFF) s->angle[0] = 0x1FFF;
    s->angle[1] += b->seconds / 4, b->player.look[0] = s->angle[0];
    ohb_ship_axes(s->axis, s->angle);
    for (int i = 0; i < 3; i++) s->at[i] += mul16(mul16(500000, b->seconds), s->axis[i][2]);
    const int32_t ground = ohb_below(&b->ground, s->at[0], s->at[1], s->at[2]) + 0x20000;
    if (s->at[1] >= ground) return 0;
    s->at[1] = ground, b->player.falls = 0;
    ohb_blast_cloud(b, s->at, 0x20000, 10);
    ohb_player_begin(b);
    b->player.gone = 0x10000;
    return 1;
}
