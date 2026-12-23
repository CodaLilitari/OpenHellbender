/* gifts.c - see battle.h: what one picks up, and what it gives */
#include "battle.h"
#include "../data/objectives.h"
#include "../math/way.h"

#include <string.h>

static void say(OhbBattle *b, int32_t number) { b->host.say(b->host.who, number); }
static void show(OhbBattle *b, const char *text) { b->host.show(b->host.who, text, 0x10000); }
static void rings(OhbBattle *b) { b->host.sound(b->host.who, "power-1.wav", OHB_SOUND_BLAST, NULL); }

void ohb_gift_left(OhbBattle *b, const int32_t at[3], int32_t kind) {
    if (b->gifts >= OHB_GIFTS) return;
    OhbGift *g = &b->gift[b->gifts];
    const int32_t size = b->host.gift_size(b->host.who, kind);
    const int32_t low = ohb_below(&b->ground, at[0], at[1], at[2]) + size * 2, high = ohb_above(&b->ground, at[0], at[1], at[2]) - size * 2;
    memcpy(g->at, at, sizeof g->at), g->kind = kind, g->size = size;
    if (g->at[1] > b->clouds * 2) g->at[1] = b->clouds * 2;
    if (at[1] < low) g->at[1] = low;
    if (at[1] > high) g->at[1] = at[1] < low ? (high + low) / 2 : high;
    b->gifts++;
}

/* So much more of the hull, when some of it is gone. E.V.E. has another sentence for each case. */
static int mends(OhbBattle *b, int32_t more, int32_t enough, int whole, int some) {
    if (b->arms.hull > enough) { say(b, 78); return 0; }
    b->arms.hull += more;
    if (b->arms.hull > 0xFFFF) b->arms.hull = 0xFFFF, say(b, whole); else say(b, some);
    return 1;
}
static int charges(OhbBattle *b, int32_t more, const char *text, int32_t said_below) {
    if (b->arms.energy >= 0xFFFF) { say(b, 77); return 0; }
    if (b->arms.energy < said_below) show(b, text), say(b, 72);
    ohb_ship_energy(b, more);
    return 1;
}
int ohb_gift_taken(OhbBattle *b, OhbGift *g) {
    static const struct { int8_t weapon, says; int32_t more, against; } arms[] = {   /* against: with others, who want some too */
        [OHB_GIFT_RAPID_FIRE] = { OHB_ARM_RAPID_FIRE, 16, 100, 100 }, [OHB_GIFT_DISPERSION] = { OHB_ARM_DISPERSION, 14, 100, 100 }, [OHB_GIFT_DEAD_ON] = { OHB_ARM_DEAD_ON, 17, 20, 6 },
        [OHB_GIFT_VIPER] = { OHB_ARM_VIPER, 19, 20, 4 }, [OHB_GIFT_BION_FURY] = { OHB_ARM_VIPER, 19, 20, 4 }, [OHB_GIFT_GUIDED_MIRV] = { OHB_ARM_GUIDED_MIRV, 22, 1, 1 },
        [OHB_GIFT_CRUISE] = { OHB_ARM_CRUISE, 18, 5, 2 }, [OHB_GIFT_CLUSTER] = { OHB_ARM_CLUSTER, 20, 10, 2 }, [OHB_GIFT_MIRV] = { OHB_ARM_MIRV, 21, 1, 1 }, [OHB_GIFT_MINES] = { OHB_ARM_MINE, 23, 5, 5 } };
    const int against = b->pilot && b->sides != OHB_TOGETHER;
    enum { NEARLY = 60000 };
    int taken = 1;
    if (g->kind >= 0 && g->kind < (int32_t)(sizeof arms / sizeof *arms) && arms[g->kind].weapon) {
        b->arms.ammunition[arms[g->kind].weapon][0] += against ? arms[g->kind].against : arms[g->kind].more, say(b, arms[g->kind].says);
    } else switch (g->kind) {
    case OHB_GIFT_CLOAK: show(b, "Cloaking Device"); break;
    case OHB_GIFT_TURBO: b->arms.ammunition[OHB_ARM_TURBO][0] = 0xFFFF, show(b, "Afterburner Fuel"), rings(b); break;
    case OHB_GIFT_CAN: taken = mends(b, 0x4000, 0xFFF9, 66, 41); break;
    case OHB_GIFT_HULL: taken = mends(b, 0x4000, NEARLY, 75, 74); break;
    case OHB_GIFT_HULL_HALF:
        taken = mends(b, 0x8000, NEARLY, 75, 74);
        if (taken) show(b, "50% Damage Repair"), rings(b);
        break;
    case OHB_GIFT_HULL_WHOLE: taken = mends(b, 0x10000, NEARLY, 75, 74); break;
    case OHB_GIFT_ENERGY: taken = charges(b, 0x4000, "25% Energy Boost", 0x10000); break;
    case OHB_GIFT_ENERGY_HALF: taken = charges(b, 0x8000, "50% Energy Boost", 0x8000); break;
    case OHB_GIFT_ENERGY_FULL:
        if (b->arms.energy >= 0xFFFF) say(b, 77), taken = 0; else b->arms.energy = 0xFFFF, say(b, 39);
        break;
    case OHB_GIFT_MESSAGE: say(b, 85); break;
    default:
        if (g->kind < OHB_GIFT_PART || g->kind >= OHB_GIFT_KINDS) break;
        b->arms.parts |= 1 << (g->kind - OHB_GIFT_PART), say(b, 67);
        if (b->arms.parts != 0xFF) break;
        b->arms.ammunition[OHB_ARM_SUPER][0] = -1, b->arms.weapon = OHB_ARM_SUPER, say(b, 68);
    }
    if (taken) g->taken_for = 0, g->kind = (int32_t)((uint32_t)g->kind | 0x80000000u);
    return taken;
}
/* He is near enough to one: it is his, and when it was a message, that one is got. */
static void picks_up(OhbBattle *b, int i) {
    OhbGift *g = &b->gift[i];
    const int message = g->kind == OHB_GIFT_MESSAGE;
    if (!ohb_gift_taken(b, g)) return;
    for (int k = 0; message && k < OHB_GOALS; k++) if (b->goal[k].aim == OHB_MESSAGE && b->goal[k].number[0] == i) { b->goal[k].done = 1; break; }
}
/* Several who fly together: each of them can have each once, so nobody takes anything away from another. A message is one for all, and a part of the super weapon
 * is everybody's as soon as somebody has it. */
