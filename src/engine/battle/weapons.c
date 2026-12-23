/* weapons.c - see battle.h: what the player's weapons do when he fires them */
#include "battle.h"
#include "../math/angle.h"
#include "../math/way.h"
#include "../flight/ship.h"

#include <string.h>

/* The original's table (0x50E784, 68 bytes each). Those without a rate are the others'. */
const OhbWeapon ohb_weapon[OHB_WEAPONS] = {
    [0] = { 0x200000, 0x1000, 0, 0, "" },
    [OHB_ARM_SERVO_KINETIC] = { 0x200000, 0x1000, 1, 6, "laser4.wav" }, [OHB_ARM_DISPERSION] = { 0x180000, 0x2000, 1, 2, "laser3.wav" },
    [OHB_ARM_RAPID_FIRE] = { 0x400000, 0x1000, 1, 6, "laser5.wav" },
    [4] = { 0x200000, 0x4000, 0, 0, "" }, [5] = { 0x200000, 0x4000, 0, 0, "" }, [6] = { 0x200000, 0x4000, 0, 0, "" }, [7] = { 0x200000, 0x4000, 0, 0, "" },
    [8] = { 0x200000, 0x4000, 0, 0, "" }, [9] = { 0, 0x4000, 0, 0, "" }, [10] = { 0, 0x4000, 0, 0, "" }, [11] = { 0, 0x4000, 0, 0, "" }, [12] = { 0, 0x4000, 0, 0, "" },
    [13] = { 0, 0x4000, 0, 0, "" }, [14] = { 0, 0x4000, 0, 0, "" }, [15] = { 0, 0x4000, 0, 0, "" }, [16] = { 0, 0x4000, 0, 0, "" }, [OHB_ARM_PLASMA] = { 0, 0x4000, 0, 0, "" },
    [OHB_ARM_DEAD_ON] = { 0x400000, 0x10000, 1, 1, "missile.wav" }, [OHB_ARM_VIPER] = { 0x400000, 0x10000, 1, 1, "missl-2.wav" },
    [20] = { 0, 0, 0, 0, "" }, [21] = { 0, 0, 0, 0, "" }, [OHB_ARM_TURBO] = { 0, 0x2000, 0, 6, "" },
    [OHB_ARM_VALKYRIE] = { 0x800000, 0x2000, 1, 6, "m-gun-r.wav" }, [OHB_ARM_CRUISE] = { 0x400000, 0x10000, 1, 1, "missl-1.wav" },
    [OHB_ARM_CLUSTER] = { 0x400000, 0x10000, 1, 1, "missl-3.wav" }, [OHB_ARM_MIRV] = { 0x400000, 0x10000, 0, 1, "missl-4.wav" },
    [OHB_ARM_GUIDED_MIRV] = { 0x400000, 0x10000, 0, 1, "missl-4.wav" }, [OHB_ARM_MINE] = { 0x400000, 0x10000, 0, 1, "mines-x8.wav" },
    [OHB_ARM_CLOAK] = { 0, 0, 0, 1, "cloak-b.wav" }, [OHB_ARM_SUPER] = { 0x300000, 0x10000, 0, 1, "missile.wav" }
};
enum { RIGHT, UP, AHEAD };
#define ME (-b->me)                                      /* whose shots they are */

static int32_t chance(const OhbBattle *b) { return b->host.chance(b->host.who); }
static void go(int32_t at[3], const OhbBody *p, int along, int sign, int part, int of) {   /* by so much of an axis */
    for (int i = 0; i < 3; i++) at[i] += sign * (p->axis[i][along] * part / of);
}

/* ---- energy ------------------------------------------------------------ */
static int32_t within(int32_t *energy) {
    int32_t over = 0;
    if (*energy > OHB_FULL) over = *energy - OHB_FULL, *energy = OHB_FULL;
    if (*energy < 0) over = *energy, *energy = 0;
    return over;
}
int32_t ohb_weapon_energy(OhbBattle *b, int32_t more) {
    const int32_t was = b->arms.weapon_energy;
    if (was + more < 6554 && was > 6554) b->host.say(b->host.who, 79);
    b->arms.weapon_energy += more;
    return within(&b->arms.weapon_energy);
}
int32_t ohb_ship_energy(OhbBattle *b, int32_t more) {
    const int32_t was = b->arms.energy;
    if (was + more > OHB_FULL && was < OHB_FULL) b->host.say(b->host.who, 76);
    b->arms.energy += more;
    return within(&b->arms.energy);
}
static int32_t shield(OhbBattle *b, int32_t more) {        /* 0x465980 */
    const int32_t was = b->arms.shield;
    if (was + more < 6554 && was > 6554) b->host.say(b->host.who, 80);
    b->arms.shield += more;
    return within(&b->arms.shield);
}
void ohb_energy_moves(OhbBattle *b, int to_shield) {
    const int32_t more = ohb_ship_energy(b, -0x2000) + 0x2000;   /* what there is of it */
    ohb_ship_energy(b, to_shield ? shield(b, more) : ohb_weapon_energy(b, more));
}
/* How many bolts there is energy for. */
static int bolts(const OhbBattle *b) { return b->arms.weapon_energy <= 0 ? 1 : b->arms.weapon_energy <= 0x8000 ? 2 : 4; }

