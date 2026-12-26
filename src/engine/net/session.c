/* session.c - see session.h */
#include "session.h"
#include "pack.h"
#include "../math/way.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum { SECOND = 1000000, SILENT = 8 * SECOND, KNOCK_EACH = SECOND / 4, NO_FASTER = SECOND / 75, NO_SLOWER = SECOND / 20, WINDOW = 30, EARLY = 1, MANY_STEPS = 48, AT_ONCE = 4, KNOCK_SIZE = 96, SUM = 4, ROSTER_EACH = 2 * SECOND };
enum { KNOCK = 1, COOKIE, COME_IN, NO, PLAY, BYE, SEEK, FOUND };                       /* packets */
enum { SETUP = 1, ROSTER, GO, HALT, STATE, PART, LINE, TAUNT, ME, LOADED, STATE_AGAIN };   /* letters */
static const uint8_t k_magic[4] = { 'O', 'H', 'B', OHB_FLIGHTS_VERSION };

/* HalfSipHash: a number of an address and another number that only this machine can make, and nobody finds the secret out from it. Never 0. */
static uint32_t hidden(const OhbSession *s, const OhbAddress *at, uint32_t number) {
    uint32_t v[4] = { s->secret[0], s->secret[1], 0x6C796765u ^ s->secret[0], 0x74656462u ^ s->secret[1] }, words[10] = { number, at->size };
    #define TURN(a, b) ((a) << (b) | (a) >> (32 - (b)))
    memcpy(words + 2, at->is, sizeof at->is);
    for (int i = 0; i < 12; i++) {
        const uint32_t word = i < 10 ? words[i] : 0;
        if (i == 10) v[2] ^= 0xFF;
        v[3] ^= word;
        for (int k = 0; k < 2; k++) {
            v[0] += v[1], v[1] = TURN(v[1], 5) ^ v[0], v[0] = TURN(v[0], 16), v[2] += v[3], v[3] = TURN(v[3], 8) ^ v[2];
            v[0] += v[3], v[3] = TURN(v[3], 7) ^ v[0], v[2] += v[1], v[1] = TURN(v[1], 13) ^ v[2], v[2] = TURN(v[2], 16);
        }
        v[0] ^= word;
    }
    #undef TURN
    return (v[1] ^ v[3]) | 1;
}
static double step_time(void) { return (double)SECOND / OHB_STEPS; }
static uint32_t any(OhbSession *s) { static const OhbAddress nowhere; return hidden(s, &nowhere, ++s->anys); }   /* another one each time, and nobody can tell the next from the last */
static void name_of(char *to, const char *from, size_t room) { memset(to, 0, room), snprintf(to, room, "%s", from); }
static uint8_t card(const OhbSeat *a) { return (uint8_t)((a->looks < 1 || a->looks > OHB_LOOKS ? 1 : a->looks) | (a->team & 3) << 4); }
static void tells(const OhbSession *s, OhbTold what, int who, int number, const char *text) { if (s->host.told) s->host.told(s->host.ctx, what, who, number, text); }
static int same_place(const OhbAddress *a, const OhbAddress *b) { return a->size == b->size && !memcmp(a->is, b->is, a->size); }

/* ---- packets and letters ----------------------------------------------- */
uint32_t ohb_packet_sum(const uint8_t *bytes, int size) {   /* FNV-1a: no single byte changes without it */
    uint32_t sum = 2166136261u;
    for (int i = 0; i < size; i++) sum = (sum ^ bytes[i]) * 16777619u;
    return sum;
}
static OhbWriter packet(uint8_t *out, int kind) {
    OhbWriter w = { out, out + OHB_PACKET - SUM, 0 };
    ohb_put_bytes(&w, k_magic, sizeof k_magic), ohb_put(&w, (uint32_t)kind, 1);
    return w;
}
static int sealed(uint8_t *out, OhbWriter *w) {          /* its size, or 0 */
    if (w->bad) return 0;
    w->end += SUM, ohb_put(w, ohb_packet_sum(out, (int)(w->at - out)), SUM);
    return (int)(w->at - out);
}
static int is_whole(const uint8_t *bytes, int size) {
    OhbReader r = { bytes + size - SUM, bytes + size, 0 };
    return ohb_get(&r, SUM) == ohb_packet_sum(bytes, size - SUM);
}
static void posts(OhbSession *s, const OhbAddress *to, uint8_t *out, OhbWriter *w) {
    const int size = sealed(out, w);
    if (!size) return;
    s->packets_out++, s->bytes_out += (uint64_t)size;
    s->host.send(s->host.ctx, to, out, size);
}
typedef struct { uint8_t bytes[OHB_LETTER]; OhbWriter w; } Letter;
static OhbWriter *letter(Letter *l, int kind) {
    l->w = (OhbWriter){ l->bytes, l->bytes + sizeof l->bytes, 0 };
    ohb_put(&l->w, (uint32_t)kind, 1);
    return &l->w;
}
static void to_line(OhbLine *l, const Letter *what) { if (l->used && !what->w.bad) ohb_post_send(&l->post, what->bytes, (int)(what->w.at - what->bytes)); }
static void to_all(OhbSession *s, const Letter *what, int but) { for (int i = 0; i < OHB_PILOTS; i++) if (i != but) to_line(&s->line[i], what); }

static void put_set(OhbWriter *w, const OhbSetUp *set) {
    ohb_put_text(w, set->name), ohb_put_text(w, set->level), ohb_put(w, set->sides, 1), ohb_put_some(w, (uint32_t)set->kills), ohb_put_some(w, (uint32_t)set->seconds), ohb_put(w, set->difficulty, 1);
}
static void get_set(OhbReader *r, OhbSetUp *set) {
    ohb_get_text(r, set->name, sizeof set->name), ohb_get_text(r, set->level, sizeof set->level);
    set->sides = (uint8_t)(ohb_get(r, 1) % 3), set->kills = (int32_t)(ohb_get_some(r) & 0xFFFF), set->seconds = (int32_t)(ohb_get_some(r) & 0x7FFF), set->difficulty = (uint8_t)(ohb_get(r, 1) & 3);
}
static void send_set(OhbSession *s, OhbLine *one) {
    Letter l;
    put_set(letter(&l, SETUP), &s->set);
    if (one) to_line(one, &l); else to_all(s, &l, -1);
}
static void send_roster(OhbSession *s) {
    Letter l;
    OhbWriter *w = letter(&l, ROSTER);
    for (int i = 0; i < OHB_PILOTS; i++) {
        const OhbSeat *a = &s->seat[i];
        ohb_put(w, (uint32_t)a->of, 1);
        if (a->of == OHB_SEAT_FREE) continue;
        ohb_put_text(w, a->name), ohb_put(w, card(a), 1), ohb_put(w, (uint32_t)(a->ready | a->flies << 1 | a->skill << 2), 1), ohb_put_some(w, (uint32_t)(a->ping + 1));
    }
    to_all(s, &l, -1);
}
static void send_go(OhbSession *s, OhbLine *one) {
    Letter l;
    OhbWriter *w = letter(&l, GO);
    ohb_put_some(w, s->fight), put_set(w, &s->set), ohb_put(w, s->rules.chance, 4);
    one->loaded = one->settled = 0, one->newest = one->has = 0;
    to_line(one, &l);
}

