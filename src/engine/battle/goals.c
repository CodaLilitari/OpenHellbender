/* goals.c - see battle.h: what there is to do in a mission, and whether it is done */
#include "battle.h"
#include "../math/way.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum { UNITS = 0x10000, BEACONS = 10, IT = 0 /* number[]: which of the things */, TUNE = 1 /* a guardian's music, as text */ };

/* What is said and shown is for him; or, of several, for all of them, since it is about what they have to do together. */
static void say(OhbBattle *b, int32_t number) { b->host.say(b->host.who, number); }
static void show(OhbBattle *b, const char *text) { b->host.show(b->host.who, text, 0x10000); }
static int32_t for_all(OhbBattle *b) {                   /* until his number is put back */
    const int32_t me = b->me;
    if (b->pilot) b->me = -1;
    return me;
}
static void say_all(OhbBattle *b, int32_t number) { const int32_t me = for_all(b); say(b, number), b->me = me; }
static void show_all(OhbBattle *b, const char *text) { const int32_t me = for_all(b); show(b, text), b->me = me; }
static void say_of(OhbBattle *b, const char *sound) { const int32_t me = for_all(b); b->host.say_of(b->host.who, sound), b->me = me; }
static void begins(OhbBattle *b, int32_t goal) { b->host.begins(b->host.who, goal); }
static int  lives(const OhbActor *a) { return a->toughness > 0 && a->state != OHB_STATE_RUIN; }
/* The first of those to destroy that still stands, or -1. */
static int32_t standing(const OhbBattle *b, const OhbGoal *g) {
    for (int32_t i = 1; i <= g->number[0]; i++) if (lives(&b->actors.actor[g->number[i]])) return g->number[i];
    return -1;
}
int ohb_goal_left(const OhbBattle *b) {                  /* with several: of what he was after who has just destroyed something */
    const OhbGoal *g = &b->goal[b->pilot && b->me < 0 ? b->pilot[b->by < 0 ? 0 : b->by].now : b->now];
    return g->aim != OHB_DESTROY || standing(b, g) >= 0;
}
int32_t ohb_goal_sought(const OhbBattle *b, int32_t aim) {
    if (!b->pilot) return b->goal[b->now].aim == aim ? b->now : -1;
    for (int32_t i = 0; i < OHB_PILOTS; i++) {
        const int32_t now = i == b->me ? b->now : b->pilot[i].now;
        if (b->pilot[i].here && now < b->goals && b->goal[now].aim == aim) return now;
    }
    return -1;
}

