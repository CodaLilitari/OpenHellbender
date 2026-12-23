/* shots.c - see battle.h: bolts, missiles and mines, once they are on their way */
#include "battle.h"
#include "../math/angle.h"
#include "../math/way.h"

#include <string.h>

static int32_t chance(const OhbBattle *b) { return b->host.chance(b->host.who); }
static void seen(const OhbBattle *b, OhbSeen what, const void *record) { if (b->host.seen) b->host.seen(b->host.who, what, record); }
static void place(int32_t to[3], const int32_t from[3]) { for (int i = 0; i < 3; i++) to[i] = from[i]; }
static int inside(const OhbBattle *b, const int32_t at[3]) {   /* neither in the ground nor in what is above */
    return ohb_below(&b->ground, at[0], at[1], at[2]) <= at[1] && ohb_above(&b->ground, at[0], at[1], at[2]) >= at[1];
}
/* Who is hit there: the things by the player's, the player by theirs; the one to keep safe by both; and, of several who fly, one by another's. */
static OhbActor *hits(OhbBattle *b, const int32_t at[3], int32_t damage, int32_t weapon, int32_t owner, int *player) {
    OhbActor *a = ohb_ward_hit(b, at, damage, weapon);
    *player = 0;
    if (a) return a;
    if (owner <= 0) {
        *player = b->pilot && ohb_rival_at(b, at, damage, -owner);
        return *player ? NULL : ohb_actors_hit(b, at, damage, weapon);
    }
    *player = b->pilot ? ohb_pilots_at(b, at, damage) : ohb_player_at(b, at, damage);
    return NULL;
}

/* Of several who fly together: whose doing it is, whatever becomes of the things now. */
static void by(OhbBattle *b, int32_t owner) { if (b->sides == OHB_TOGETHER) b->by = owner > 0 ? -1 : -owner; }
static void by_nobody(OhbBattle *b) { if (b->sides == OHB_TOGETHER) b->by = -1; }

