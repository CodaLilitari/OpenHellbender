/* others.c - see battle.h: several who fly in one world, and what they do to each other */
#include "battle.h"
#include "../math/way.h"

#include <string.h>

/* What is the player's: out of the battle, or into it. */
static void change(OhbBattle *b, OhbPilot *p, int out) {
    #define HIS(kept, used) (out ? memcpy(&(kept), &(used), sizeof(kept)) : memcpy(&(used), &(kept), sizeof(kept)))
    HIS(p->ship, b->ship), HIS(p->quarry, *b->quarry), HIS(p->ahead, b->ahead), HIS(p->velocity, b->velocity), HIS(p->hidden, b->hidden), HIS(p->arms, b->arms);
    HIS(p->player, b->player), HIS(p->now, b->now), HIS(p->there, b->there), HIS(p->distance, b->distance), HIS(p->bearing, b->bearing), HIS(p->close, b->close);
    #undef HIS
    if (out) p->hit = b->hit ? 1 + (int32_t)(b->hit - b->actors.actor) : 0; else b->hit = p->hit ? &b->actors.actor[p->hit - 1] : NULL;
}
void ohb_as(OhbBattle *b, int32_t pilot) {
    if (!b->pilot || pilot == b->me) return;
    if (b->me >= 0) change(b, &b->pilot[b->me], 1);
    b->me = pilot;
    if (pilot >= 0) change(b, &b->pilot[pilot], 0), b->eye_heading = b->ship.angle[2];
}
int ohb_against(const OhbBattle *b, int32_t one, int32_t other) {
    return one != other && one >= 0 && other >= 0 && (b->sides == OHB_EACH || (b->sides == OHB_BY_TEAMS && b->pilot[one].team != b->pilot[other].team));
}
int ohb_flies(const OhbBattle *b, int32_t pilot) { return b->pilot[pilot].here && (pilot == b->me ? &b->arms : &b->pilot[pilot].arms)->hull > 0; }

/* ---- harm -------------------------------------------------------------- */
static void harm(OhbBattle *b, int32_t who, int32_t damage, int32_t by) {
    const int32_t was = b->me;
    ohb_as(b, who), b->by = by;
    ohb_player_hurt(b, damage);
    b->by = -1, ohb_as(b, was);
}
void ohb_pilot_hurt(OhbBattle *b, int32_t who, int32_t damage, int32_t by) { harm(b, who, damage, by); }
void ohb_pilot_lost(OhbBattle *b) {
    b->pilot[b->me].deaths++;
    if (ohb_against(b, b->by, b->me)) b->pilot[b->by].kills++;
    b->host.lost(b->host.who, b->me, b->by);
}
int ohb_rival_at(OhbBattle *b, const int32_t at[3], int32_t damage, int32_t by) {
    for (int32_t i = 0; i < OHB_PILOTS; i++) {
        const OhbPilot *p = &b->pilot[i];
        if (!ohb_against(b, by, i) || !ohb_flies(b, i) || p->player.struck || !ohb_within(p->ship.at, at, p->size)) continue;
        ohb_blast(b, p->ship.at, 60000, OHB_BLAST_AIR, OHB_BLAST_PIECES);
        harm(b, i, damage, by);
        return 1;
    }
    return 0;
}
int ohb_pilots_at(OhbBattle *b, const int32_t at[3], int32_t damage) {
    for (int32_t i = 0; i < OHB_PILOTS; i++) {
        const OhbPilot *p = &b->pilot[i];
        if (!ohb_flies(b, i) || p->player.struck || p->player.unhurt || !ohb_within(p->ship.at, at, 0x20000)) continue;
        harm(b, i, damage, -1);
        return 1;
    }
    return 0;
}
void ohb_rivals_about(OhbBattle *b, const int32_t at[3], int32_t reach, int32_t damage, int32_t by) {
    for (int32_t i = 0; i < OHB_PILOTS; i++) {
        const OhbPilot *p = &b->pilot[i];
        if (ohb_against(b, by, i) && ohb_flies(b, i) && !p->player.struck && ohb_within(p->ship.at, at, reach)) harm(b, i, damage, by);
    }
}

/* ---- who is where ------------------------------------------------------ */
int32_t ohb_nearest(const OhbBattle *b, const int32_t at[3], int32_t against) {
    int32_t who = -1, least = INT32_MAX;
    for (int32_t i = 0; i < OHB_PILOTS; i++) {
        if (!ohb_flies(b, i) || (against >= 0 && (!ohb_against(b, against, i) || b->pilot[i].hidden))) continue;
        const int32_t far = ohb_far(at, i == b->me ? b->ship.at : b->pilot[i].ship.at);
        if (far < least) who = i, least = far;
    }
    return who;
}
const OhbMissile *ohb_missile_after_pilot(const OhbBattle *b, int32_t pilot) {
    for (const OhbMissile *m = b->missile; m < b->missile + b->missiles; m++) if (m->speed && m->target == (m->owner > 0 ? pilot : OHB_RIVAL + pilot)) return m;
    return NULL;
}