/* ---- guns: one bolt from one side after the other, two, or four (0x479CE0, 0x47A5D0) */
static void guns(OhbBattle *b, int32_t weapon, int32_t speed, int32_t damage) {
    const int cannon = weapon == OHB_ARM_VALKYRIE, n = bolts(b);
    const OhbBody *p = &b->ship;
    const int32_t step = mul16(speed, b->seconds), back = b->outside ? step / 2 : step;   /* it flies a step before it is seen */
    int32_t at[3];
    #define BOLT() ohb_shot(b, at, p->angle, p->axis, damage, speed, ME, weapon)
    for (int i = 0; i < 3; i++) at[i] = p->at[i] - mul16(back, p->axis[i][AHEAD]);
    if (!cannon) go(at, p, AHEAD, 1, 1, 2);
    if (!cannon && n != 4) go(at, p, UP, -1, 1, 4);
    if (cannon && n != 4) go(at, p, UP, -1, 1, 2);
    if (n == 1) {
        const int side = b->arms.side;
        b->arms.side = 1 - side;
        go(at, p, RIGHT, side == 1 ? -1 : 1, cannon ? 3 : 1, cannon ? 4 : 2);
        BOLT();
        return;
    }
    if (n == 2) go(at, p, RIGHT, 1, 1, 2);
    else for (int i = 0; i < 3; i++) at[i] += (p->axis[i][RIGHT] + p->axis[i][UP]) / 2;
    BOLT(), go(at, p, RIGHT, -1, 1, 1), BOLT();
    if (n == 4) go(at, p, UP, -1, 1, 1), BOLT(), go(at, p, RIGHT, 1, 1, 1), BOLT();
    #undef BOLT
    ohb_weapon_energy(b, n == 2 ? -0x100 : -0x200);
}

/* ---- the dispersion gun: a spray ahead, and a little of it behind (0x47AB60, 0x47B1D0) */
enum { SPRAYS = 5 };
static void drop(OhbBattle *b, int32_t pitch, int32_t heading, int32_t weapon, int32_t speed, int32_t damage) {
    static const int32_t aside[SPRAYS] = { -1, -1, 0, 1, 1 };   /* meant for whole halves of a ship, but they count as 65536ths */
    const int32_t angle[3] = { pitch, b->ship.angle[1], heading };
    int32_t axis[3][3], at[3];
    ohb_ship_axes(axis, angle);
    for (int i = 0; i < 3; i++) at[i] = b->ship.at[i] - b->ship.axis[i][UP] / 2 + mul16(aside[b->arms.spread], b->ship.axis[i][RIGHT] / 2);
    ohb_shot(b, at, angle, axis, damage, speed, ME, weapon);
}
static void spray(OhbBattle *b, int32_t weapon, int32_t speed, int32_t damage) {
    static const int32_t up[SPRAYS] = { -1024, 0, 0, 0, 1024 }, round[SPRAYS] = { 0, -1024, 0, 1024, 0 };
    const int n = bolts(b), ahead = n == 4 ? 9 : n == 2 ? 4 : 1, behind = n == 1 ? 1 : 2;
    const int32_t *angle = b->ship.angle;
    int32_t *k = &b->arms.spread;
    #define NEXT() (*k = *k + 1 >= SPRAYS ? 0 : *k + 1)
    for (int i = 0; i < ahead; i++) {
        int32_t pitch = up[*k] + angle[0], heading = round[*k] + angle[2];
        if (n == 4) pitch = (chance(b) & 0xFFF) + angle[0] - 0x800, heading = (chance(b) & 0xFFF) + angle[2] - 0x800;
        drop(b, pitch, heading, weapon, speed, damage);
        if (n != 1) NEXT();
    }
    for (int i = 0; i < behind; i++) {
        drop(b, -(up[*k] + angle[0]), (round[*k] + angle[2] + 0x8000) & 0xFFFF, weapon, speed, damage);
        NEXT();
    }
    #undef NEXT
    if (n != 1) ohb_weapon_energy(b, n == 2 ? -0x100 : -0x200);
}