/* ---- bolts ------------------------------------------------------------- */
OhbShot *ohb_shot(OhbBattle *b, const int32_t at[3], const int32_t angle[3], const int32_t axis[3][3], int32_t damage, int32_t speed, int32_t owner, int32_t weapon) {
    const int first = owner > 0 ? b->ours : 0, end = owner > 0 ? b->shots : b->ours;
    int slot = first;
    for (int i = first; i < end; i++) if (!b->shot[i].speed) { slot = i; break; }
    OhbShot *s = &b->shot[slot];
    place(s->at, at), place(s->angle, angle), memcpy(s->axis, axis, sizeof s->axis);
    s->damage = damage, s->speed = speed, s->owner = owner, s->weapon = weapon, s->life = 0x20000;
    s->fresh = owner <= 0, s->heard = 0, s->away = INT32_MAX;
    return s;
}
/* Another's flies past: heard as it comes within 16 units (0x4768A0). */
static void whizzes(const OhbBattle *b, OhbShot *s) {
    if ((s->owner == 2 && b->alone) || !s->owner || s->heard) return;
    const int32_t away = ohb_whole(ohb_far(b->eye, s->at) * 0x1p-16);
    if (s->away > away && away < 16) {
        const char *name = ohb_weapon[s->weapon].sound;
        if (s->weapon == OHB_ARM_PLASMA) b->host.sound(b->host.who, "missile.wav", OHB_SOUND_NEAR, s->at);
        else b->host.sound(b->host.who, name[0] ? name : "whiz3.wav", OHB_SOUND_THEIRS, s->at);
        s->heard = 1;
    }
    s->away = away;
}
/* It has met the ground, a box or what is above. */
static void lands(OhbBattle *b, OhbShot *s, const int32_t before[3]) {
    const int lamp = b->host.lamp(b->host.who, s->at, s->was);
    if (s->weapon == OHB_ARM_PLASMA) ohb_blast(b, before, 0x10000, OHB_BLAST_GROUND, OHB_BLAST_PIECES);
    else if (lamp) ohb_blast(b, before, 0x10000, OHB_BLAST_AIR, OHB_BLAST_PIECES);
    else if (s->weapon == OHB_ARM_VALKYRIE) {                /* sparks, away from what it hit (0x4011B0) */
        OhbHit hit = { .when = 0x10000 };
        b->host.trace(b->host.who, s->was, s->at, 251, &hit);
        if (hit.hit == 1) ohb_burst(b, hit.at, hit.normal, 20, 500000, 0x20000, 1);
    } else ohb_blast(b, before, 60000, OHB_BLAST_AIR, OHB_BLAST_QUIET);
    if (s->owner <= 0) b->host.struck(b->host.who, s->at, s->weapon);
}
void ohb_shots_step(OhbBattle *b) {
    for (OhbShot *s = b->shot; s < b->shot + b->shots; s++) {
        const int32_t speed = s->speed;
        by(b, s->owner);
        for (int part = 0; part < 8 && s->speed; part++) {
            int32_t before[3];
            int player;
            place(before, s->at);
            OhbActor *a = hits(b, before, s->damage, s->weapon, s->owner, &player);
            if (a || player) {
                s->speed = 0;
                if (a) ohb_actor_pushed(b, a, s->at, s->was);
                break;
            }
            place(s->was, s->at);
            for (int i = 0; i < 3; i++) s->at[i] += mul16(mul16(s->axis[i][2], b->seconds / 8), speed);
            if (s->fresh || inside(b, s->at)) continue;
            s->speed = 0;
            if (s->damage) lands(b, s, before);
        }
    }
    by_nobody(b);
    for (OhbShot *s = b->shot; s < b->shot + b->shots; s++) {
        if (!s->speed && !s->fresh) continue;
        if (!b->pilot) whizzes(b, s);                    /* each of several hears others: ohb_scene_heard */
        seen(b, OHB_SEEN_SHOT, s);
        if (!(b->lit++ & 3) && b->host.light) b->host.light(b->host.who, s->at, 92662, 0x3FFF);
        s->life -= b->seconds;
        if (s->life < 0) s->speed = 0;
        s->fresh = 0;
    }
}