/* What all of them ask in a step; most of it goes on as it was, and then it takes a byte. */
static void put_ask(OhbWriter *w, const OhbAsk *a, const OhbAsk *was) {
    const uint32_t how = (a->turn != was->turn) | (a->up != was->up) << 1 | (a->roll != was->roll) << 2 | (a->does != was->does) << 3 | (a->chosen != was->chosen) << 4 | (a->here != was->here) << 5;
    ohb_put(w, how, 1);
    if (how & 1) ohb_put_near(w, a->turn - was->turn);
    if (how & 2) ohb_put_near(w, a->up - was->up);
    if (how & 4) ohb_put_near(w, a->roll - was->roll);
    if (how & 8) ohb_put_some(w, (uint32_t)(a->does ^ was->does));
    if (how & 16) ohb_put(w, a->chosen, 1);
    if (how & 32) ohb_put(w, a->here, 1);
}
static OhbAsk get_ask(OhbReader *r, const OhbAsk *was) {
    OhbAsk a = *was;
    const uint32_t how = ohb_get(r, 1);
    if (how & 1) a.turn = (int16_t)(a.turn + ohb_get_near(r));
    if (how & 2) a.up = (int16_t)(a.up + ohb_get_near(r));
    if (how & 4) a.roll = (int16_t)(a.roll + ohb_get_near(r));
    if (how & 8) a.does ^= (uint16_t)ohb_get_some(r);
    if (how & 16) a.chosen = (uint8_t)ohb_get(r, 1);
    if (how & 32) a.here = (uint8_t)ohb_get(r, 1);
    return a;
}
static int same_ask(const OhbAsk *a, const OhbAsk *b) { return !memcmp(a, b, sizeof *a); }
static void put_step(OhbWriter *w, const OhbAsk a[OHB_PILOTS], const OhbAsk was[OHB_PILOTS]) {
    OhbAsk on[OHB_PILOTS];
    uint32_t others = 0;
    for (int i = 0; i < OHB_PILOTS; i++) on[i] = ohb_ask_on(was[i]), others |= (uint32_t)!same_ask(&a[i], &on[i]) << i;
    ohb_put(w, others, 1);
    for (int i = 0; i < OHB_PILOTS; i++) if (others >> i & 1) put_ask(w, &a[i], &on[i]);
}
static void get_step(OhbReader *r, OhbAsk a[OHB_PILOTS], const OhbAsk was[OHB_PILOTS]) {
    const uint32_t others = ohb_get(r, 1);
    for (int i = 0; i < OHB_PILOTS; i++) {
        a[i] = ohb_ask_on(was[i]);
        if (others >> i & 1) a[i] = get_ask(r, &a[i]);
    }
}

/* ---- the host settles a step ------------------------------------------- */
static OhbAsk his(OhbLine *l, uint32_t step) {
    OhbAsk a = l->asks[step % OHB_PAST];
    if (l->asked[step % OHB_PAST] != step) a = ohb_ask_on(l->last), l->lates++;
    a.does |= l->late.does;
    if (!a.chosen) a.chosen = l->late.chosen;
    memset(&l->late, 0, sizeof l->late);
    const int32_t early = (int32_t)(l->newest - step);
    if (early < l->least) l->least = early;
    if (++l->steps >= WINDOW) l->slack = l->least, l->windows++, l->steps = 0, l->least = INT32_MAX;
    return l->last = a;
}
static void who_was_lost(const OhbSession *s) {
    const OhbScene *scene = s->truth.scene;
    for (int i = 0; i < scene->losses; i++) tells(s, OHB_TOLD_LOST, scene->loss[i].who, scene->loss[i].by, "");
}
static uint32_t sum_of(OhbSession *s, OhbFlight *f) {
    const size_t needs = ohb_match_keep(f, OHB_SAME_BYTES, NULL, 0) + 65536;
    if (needs > s->room_size) {
        uint8_t *more = (uint8_t *)realloc(s->room, needs);
        if (!more) return 0;
        s->room = more, s->room_size = needs;
    }
    return ohb_match_sum(f, s->room, s->room_size);
}
/* Eight programs fight for two seconds, the same everywhere, and then it is as it was. */
static uint32_t tries(OhbSession *s, OhbFlight *f) {
    OhbBot bot[OHB_PILOTS];
    OhbAsk ask[OHB_PILOTS] = { { 0 } };
    uint32_t sum = ohb_match_level(f) * 31 + sum_of(s, f);
    const size_t size = ohb_match_keep(f, OHB_SAME_BYTES, NULL, 0);
    uint8_t *was = (uint8_t *)malloc(size);
    if (!was) return 0;
    ohb_match_keep(f, OHB_SAME_BYTES, was, size);
    for (int i = 0; i < OHB_PILOTS; i++) ohb_bot_begin(&bot[i], 1996 + (uint32_t)i, 3);
    for (int n = 0; n < 2 * OHB_STEPS; n++) {
        for (int i = 0; i < OHB_PILOTS; i++) ask[i] = f->scene->pilot[i].here ? ohb_bot_asks(&bot[i], NULL, f, i, -1) : ask[i], ask[i].here = (uint8_t)(1 + i);
        ohb_match_step(f, ask);
    }
    sum = sum * 31 + sum_of(s, f);
    ohb_match_keep_back(f, OHB_SAME_BYTES, was, size), free(was);
    return sum;
}
static void sums(OhbSession *s) {
    if (s->settled % OHB_STEPS) return;
    const uint32_t k = s->settled / OHB_STEPS % 8;
    s->sum[k] = sum_of(s, &s->truth), s->sum_of[k] = s->settled;
}
/* The nearest to that one of the players who fly, or -1. */
static int player_by(const OhbSession *s, int pilot) {
    const OhbSeveral *m = &s->truth.several;
    int best = -1;
    for (int i = 0; i < OHB_PILOTS; i++) if (s->seat[i].of == OHB_SEAT_PLAYER && ohb_flies(&s->truth.scene->battle, i) &&
                                             (best < 0 || ohb_far(m->ship[pilot].at, m->ship[i].at) < ohb_far(m->ship[pilot].at, m->ship[best].at))) best = i;
    return best;
}
static void settle(OhbSession *s, OhbAsk mine) {
    const uint32_t step = s->settled + 1;
    OhbAsk *all = s->sure[step % OHB_PAST];
    for (int i = 0; i < OHB_PILOTS; i++) {
        OhbSeat *seat = &s->seat[i];
        OhbLine *l = &s->line[i];
        memset(&all[i], 0, sizeof all[i]);
        if (i == s->me) all[i] = mine;
        else if (seat->of == OHB_SEAT_BOT) all[i] = ohb_bot_asks(&s->bot[i], s->ways, &s->truth, i, player_by(s, i));
        else if (seat->of == OHB_SEAT_PLAYER && l->settled && l->newest) all[i] = his(l, step);
        else continue;
        seat->flies = 1, all[i].here = card(seat);
    }
    s->is_sure[step % OHB_PAST] = step;
    ohb_match_step(&s->truth, all);
    s->settled = s->have = step, s->step = step + 1;
    sums(s), who_was_lost(s);
    if (s->host.flown) s->host.flown(s->host.ctx, &s->truth, step, 0);
}