/* ---- the list ---------------------------------------------------------- */
static void text(char *out, size_t room, const char *from) {   /* as much of it as there is room for, behind it zeros */
    const size_t n = strlen(from);
    memset(out, 0, room), memcpy(out, from, n < room ? n : room - 1);
}
static void insert(OhbBattle *b, int32_t before) {
    if (b->goals >= OHB_GOALS) return;
    memmove(b->goal + before + 1, b->goal + before, (size_t)(b->goals++ - before) * sizeof *b->goal);
    b->goal[before] = (OhbGoal){ .aim = OHB_SYNC, .text = "Sync point: auto added" };
}
static int gated(int32_t aim) { return aim == OHB_WAY_DOWN || aim == OHB_WAY_UP || aim == OHB_JUMP; }
void ohb_goals_begin(OhbBattle *b, const OhbObjectives *file) {
    int32_t i;
    memset(b->goal, 0, OHB_GOALS * sizeof *b->goal);
    for (b->goals = 0; b->goals < file->aims && b->goals < OHB_GOALS; b->goals++) {
        const OhbObjectiveFile *f = &file->aim[b->goals];
        OhbGoal *g = &b->goal[b->goals];
        g->aim = f->aim, memcpy(g->at, f->at, sizeof g->at), g->optional = f->priority, g->time = f->time;
        text(g->text, sizeof g->text, f->text), text(g->done_sound, sizeof g->done_sound, f->done_sound);
        text(g->done_text, sizeof g->done_text, f->done_text), text(g->near_sound, sizeof g->near_sound, f->near_sound);
        int32_t *n = g->number;
        if (f->aim == OHB_DESTROY) *n++ = f->numbers;
        for (i = 0; i < f->numbers && n < g->number + 17; i++) *n++ = f->number[i];
        if (f->aim == OHB_GUARDIAN) text((char *)&g->number[TUNE], 16, f->music);
        const int32_t ground = ohb_below(&b->ground, g->at[0], g->at[1], g->at[2]);
        if (g->at[1] < ground) g->at[1] = ground;
        if (f->aim == OHB_DESTROY && f->numbers) memcpy(g->at, b->actors.actor[f->number[0]].at, sizeof g->at);
        if (f->aim == OHB_GUARDIAN) memcpy(g->at, b->actors.actor[0].at, sizeof g->at);   /* a slip of the original's: thing 0's; but one goes to where the guardian is */
    }
    for (i = 0; i < b->goals && b->goal[i].aim != OHB_LAST; i++) {}
    if (i == b->goals && b->goals < OHB_GOALS) b->goal[b->goals++] = (OhbGoal){ .aim = OHB_LAST, .optional = 1 };
    for (i = 0; i + 1 < b->goals; i++) if (b->goal[i].aim == OHB_WAY_UP && b->goal[i + 1].aim != OHB_SYNC) insert(b, i + 1);
    for (i = 1; i < b->goals; i++) if (gated(b->goal[i].aim) && b->goal[i - 1].aim != OHB_SYNC) insert(b, i);
    for (i = 0; i < b->goals; i++) if (b->goal[i].optional == 1 && b->goal[i].aim <= OHB_LAST && b->host.chance(b->host.who) / 32767.0 * 100.0 > 33.0) b->goal[i].done = 1;
    b->now = 0;
    if (b->goal[0].aim == OHB_START) b->goal[0].done = 1, b->now = 1;
}

