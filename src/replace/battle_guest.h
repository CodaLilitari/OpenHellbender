/* The original's shots, explosions and the rest, where they are in its memory,
 * for the engine's (src/engine/battle/battle.h). */
#ifndef OHB_BATTLE_GUEST_H
#define OHB_BATTLE_GUEST_H

#include <stddef.h>
#include "ground_guest.h"
#include "guest_call.h"
#include "../engine/battle/doings.h"

/* What it counts, at the addresses given. A function of the original's that is called in between may change them: they are put back before, and taken again after it. */
static const struct { uint32_t va, at; } k_battle[] = {
    #define AT(va, field) { va, (uint32_t)offsetof(OhbBattle, field) }
    AT(0x50F090, next_piece), AT(0x50E6F8, next_puff), AT(0x500210, next_burst), AT(0x50F028, lit),
    AT(0x5B3348, destroyed[0]), AT(0x5B3A1C, destroyed[1]), AT(0x5B3670, destroyed[2]), AT(0x512724, wards_lost), AT(0x512720, failed),
    AT(0x5B39EC, arms.hull), AT(0x62D63C, arms.energy), AT(0x62D678, arms.weapon_energy), AT(0x62D6E0, arms.shield),
    AT(0x612220, arms.weapon), AT(0x613C88, arms.weapon_before), AT(0x50E6FC, arms.target), AT(0x613C84, arms.charge),
    AT(0x50F020, arms.cloak_costs), AT(0x51261C, hidden), AT(0x5B36A4, player.struck), AT(0x512620, player.safe), AT(0x512618, player.gone), AT(0x62D630, player.falls),
    AT(0x51255C, player.look[0]), AT(0x512564, player.look[1]), AT(0x50CC64, player.dry),
    AT(0x50F034, arms.side), AT(0x50F088, arms.rack), AT(0x50F038, arms.spread), AT(0x50F030, arms.pick), AT(0x511B80, aside), AT(0x511C18, swarm),
    AT(0x671980, gifts), AT(0x6283AC, goals), AT(0x6283BC, now), AT(0x6283C0, distance), AT(0x59D118, bearing), AT(0x5125C8, won), AT(0x5125CC, all_done), AT(0x62D634, arms.parts)
    #undef AT
};
static inline void battle_in(OhbBattle *b) {
    for (size_t i = 0; i < sizeof k_battle / sizeof *k_battle; i++) memcpy((char *)b + k_battle[i].at, (const void *)ADDR(k_battle[i].va), 4);
    memcpy(b->arms.ammunition, (const void *)ADDR(0x61BCE0u), sizeof b->arms.ammunition);
    memcpy(&b->ship, (const void *)ADDR(0x5B3830u), sizeof b->ship);
}
static inline void battle_put(const OhbBattle *b) {
    for (size_t i = 0; i < sizeof k_battle / sizeof *k_battle; i++) memcpy((void *)ADDR(k_battle[i].va), (const char *)b + k_battle[i].at, 4);
    memcpy((void *)ADDR(0x61BCE0u), b->arms.ammunition, sizeof b->arms.ammunition);
    memcpy((void *)ADDR(0x5B3830u), &b->ship, sizeof b->ship);
    if (b->hit) MEM32(0x781840u) = guest_va(b->hit), MEM32(0x781844u) = guest_va(ohb_actor_type(&b->actors, b->hit));
}
#define ASK(function, ...) (battle_put((OhbBattle *)who), battle_answer((OhbBattle *)who, GUEST(function, __VA_ARGS__)))
static inline uint32_t battle_answer(OhbBattle *b, uint32_t answer) { battle_in(b); return answer; }