/* ---- the others fly ahead of it ---------------------------------------- */
/* What is thought to be asked in a step that is not settled: each goes on with what he did last, and I ask for what I asked for. */
static void think(OhbSession *s, uint32_t step) {
    OhbAsk *all = s->thought[step % OHB_PAST];
    const OhbAsk *last = s->sure[s->settled % OHB_PAST];
    for (int i = 0; i < OHB_PILOTS; i++) all[i] = ohb_ask_on(last[i]);
    if (s->me >= 0 && last[s->me].here) all[s->me] = s->mine[step % OHB_PAST], all[s->me].here = card(&s->seat[s->me]);
}
static void moves_off(OhbOff *o, const OhbFrame *was, const OhbFrame *is, int32_t far) {
    const float *a[3] = { was->right, was->up, was->ahead }, *b[3] = { is->right, is->up, is->ahead };
    for (int i = 0; i < 3; i++) {
        o->at[i] += (float)(int32_t)(((uint32_t)was->at[i] - (uint32_t)is->at[i]) << 6) / 64.0f / 65536.0f;
        if (o->at[i] > (float)far || o->at[i] < (float)-far) { memset(o, 0, sizeof *o); return; }   /* somewhere else altogether: he has another ship */
        for (int k = 0; k < 3; k++) o->axis[i][k] += a[i][k] - b[i][k];
    }
}
/* From what is settled, the same steps once more. */
static void once_more(OhbSession *s) {
    OhbFrame was[OHB_PILOTS];
    OhbScene *scene = s->ahead.scene;
    int here[OHB_PILOTS];
    for (int i = 0; i < OHB_PILOTS; i++) here[i] = scene->pilot[i].here, was[i] = ohb_match_ship(&s->ahead, i, 1);
    const size_t n = ohb_match_keep(&s->truth, OHB_SAME_BYTES, s->room, s->room_size);
    if (n > s->room_size || !ohb_match_keep_back(&s->ahead, OHB_SAME_BYTES, s->room, n)) return;   /* it is one of ours: it always can */
    s->again = 0, s->agains++;
    for (uint32_t step = s->settled + 1; step < s->step; step++) {
        think(s, step), ohb_match_step(&s->ahead, s->thought[step % OHB_PAST]), s->redone++;
        if (s->host.flown) s->host.flown(s->host.ctx, &s->ahead, step, (int)s->agains);
    }
    for (int i = 0; i < OHB_PILOTS; i++) {
        const OhbFrame is = ohb_match_ship(&s->ahead, i, 1);
        if (here[i] && scene->pilot[i].here) moves_off(&s->off[i], &was[i], &is, 12); else memset(&s->off[i], 0, sizeof s->off[i]);
    }
}
static void send_again(OhbSession *s) {
    Letter l;
    letter(&l, STATE_AGAIN);
    to_line(&s->line[0], &l), s->lost_steps++, s->asks_state = 1;
}
/* So far ahead that what is asked from now on gets there in time, as far as the ping tells. What the host says of the asks before that is of no use. */
static void jumps_ahead(OhbSession *s) {
    const int64_t ping = s->line[0].ping ? s->line[0].ping : SECOND / 10;
    const uint32_t to = s->have + 3 + (uint32_t)((double)ping / step_time());
    if (to > s->step) s->step = to;
    s->shift = 0, s->quiet = s->windows + 3;
}
/* What has been settled since then. */
static void catch_up(OhbSession *s) {
    if (s->phase != OHB_FIGHTS || s->hosts) return;
    while (s->is_sure[(s->settled + 1) % OHB_PAST] == s->settled + 1) {
        const uint32_t step = ++s->settled;
        ohb_match_step(&s->truth, s->sure[step % OHB_PAST]);
        sums(s), who_was_lost(s);
        s->again |= step >= s->step || memcmp(s->sure[step % OHB_PAST], s->thought[step % OHB_PAST], sizeof s->sure[0]);
    }
    if (s->step <= s->settled) jumps_ahead(s);           /* it has fallen behind altogether */
    const uint32_t k = s->his_sum_of / OHB_STEPS % 8;
    if (s->his_sum_of && s->sum_of[k] == s->his_sum_of && s->sum[k] != s->his_sum && !s->asks_state) send_again(s);
    if (s->again) once_more(s);
}
static void fly_ahead(OhbSession *s, OhbAsk mine) {
    if (s->phase != OHB_FIGHTS || s->step - s->settled > OHB_AHEAD) return;   /* nothing has come for a second: it waits */
    const uint32_t step = s->step++;
    s->mine[step % OHB_PAST] = mine;
    think(s, step);
    ohb_match_step(&s->ahead, s->thought[step % OHB_PAST]);
    for (int i = 0; i < OHB_PILOTS; i++) {               /* half of it in 70 ms */
        for (int k = 0; k < 3; k++) s->off[i].at[k] *= 0.85f;
        for (int k = 0; k < 9; k++) s->off[i].axis[k / 3][k % 3] *= 0.85f;
    }
    if (s->host.flown) s->host.flown(s->host.ctx, &s->ahead, step, 0);
}
void ohb_session_fly(OhbSession *s, OhbAsk mine) {
    if (s->phase != OHB_FIGHTS) return;
    if (s->hosts) settle(s, mine); else fly_ahead(s, mine);
}

/* ---- when -------------------------------------------------------------- */
int ohb_session_due(OhbSession *s, int64_t now) {
    s->now = now;
    catch_up(s);
    if (s->phase != OHB_FIGHTS) { s->clock = now; return 0; }
    int due = 0;
    while (now >= s->clock && due < 8) {
        double takes = step_time();
        if (!s->hosts && s->shift != 0) {                /* a little faster, or slower, until it is made up for: a twentieth, and more when it is much */
            double part = fabs(s->shift) > 8 ? 0.5 : fabs(s->shift) > 3 ? 0.2 : 0.05;
            if (part > fabs(s->shift)) part = fabs(s->shift);
            takes *= s->shift > 0 ? 1 - part : 1 + part, s->shift -= s->shift > 0 ? part : -part;
        }
        s->clock += (int64_t)(takes + 0.5), due++;
    }
    if (due == 8) {                                      /* this machine has stood still: what it missed is gone */
        s->clock = now + (int64_t)step_time();
        if (!s->hosts) due = 1, jumps_ahead(s);
    }
    return due;
}
float ohb_session_part(const OhbSession *s, int64_t now) {
    const double part = 1 - (double)(s->clock - now) / step_time();
    return part < 0 ? 0 : part > 1 ? 1 : (float)part;
}
/* The host says how early my asks came at the least: no earlier than it takes, and no later. */
static void goes_by(OhbSession *s, int32_t slack, int32_t windows) {
    if (windows == s->windows) return;
    s->windows = windows, s->slack = slack;
    if (windows < s->quiet) return;
    const int32_t late = EARLY - slack;
    if (!late) return;
    if (late > 8) { s->step += (uint32_t)(late < OHB_AHEAD ? late : OHB_AHEAD), s->shift = 0, s->quiet = windows + 3; return; }
    s->shift = late < -30 ? -30 : late < 0 ? late * 0.75 : late;
    s->quiet = windows + 2 + (int32_t)((double)s->line[0].ping / (WINDOW * step_time()) + fabs(s->shift) / (WINDOW * (fabs(s->shift) > 8 ? 0.3 : fabs(s->shift) > 3 ? 0.15 : 0.05)));
}