/* ---- missiles, from one wing after the other (0x47CD70); and four at once (0x47CEC0) */
static void launch(OhbBattle *b, int32_t target, int32_t weapon, int32_t along) {
    const OhbBody *p = &b->ship;
    const int rack = b->arms.rack;
    int32_t at[3] = { p->at[0], p->at[1], p->at[2] };
    b->arms.rack = 1 - rack;
    go(at, p, AHEAD, 1, 1, 2), go(at, p, RIGHT, rack == 1 ? -1 : 1, 1, 1), go(at, p, UP, -1, 1, 1);
    ohb_missile(b, at, p->angle, target, ohb_weapon[weapon].damage, ohb_weapon[weapon].speed, ME, along + 1, weapon, 0x40000);
}
static void launch_four(OhbBattle *b, int32_t along) {
    enum { APART = 0x1000 };
    const OhbBody *p = &b->ship;
    const int32_t full = mul16((chance(b) & 0x1FFF) + 0xC000, ohb_weapon[OHB_ARM_CLUSTER].speed), agility = mul16((chance(b) & 0x7FFF) + 0x10000, 0x40000);
    int32_t at[3] = { p->at[0], p->at[1], p->at[2] }, bank = p->angle[1];
    go(at, p, AHEAD, 1, 1, 2);
    if (bank > 0x8000) bank |= -0x10000; else if (bank < -0x8000) bank &= 0xFFFF;
    const int upright = (bank < 0 ? -bank : bank) < 0x4000 ? 1 : -1;
    for (int i = 0; i < 3; i++) at[i] += (p->axis[i][RIGHT] + p->axis[i][UP]) / 2;
    for (int i = 0; i < 4; i++) {
        static const int8_t up[4] = { -1, -1, 1, 1 }, right[4] = { 1, -1, -1, 1 };
        int32_t angle[3] = { p->angle[0] + up[i] * upright * APART, bank, p->angle[2] + right[i] * upright * APART };
        if (angle[0] > 0x4000) angle[0] = 0x8000 - angle[0], angle[2] += 0x8000;
        if (angle[0] < -0x4000) angle[0] += 0x8000, angle[2] += 0x8000;
        ohb_missile(b, at, angle, b->arms.target, ohb_weapon[OHB_ARM_CLUSTER].damage, full, ME, along + 1, OHB_ARM_CLUSTER, agility);
        if (i == 0) go(at, p, RIGHT, -1, 1, 1); else if (i == 1) go(at, p, UP, -1, 1, 1); else go(at, p, RIGHT, 1, 1, 1);
    }
}
static void lay_mine(OhbBattle *b) {
    OhbMine *m = NULL;
    if (b->ahead < 400000) b->host.show(b->host.who, "Go Faster to Deploy Mine", 0x20000);
    else for (int i = 0; i < OHB_MINES; i++) if (!b->mine[i].on) { m = &b->mine[i]; break; }
    if (!m) {
        b->host.sound(b->host.who, "buzz.wav", OHB_SOUND_NEAR, b->ship.at);
        b->arms.ammunition[OHB_ARM_MINE][0]++;               /* he keeps it */
        return;
    }
    *m = (OhbMine){ 1, { 0 }, { 0 }, 0x100000, ME, ohb_weapon[OHB_ARM_MINE].damage, 0x200000, 0, 0 };
    for (int i = 0; i < 3; i++) m->at[i] = b->ship.at[i] - b->ship.axis[i][AHEAD];
    b->host.sound(b->host.who, ohb_weapon[OHB_ARM_MINE].sound, OHB_SOUND_NEAR, b->ship.at);
}

