/* blasts.c - see battle.h: explosions, and what they throw */
#include "battle.h"
#include "../math/angle.h"
#include "../math/way.h"

#include <stddef.h>

static int32_t chance(const OhbBattle *b) { return (b->host.flicker ? b->host.flicker : b->host.chance)(b->host.who); }   /* all of this is only seen and heard */
static void seen(const OhbBattle *b, OhbSeen what, const void *record) { if (b->host.seen) b->host.seen(b->host.who, what, record); }
static void light(const OhbBattle *b, const int32_t at[3], int32_t bright) { if (b->host.light) b->host.light(b->host.who, at, 92662, bright); }
static void place(int32_t to[3], const int32_t from[3]) { for (int i = 0; i < 3; i++) to[i] = from[i]; }
static int32_t below(const OhbBattle *b, const int32_t at[3]) { return ohb_below(&b->ground, at[0], at[1], at[2]); }
static int32_t above(const OhbBattle *b, const int32_t at[3]) { return ohb_above(&b->ground, at[0], at[1], at[2]); }
/* What is left of a time, and nothing below it. */
static int32_t shorter(int32_t left, int32_t seconds) { return left < seconds ? 0 : left - seconds; }

/* ---- explosions -------------------------------------------------------- */
void ohb_blast_noise(OhbBattle *b, const int32_t at[3]) {
    static const char *const sound[] = { "exp1.wav", "exp2.wav", "exp3.wav", "exp4.wav", "exp5.wav", "exp5.wav" };
    b->host.sound(b->host.who, sound[chance(b) * 5 / 0x7FFF], OHB_SOUND_BLAST, at);
}
OhbBlast *ohb_blast(OhbBattle *b, const int32_t at[3], int32_t size, OhbBlastKind kind, int how) {
    int slot = 0;
    for (int i = 0; i < OHB_BLASTS; i++) if (!b->blast[i].life) { slot = i; break; }
    OhbBlast *e = &b->blast[slot];
    e->pace = 0x10000;
    if (kind == OHB_BLAST_AIR_SOON) kind = OHB_BLAST_AIR, e->pace = chance(b) + 0x4000;
    const int low = kind == OHB_BLAST_GROUND || kind == OHB_BLAST_WATER;
    e->at[0] = at[0], e->at[2] = at[2];
    e->at[1] = low ? below(b, at) : at[1], e->size = low ? size * 2 : size;
    int pieces = chance(b) * 8 / 0x7FFF + 2;
    if (b->pieces == 2) pieces *= 2;
    if (how & OHB_BLAST_PIECES) while (pieces--) ohb_piece(b, at, !low);
    e->life = 0x20000, e->age = 0, e->kind = (int32_t)kind;
    if (how & OHB_BLAST_QUIET) { e->pace *= 2; return e; }
    ohb_blast_noise(b, at);
    return e;
}
void ohb_blast_cloud(OhbBattle *b, const int32_t at[3], int32_t size, int more) {
    while (more-- > 0) {
        int32_t there[3];
        for (int i = 0; i < 3; i++) there[i] = at[i] + mul16(size * 4, chance(b) - 0x4000);
        ohb_blast(b, there, size * 2, OHB_BLAST_AIR_SOON, 0);
    }
    ohb_blast(b, at, size * 4, OHB_BLAST_AIR_SOON, OHB_BLAST_PIECES);
}
void ohb_blasts_step(OhbBattle *b) {
    for (OhbBlast *e = b->blast; e < b->blast + OHB_BLASTS; e++) {
        if (e->life <= 0) continue;
        e->age += mul16(b->seconds, e->pace);
        if (e->age > e->life) { e->life = 0; continue; }
        seen(b, OHB_SEEN_BLAST, e);
        light(b, e->at, (int32_t)((int64_t)(e->life - e->age) * 0x10000 / e->life));
    }
}