/* ---- a flight for one who comes later, or whose truth is another one ---- */
static void send_state(OhbSession *s, int seat) {
    OhbLine *l = &s->line[seat];
    Letter head;
    sum_of(s, &s->truth);                                /* there is room for it then */
    const size_t n = ohb_match_keep(&s->truth, OHB_SAME_FLIGHT, s->room, s->room_size), most = ohb_pack_most(n);
    uint8_t *packed = n <= s->room_size ? (uint8_t *)malloc(most) : NULL;
    const size_t size = packed ? ohb_pack(s->room, n, packed, most) : 0;
    if (!size) { free(packed); return; }
    free(l->state), l->state = packed, l->state_size = (uint32_t)size, l->state_sent = 0;
    OhbWriter *w = letter(&head, STATE);
    ohb_put_some(w, s->fight), ohb_put_some(w, s->settled), ohb_put_some(w, (uint32_t)n), ohb_put_some(w, (uint32_t)size);
    ohb_put_bytes(w, s->sure[s->settled % OHB_PAST], sizeof s->sure[0]);   /* what they go on from */
    to_line(l, &head);
    l->settled = 1, l->has = s->settled, l->least = INT32_MAX, l->steps = 0;
}
static void goes_on_with_state(OhbLine *l) {
    while (l->state && l->state_sent < l->state_size && ohb_post_room(&l->post) > 8) {
        Letter part;
        OhbWriter *w = letter(&part, PART);
        const uint32_t left = l->state_size - l->state_sent, now = left < OHB_LETTER - 1 ? left : OHB_LETTER - 1;
        ohb_put_bytes(w, l->state + l->state_sent, now);
        to_line(l, &part), l->state_sent += now;
    }
    if (l->state && l->state_sent == l->state_size) free(l->state), l->state = NULL;
}
static void farewell(OhbSession *s, OhbLine *l, const char *why) {   /* three times, since nobody answers it */
    for (int i = 0; i < 3 && l->used && l->token; i++) {
        uint8_t out[OHB_PACKET];
        OhbWriter w = packet(out, BYE);
        ohb_put(&w, l->token, 4), ohb_put_text(&w, why);
        posts(s, &l->at, out, &w);
    }
}
static void is_gone(OhbSession *s, const char *why, int tell_him) {
    if (s->phase == OHB_GONE) return;
    if (tell_him) farewell(s, &s->line[0], "");
    s->phase = OHB_GONE, name_of(s->why, why, sizeof s->why);
    s->line[0].used = 0;
}
static void has_state(OhbSession *s) {
    uint8_t *plain = (uint8_t *)malloc(s->state_size);
    const size_t n = plain ? ohb_unpack(s->state, s->state_packed, plain, s->state_size) : 0;
    const int ok = n == s->state_size && ohb_match_keep_back(&s->truth, OHB_SAME_FLIGHT, plain, n);
    free(plain), free(s->state), s->state = NULL;
    if (!ok) { is_gone(s, "The host's flight cannot be read.", 1); return; }
    s->settled = s->state_step, s->again = 1, s->asks_state = 0, s->his_sum_of = 0;
    memset(s->sum_of, 0, sizeof s->sum_of);
    if (s->phase == OHB_FIGHTS) return;                  /* it was only made the same again */
    s->phase = OHB_FIGHTS, s->step = 0, s->clock = s->now, s->windows = 0, jumps_ahead(s);
}

/* ---- the seats --------------------------------------------------------- */
static void takes_seat(OhbSeat *a, const OhbSeat *from) {
    a->of = from->of, name_of(a->name, from->name[0] ? from->name : "Pilot", sizeof a->name);
    a->looks = from->looks < 1 || from->looks > OHB_LOOKS ? 1 : from->looks, a->team = from->team & 3, a->ready = from->ready, a->skill = from->skill & 3;
}
static int team_for(const OhbSession *s, int seat) {     /* the one that has the fewest; there are at least two */
    int in[4] = { 0 }, best = 0;
    for (int i = 0; i < OHB_PILOTS; i++) if (i != seat && s->seat[i].of != OHB_SEAT_FREE) in[s->seat[i].team & 3]++;
    for (int t = 1; t < 4; t++) if ((t < 2 || in[t]) && in[t] < in[best]) best = t;
    return best;
}
static void only_name(OhbSession *s, int seat) {         /* no two of the same */
    OhbSeat *a = &s->seat[seat];
    for (int n = 2, i = 0; i < OHB_PILOTS; i++) {
        if (i == seat || s->seat[i].of == OHB_SEAT_FREE || strcmp(s->seat[i].name, a->name)) continue;
        char *end = a->name + strlen(a->name);
        if (n > 2 && end - a->name > 2) end -= 2;
        if (end > a->name + sizeof a->name - 3) end = a->name + sizeof a->name - 3;
        snprintf(end, (size_t)(a->name + sizeof a->name - end), " %d", n++), i = -1;
        if (n > 9) return;
    }
}
static void leaves(OhbSession *s, int seat, const char *why, int tell_him) {
    OhbLine *l = &s->line[seat];
    if (tell_him) farewell(s, l, why);
    free(l->state), memset(l, 0, sizeof *l);
    tells(s, OHB_TOLD_GOES, seat, 0, s->seat[seat].name);
    memset(&s->seat[seat], 0, sizeof s->seat[seat]);
    send_roster(s);
}
/* ---- the host's door --------------------------------------------------- */
static void at_the_door(OhbSession *s, const OhbAddress *from, OhbReader *r) {
    uint8_t out[OHB_PACKET];
    const uint32_t question = ohb_get(r, 4), cookie = ohb_get(r, 4);
    OhbSeat him = { .of = OHB_SEAT_PLAYER, .ping = -1 };
    ohb_get_text(r, him.name, sizeof him.name), him.looks = (uint8_t)ohb_get(r, 1), him.team = (uint8_t)ohb_get(r, 1);
    if (r->bad || s->phase == OHB_GONE) return;
    if (cookie != hidden(s, from, question)) {        /* is he where he says he is? The answer is no longer than the question */
        OhbWriter w = packet(out, COOKIE);
        ohb_put(&w, question, 4), ohb_put(&w, hidden(s, from, question), 4);
        posts(s, from, out, &w);
        return;
    }
    int seat = -1, fresh = 0;
    for (int i = 0; i < OHB_PILOTS; i++) if (s->line[i].used && same_place(&s->line[i].at, from)) seat = i;   /* he did not hear that he may */
    if (seat >= 0 && s->line[seat].stamp) leaves(s, seat, "", 0), seat = -1;                                 /* or he has begun anew */
    for (int i = 0; i < OHB_PILOTS && seat < 0; i++) if (s->seat[i].of == OHB_SEAT_FREE) seat = i, fresh = 1;
    for (int i = OHB_PILOTS - 1; i >= 0 && seat < 0; i--) if (s->seat[i].of == OHB_SEAT_BOT) leaves(s, i, "", 0), seat = i, fresh = 1;   /* a program makes room for him */
    if (seat < 0) {
        OhbWriter w = packet(out, NO);
        ohb_put(&w, question, 4), ohb_put_text(&w, "All eight seats are taken.");
        posts(s, from, out, &w);
        return;
    }
    OhbLine *l = &s->line[seat];
    if (fresh) {
        memset(l, 0, sizeof *l);
        l->used = 1, l->at = *from, l->token = any(s) | 1, l->heard = s->now, ohb_post_begin(&l->post);
        memset(&s->seat[seat], 0, sizeof s->seat[seat]);
        takes_seat(&s->seat[seat], &him), only_name(s, seat), s->seat[seat].ping = -1;
        if (s->set.sides == OHB_BY_TEAMS) s->seat[seat].team = (uint8_t)team_for(s, seat);
        send_set(s, l), send_roster(s);
        if (s->phase == OHB_FIGHTS) send_go(s, l);
        tells(s, OHB_TOLD_COMES, seat, 0, s->seat[seat].name);
    }
    OhbWriter w = packet(out, COME_IN);
    ohb_put(&w, question, 4), ohb_put(&w, l->token, 4), ohb_put(&w, (uint32_t)seat, 1);
    posts(s, from, out, &w);
}
static void answers_seeker(OhbSession *s, const OhbAddress *from, OhbReader *r) {
    uint8_t out[OHB_PACKET];
    const uint32_t question = ohb_get(r, 4);
    if (r->bad || r->end - r->at < 48) return;           /* he has sent as much as he will get */
    OhbWriter w = packet(out, FOUND);
    int players = 0;
    for (int i = 0; i < OHB_PILOTS; i++) players += s->seat[i].of == OHB_SEAT_PLAYER;
    ohb_put(&w, question, 4), ohb_put_text(&w, s->set.name), ohb_put_text(&w, s->set.level), ohb_put(&w, s->set.sides, 1), ohb_put(&w, (uint32_t)players, 1), ohb_put(&w, s->phase == OHB_FIGHTS, 1), ohb_put(&w, s->id, 4);
    posts(s, from, out, &w);
}
int ohb_seek(uint8_t *out, int room, uint32_t question) {
    if (room < OHB_PACKET) return 0;
    OhbWriter w = packet(out, SEEK);
    const uint8_t more[64] = { 0 };
    ohb_put(&w, question, 4), ohb_put_bytes(&w, more, sizeof more);
    return sealed(out, &w);
}
int ohb_sought(const uint8_t *bytes, int size, uint32_t question, OhbFound *found) {
    if (size < 5 + SUM || memcmp(bytes, k_magic, 3) || bytes[4] != FOUND || !is_whole(bytes, size)) return 0;
    OhbReader r = { bytes + 5, bytes + size - SUM, 0 };
    if (ohb_get(&r, 4) != question) return 0;
    memset(found, 0, sizeof *found);
    ohb_get_text(&r, found->name, sizeof found->name), ohb_get_text(&r, found->level, sizeof found->level);
    found->sides = (uint8_t)(ohb_get(&r, 1) % 3), found->players = (uint8_t)ohb_get(&r, 1), found->fights = (uint8_t)ohb_get(&r, 1), found->id = ohb_get(&r, 4), found->same = bytes[3] == k_magic[3];
    return !r.bad;
}