static inline int32_t battle_chance(void *who) {
    (void)who;
    g_esp -= 4u, MEM32(g_esp) = 0, sub_004ABA20();
    return (int32_t)g_eax;
}
static inline int battle_sound(void *who, const char *name, OhbSoundOf of, const int32_t at[3]) {
    static const int32_t here[3] = { -1, -1, -1 };
    const uint32_t esp = g_esp, place = guest_put(at ? at : here, 12), text = guest_put(name, (uint32_t)strlen(name) + 1u);
    (void)who;
    const int channel = (int)GUEST(sub_0041F0B0, text, (uint32_t)of, place);
    g_esp = esp;
    return channel;
}
static inline void battle_light(void *who, const int32_t at[3], int32_t reach, int32_t bright) {
    const uint32_t esp = g_esp, place = guest_put(at, 12);
    (void)who;
    GUEST(sub_0048A7F0, place, (uint32_t)reach, (uint32_t)bright);
    g_esp = esp;
}
static inline void battle_trace(void *who, const int32_t from[3], const int32_t to[3], uint32_t look_at, OhbHit *hit) {
    const uint32_t esp = g_esp, out = guest_put(hit, sizeof *hit), b = guest_put(to, 12), a = guest_put(from, 12);
    (void)who;
    GUEST(sub_004279B0, a, b, look_at, out);
    memcpy(hit, (const void *)ADDR(out), sizeof *hit);
    g_esp = esp;
}
static inline void battle_shaken(void *who) { (void)who; GUEST(sub_00483D60, 0), MEM32(0x50CC60u) = 0; }
static inline int battle_lamp(void *who, const int32_t at[3], const int32_t was[3]) {
    (void)who;
    return (int)GUEST(sub_0048C800, (uint32_t)at[2], (uint32_t)at[0], (uint32_t)at[1], (uint32_t)was[2], (uint32_t)was[0], (uint32_t)was[1]);
}
static inline void battle_corner(void *who, const OhbActorType *type, int32_t corner, int32_t out[3]) {
    const uint32_t esp = g_esp, to = guest_put(out, 12);
    (void)who;
    GUEST(sub_00406AC0, to, 0, guest_va(type), (uint32_t)corner);
    memcpy(out, (const void *)ADDR(to), 12);
    g_esp = esp;
}
static inline int battle_has_parts(void *who, const OhbActorType *type) { (void)who; return MEM32(type->model) == 38; }
static inline int battle_parts_hit(void *who, OhbActor *a, const int32_t at[3], int32_t damage) {
    const uint32_t esp = g_esp, place = guest_put(at, 12), actor = guest_va(a), parts = guest_va(a->part);
    const uint32_t model = ((const OhbActorType *)ADDR(MEM32(0x500748u) + 664u * (uint32_t)a->type))->model;
    ASK(sub_0046E460, parts, model);
    const int hit = (int)ASK(sub_0046E4F0, place, actor, guest_va(a->axis), model, (uint32_t)damage);
    if (hit) a->toughness = (int32_t)ASK(sub_0046E4A0, parts, model);
    g_esp = esp;
    return hit;
}
static inline void battle_say_of(void *who, const char *sound) {
    const uint32_t esp = g_esp, text = guest_put(sound, (uint32_t)strlen(sound) + 1u);
    (void)who;
    GUEST(sub_00454880, text);
    g_esp = esp;
}
static inline int32_t battle_gift_size(void *who, int32_t kind) {
    int32_t box[13] = { 0 };
    const uint32_t esp = g_esp, to = guest_put(box, sizeof box), from = GUEST(sub_00473EE0, to, MEM32(0x671990u + 4u * (uint32_t)kind));
    (void)who;
    memcpy(box, (const void *)ADDR(from), sizeof box);
    g_esp = esp;
    return box[9];
}
static inline void battle_begins(void *who, int32_t goal) { ASK(sub_00410C60, (uint32_t)goal); }
/* The track that is played: its name is at 0x666E1C, and at 0x628390 the one before a guardian's, if that was another (0x471A80, 0x4721B4). */
static inline void battle_music(void *who, const char *name) {
    char *now = (char *)ADDR(0x666E1Cu), *was = (char *)ADDR(0x628390u);
    (void)who;
    if (!name) {
        if (!*was) return;
        strcpy(now, was);
        if (!MEM32(0x5125B4u) || !GUEST(sub_0044B4F0, MEM32(0x667078u))) GUEST(sub_00451840, 0x666E1Cu);
    } else {
        if (!strcmp(now, name)) { *was = 0; return; }
        strcpy(was, now), strcpy(now, name);
        GUEST(sub_00451840, guest_va(name));
    }
    guest_call(sub_00451CF0, 0, NULL);
}
static inline void battle_say(void *who, int32_t number) { (void)who; GUEST(sub_00454730, (uint32_t)number, 0); }
static inline void battle_show(void *who, const char *text, int32_t seconds) {
    const uint32_t esp = g_esp, copy = guest_put(text, (uint32_t)strlen(text) + 1u);
    (void)who;
    GUEST(sub_00480EE0, copy, (uint32_t)seconds);
    g_esp = esp;
}
static inline void battle_followed(void *who) { (void)who; g_esp -= 4u, MEM32(g_esp) = 0, sub_0044ECF0(); }
static inline void battle_armed(void *who) { (void)who; MEM32(0x674D74u) = 0x140000, MEM32(0x674D68u) = 0, MEM32(0x5017C4u) = 9; }
/* The turbo's noise begins, and then gets higher: its channel is at 0x655240 + 96 * number (0x47D6A0). */
static inline void battle_turbo(void *who, int on) {
    if (!on) {
        if (!MEM32(0x61AD7Cu)) return;
        const int32_t channel = (int32_t)GUEST(sub_0041F2A0, 0, OHB_SOUND_TURBO);
        MEM32(0x6136F0u) = (uint32_t)channel;
        if (channel >= 0) for (uint32_t i = 0; i < 3; i++) MEM32((i ? 0x655290u + 4u * i : 0x655240u) + 96u * (uint32_t)channel) = 0;
        MEM32(0x61AD7Cu) = 0;
        battle_sound(who, "shut-dn7.wav", OHB_SOUND_NEAR, NULL);
        return;
    }
    if (!MEM32(0x61AD7Cu)) {
        battle_sound(who, "blast7.wav", OHB_SOUND_NEAR, NULL);
        const int channel = battle_sound(who, "engine4.wav", OHB_SOUND_TURBO, NULL);
        MEM32(0x6136F0u) = (uint32_t)channel;
        if (channel != -1) MEM32(0x61AD7Cu) = 1, MEM32(0x65525Cu + 96u * (uint32_t)channel) = 1;
    }
    if (!MEM32(0x61AD7Cu)) return;
    const int channel = (int)GUEST(sub_0041F2A0, 0, OHB_SOUND_TURBO);
    MEM32(0x6136F0u) = (uint32_t)channel;
    if (channel < 0) return;
    const uint32_t pitch = 0x655250u + 96u * (uint32_t)channel;
    MEM32(pitch) += 200u;
    if ((int32_t)MEM32(pitch) > 22050) MEM32(pitch) = 22050;
}
static inline void battle_struck(void *who, const int32_t at[3], int32_t weapon) {
    ASK(sub_00410B80, (uint32_t)at[2], (uint32_t)at[0], (uint32_t)at[1], (uint32_t)weapon);
}
static inline int battle_moving(void *who, const int32_t at[3]) {
    const uint32_t esp = g_esp, out = guest_put(&(uint32_t){ 0 }, 4);
    (void)who;
    const int moves = GUEST(sub_00412310, (uint32_t)at[0], (uint32_t)at[1], (uint32_t)at[2], out) || GUEST(sub_004123F0, (uint32_t)at[0], (uint32_t)at[1], (uint32_t)at[2], out);
    g_esp = esp;
    return moves;
}
static inline int battle_in_sight(void *who, const int32_t at[3]) { (void)who; return GUEST(sub_0042F710, (uint32_t)at[0], (uint32_t)at[1], (uint32_t)at[2], 0) == 1; }
/* What the original draws there and then: a model in its place, or something that a function of its own draws later. */
static inline void battle_seen(void *who, OhbSeen what, const void *record) {
    static const uint32_t later[] = { [OHB_SEEN_BLAST] = 0x477790u, [OHB_SEEN_PUFF] = 0x479040u, [OHB_SEEN_FLASH] = 0x47EF30u, [OHB_SEEN_BURST] = 0x401C90u, [OHB_SEEN_GIFT] = 0x4266C0u };
    const uint32_t esp = g_esp;
    const int32_t to_eye[3] = { (int32_t)MEM32(0x5B37C8u), 0, (int32_t)MEM32(0x5B37C4u) }, *at = NULL, *angle = to_eye;
    int32_t place[6], size = 0x10000;
    uint32_t model = 0;
    (void)who;
    switch (what) {
    case OHB_SEEN_SHOT: {
        const OhbShot *s = (const OhbShot *)record;
        const int32_t w = s->weapon;
        at = s->at;
        if (w == OHB_ARM_VALKYRIE) MEM32(0x50F024u) = MEM32(0x50F024u) + 1u >= 3u ? 0u : MEM32(0x50F024u) + 1u, model = MEM32(0x61AD70u + 4u * MEM32(0x50F024u));
        else model = MEM32(0x61BC60u + 4u * (uint32_t)w);
        if (w != 2 && w != 4 && !(w >= 9 && w <= 16)) angle = s->angle;   /* the others look to whoever looks */
        break;
    }
    case OHB_SEEN_MISSILE: at = ((const OhbMissile *)record)->at, angle = ((const OhbMissile *)record)->angle, model = MEM32(0x61BC60u + 4u * (uint32_t)((const OhbMissile *)record)->weapon); break;
    case OHB_SEEN_PIECE:   at = ((const OhbPiece *)record)->at, angle = ((const OhbPiece *)record)->angle, model = MEM32(0x61D0A0u + 4u * (uint32_t)((const OhbPiece *)record)->model); break;
    case OHB_SEEN_MINE:    at = ((const OhbMine *)record)->at, model = MEM32(0x61ADB4u), size = (int32_t)MEM32(0x61ADA4u); break;
    case OHB_SEEN_BLAST:   at = ((const OhbBlast *)record)->at, size = ((const OhbBlast *)record)->size; break;
    case OHB_SEEN_PUFF:    at = ((const OhbPuff *)record)->to; break;
    case OHB_SEEN_BURST:   at = ((const OhbBurst *)record)->at, size = ((const OhbBurst *)record)->size; break;
    case OHB_SEEN_GIFT:    at = ((const OhbGift *)record)->at, size = ((const OhbGift *)record)->size; break;
    case OHB_SEEN_FLASH:   at = ((const OhbFlash *)record)->at, size = ((const OhbFlash *)record)->size; break;
    }
    memcpy(place, at, 12), memcpy(place + 3, angle, 12);
    if (what == OHB_SEEN_MINE) place[3] = ((const OhbMine *)record)->angle[0], place[4] = 0, place[5] = ((const OhbMine *)record)->angle[1];
    const uint32_t there = guest_put(place, sizeof place);
    if (what < sizeof later / sizeof *later && later[what]) GUEST(sub_0042FA90, later[what], guest_va(record), there, (uint32_t)size);
    else GUEST(sub_0042F910, there, model, (uint32_t)size);
    g_esp = esp;
}