/* ---- pieces, which bounce ---------------------------------------------- */
enum { FAST = 1000000 };
void ohb_piece(OhbBattle *b, const int32_t at[3], int any_way) {
    if (!b->pieces) return;
    OhbPiece *p = &b->piece[b->next_piece];
    if (++b->next_piece >= OHB_PIECES) b->next_piece = 0;
    place(p->at, at);
    p->pull = -0x100000;
    const int32_t up = any_way ? chance(b) - 0x4000 : chance(b) / 4 + 0x2000, heading = chance(b) * 2;
    const OhbSinCos h = ohb_angle((uint32_t)heading), u = ohb_angle((uint32_t)up);
    p->velocity[0] = mul16(mul16(FAST, h.cosine), u.cosine), p->velocity[1] = mul16(FAST, u.sine), p->velocity[2] = mul16(mul16(FAST, h.sine), u.cosine);
    p->angle[0] = p->angle[1] = p->angle[2] = 0;
    for (int i = 0; i < 3; i++) p->spin[i] = chance(b) * 4 - 0x10000;
    p->model = chance(b) * 4 / 0x7FFF;
    p->life = 0x30000;
}
static void bounce(OhbBattle *b, OhbPiece *p) {          /* 0x47EA10 */
    const int32_t roof = above(b, p->at);
    if (!b->pilot && roof < b->eye[1] && roof > p->at[1]) { p->life = 0; return; }   /* in the caves, and he is not */
    const int32_t ground = below(b, p->at);
    if (p->at[1] >= ground) return;
    p->at[1] = ground;
    const int cx = (int)((uint32_t)p->at[0] >> 19 & (OHB_CELLS - 1)), cz = (int)((uint32_t)p->at[2] >> 19 & (OHB_CELLS - 1));
    const int32_t fx = (p->at[0] & 0x7FFFF) >> 3, fz = (p->at[2] & 0x7FFFF) >> 3;
    int32_t n[3], *v = p->velocity;
    ohb_normal(&b->ground, OHB_HIT_GROUND, cx, cz, (cx ^ cz) & 1 ? 0x10000 - fx > fz : fz < fx, n);
    const int32_t back = (mul16(n[2], -v[2]) + mul16(n[1], -v[1]) + mul16(n[0], -v[0])) * 2;
    for (int i = 0; i < 3; i++) v[i] += mul16(back, n[i]);
}
void ohb_pieces_step(OhbBattle *b) {
    const int32_t s = b->seconds;
    for (OhbPiece *p = b->piece; p < b->piece + OHB_PIECES; p++) {
        if (!p->life) continue;
        p->velocity[1] += mul16(p->pull, s);
        for (int i = 0; i < 3; i++) p->at[i] += mul16(p->velocity[i], s), p->angle[i] += mul16(p->spin[i], s);
        bounce(b, p);
        seen(b, OHB_SEEN_PIECE, p);
        p->life = shorter(p->life, s);
    }
}

/* ---- flashes, smoke ---------------------------------------------------- */
void ohb_flash(OhbBattle *b, const int32_t at[3], int32_t size) {
    for (OhbFlash *f = b->flash; f < b->flash + OHB_FLASHES; f++) if (!f->life) {
        place(f->at, at), f->size = size, f->life = 0x8000;
        return;
    }
}
void ohb_flashes_step(OhbBattle *b) {
    for (OhbFlash *f = b->flash; f < b->flash + OHB_FLASHES; f++) {
        if (!f->life) continue;
        seen(b, OHB_SEEN_FLASH, f);
        f->life = shorter(f->life, b->seconds);
    }
}
void ohb_puff(OhbBattle *b, const int32_t from[3], const int32_t to[3], int32_t life, int32_t delay, int32_t look) {
    OhbPuff *p = &b->puff[b->next_puff];
    if (++b->next_puff >= OHB_PUFFS) b->next_puff = 0;
    place(p->from, from), place(p->to, to);
    p->life = life, p->delay = delay, p->look = look, p->age = 0;
    ohb_aim(from, to, &p->pitch, &p->heading);
}
void ohb_puffs_step(OhbBattle *b) {
    for (OhbPuff *p = b->puff; p < b->puff + OHB_PUFFS; p++) {
        if (p->life <= 0) continue;
        p->age += b->seconds;
        if (p->age > p->life) p->life = 0;
        else if (p->delay < p->age) seen(b, OHB_SEEN_PUFF, p);
    }
}