static void for_each(OhbBattle *b, int i) {
    OhbGift *g = &b->gift[i];
    const int32_t kind = g->kind;
    int32_t had = g->taken_for;
    for (int32_t p = 0; p < OHB_PILOTS && g->kind >= 0; p++) {
        if (had >> p & 1 || !ohb_flies(b, p) || !ohb_within(g->at, b->pilot[p].ship.at, g->size)) continue;
        ohb_as(b, p), picks_up(b, i), ohb_as(b, -1);
        if (g->kind >= 0 || kind == OHB_GIFT_MESSAGE) continue;
        for (int32_t k = 0; k < OHB_PILOTS && kind >= OHB_GIFT_PART; k++) if (k != p && b->pilot[k].here) g->kind = kind, ohb_as(b, k), ohb_gift_taken(b, g), ohb_as(b, -1);
        if (kind < OHB_GIFT_PART) g->kind = kind, g->taken_for = had |= 1 << p;
    }
}
/* Against each other whoever is near enough first gets it, and it is there again after two minutes. */
static void for_several(OhbBattle *b, int i) {
    OhbGift *g = &b->gift[i];
    if (b->sides == OHB_TOGETHER) { for_each(b, i); return; }
    if (g->kind < 0) {
        if ((g->taken_for += b->seconds) <= 0x780000) return;
        g->kind = (int32_t)((uint32_t)g->kind & 0x7FFFFFFFu);
        ohb_flash(b, g->at, g->size);
    }
    for (int32_t p = 0; p < OHB_PILOTS && g->kind >= 0; p++) {
        if (!ohb_flies(b, p) || !ohb_within(g->at, b->pilot[p].ship.at, g->size)) continue;
        ohb_as(b, p), picks_up(b, i), ohb_as(b, -1);
    }
}
void ohb_gifts_step(OhbBattle *b) {
    for (int i = 0; i < b->gifts; i++) {
        OhbGift *g = &b->gift[i];
        if (b->pilot) { for_several(b, i); continue; }
        if (g->kind < 0) continue;
        if (ohb_within(g->at, b->ship.at, g->size)) picks_up(b, i);
        else if (b->host.seen) b->host.seen(b->host.who, OHB_SEEN_GIFT, g);
    }
}