/* ---- from one to another ----------------------------------------------- */
static int32_t after(const OhbBattle *b, int32_t i) { return i + 1 < b->goals ? i + 1 : 0; }
static int32_t before(const OhbBattle *b, int32_t i) { return i > 0 ? i - 1 : b->goals - 1; }
/* A gate is closed as long as something before it is not done: the first of that, or a beacon of his, which come after the last. */
static int32_t inside(const OhbBattle *b, int32_t gate) {
    int32_t i = gate;
    for (int32_t k = 0; k < b->goals; k++) if (b->goal[k].aim == OHB_LAST) { i = after(b, k); break; }
    if (b->goal[i].aim == OHB_BEACON || b->goal[i].aim == OHB_TELEPORT) return i;
    for (int32_t k = 0; k < i; k++) if (!b->goal[k].optional && !b->goal[k].done) return k;
    return i;
}
void ohb_goal_next(OhbBattle *b) {
    if (b->goal[b->now].time > 0) return;                /* he cannot put that one off */
    int32_t i = after(b, b->now), steps = 0;
    do {
        if (b->goal[i].done) i = after(b, i);
        if (b->goal[i].aim == OHB_SYNC && !b->goal[i].done) i = inside(b, i);
        else if (b->goal[i].aim == OHB_LAST) i = after(b, i);
    } while (++steps < b->goals && b->goal[i].done);
    b->now = steps == b->goals ? 0 : i;
}
void ohb_goal_previous(OhbBattle *b) {
    if (b->goal[b->now].time > 0) return;
    int32_t i = before(b, b->now), steps = 0;
    for (int found = 0; !found && steps < b->goals; steps++) {
        const OhbGoal *g = &b->goal[i];
        if (g->aim == OHB_SYNC && g->done) {             /* back through a gate that is open: to the start, but for what he need not do */
            while (i > 0 && !(b->goal[i].optional == 1 && !b->goal[i].done)) i--;
        } else if (g->aim == OHB_START || g->aim == OHB_SYNC) i = before(b, i);
        else if (g->aim == OHB_LAST) {                   /* from the end of the list to the first gate that is closed */
            for (i = 0; i < b->goals; i++) if ((b->goal[i].aim == OHB_SYNC || b->goal[i].aim == OHB_JUMP || b->goal[i].aim == OHB_LAST) && !b->goal[i].done) break;
            if (i < OHB_GOALS && b->goal[i].aim == OHB_LAST) i--;
        } else if (g->aim == OHB_BEACON || !g->done) found = 1;
        else i = before(b, i);
    }
    b->now = steps == b->goals ? 0 : i;
}
/* What is next for him, now that this is done. */
static void goes_on(OhbBattle *b) {
    ohb_goal_next(b);
    const OhbGoal *g = &b->goal[b->now];
    if (g->aim == OHB_GUARDIAN) {
        b->host.music(b->host.who, (const char *)&g->number[TUNE]);
        if (b->pilot) b->host.sound(b->host.who, "warning.wav", OHB_SOUND_BLAST, NULL);   /* each in his own cockpit */
        else b->host.sound(b->host.who, "warning.wav", OHB_SOUND_NEAR, b->ship.at);
        show(b, "Mission Goal Ahead!");
    }
    if (g->aim == OHB_JUMP) say(b, b->now & 1 ? 87 : 88);
}
void ohb_goal_done(OhbBattle *b) {
    OhbGoal *g = &b->goal[b->now];
    if (g->aim != OHB_BEACON) g->done = 1;
    g->time = 0;
    for (int32_t i = 0; i < b->goals; i++) {             /* with everything before it done, a gate opens */
        OhbGoal *o = &b->goal[i];
        if (o->aim == OHB_SYNC && !o->done) { o->done = 1, begins(b, i); break; }
        if (!o->optional && !o->done) break;
    }
    goes_on(b);
}
void ohb_goal_beacon(OhbBattle *b, int32_t now) {
    uint32_t oldest = 0xFFFFFFFFu;
    int32_t at = b->goals, beacons = 0;
    for (int32_t i = 0; i < b->goals; i++) beacons += b->goal[i].aim == OHB_BEACON;
    if (beacons >= BEACONS) for (int32_t i = 0; i < b->goals; i++) if (b->goal[i].aim == OHB_BEACON && (uint32_t)b->goal[i].number[0] < oldest) oldest = (uint32_t)b->goal[i].number[0], at = i;
    if (at >= OHB_GOALS) return;
    OhbGoal *g = &b->goal[at];
    g->aim = OHB_BEACON, memcpy(g->at, b->ship.at, sizeof g->at), g->number[0] = now, strcpy(g->text, "Beacon"), g->optional = 1, g->time = 0, g->done = 0;
    if (b->goal[b->now].aim != OHB_BEACON_HERE) say(b, 94); else show(b, "Beacon launched");
    if (at == b->goals) b->goals++;
}