static inline void battle_take(OhbBattle *b) {
    *b = (OhbBattle){
        .shot = (OhbShot *)ADDR(0x614570u), .missile = (OhbMissile *)ADDR(0x613700u), .shots = OHB_SHOTS, .ours = OHB_SHOTS / 2, .missiles = OHB_MISSILES, .blast = (OhbBlast *)ADDR(0x612230u), .piece = (OhbPiece *)ADDR(0x613CD0u),
        .puff = (OhbPuff *)ADDR(0x612430u), .mine = (OhbMine *)ADDR(0x61BDE0u), .laid = (OhbMine *)ADDR(0x5C00E0u), .flash = (OhbFlash *)ADDR(0x6144D0u), .burst = (OhbBurst *)ADDR(0x7B3550u),
        .gift = (OhbGift *)ADDR(0x66FD60u), .goal = (OhbGoal *)ADDR(0x625140u),
        .pieces = (int32_t)MEM32(0x5126C8u), .ahead = (int32_t)MEM32(0x50CC50u), .outside = MEM32(0x512568u) != 0, .quarry = (OhbBody *)ADDR(0x59D160u),
        .alone = MEM32(0x503C6Cu) == 1, .clouds = (int32_t)MEM32(0x5055D4u),
        .player = { .unhurt = (int32_t)MEM32(0x512570u), .easy = !MEM32(0x512628u), .rate = (int32_t *)ADDR(0x50CC54u) },
        .actors = { (OhbActor *)ADDR(MEM32(0x50074Cu)), (const OhbActorType *)ADDR(MEM32(0x500748u)), (int32_t)MEM32(0x781848u), (int32_t)MEM32(0x781850u),
                    (const uint32_t *)ADDR(0x781070u), (int32_t)MEM32(0x7B3540u), MEM32(0x50074Cu), sizeof(OhbActor) },
        .ground = guest_heights(), .path = (const OhbPath *)ADDR(0x5B3A20u), .cells = (const uint8_t *)ADDR(0x6210D0u), .route = (uint8_t *)ADDR(0x592C70u), .eye = (const int32_t *)ADDR(0x5B37CCu), .eye_heading = (int32_t)MEM32(0x5B37C4u), .seconds = (int32_t)MEM32(0x59D14Cu),
        .host = { b, battle_chance, battle_sound, battle_seen, battle_light, battle_shaken, battle_trace, battle_struck, battle_moving, battle_lamp,
                  battle_corner, battle_has_parts, battle_parts_hit, battle_say_of, battle_gift_size, battle_begins, battle_music, battle_say, battle_show, battle_followed, battle_turbo, battle_armed, battle_in_sight }
    };
    memcpy(b->velocity, (const void *)ADDR(0x5B3A00u), sizeof b->velocity);
    battle_in(b);
}
/* None of this is for a game with others, whose shots go to them too, nor for a tunnel, which has no ground: none of the missions is one. */
static inline int battle_not_ours(void) { return MEM32(0x5B3340u) || MEM32(0x5125E4u) == 1; }
#define BATTLE(va, lifted) \
    if (battle_not_ours()) { lifted(); return; } \
    OR_LIFTED(va, lifted); \
    ENTER(va); \
    OhbBattle b; \
    battle_take(&b)

#endif