/* ---- missiles ---------------------------------------------------------- */
OhbMissile *ohb_missile(OhbBattle *b, const int32_t at[3], const int32_t angle[3], int32_t target, int32_t damage, int32_t full, int32_t owner, int32_t speed,
                        int32_t weapon, int32_t agility) {
    int slot = 0;
    for (int i = 0; i < b->missiles; i++) if (!b->missile[i].speed) { slot = i; break; }
    OhbMissile *m = &b->missile[slot];
    m->weapon = weapon, place(m->at, at), place(m->angle, angle), m->damage = damage, m->life = weapon == OHB_ARM_CRUISE ? 0xA0000 : 0x60000;
    m->agility = agility, m->speed = speed, m->full = full, m->owner = owner, m->target = target, m->age = 0, m->puff_in = 0x3000, place(m->puff_at, at);
    if (owner > 0) b->host.sound(b->host.who, ohb_weapon[weapon].sound, OHB_SOUND_THEIRS, m->at);
    return m;
}
const OhbMissile *ohb_missile_after(const OhbBattle *b, int32_t one) {
    for (const OhbMissile *m = b->missile; m < b->missile + b->missiles; m++) if (m->speed && m->target == one && m->owner != one) return m;
    return NULL;
}
/* Where it wants to go: its target's place, or on as it is (0x477F20). */
static void aims(const OhbBattle *b, OhbMissile *m, int32_t *pitch, int32_t *heading) {
    *pitch = m->angle[0], *heading = m->angle[2];
    if (m->target == -1) return;
    int32_t to[3];
    if (m->owner > 0) place(to, b->pilot ? b->pilot[m->target].quarry.at : b->quarry->at);
    else if (m->target >= OHB_RIVAL) place(to, b->pilot[m->target - OHB_RIVAL].ship.at);
    else {
        const OhbActor *a = &b->actors.actor[m->target];
        if (a->toughness <= 0) { m->target = -1; return; }
        ohb_actor_aim_at(b, a, to);
    }
    ohb_aim(m->at, to, pitch, heading);
}
/* It gets faster, turns, and goes a quarter of the step. For a second it does not turn as well as it can; and after another half, or two for a cruise missile, it just looks at its target. */
static int32_t flies(OhbBattle *b, OhbMissile *m, int32_t pitch, int32_t heading) {
    const int cruise = m->weapon == OHB_ARM_CRUISE;
    int32_t agility = m->agility;
    m->speed += mul16(0x100000, b->seconds);
    if (cruise) m->full = ohb_weapon[OHB_ARM_CRUISE].speed;
    if (m->speed > m->full) m->speed = m->full;
    const int32_t up = pitch - m->angle[0], round = (int16_t)(uint16_t)(heading - m->angle[2]);
    if (m->age < 0x10000) agility = mul16(m->age, agility);
    else if (m->age > (cruise ? 0x30000 : 0x18000)) agility = 0, m->angle[0] = pitch, m->angle[2] = heading;
    const int32_t part = b->seconds / 4, turn = mul16(agility, part);
    m->angle[0] += mul16(up, turn), m->angle[2] += mul16(round, turn);
    const OhbSinCos h = ohb_angle((uint32_t)m->angle[2]), p = ohb_angle((uint32_t)m->angle[0]);
    const int32_t way[3] = { mul16(h.sine, p.cosine), -p.sine, mul16(h.cosine, p.cosine) };
    place(m->was, m->at);
    for (int i = 0; i < 3; i++) m->at[i] += mul16(m->speed, mul16(way[i], part));
    return way[1];
}
static void bursts(OhbBattle *b, OhbMissile *m);
/* A cruise missile keeps to the ground, and to what is above; when it dives at one of them, it goes off (0x4780B0). */
static void cruises(OhbBattle *b, OhbMissile *m, int32_t pitch, int32_t heading) {
    const int32_t fall = flies(b, m, pitch, heading);
    const OhbActor *a = m->target < 0 || m->target >= OHB_RIVAL ? NULL : &b->actors.actor[m->target];
    const int32_t off = b->actors.type[a ? a->type : 0].size / 2;
    const int32_t floor = off + ohb_below(&b->ground, m->at[0], m->at[1], m->at[2]);
    const int low = m->at[1] < floor;
    if (low) m->at[1] = floor;
    const int32_t roof = ohb_above(&b->ground, m->at[0], m->at[1], m->at[2]) - off;
    const int high = m->at[1] > roof;
    if (high) m->at[1] = roof;
    if ((fall < 0 ? -fall : fall) <= 64000 || (!low && !high)) return;
    const int32_t at[3] = { m->at[0], low ? ohb_below(&b->ground, m->at[0], m->at[1], m->at[2]) : ohb_above(&b->ground, m->at[0], m->at[1], m->at[2]), m->at[2] };
    m->speed = 0;
    ohb_blast(b, at, 0x10000, OHB_BLAST_AIR, OHB_BLAST_PIECES);
    ohb_blast_cloud(b, at, 0x10000, 3);
    OhbHit hit = { .when = 0x10000 };
    if (a) b->host.trace(b->host.who, m->at, a->at, 251, &hit);
    if (!hit.hit) ohb_actors_about(b, at, 0x100000, m->damage, OHB_ARM_CRUISE);
    if (!hit.hit && b->pilot) ohb_rivals_about(b, at, 0x100000, m->damage, -m->owner);
}