/* ---- once a frame ------------------------------------------------------ */
static void done(OhbBattle *b, const OhbGoal *g) { begins(b, b->now), say_of(b, g->done_sound), ohb_goal_done(b); }
static int beacon_at(const OhbBattle *b, const OhbGoal *g) {
    for (int32_t i = 0; i < b->goals; i++) {
        const OhbGoal *o = &b->goal[i];
        if (o->aim != OHB_BEACON || (o->at[1] < 0) != (g->at[1] < 0)) continue;
        const int32_t x = ohb_less(o->at[0], g->at[0]), z = ohb_less(o->at[2], g->at[2]);
        if ((x < 0 ? -x : x) < 8 * UNITS && (z < 0 ? -z : z) < 8 * UNITS) return 1;
    }
    return 0;
}
static void guardian_falls(OhbBattle *b, OhbGoal *g, const OhbActor *a) {
    const int32_t at[3] = { a->at[0], a->at[1], a->at[2] };
    show_all(b, "Guardian Destroyed"), b->host.music(b->host.who, NULL);
    ohb_blast_cloud(b, at, ohb_actor_type(&b->actors, a)->radius, 10);
    say_of(b, g->done_sound), begins(b, b->now), ohb_goal_done(b);
}
static void time_step(OhbBattle *b, OhbGoal *g) {
    const int32_t was = g->time;
    if (!was) return;
    g->time -= b->seconds;
    if (was > 20 * UNITS && g->time <= 20 * UNITS) say_of(b, "20-sec.wav");
    else for (int32_t n = 10; n; n--) if (was > n * UNITS && g->time <= n * UNITS) { say_all(b, 171 - n); break; }   /* she counts the last ten */
    if (g->time <= 0) b->failed = 1, g->time = 0;
}
static const OhbActor *thing_of(const OhbBattle *b, const OhbGoal *g) {
    return g->aim == OHB_GUARDIAN || g->aim == OHB_ESCORT || g->aim == OHB_DESTROY_ONE ? &b->actors.actor[g->number[IT]] : NULL;
}
const int32_t *ohb_goal_place(const OhbBattle *b, int32_t goal) {
    const OhbGoal *g = &b->goal[goal];
    const OhbActor *a = thing_of(b, g);
    const int32_t one = g->aim == OHB_DESTROY ? standing(b, g) : -1;
    return a ? a->at : one >= 0 ? b->actors.actor[one].at : g->aim == OHB_MESSAGE ? b->gift[g->number[IT]].at : g->at;
}
/* The cockpit can ask for the bearing and distance before the first step
 * or when the objective changes, without running any mission rules. */
double ohb_goal_direction(const OhbBattle *b, const int32_t there[3], int32_t *bearing, int32_t *distance) {
    const int32_t x = ohb_less(b->ship.at[0], there[0]), z = ohb_less(b->ship.at[2], there[2]);
    const double far = sqrt((double)x * x + (double)z * z);
    *bearing = (ohb_whole(ohb_fpatan(x, z) * 10430.378350768575) - b->ship.angle[2]) & 0xFFFF;
    *distance = ohb_whole((float)far / 65536.0);
    return far;
}
static float points(OhbBattle *b, const int32_t there[3]) {
    memcpy(b->there, there, sizeof b->there);
    const double far = ohb_goal_direction(b, there, &b->bearing, &b->distance);
    b->close = far < 60 * UNITS;
    return (float)far;
}
/* In co-op, keep pointing to the way down or up until this pilot follows. */
int32_t ohb_goal_shown(const OhbBattle *b) {
    if (!b->pilot || b->now >= b->goals) return b->now;
    const int under = ohb_goal_place(b, b->now)[1] < 0;
    if (under == (b->ship.at[1] < 0)) return b->now;
    for (int32_t i = b->now - 1; i > 0; i--) if (b->goal[i].aim == (under ? OHB_WAY_DOWN : OHB_WAY_UP)) return i;
    return b->now;
}
static void step(OhbBattle *b) {
    OhbGoal *g = &b->goal[b->now];                       /* it is the one for this step, even when it is done now */
    const OhbActor *a = thing_of(b, g);
    const int32_t *there = ohb_goal_place(b, b->now);
    switch (g->aim) {
    case OHB_DESTROY: if (standing(b, g) < 0) say_of(b, g->done_sound), begins(b, b->now), ohb_goal_done(b); break;
    case OHB_GUARDIAN: if (!lives(a)) guardian_falls(b, g, a); break;
    case OHB_SYNC: ohb_goal_done(b); break;
    case OHB_BEACON_HERE: if (beacon_at(b, g)) say_of(b, g->done_sound), ohb_goal_done(b); break;
    default: break;
    }
    const float far = points(b, there);
    const int32_t up = ohb_less(b->ship.at[1], there[1]);
    if (g->aim == OHB_JUMP && far < 15 * UNITS && b->ship.at[1] > g->at[1] && ohb_add(g->at[1], 20 * UNITS) > b->ship.at[1]) b->won = 1;
    if (far < 80 * UNITS) {
        if (g->near_sound[0]) say_of(b, g->near_sound);
        g->near_sound[0] = 0;
    }
    const int here = far < 40 * UNITS;
    switch (g->aim) {
    case OHB_WAY_DOWN:   if (here && b->ship.at[1] < 0) show(b, "Enter Tunnel"), done(b, g); break;
    case OHB_CHECKPOINT: if (here) show_all(b, "Checkpoint"), done(b, g); break;
    case OHB_WAY_UP:     if (here && b->ship.at[1] > 0) show(b, "Exit Tunnel"), done(b, g); break;
    case OHB_BEACON:     if (here && (up < 0 ? -up : up) < 20 * UNITS) say(b, 60), ohb_goal_done(b); break;
    case OHB_ESCORT:     if (a->toughness <= 0) done(b, g); break;      /* it has got away: had it been destroyed, the mission would be lost */
    case OHB_MESSAGE:    if (g->done) begins(b, b->now), ohb_goal_done(b); break;
    case OHB_DESTROY_ONE:
        if (a->toughness > 0) break;
        begins(b, b->now), say_of(b, g->done_sound);
        if (b->arms.hull > 0) b->won = 1;
        break;
    default: break;
    }
    int all = 1;
    for (int32_t i = 0; i < OHB_GOALS && b->goal[i].aim != OHB_LAST; i++) all = all && (b->goal[i].done || b->goal[i].optional);
    if (all) b->all_done = 1;
}
void ohb_goals_step(OhbBattle *b) { step(b), time_step(b, &b->goal[b->now]); }