/* ---- sparks ------------------------------------------------------------ */
static OhbBurst *burst(OhbBattle *b, const int32_t at[3], int32_t life) {
    OhbBurst *s = &b->burst[b->next_burst];
    if (++b->next_burst >= OHB_BURSTS) b->next_burst = 0;
    s->unused = 0, place(s->at, at), s->size = 0x10000, s->age = 0, s->life = life;
    return s;
}
static OhbSpark *spark(OhbBattle *b, OhbBurst *of, int n, int32_t most, int32_t *speed) {
    OhbSpark *k = &of->spark[n];
    k->on = 1, k->age = 0, place(k->at, of->at);
    k->life = mul16(of->life, chance(b) % 0x6000 + 0x2000);
    *speed = mul16(chance(b) % 0x6000 + 0x2000, most);
    return k;
}
void ohb_burst(OhbBattle *b, const int32_t at[3], const int32_t way[3], int32_t sparks, int32_t most, int32_t life, int32_t bright) {
    OhbBurst *s = burst(b, at, life);
    s->sparks = sparks, s->stopped = b->host.moving(b->host.who, at), s->bright = bright;
    for (int i = 0; i < sparks; i++) {
        int32_t speed, to[3];
        OhbSpark *k = spark(b, s, i, most, &speed);
        for (int j = 0; j < 3; j++) to[j] = way[j] + (chance(b) & 0x1FFF) - 0x1000;
        for (int j = 0; j < 3; j++) k->velocity[j] = mul16(to[j], speed);
        k->look = 7;
    }
}
void ohb_burst_round(OhbBattle *b, const int32_t at[3], int two_colours) {
    OhbBurst *s = burst(b, at, two_colours ? 0x20000 : 0x40000);
    int n = 0;
    s->bright = 1, s->stopped = 0;
    for (int32_t pitch = -0x8000; pitch < 0x8000; pitch += 0x1000) for (int32_t heading = 0; heading < 0x10000; heading += 0x1000) {
        int32_t speed;
        OhbSpark *k = spark(b, s, n++, 2000000, &speed);
        const OhbSinCos h = ohb_angle((uint32_t)heading), p = ohb_angle((uint32_t)pitch);
        k->velocity[0] = mul16(mul16(h.sine, p.cosine), speed), k->velocity[1] = mul16(-p.sine, speed), k->velocity[2] = mul16(mul16(h.cosine, p.cosine), speed);
        k->look = two_colours && chance(b) & 1 ? 8 : 7;
    }
    s->sparks = n - 1;                                   /* the last of them never moves: the original's count is one short */
}
void ohb_bursts_step(OhbBattle *b) {
    const int32_t s = b->seconds;
    for (OhbBurst *e = b->burst; e < b->burst + OHB_BURSTS; e++) {
        if (e->life <= 0) continue;
        e->age += s;
        if (e->life < e->age) { e->life = 0; continue; }
        int left = 0;
        for (OhbSpark *k = e->spark; k < e->spark + e->sparks; k++) {   /* 0x401FB0 */
            if (k->on != 1) continue;
            k->age += s;
            if (k->life >= k->age) {
                k->velocity[1] -= mul16(k->velocity[1], 0x2000);
                for (int i = 0; i < 3; i++) k->at[i] += mul16(k->velocity[i], s);
                if (!e->stopped || (below(b, k->at) <= k->at[1] && above(b, k->at) >= k->at[1])) { left++; continue; }
            }
            k->on = 0;
        }
        seen(b, OHB_SEEN_BURST, e);
        if (e->bright) light(b, e->at, (int32_t)((int64_t)left * 0x10000 / (e->sparks + 1)));
    }
}