/* ---- letters ----------------------------------------------------------- */
static void reads_for_host(OhbSession *s, int seat, OhbReader *r) {
    OhbLine *l = &s->line[seat];
    OhbSeat *a = &s->seat[seat];
    char text[OHB_LINE];
    Letter on;
    switch (ohb_get(r, 1)) {
    case ME: {
        OhbSeat now = { .of = OHB_SEAT_PLAYER };
        ohb_get_text(r, now.name, sizeof now.name), now.looks = (uint8_t)ohb_get(r, 1), now.team = (uint8_t)ohb_get(r, 1), now.ready = (uint8_t)(ohb_get(r, 1) & 1);
        if (r->bad) return;
        takes_seat(a, &now), only_name(s, seat), send_roster(s);
        return;
    }
    case LOADED: {
        const uint32_t fight = ohb_get_some(r), fresh = ohb_get(r, 4);
        if (r->bad || fight != s->fight || s->phase != OHB_FIGHTS) return;
        if (fresh != s->fresh) { leaves(s, seat, "Your game files or your version of OpenHellbender are not the host's.", 1); return; }
        l->loaded = 1, send_state(s, seat);
        return;
    }
    case STATE_AGAIN: if (l->loaded && !l->state && s->phase == OHB_FIGHTS) send_state(s, seat); return;
    case LINE:
        ohb_get_text(r, text, sizeof text);
        if (r->bad || !text[0]) return;
        { OhbWriter *w = letter(&on, LINE); ohb_put(w, (uint32_t)seat, 1), ohb_put_text(w, text); }
        to_all(s, &on, seat), tells(s, OHB_TOLD_LINE, seat, 0, text);
        return;
    case TAUNT: {
        const uint32_t which = ohb_get(r, 1);
        if (r->bad || which < 1 || which > 7) return;
        OhbWriter *w = letter(&on, TAUNT);
        ohb_put(w, (uint32_t)seat, 1), ohb_put(w, which, 1);
        to_all(s, &on, seat), tells(s, OHB_TOLD_TAUNT, seat, (int)which, a->name);
        return;
    }
    default: return;
    }
}
static void goes(OhbSession *s, OhbReader *r) {          /* a fight begins, or one that I come into */
    OhbSetUp set;
    Letter l;
    OhbFlight *both[2] = { &s->truth, &s->ahead };
    const uint32_t fight = ohb_get_some(r);
    get_set(r, &set);
    const uint32_t chance = ohb_get(r, 4);
    if (r->bad) return;
    s->fight = fight, s->set = set, s->rules = (OhbRules){ (OhbSides)set.sides, set.kills, set.seconds, chance, set.difficulty }, s->phase = OHB_LOADS;
    memset(s->is_sure, 0, sizeof s->is_sure), memset(s->sure, 0, sizeof s->sure), memset(s->thought, 0, sizeof s->thought), memset(s->mine, 0, sizeof s->mine), memset(s->off, 0, sizeof s->off);
    s->settled = s->have = s->step = s->state_step = 0, s->his_sum_of = 0, s->again = s->asks_state = 0, free(s->state), s->state = NULL;
    if (!s->host.begin(s->host.ctx, set.level, &s->rules, both)) { is_gone(s, "This level is not in your game files.", 1); return; }
    s->fresh = tries(s, &s->truth);
    ohb_match_look(&s->truth, s->me), ohb_match_look(&s->ahead, s->me);
    OhbWriter *w = letter(&l, LOADED);
    ohb_put_some(w, s->fight), ohb_put(w, s->fresh, 4);
    to_line(&s->line[0], &l);
}
static void reads(OhbSession *s, OhbReader *r) {
    char text[OHB_LINE];
    switch (ohb_get(r, 1)) {
    case SETUP: { OhbSetUp set; get_set(r, &set); if (!r->bad) s->set = set; return; }
    case ROSTER: {
        OhbSeat all[OHB_PILOTS];
        memset(all, 0, sizeof all);
        for (int i = 0; i < OHB_PILOTS; i++) {
            OhbSeat *a = &all[i];
            a->of = (OhbSeatOf)(ohb_get(r, 1) % 3);
            if (a->of == OHB_SEAT_FREE) continue;
            ohb_get_text(r, a->name, sizeof a->name);
            const uint32_t is = ohb_get(r, 1), how = ohb_get(r, 1);
            a->looks = (uint8_t)(is & 15), a->team = (uint8_t)(is >> 4 & 3), a->ready = how & 1, a->flies = how >> 1 & 1, a->skill = (uint8_t)(how >> 2 & 3), a->ping = (int32_t)ohb_get_some(r) - 1;
        }
        if (r->bad) return;
        for (int i = 0; i < OHB_PILOTS; i++) {
            const int was = s->seat[i].of != OHB_SEAT_FREE, is = all[i].of != OHB_SEAT_FREE;
            if (was && (!is || strcmp(s->seat[i].name, all[i].name)) && i != s->me && !is) tells(s, OHB_TOLD_GOES, i, 0, s->seat[i].name);
            if (is && !was && i != s->me) tells(s, OHB_TOLD_COMES, i, 0, all[i].name);
            s->seat[i] = all[i];
        }
        return;
    }
    case GO: goes(s, r); return;
    case HALT: if (s->phase == OHB_FIGHTS || s->phase == OHB_LOADS) s->phase = OHB_LOBBY; return;
    case STATE: {
        const uint32_t fight = ohb_get_some(r), step = ohb_get_some(r), size = ohb_get_some(r), packed = ohb_get_some(r);
        OhbAsk last[OHB_PILOTS];
        ohb_get_bytes(r, last, sizeof last);
        if (r->bad || fight != s->fight || !size || !packed || size > 8 << 20 || packed > 8 << 20 || (s->phase != OHB_LOADS && s->phase != OHB_FIGHTS)) return;
        free(s->state), s->state = (uint8_t *)malloc(packed);
        s->state_step = step, s->state_size = size, s->state_packed = packed, s->state_got = 0;
        memcpy(s->sure[step % OHB_PAST], last, sizeof last), s->is_sure[step % OHB_PAST] = step;
        if (s->phase == OHB_LOADS || step > s->have) s->have = step;
        return;
    }
    case PART: {
        const size_t size = (size_t)(r->end - r->at);
        if (!s->state || size > s->state_packed - s->state_got) return;
        ohb_get_bytes(r, s->state + s->state_got, size), s->state_got += (uint32_t)size;
        if (s->state_got == s->state_packed) has_state(s);
        return;
    }
    case LINE: {
        const uint32_t from = ohb_get(r, 1);
        ohb_get_text(r, text, sizeof text);
        if (!r->bad && from < OHB_PILOTS && text[0]) tells(s, OHB_TOLD_LINE, (int)from, 0, text);
        return;
    }
    case TAUNT: {
        const uint32_t from = ohb_get(r, 1), which = ohb_get(r, 1);
        if (!r->bad && from < OHB_PILOTS && which >= 1 && which <= 7) tells(s, OHB_TOLD_TAUNT, (int)from, (int)which, s->seat[from].name);
        return;
    }
    default: return;
    }
}