/* One after the other, as the player. What one of them has done nobody goes for any more; and where time runs out, it does so for all, and all go there. */
void ohb_goals_several(OhbBattle *b) {
    int32_t timed = -1;
    for (int32_t i = 0; i < OHB_PILOTS; i++) {
        if (!b->pilot[i].here) continue;
        ohb_as(b, i);
        const int32_t was = b->now;
        if (b->arms.hull > 0) step(b);
        const int32_t shown = ohb_goal_shown(b);
        if (shown != b->now) points(b, b->goal[shown].at);
        ohb_as(b, -1);
        for (int32_t k = 0; b->goal[was].done && b->pilot[i].now != was && k < OHB_PILOTS; k++) if (b->pilot[k].here && b->pilot[k].now == was) ohb_as(b, k), goes_on(b), ohb_as(b, -1);
    }
    for (int32_t i = 0; i < OHB_PILOTS; i++) if (b->pilot[i].here && b->goal[b->pilot[i].now].time > 0 && (timed < 0 || b->pilot[i].now < timed)) timed = b->pilot[i].now;
    if (timed < 0) return;
    for (int32_t i = 0; i < OHB_PILOTS; i++) b->pilot[i].now = timed;
    time_step(b, &b->goal[timed]);
}
int ohb_goal_words(const OhbBattle *b, int32_t goal, char out[48]) {
    static const char *const words[] = { [OHB_DESTROY] = "Destroy Target", [OHB_WAY_DOWN] = "Enter Tunnel", [OHB_CHECKPOINT] = "Fly to Checkpoint", [OHB_JUMP] = "Fly to Jump Zone",
        [OHB_WAY_UP] = "Exit Tunnel", [OHB_ESCORT] = "Escort Ship", [OHB_MESSAGE] = "Pick up Message Pod", [OHB_DESTROY_ONE] = "Destroy Target" };
    const OhbGoal *g = &b->goal[goal];
    if (g->aim == OHB_GUARDIAN) {
        const OhbActor *a = &b->actors.actor[g->number[IT]];
        if (!lives(a) || !a->whole) return 0;
        snprintf(out, 48, "Guardian: %d%%", (int)((int64_t)a->toughness * 100 / a->whole));
        return 1;
    }
    if (g->aim < 0 || g->aim >= (int32_t)(sizeof words / sizeof *words) || !words[g->aim]) return 0;
    strcpy(out, words[g->aim]);
    return 1;
}