/* The next one that he can choose and has something for. */
static void next(OhbArms *a, int32_t weapon) {
    do {
        do {
            a->weapon = ++weapon;
            if (weapon >= 32) weapon = 0;
        } while (!a->ammunition[weapon][0]);
    } while (weapon >= OHB_WEAPONS || !ohb_weapon[weapon].chosen);
    a->weapon = weapon;
}
void ohb_fire(OhbBattle *b) {
    OhbArms *a = &b->arms;
    int32_t (*left)[2] = &a->ammunition[a->weapon];
    if (!(*left)[0]) next(a, a->weapon);
    const int32_t weapon = a->weapon;
    const double x = b->velocity[0], y = b->velocity[1], z = b->velocity[2];
    const int32_t along = ohb_whole(sqrt(x * x + (z * z + y * y))), damage = ohb_weapon[weapon].damage, speed = ohb_weapon[weapon].speed + along;
    int sound = 1;
    switch (weapon) {
    case OHB_ARM_SERVO_KINETIC: case OHB_ARM_RAPID_FIRE: case OHB_ARM_VALKYRIE: guns(b, weapon, speed, damage); break;
    case OHB_ARM_DISPERSION: spray(b, weapon, speed, damage); break;
    case OHB_ARM_DEAD_ON: case OHB_ARM_MIRV: launch(b, -1, weapon, along); break;
    case OHB_ARM_VIPER: case OHB_ARM_CRUISE: case OHB_ARM_SUPER: launch(b, a->target, weapon, along); break;
    case OHB_ARM_CLUSTER: launch_four(b, along); break;
    case OHB_ARM_GUIDED_MIRV: launch(b, -1, weapon, along); break;
    case OHB_ARM_MINE: lay_mine(b), sound = 0; break;
    case OHB_ARM_TURBO: b->host.turbo(b->host.who, 1), sound = 0; break;
    default: sound = 0;
    }
    if (sound) b->host.sound(b->host.who, ohb_weapon[weapon].sound, OHB_SOUND_FIRED, NULL);
    if (weapon == OHB_ARM_GUIDED_MIRV) a->hull = OHB_FULL, ohb_ship_energy(b, OHB_FULL);   /* and it makes him whole again */

    int32_t now = weapon;
    if ((*left)[0] == -1) return;
    if (weapon == OHB_ARM_TURBO) {
        (*left)[0] += -0x1000 / ohb_weapon[OHB_ARM_TURBO].rate;
        if ((*left)[0] < 0) (*left)[0] = 0, now = a->weapon_before, left = &a->ammunition[now];
    } else (*left)[0]--;
    a->weapon = now;
    if ((*left)[0]) return;
    if ((*left)[1] > 1) (*left)[0] = -1, (*left)[1] = 1;
    else next(a, now);
}

/* The one after it, or before it, that he has something for. */
static int32_t beside(const OhbArms *a, int32_t weapon, int step) {
    static const int8_t order[] = { OHB_ARM_VALKYRIE, OHB_ARM_DISPERSION, OHB_ARM_SERVO_KINETIC, OHB_ARM_RAPID_FIRE, OHB_ARM_DEAD_ON, OHB_ARM_CRUISE, OHB_ARM_VIPER, OHB_ARM_CLUSTER, OHB_ARM_MIRV,
                                    OHB_ARM_GUIDED_MIRV, OHB_ARM_MINE, OHB_ARM_SUPER };
    enum { MANY = sizeof order };
    int i = 0;
    while (i < MANY && order[i] != weapon) i++;
    if (i == MANY) return weapon;
    do i = (i + step + MANY) % MANY; while (!a->ammunition[order[i]][0]);
    return order[i];
}
void ohb_weapons_step(OhbBattle *b, const OhbTriggers *t) {
    /* Their keys, in the order in which they count when several go down at once; and what E.V.E. says when there is nothing for one. */
    static const struct { int8_t weapon, says; } keys[] = {
        { OHB_ARM_VALKYRIE, 0 }, { OHB_ARM_DISPERSION, 30 }, { OHB_ARM_SERVO_KINETIC, 0 }, { OHB_ARM_RAPID_FIRE, 31 }, { OHB_ARM_DEAD_ON, 32 }, { OHB_ARM_CRUISE, 33 }, { OHB_ARM_VIPER, 34 },
        { OHB_ARM_CLUSTER, 35 }, { OHB_ARM_MIRV, 36 }, { OHB_ARM_GUIDED_MIRV, 37 }, { OHB_ARM_CLOAK, 0 }, { OHB_ARM_MINE, 38 } };
    OhbArms *a = &b->arms;
    if (a->hull <= 0 || !b->seconds) return;
    const int32_t first = a->weapon;
    int32_t now = first;
    if (!t->turbo) { if (now == OHB_ARM_TURBO) now = a->weapon_before; }
    else if (now != OHB_ARM_TURBO && a->ammunition[OHB_ARM_TURBO][0] > 0) a->weapon_before = now, now = OHB_ARM_TURBO;
    if (now == OHB_ARM_TURBO) {
        a->weapon = now;
        if (a->ammunition[OHB_ARM_TURBO][0] <= 0) now = a->weapon_before;
    }
    if (!t->fire && now != OHB_ARM_TURBO) a->charge = 0x10000;
    else {
        a->weapon = now, a->charge += b->seconds * ohb_weapon[now].rate;
        if (a->charge > 0x10000) ohb_fire(b), a->charge -= 0x10000, now = a->weapon;
    }
    if (now != OHB_ARM_TURBO) a->weapon = now, b->host.turbo(b->host.who, 0);

    for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) {
        const int32_t w = keys[i].weapon;
        if (w == OHB_ARM_CLOAK) {
            if (!t->cloak || b->hidden || a->cloak_costs * -4 >= a->energy) continue;
            b->hidden = 1;
            b->host.sound(b->host.who, ohb_weapon[OHB_ARM_CLOAK].sound, OHB_SOUND_NEAR, NULL);
            b->host.show(b->host.who, "Cloaking", 0x10000);
        } else if (t->chosen >> w & 1) {
            if (a->ammunition[w][0]) now = w; else if (keys[i].says) b->host.say(b->host.who, keys[i].says);
        }
    }
    if (t->next) now = beside(a, now, 1);
    if (t->previous) now = beside(a, now, -1);
    a->weapon = now;
    if ((t->chosen || t->next || t->previous) && now != OHB_ARM_TURBO && first != OHB_ARM_TURBO) b->host.armed(b->host.who);
}