/* ---- a packet of a line ------------------------------------------------ */
static void play(OhbSession *s, int seat, int64_t now, int only_letters) {
    OhbLine *l = &s->line[seat];
    uint8_t out[OHB_PACKET];
    OhbWriter w = packet(out, PLAY);
    ohb_put(&w, l->token, 4), ohb_put(&w, (uint32_t)(now / 1000) | 1, 4), ohb_put(&w, l->stamp, 4), ohb_put(&w, l->stamp ? (uint32_t)((now - l->heard) / 1000 > 60000 ? 60000 : (now - l->heard) / 1000) : 0, 2);
    const int fights = s->phase == OHB_FIGHTS && (s->hosts ? l->settled : 1);
    ohb_put(&w, fights ? 1 + s->fight % 255 : 0, 1);
    if (fights && s->hosts) {
        uint32_t steps = s->settled - l->has;
        uint8_t *many, *full = w.end;
        if (steps > MANY_STEPS) steps = MANY_STEPS;
        if (only_letters) steps = 0;
        ohb_put_some(&w, l->newest), ohb_put_near(&w, l->slack), ohb_put_some(&w, (uint32_t)l->windows);
        const uint32_t k = s->settled / OHB_STEPS % 8;
        ohb_put_some(&w, s->sum_of[k]), ohb_put(&w, s->sum[k], 4);
        ohb_put_some(&w, l->has + 1), many = w.at, ohb_put(&w, 0, 1);
        w.end = out + 1000;                              /* what has come of his letters still has room */
        for (uint32_t i = 1; i <= steps; i++) {
            const OhbWriter so_far = w;
            put_step(&w, s->sure[(l->has + i) % OHB_PAST], s->sure[(l->has + i - 1) % OHB_PAST]);
            if (w.bad) { w = so_far; break; }
            *many = (uint8_t)i;
        }
        w.end = full;
    } else if (fights) {
        const uint32_t last = s->step - 1, first = last - l->newest > MANY_STEPS ? last - MANY_STEPS + 1 : l->newest + 1;
        OhbAsk was = { 0 };
        ohb_put_some(&w, s->have), ohb_put_some(&w, first), ohb_put(&w, last - first + 1, 1);
        for (uint32_t i = first; i != last + 1; i++) put_ask(&w, &s->mine[i % OHB_PAST], &was), was = ohb_ask_on(s->mine[i % OHB_PAST]);
    } else if (!s->hosts) ohb_put_some(&w, s->have);
    ohb_post_put(&l->post, &w, now);
    posts(s, &l->at, out, &w), l->told = now;
}
static void heard_play(OhbSession *s, int seat, OhbReader *r) {
    OhbLine *l = &s->line[seat];
    const uint32_t stamp = ohb_get(r, 4), mine = ohb_get(r, 4), waited = ohb_get(r, 2);
    if (r->bad) return;
    if (mine) {
        const int64_t ping = ((int64_t)(uint32_t)((uint32_t)(s->now / 1000) - mine) - waited) * 1000;
        if (ping >= 0 && ping < 10 * SECOND) l->ping = l->ping ? (l->ping * 7 + ping) / 8 : ping ? ping : 1;
        l->post.wait = l->ping * 5 / 4 + SECOND / 40;
    }
    l->stamp = stamp, l->heard = s->now;
    const uint32_t fights = ohb_get(r, 1), same = s->phase == OHB_FIGHTS || s->phase == OHB_LOADS ? 1 + s->fight % 255 : 0;
    if (s->hosts) {
        const uint32_t have = ohb_get_some(r);
        if (l->settled && have > l->has && have <= s->settled) l->has = have;
        if (fights) {
            const uint32_t first = ohb_get_some(r), many = ohb_get(r, 1);
            OhbAsk was = { 0 };
            for (uint32_t i = 0; i < many && !r->bad; i++) {
                const uint32_t step = first + i;
                const OhbAsk a = get_ask(r, &was);
                was = ohb_ask_on(a);
                if (r->bad || fights != same || !l->settled || step > s->settled + OHB_PAST / 2 || step + OHB_PAST / 2 <= s->settled || !step) continue;
                if (l->asked[step % OHB_PAST] == step) continue;
                l->asks[step % OHB_PAST] = a, l->asked[step % OHB_PAST] = step;
                if (step <= s->settled) {                /* too late: at least what he pressed */
                    l->late.does |= a.does & (uint16_t)~OHB_ASKS_HELD;
                    if (a.chosen) l->late.chosen = a.chosen;
                }
                if (!i && first > l->newest + 1) l->newest = first - 1;   /* he has nothing for those between */
            }
            if (fights == same && l->settled) while (l->asked[(l->newest + 1) % OHB_PAST] == l->newest + 1) l->newest++;
        }
    } else if (fights) {
        const uint32_t newest = ohb_get_some(r);
        const int32_t slack = ohb_get_near(r), windows = (int32_t)ohb_get_some(r);
        const uint32_t of = ohb_get_some(r), sum = ohb_get(r, 4), first = ohb_get_some(r), many = ohb_get(r, 1);
        const int ours = fights == same && s->state_step + 1 <= first && first <= s->have + 1 && s->is_sure[(first - 1) % OHB_PAST] == first - 1;
        if (!r->bad && ours) {
            if (newest > l->newest) l->newest = newest;
            s->his_sum_of = of, s->his_sum = sum;
            if (s->phase == OHB_FIGHTS) goes_by(s, slack, windows);
        }
        OhbAsk was[OHB_PILOTS] = { { 0 } }, now[OHB_PILOTS];
        if (ours) memcpy(was, s->sure[(first - 1) % OHB_PAST], sizeof was);
        for (uint32_t i = 0; i < many && !r->bad; i++) {
            get_step(r, now, was);
            if (!r->bad && ours && first + i == s->have + 1 && s->have < s->settled + OHB_PAST - 80) {
                s->have++;
                memcpy(s->sure[s->have % OHB_PAST], now, sizeof now), s->is_sure[s->have % OHB_PAST] = s->have;
            }
            memcpy(was, now, sizeof was);
        }
    }
    ohb_post_get(&l->post, r);
    const uint32_t token = l->token;
    int size;
    for (const uint8_t *text; l->used && l->token == token && (text = ohb_post_next(&l->post, &size)) != NULL;) {
        OhbReader one = { text, text + size, 0 };
        if (s->hosts) reads_for_host(s, seat, &one); else reads(s, &one);
    }
}