/* A MIRV bursts into ten that fly on by themselves; the guided one into eight, as many of which have targets as there are near. */
static void apart(OhbBattle *b, const OhbMissile *m, int32_t target, int32_t weapon, int32_t agility) {
    const int32_t at[3] = { m->at[0], m->at[1], m->at[2] }, pitch = chance(b) - 0x4000, heading = chance(b) & 0xFFFF;
    ohb_missile(b, at, (const int32_t[3]){ pitch, 0, heading }, target, m->damage, m->full, m->owner, m->speed / 2, weapon, agility);
}
static void bursts(OhbBattle *b, OhbMissile *m) {        /* 0x477B90, 0x477D10 */
    if (m->age <= 0x10000 || b->seconds <= 0) return;
    const int32_t at[3] = { m->at[0], m->at[1], m->at[2] };
    ohb_burst_round(b, at, 0);
    if (m->weapon == OHB_ARM_MIRV) {
        for (int i = 0; i < 10; i++) apart(b, m, -1, OHB_ARM_DEAD_ON, 0);
        m->speed = 0;
        ohb_actors_about(b, at, 0x200000, 0x8000, OHB_ARM_MIRV);
        if (b->pilot) ohb_rivals_about(b, at, 0x200000, 0x8000, -m->owner);
        return;
    }
    if (b->pilot && b->sides != OHB_TOGETHER) {          /* one for each whom he is against */
        int left = 8;
        for (int32_t i = 0; i < OHB_PILOTS; i++) if (ohb_against(b, -m->owner, i) && ohb_flies(b, i)) apart(b, m, OHB_RIVAL + i, OHB_ARM_VIPER, 0x30000), left--;
        while (left-- > 0) apart(b, m, -1, OHB_ARM_DEAD_ON, 0);
        m->speed = 0;
        return;
    }
    const int near = b->actors.nears;
    for (int i = 0; i < near; i++) {
        int32_t k = b->arms.pick;
        for (int n = 0; n < b->actors.actors; n++) {
            const OhbActor *a = &b->actors.actor[k];
            if (a->near && a->state != OHB_STATE_RUIN) break;
            if (++k >= b->actors.actors) k = 0;
        }
        b->arms.pick = k + 1 >= b->actors.actors ? 0 : k + 1;
        apart(b, m, k, OHB_ARM_VIPER, 0x30000);
    }
    for (int i = near; i < 8; i++) apart(b, m, -1, OHB_ARM_DEAD_ON, 0);
    m->speed = 0;
}
static void bursts_at_once(OhbBattle *b, OhbMissile *m) {
    if (m->weapon != OHB_ARM_MIRV && m->weapon != OHB_ARM_GUIDED_MIRV) return;
    OhbHit hit = { .when = 0x10000 };
    b->host.trace(b->host.who, m->was, m->at, 251, &hit);
    if (hit.hit) for (int i = 0; i < 3; i++) m->at[i] = hit.normal[i] + hit.at[i];
    m->age = 0x1FFFFF;
    bursts(b, m);
}
static void lost(OhbBattle *b, OhbMissile *m) { if (!m->target && !b->pilot) m->target = -1, b->host.followed(b->host.who); }
static void meets(OhbBattle *b, OhbMissile *m) {         /* 0x478C10 */
    const int32_t at[3] = { m->at[0], m->at[1], m->at[2] };
    int player;
    if (!hits(b, at, m->damage, m->weapon, m->owner, &player) && !player) return;
    m->speed = 0;
    bursts_at_once(b, m);
    lost(b, m);
}
static int crashes(OhbBattle *b, OhbMissile *m) {        /* 0x478910 */
    if (inside(b, m->at)) return 0;
    bursts_at_once(b, m);
    const int32_t at[3] = { m->at[0], m->at[1], m->at[2] };
    m->speed = 0;
    const int lamp = b->host.lamp(b->host.who, m->at, m->was);
    ohb_blast(b, at, 0x10000, OHB_BLAST_AIR, OHB_BLAST_PIECES);
    if (!lamp) ohb_blast_cloud(b, at, 0x10000, 3);
    if (m->owner <= 0) b->host.struck(b->host.who, m->at, m->weapon);
    lost(b, m);
    return 1;
}
static void trails(OhbBattle *b, OhbMissile *m) {        /* 0x478D90 */
    switch (m->weapon) {
    case OHB_ARM_DEAD_ON: case OHB_ARM_MIRV: case OHB_ARM_GUIDED_MIRV: {
        const OhbSinCos h = ohb_angle((uint32_t)m->angle[2]), p = ohb_angle((uint32_t)m->angle[0]);
        m->puff_in += 0x1000;
        ohb_burst(b, m->at, (const int32_t[3]){ -mul16(h.sine, p.cosine), p.sine, -mul16(h.cosine, p.cosine) }, 25, 500000, 0x20000, 1);
        break;
    }
    case OHB_ARM_VIPER: case OHB_ARM_CRUISE: case OHB_ARM_CLUSTER:
        ohb_puff(b, m->puff_at, m->at, 0x20000, 0x2000, 25000);
        place(m->puff_at, m->at);
        break;
    case OHB_ARM_SUPER:
        m->puff_in += 0x1000;
        ohb_burst_round(b, m->at, 1);
        break;
    }
}
/* Its target has hidden itself, or, one of several who fly, is not there any more. */
static int out_of_sight(const OhbBattle *b, const OhbMissile *m) {
    const int32_t pilot = !b->pilot ? -1 : m->owner > 0 ? m->target : m->target - OHB_RIVAL;
    if (pilot >= 0) return b->pilot[pilot].hidden || !ohb_flies(b, pilot);
    return m->owner > 0 ? b->hidden : b->actors.actor[m->target].hidden;
}
void ohb_missiles_step(OhbBattle *b) {
    for (OhbMissile *m = b->missile; m < b->missile + b->missiles; m++) for (int part = 0; part < 4 && m->speed; part++) {
        int32_t pitch, heading;
        by(b, m->owner);
        if (m->weapon == OHB_ARM_MIRV || m->weapon == OHB_ARM_GUIDED_MIRV) bursts(b, m);
        else if (m->weapon == OHB_ARM_SUPER) {
            const int32_t at[3] = { m->at[0], m->at[1], m->at[2] };
            ohb_actors_about(b, at, 0x100000, m->damage / 4, OHB_ARM_SUPER);
            if (b->pilot) ohb_rivals_about(b, at, 0x100000, m->damage / 4, -m->owner);
        }
        if (!m->speed) break;
        if (m->target >= 0 && out_of_sight(b, m)) m->target = -1;
        aims(b, m, &pitch, &heading);
        if (m->weapon == OHB_ARM_CRUISE) cruises(b, m, pitch, heading); else flies(b, m, pitch, heading);
        meets(b, m);
        crashes(b, m);
    }
    by_nobody(b);
    for (OhbMissile *m = b->missile; m < b->missile + b->missiles; m++) {
        if (!m->speed) continue;
        seen(b, OHB_SEEN_MISSILE, m);
        if (m->life < m->age) m->speed = 0; else m->age += b->seconds;
        m->puff_in -= b->seconds;
        if (m->puff_in < 0) trails(b, m);
    }
}