int ohb_target_fits(const OhbBattle *b, int32_t weapon) {
    static const uint8_t kinds[65] = {                   /* 1: on the ground (0x40DC5C), 2: it flies (0x40DCFC) */
        1, 1, 2, 1, 2, 1, 1, 2, 2, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 1, 1, 1, 1, 1, 1, 2, 2, 1, 2, 2, 1, 1,
        2, 1, 1, 2, 1, 1, 2, 2, 2, 1, 1, 2, 2, 1, 2, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 1, 2,
        2
    };
    const int32_t target = b->arms.target;
    if (target == -1) return 1;
    if (weapon == OHB_ARM_TURBO) weapon = b->arms.weapon_before;
    if (weapon != OHB_ARM_VIPER && weapon != OHB_ARM_CRUISE && weapon != OHB_ARM_CLUSTER && weapon != OHB_ARM_SUPER) return 0;
    if (target >= OHB_RIVAL) return ohb_against(b, b->me, target - OHB_RIVAL) && ohb_flies(b, target - OHB_RIVAL) && !b->pilot[target - OHB_RIVAL].hidden;
    const OhbActor *a = &b->actors.actor[target];
    const OhbActorType *t = ohb_actor_type(&b->actors, a);
    if (!a->near || a->hidden || t->friendly || a->state == OHB_STATE_RUIN || a->state == OHB_STATE_FALLS || t->kind == 33 || !b->host.in_sight(b->host.who, a->at)) return 0;
    if (weapon != OHB_ARM_VIPER && weapon != OHB_ARM_CRUISE) return 1;
    return (uint32_t)t->kind < sizeof kinds && kinds[t->kind] & (weapon == OHB_ARM_VIPER ? 2 : 1);
}
/* The next one after that, or -1. */
static int32_t another(OhbBattle *b, int32_t from) {
    for (int32_t i = 0; i < b->actors.actors; i++) {
        from = b->arms.target = from + 1 == b->actors.actors ? 0 : from + 1;
        if (ohb_target_fits(b, b->arms.weapon)) return from;
    }
    return -1;
}
/* Of several who are against each other: the nearest, till he asks for another one. */
static void rival(OhbBattle *b, int asked) {
    int32_t now = b->arms.target >= OHB_RIVAL ? b->arms.target - OHB_RIVAL : -1;
    for (int32_t i = 1, from = now; asked && i <= OHB_PILOTS; i++) {
        b->arms.target = OHB_RIVAL + (from + i) % OHB_PILOTS;
        if (ohb_target_fits(b, b->arms.weapon)) { now = b->arms.target - OHB_RIVAL; break; }
    }
    if (now < 0) now = ohb_nearest(b, b->ship.at, b->me);
    b->arms.target = now < 0 ? -1 : OHB_RIVAL + now;
    if (now >= 0 && !ohb_target_fits(b, b->arms.weapon)) b->arms.target = -1;
}
void ohb_target_step(OhbBattle *b, int asked) {
    if (b->pilot && b->sides != OHB_TOGETHER) { rival(b, asked); return; }
    int32_t now = b->arms.target;
    if (asked) now = another(b, now);
    if (now == -1) now = another(b, -1);
    b->arms.target = now;
    if (now >= 0 && !ohb_target_fits(b, b->arms.weapon)) b->arms.target = -1;
}