void ohb_session_heard(OhbSession *s, const OhbAddress *from, const uint8_t *bytes, int size, int64_t now) {
    if (size < 5 + SUM || size > OHB_PACKET || s->phase == OHB_GONE || memcmp(bytes, k_magic, 3) || !is_whole(bytes, size)) return;
    s->now = now, s->packets_in++, s->bytes_in += (uint64_t)size;
    OhbReader r = { bytes + 5, bytes + size - SUM, 0 };
    const int kind = bytes[4];
    if (s->hosts && kind == SEEK) { answers_seeker(s, from, &r); return; }
    if (bytes[3] != k_magic[3]) {
        if (s->hosts && kind == KNOCK && size >= KNOCK_SIZE) {
            uint8_t out[OHB_PACKET];
            OhbWriter w = packet(out, NO);
            ohb_put(&w, ohb_get(&r, 4), 4), ohb_put_text(&w, "The host has another version of OpenHellbender.");
            posts(s, from, out, &w);
        }
        if (s->hosts || kind != NO) return;
    }
    if (kind == PLAY || kind == BYE) {
        const uint32_t token = ohb_get(&r, 4);
        for (int i = 0; i < OHB_PILOTS; i++) {
            OhbLine *l = &s->line[i];
            if (!l->used || l->token != token || !token) continue;
            if (!same_place(&l->at, from)) {             /* he has another address now, if nothing comes from the old one any more */
                if (!s->hosts || kind != PLAY || now - l->heard < SECOND) continue;
                l->at = *from;
            }
            if (kind == PLAY) heard_play(s, i, &r);
            else if (s->hosts) leaves(s, i, "", 0);
            else {
                char why[96];
                ohb_get_text(&r, why, sizeof why), is_gone(s, why[0] ? why : "The host has ended the game.", 0);
            }
            return;
        }
        return;
    }
    if (s->hosts) { if (kind == KNOCK && size >= KNOCK_SIZE) at_the_door(s, from, &r); return; }
    if (s->phase != OHB_KNOCKS || !same_place(from, &s->line[0].at) || ohb_get(&r, 4) != s->secret[0]) return;
    if (kind == COOKIE) s->secret[1] = ohb_get(&r, 4), s->line[0].told = 0;   /* and at once again, with it */
    else if (kind == NO) {
        char why[96];
        ohb_get_text(&r, why, sizeof why), is_gone(s, why, 0);
    } else if (kind == COME_IN) {
        const uint32_t token = ohb_get(&r, 4), seat = ohb_get(&r, 1);
        if (r.bad || seat >= OHB_PILOTS) return;
        s->line[0].token = token, s->line[0].heard = now, s->me = (int)seat, s->phase = OHB_LOBBY;
    }
}

/* ---- what goes out ----------------------------------------------------- */
static void knock(OhbSession *s, int64_t now) {
    OhbLine *l = &s->line[0];
    if (now - l->heard > SILENT) { is_gone(s, "Nobody answers there.", 0); return; }
    if (l->told && now - l->told < KNOCK_EACH) return;
    uint8_t out[OHB_PACKET];
    OhbWriter w = packet(out, KNOCK);
    const OhbSeat *me = &s->seat[0];
    ohb_put(&w, s->secret[0], 4), ohb_put(&w, s->secret[1], 4), ohb_put_text(&w, me->name), ohb_put(&w, me->looks, 1), ohb_put(&w, me->team, 1);
    while (w.at - out < KNOCK_SIZE) ohb_put(&w, 0, 1);   /* longer than any answer to a stranger: nobody is worth knocking in another's name */
    posts(s, &l->at, out, &w), l->told = now;
}
void ohb_session_tell(OhbSession *s, int64_t now) {
    s->now = now;
    if (s->phase == OHB_GONE) return;
    if (s->phase == OHB_KNOCKS) { knock(s, now); return; }
    if (s->hosts && now - s->roster_told > ROSTER_EACH) {
        for (int i = 0; i < OHB_PILOTS; i++) if (s->line[i].used) s->seat[i].ping = s->line[i].ping ? 1 + (int32_t)(s->line[i].ping / 1000) : -1;
        send_roster(s), s->roster_told = now;
    }
    for (int i = 0; i < OHB_PILOTS; i++) {
        OhbLine *l = &s->line[i];
        if (!l->used) continue;
        if (now - l->heard > SILENT) {
            if (s->hosts) leaves(s, i, "Nothing has come from you for a while.", 1); else is_gone(s, "Nothing comes from the host any more.", 1);
            continue;
        }
        if (s->hosts && l->settled && s->settled - l->has > OHB_PAST - 100 && !l->state && s->phase == OHB_FIGHTS) send_state(s, i);   /* he has missed too much */
        goes_on_with_state(l);
        const int news = s->phase == OHB_FIGHTS && l->step_told != s->step, letters = ohb_post_room(&l->post) < OHB_LETTERS || l->post.owes;
        if (now - l->told < (news ? NO_FASTER : letters ? NO_FASTER : NO_SLOWER)) continue;
        l->step_told = s->step;
        play(s, i, now, 0);
        for (int more = 0; more < AT_ONCE && ohb_post_due(&l->post, now); more++) play(s, i, now, 1);   /* what had no room beside the steps */
    }
}