/* ---- mines ------------------------------------------------------------- */
static int32_t felt(const OhbMine *m, const int32_t at[3]) {   /* the nearer the worse, but never less than a quarter */
    int32_t d = m->reach - ohb_far(m->at, at);
    d = (int32_t)((int64_t)(d < 0 ? -d : d) * 0x10000 / m->reach);
    return mul16(d < 0x4000 ? 0x4000 : d, m->damage);
}
/* Several who fly: anyone who has once been away from it sets it off, he who has laid it as well. */
static void met(OhbBattle *b, OhbMine *m, const int32_t at[3]) {
    for (int32_t i = 0; i < OHB_PILOTS && m->on; i++) {
        const int32_t there[3] = { b->pilot[i].ship.at[0], b->pilot[i].ship.at[1], b->pilot[i].ship.at[2] };
        if (!ohb_flies(b, i)) m->armed &= ~(1 << i);
        else if (!ohb_within(m->at, there, m->reach)) m->armed |= 1 << i;
        else if (m->armed >> i & 1) {
            ohb_actors_about(b, at, 0x200000, m->damage, OHB_ARM_MIRV);
            ohb_pilot_hurt(b, i, felt(m, there), -m->owner);
            ohb_rivals_about(b, at, 0x200000, m->damage, -m->owner);
            m->on = 0;
        }
    }
}
void ohb_mines_step(OhbBattle *b) {
    for (OhbMine *m = b->mine; m < b->mine + OHB_MINES; m++) {
        if (!m->on) continue;
        const int32_t at[3] = { m->at[0], m->at[1], m->at[2] };
        by(b, m->owner), seen(b, OHB_SEEN_MINE, m);
        if (m->armed) m->angle[0] += mul16(0x4000, b->seconds), m->angle[1] += mul16(0x2000, b->seconds);
        else if (!b->pilot) m->armed = !ohb_within(m->at, b->ship.at, m->reach);
        if (b->pilot) met(b, m, at);
        else if (m->armed && ohb_within(m->at, b->ship.at, m->reach)) {
            const int32_t damage = felt(m, b->ship.at);
            ohb_actors_about(b, at, 0x200000, m->damage, OHB_ARM_MIRV);
            ohb_player_hurt(b, damage);
            m->on = 0;
        }
        for (int i = 0; i < b->actors.nears; i++) {
            OhbActor *a = ohb_actor_near(&b->actors, i);
            if (!ohb_within(m->at, a->at, m->reach)) continue;
            const int32_t there[3] = { a->at[0], a->at[1], a->at[2] };
            ohb_actor_hurt(b, a, felt(m, a->at), OHB_ARM_NONE, there);
            m->on = 0;
        }
        if (!m->on) ohb_blast(b, at, 100000, OHB_BLAST_AIR, OHB_BLAST_PIECES);
        m->age += b->seconds;
        if (m->life < m->age) {
            ohb_flash(b, m->at, 0x10000);
            m->life = 0, m->on = 0;
        }
    }
    by_nobody(b);
}
void ohb_mine_laid(OhbBattle *b, const int32_t at[3], int32_t reach, int32_t damage) {
    for (OhbMine *m = b->laid; m < b->laid + OHB_MINES; m++) if (!m->on) {
        *m = (OhbMine){ .on = 1, .at = { at[0], at[1], at[2] }, .reach = reach, .owner = 0x10000, .damage = damage, .life = 0x80000 };
        return;
    }
}
void ohb_laid_step(OhbBattle *b) {
    for (OhbMine *m = b->laid; m < b->laid + OHB_MINES; m++) {
        if (!m->on) continue;
        const int32_t at[3] = { m->at[0], m->at[1], m->at[2] };
        seen(b, OHB_SEEN_MINE, m);
        for (int32_t i = 0; b->pilot && i < OHB_PILOTS && m->on; i++) {
            const int32_t there[3] = { b->pilot[i].ship.at[0], b->pilot[i].ship.at[1], b->pilot[i].ship.at[2] };
            if (ohb_flies(b, i) && ohb_within(m->at, there, m->reach)) ohb_pilot_hurt(b, i, felt(m, there), -1), m->on = 0;
        }
        if (!b->pilot && ohb_within(m->at, b->ship.at, m->reach)) ohb_player_hurt(b, felt(m, b->ship.at)), m->on = 0;
        if (!m->on) ohb_blast(b, at, 100000, OHB_BLAST_AIR, OHB_BLAST_PIECES);
        m->age += b->seconds;
        if (m->life < m->age) ohb_blast(b, at, 100000, OHB_BLAST_AIR, OHB_BLAST_PIECES), m->on = m->life = 0;
    }
}