/* ---- the program's side ------------------------------------------------ */
static void begins(OhbSession *s, const OhbSessionHost *h, const OhbSeat *me, uint64_t chance, int64_t now) {
    memset(s, 0, sizeof *s);
    s->host = *h, s->now = s->clock = now, s->me = -1;
    s->secret[0] = (uint32_t)chance, s->secret[1] = (uint32_t)(chance >> 32), s->id = any(s);
    takes_seat(&s->seat[0], me), s->seat[0].of = OHB_SEAT_PLAYER, s->seat[0].ping = 0;
}
void ohb_session_host(OhbSession *s, const OhbSessionHost *h, const OhbSetUp *set, const OhbSeat *me, uint64_t chance, int64_t now) {
    begins(s, h, me, chance, now);
    s->hosts = 1, s->me = me->of == OHB_SEAT_FREE ? -1 : 0, s->phase = OHB_LOBBY, s->set = *set;
    if (s->me < 0) memset(&s->seat[0], 0, sizeof s->seat[0]);   /* he only keeps the house */
}
void ohb_session_join(OhbSession *s, const OhbSessionHost *h, const OhbAddress *to, const OhbSeat *me, uint64_t chance, int64_t now) {
    begins(s, h, me, chance, now);
    s->secret[0] = any(s), s->secret[1] = 0, s->phase = OHB_KNOCKS;   /* his question, and the host's cookie, once he has it */
    s->line[0].used = 1, s->line[0].at = *to, s->line[0].heard = now, ohb_post_begin(&s->line[0].post);
}
void ohb_session_end(OhbSession *s, const char *why) {
    for (int i = 0; i < OHB_PILOTS; i++) {
        OhbLine *l = &s->line[i];
        farewell(s, l, why);
        free(l->state), l->state = NULL, l->used = 0;
    }
    free(s->state), free(s->room), s->state = s->room = NULL, s->room_size = 0;
    ohb_ways_end(s->ways), s->ways = NULL;
    s->phase = OHB_GONE;
}
void ohb_session_set(OhbSession *s, const OhbSetUp *set) {
    if (!s->hosts) return;
    const int teams = set->sides == OHB_BY_TEAMS && s->set.sides != OHB_BY_TEAMS;
    s->set = *set, send_set(s, NULL);
    for (int i = 0, n = 0; teams && i < OHB_PILOTS; i++) if (s->seat[i].of != OHB_SEAT_FREE) s->seat[i].team = (uint8_t)(n++ & 1);   /* two of them, to begin with */
    if (teams) send_roster(s);
}
int ohb_session_bot(OhbSession *s, const char *name, int looks, int team, int skill) {
    if (!s->hosts) return -1;
    for (int i = 0; i < OHB_PILOTS; i++) {
        if (s->seat[i].of != OHB_SEAT_FREE || i == s->me) continue;
        OhbSeat bot = { .of = OHB_SEAT_BOT, .looks = (uint8_t)looks, .team = (uint8_t)(team < 0 ? team_for(s, i) : team), .skill = (uint8_t)skill, .ready = 1 };
        name_of(bot.name, name, sizeof bot.name);
        memset(&s->seat[i], 0, sizeof s->seat[i]), takes_seat(&s->seat[i], &bot), only_name(s, i), s->seat[i].ping = 0;
        ohb_bot_begin(&s->bot[i], any(s), skill);
        send_roster(s), tells(s, OHB_TOLD_COMES, i, 0, s->seat[i].name);
        return i;
    }
    return -1;
}
void ohb_session_clear(OhbSession *s, int seat) { if (s->hosts && seat >= 0 && seat < OHB_PILOTS && seat != s->me && s->seat[seat].of != OHB_SEAT_FREE) leaves(s, seat, "The host has taken your seat.", 1); }
int ohb_session_start(OhbSession *s) {
    OhbFlight *both[2] = { &s->truth, NULL };
    if (!s->hosts || s->phase == OHB_GONE) return 0;
    s->rules = (OhbRules){ (OhbSides)s->set.sides, s->set.kills, s->set.seconds, any(s), s->set.difficulty };
    if (!s->host.begin(s->host.ctx, s->set.level, &s->rules, both)) return 0;
    s->fight++, s->phase = OHB_FIGHTS, s->settled = s->have = 0, s->step = 1, s->clock = s->now;
    memset(s->is_sure, 0, sizeof s->is_sure), memset(s->sure, 0, sizeof s->sure), memset(s->sum_of, 0, sizeof s->sum_of);
    /* A different map can start on exactly the same step. */
    ohb_ways_end(s->ways), s->ways = ohb_ways_new();      /* without memory they fly straight for everything */
    s->fresh = tries(s, &s->truth);
    ohb_match_look(&s->truth, s->me);
    for (int i = 0; i < OHB_PILOTS; i++) {
        OhbLine *l = &s->line[i];
        s->seat[i].flies = 0;
        if (s->seat[i].of == OHB_SEAT_BOT) ohb_bot_begin(&s->bot[i], any(s), s->seat[i].skill);
        if (l->used) memset(l->asked, 0, sizeof l->asked), memset(&l->last, 0, sizeof l->last), memset(&l->late, 0, sizeof l->late), free(l->state), l->state = NULL, send_go(s, l);
    }
    return 1;
}
int ohb_session_goes_on(OhbSession *s, const char *level) {
    OhbArms has[OHB_PILOTS];
    if (!s->hosts || s->phase != OHB_FIGHTS) return 0;
    const uint32_t bits = ohb_match_takes(&s->truth, has);
    name_of(s->set.level, level, sizeof s->set.level), send_set(s, NULL);
    if (!ohb_session_start(s)) { ohb_session_stop(s); return 0; }
    memcpy(s->truth.several.brings, has, sizeof has), s->truth.several.bring = bits;   /* the others get it with the flight */
    return 1;
}
void ohb_session_stop(OhbSession *s) {
    Letter l;
    if (!s->hosts || s->phase != OHB_FIGHTS) return;
    s->phase = OHB_LOBBY, letter(&l, HALT), to_all(s, &l, -1);
    for (int i = 0; i < OHB_PILOTS; i++) s->seat[i].ready = s->seat[i].of == OHB_SEAT_BOT, s->seat[i].flies = 0, free(s->line[i].state), s->line[i].state = NULL, s->line[i].settled = s->line[i].loaded = 0;
    send_roster(s);
}
void ohb_session_me(OhbSession *s, const OhbSeat *me) {
    if (s->phase == OHB_KNOCKS) { takes_seat(&s->seat[0], me); return; }
    if (s->me < 0 || s->phase == OHB_GONE) return;
    OhbSeat *a = &s->seat[s->me];
    takes_seat(a, me), a->of = OHB_SEAT_PLAYER;          /* for him at once; the others hear it from the host */
    if (s->hosts) { only_name(s, s->me), send_roster(s); return; }
    Letter l;
    OhbWriter *w = letter(&l, ME);
    ohb_put_text(w, me->name), ohb_put(w, me->looks, 1), ohb_put(w, me->team, 1), ohb_put(w, me->ready, 1);
    to_line(&s->line[0], &l);
}
void ohb_session_says(OhbSession *s, const char *line) {
    Letter l;
    OhbWriter *w = letter(&l, LINE);
    char text[OHB_LINE];
    if (s->me < 0 || !line[0]) return;
    name_of(text, line, sizeof text);
    if (s->hosts) ohb_put(w, (uint32_t)s->me, 1);
    ohb_put_text(w, text);
    if (s->hosts) to_all(s, &l, -1); else to_line(&s->line[0], &l);
    tells(s, OHB_TOLD_LINE, s->me, 0, text);
}
void ohb_session_taunts(OhbSession *s, int number) {
    Letter l;
    OhbWriter *w = letter(&l, TAUNT);
    if (s->me < 0 || number < 1 || number > 7) return;
    if (s->hosts) ohb_put(w, (uint32_t)s->me, 1);
    ohb_put(w, (uint32_t)number, 1);
    if (s->hosts) to_all(s, &l, -1); else to_line(&s->line[0], &l);
    tells(s, OHB_TOLD_TAUNT, s->me, number, s->seat[s->me].name);
}
OhbFrame ohb_session_ship(const OhbSession *s, int pilot, float part) {
    OhbFrame f = ohb_match_ship(ohb_session_flight(s), pilot, part);
    const OhbOff *o = &s->off[pilot];
    float *const axis[3] = { f.right, f.up, f.ahead };
    if (s->hosts) return f;
    for (int i = 0; i < 3; i++) {
        float length = 0;
        f.at[i] += (int32_t)(o->at[i] * 65536.0f);
        for (int k = 0; k < 3; k++) axis[i][k] += o->axis[i][k], length += axis[i][k] * axis[i][k];
        for (int k = 0; k < 3; k++) axis[i][k] /= sqrtf(length > 0 ? length : 1);
    }
    return f;
}
int32_t ohb_session_trouble(const OhbSession *s) {
    const int64_t since = s->now - s->line[0].heard;
    return s->hosts || !s->line[0].used || since < SECOND / 2 ? 0 : (int32_t)(since / 1000);
}
