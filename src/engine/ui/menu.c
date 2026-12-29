/* menu.c - see menu.h */
#include "menu.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum { S_TITLE, S_PAUSE, S_LOST, S_WON, S_NEW, S_LOAD, S_SAVE, S_SETTINGS, S_ASK, S_OWN };
enum { ASK_LEAVE, ASK_QUIT, ASK_LOAD, ASK_REPLACE, ASK_FORGET, ASK_PART, ASK_END };   /* what S_ASK asks: at[].what, and at[].page the save */
enum { K_SIGN = 16, K_SAVE, K_NAME, K_SPACE, K_CHOICE = OHB_SET_CHOICE, K_LEVEL = OHB_SET_LEVEL, K_KEY = OHB_SET_KEY,
       K_BUTTON = OHB_SET_BUTTON, K_HEADING = OHB_SET_HEADING, K_TEXT = OHB_SET_TEXT };
enum { R_NONE, R_RESUME, R_CONTINUE, R_NEW, R_SAVE, R_LOAD, R_MULTIPLAYER, R_DEMO, R_SETTINGS, R_LEAVE, R_QUIT, R_RETRY, R_NEXT,
       R_DIFFICULTY, R_MISSION, R_BEGIN, R_FRESH, R_YES, R_NO, R_SAVES = 1000, R_THEIRS = 100000 };

#define TOP (&m->at[m->depth - 1])

#define SINCE "What you did since you last saved is lost."
#define NO_SAVES "This flight is over then."            /* where nothing can be saved */
#define OTHERS "You leave this game too. If you host it, it is over for all of them."
static const struct { OhbDo todo; const char *ask, *why, *yes, *yes_help, *no, *no_help; } k_ask[] = {   /* %s: the save's name */
    { OHB_DO_LEAVE, "Leave this mission?", SINCE, "Leave", "Back to the title.", "Fly on", "Nothing is lost." },
    { OHB_DO_QUIT, "Quit Hellbender?", SINCE, "Quit", "Leave Hellbender.", "Fly on", "Nothing is lost." },
    { OHB_DO_LOAD, "Load \"%s\"?", SINCE, "Load", NULL /* what it is */, "Fly on", "Nothing is lost." },
    { OHB_DO_SAVE, "Replace \"%s\"?", "The old one cannot be brought back.", "Replace", "The old one is gone then.", "Keep it", "Back to the list." },
    { OHB_DO_NOTHING, "Delete \"%s\"?", "It cannot be brought back.", "Delete", NULL, "Keep it", "Back to the list." },
    { OHB_DO_PART, "Leave this game?", "The others go on without you, and you can come back.", "Leave", "Back to the title.", "Stay", "Back to the others." },
    { OHB_DO_PART, "End this game?", "You host it: it is over for all of them.", "End it", "Back to the title.", "Stay", "Back to the others." },
};

/* ---- what is on the screen --------------------------------------------------- */

static OhbRow *add(OhbMenu *m, int kind, int id, const char *label, const char *help) {
    static OhbRow none;
    OhbRow *r = m->rows < OHB_MENU_ROWS ? &m->row[m->rows++] : &none;
    r->kind = kind, r->id = id, r->off = 0, r->value = r->count = 0;
    r->shown[0] = r->button[0] = 0;
    snprintf(r->label, sizeof r->label, "%s", label ? label : "");
    snprintf(r->help, sizeof r->help, "%s", help ? help : "");
    return r;
}
static void turn_off(OhbRow *r, const char *why) {
    if (!why) return;
    r->off = 1;
    snprintf(r->help, sizeof r->help, "%s", why);
}
static int has(const OhbMenu *m, OhbMenuPart part) { return !m->host->has || m->host->has(m->host->ctx, part); }
static int fits(const OhbMenu *m, int i) { return i >= 0 && i < m->rows && m->row[i].kind != K_HEADING && m->row[i].kind != K_SPACE; }   /* a row to stand on */

static int get_save(const OhbMenuHost *h, int i, OhbSave *s) { memset(s, 0, sizeof *s); return h->save(h->ctx, i, s); }
static const char *said_of_save(const OhbSave *s, char *out, size_t n) {
    snprintf(out, n, "%s%sSaved as \"%s\", %s.", s->place, s->place[0] ? ". " : "", s->name, s->when);
    return out;
}
static void mission_name(const OhbMission *w, char *out, size_t n) {
    if (w->parts > 1) snprintf(out, n, "%s, mission %d of %d", w->planet, w->part, w->parts);
    else snprintf(out, n, "%s", w->planet);
}

static void build(OhbMenu *m) {
    const OhbMenuHost *h = m->host;
    OhbSave save;
    char text[240];
    m->rows = m->tabs = 0;
    if (!m->depth) return;
    int saves = get_save(h, 0, &save);
    switch (TOP->screen) {
    case S_TITLE:
        if (saves) add(m, K_SIGN, R_CONTINUE, "Continue", said_of_save(&save, text, sizeof text));
        add(m, K_SIGN, R_NEW, "New game", "Begin the campaign, or any mission of it.");
        if (has(m, OHB_PART_SAVES))
            turn_off(add(m, K_SIGN, R_LOAD, "Load game", "Go on from a mission you saved."),
                     saves ? NULL : "There is nothing to load yet. You can save from the pause menu while you fly.");
        if (has(m, OHB_PART_MULTIPLAYER))
            add(m, K_SIGN, R_MULTIPLAYER, "Multiplayer", h->title ? "Up to eight against each other, in the house or over the internet." : "Fly against others over a network. The game's own windows set it up.");
        if (has(m, OHB_PART_DEMO)) add(m, K_SIGN, R_DEMO, "Demo", "Watch a flight. Any key brings you back.");
        add(m, K_SIGN, R_SETTINGS, "Settings", "The game, the picture, the sound and the controls.");
        add(m, K_SIGN, R_QUIT, "Quit", "Leave Hellbender.");
        break;
    case S_PAUSE:
        add(m, K_SIGN, R_RESUME, "Resume", "Fly on.");
        if (has(m, OHB_PART_SAVES)) {
            add(m, K_SIGN, R_SAVE, "Save game", "Keep this flight, just as it is now.");
            turn_off(add(m, K_SIGN, R_LOAD, "Load game", "Go back to a flight you saved."),
                     saves ? NULL : "There is nothing to load yet. Save this flight first.");
        }
        add(m, K_SIGN, R_SETTINGS, "Settings", "The game, the picture, the sound and the controls.");
        add(m, K_SIGN, R_LEAVE, "Leave mission", "Back to the title.");
        add(m, K_SIGN, R_QUIT, "Quit", "Leave Hellbender.");
        break;
    case S_LOST:
        add(m, K_SIGN, R_RETRY, "Try again", "Fly this mission again, from its beginning.");
        if (has(m, OHB_PART_SAVES)) turn_off(add(m, K_SIGN, R_LOAD, "Load game", "Go on from a flight you saved."), saves ? NULL : "There is nothing to load.");
        add(m, K_SIGN, R_LEAVE, "Leave mission", "Back to the title.");
        break;
    case S_WON: {
        OhbMission w;
        if (h->mission(h->ctx, h->now(h->ctx) + 1, &w)) {
            char name[128];
            mission_name(&w, name, sizeof name), snprintf(text, sizeof text, "On to %s.", name);
            add(m, K_SIGN, R_NEXT, "Next mission", text);
        }
        add(m, K_SIGN, R_LEAVE, "Leave", "Back to the title.");
        break;
    }
    case S_NEW: {
        OhbMission w;
        const char *level = "";
        OhbRow *r;
        if (has(m, OHB_PART_DIFFICULTY)) {
            r = add(m, K_CHOICE, R_DIFFICULTY, "Difficulty", "Easy halves what hits you. The harder, the more of them come at you at once, and the more it takes to bring them down.");
            m->chosen_difficulty = h->difficulty(h->ctx, -1, &level);
            r->value = m->chosen_difficulty, r->count = 4;
            snprintf(r->shown, sizeof r->shown, "%s", level);
        }
        r = add(m, K_CHOICE, R_MISSION, "Begin at", "The first mission begins the story. You can start at any other as well.");
        if (h->mission(h->ctx, m->mission, &w)) mission_name(&w, r->shown, sizeof r->shown);
        r->value = m->mission;
        while (h->mission(h->ctx, r->count, &w)) r->count++;
        add(m, K_SPACE, R_NONE, "", "");
        add(m, K_SIGN, R_BEGIN, "Begin mission", "Good luck, Councilor.");
        break;
    }
    case S_SAVE:
        if (m->naming) {
            OhbRow *r = add(m, K_NAME, R_FRESH, "", "Type a name, or keep this one.");
            snprintf(r->label, sizeof r->label, "%s", m->name);
        } else add(m, K_SAVE, R_FRESH, "New save", "Keep this flight beside the others.");
        /* fall through */
    case S_LOAD:
        for (int i = 0; i < OHB_MENU_ROWS - 2 && get_save(h, i, &save); i++) {
            if (TOP->screen == S_SAVE && save.theirs) continue;
            OhbRow *r = add(m, K_SAVE, R_SAVES + i, save.name,
                            TOP->screen == S_SAVE ? "Save over this one." : m->kind == OHB_MENU_PAUSE ? "Leave this flight and go back to that one." : "Fly on from here.");
            snprintf(r->shown, sizeof r->shown, "%s", save.place);
            snprintf(r->button, sizeof r->button, "%s", save.when);
            r->value = save.theirs;
        }
        break;
    case S_SETTINGS: {
        OhbSetting s;
        while (m->tabs < (int)(sizeof m->tab / sizeof *m->tab) && h->page(h->ctx, m->tabs)) m->tabs++;
        for (int i = 0; memset(&s, 0, sizeof s), h->setting(h->ctx, TOP->page, i, &s); i++) {
            OhbRow *r = add(m, (int)s.kind, R_THEIRS + s.id, s.label, s.help);
            r->value = s.value, r->count = s.count;
            snprintf(r->shown, sizeof r->shown, "%s", s.shown);
            snprintf(r->button, sizeof r->button, "%s", s.button);
            turn_off(r, s.off);
        }
        break;
    }
    case S_OWN: {
        OhbSetting s;
        for (int i = 0; memset(&s, 0, sizeof s), h->setting(h->ctx, TOP->page, i, &s); i++) {
            OhbRow *r = add(m, s.kind == OHB_SET_SIGN ? K_SIGN : s.kind == OHB_SET_ENTRY ? K_SAVE : s.kind == OHB_SET_SPACE ? K_SPACE : (int)s.kind, R_THEIRS + s.id, s.label, s.help);
            const int typed = m->naming == r->id;
            r->value = s.value, r->count = s.count;
            snprintf(r->shown, sizeof r->shown, "%s", typed ? m->name : s.shown);
            snprintf(r->button, sizeof r->button, "%s", s.button);
            turn_off(r, s.off);
        }
        int on = 0;                                      /* the row he chose, though a list may have changed above it; until he does, the first */
        for (int i = 0; i < m->rows && TOP->id; i++) if (m->row[i].id == TOP->id && m->row[i].kind != K_SPACE) on = i + 1;
        TOP->focus = on ? on - 1 : 0, TOP->id = on ? TOP->id : 0;
        break;
    }
    case S_ASK:
        if (get_save(h, TOP->page, &save)) said_of_save(&save, text, sizeof text), snprintf(m->asked, sizeof m->asked, "%s", save.name);
        else text[0] = m->asked[0] = 0;
        add(m, K_SIGN, R_YES, k_ask[TOP->what].yes, k_ask[TOP->what].yes_help ? k_ask[TOP->what].yes_help : text);
        add(m, K_SIGN, R_NO, k_ask[TOP->what].no, k_ask[TOP->what].no_help);
        break;
    }
    if (TOP->focus >= m->rows) TOP->focus = m->rows - 1;
    if (TOP->focus < 0 && TOP->screen != S_SETTINGS) TOP->focus = 0;
    if (TOP->focus >= 0) while (TOP->focus < m->rows - 1 && !fits(m, TOP->focus)) TOP->focus++;
}

/* "kresh 2", then "kresh 2 b". */
static char low(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int named_save(const OhbMenuHost *h, const char *name, OhbSave *s) {
    for (int i = 0; get_save(h, i, s); i++) {
        size_t k = 0;
        if (s->theirs) continue;
        while (name[k] && low(name[k]) == low(s->name[k])) k++;
        if (!name[k] && !s->name[k]) return i;
    }
    return -1;
}
static void suggest(const OhbMenuHost *h, char *name, size_t size) {
    char base[48] = "saved";
    OhbMission w;
    OhbSave s;
    if (h->suggest) { h->suggest(h->ctx, name, size); return; }
    if (h->mission(h->ctx, h->now(h->ctx), &w)) {
        for (char *c = w.planet; *c; c++) *c = low(*c);
        if (w.parts > 1) snprintf(base, sizeof base, "%.36s %d", w.planet, w.part); else snprintf(base, sizeof base, "%.36s", w.planet);
    }
    for (int k = 0, there = 1; there && k < 26; k++) {
        if (k) snprintf(name, size, "%s %c", base, 'a' + k); else snprintf(name, size, "%s", base);
        there = named_save(h, name, &s) >= 0;
    }
}

/* ---- going about it ---------------------------------------------------------- */

static void go(OhbMenu *m, int screen, int what, int page) {
    if (m->depth >= OHB_MENU_DEEP) return;
    m->at[m->depth].screen = screen, m->at[m->depth].what = what, m->at[m->depth].page = page;
    m->at[m->depth].focus = screen == S_SETTINGS ? -1 : screen == S_ASK ? 1 : 0;   /* asked: the one that loses nothing */
    m->at[m->depth].scroll = m->at[m->depth].want = 0, m->at[m->depth].id = 0;
    m->depth++, m->drawn = 0, m->naming = 0, m->binding = -1, m->dragging = -1;
    memset(m->glow, 0, sizeof m->glow);
    build(m);
}
static void done(OhbMenu *m, OhbDo todo, int index) { m->todo = todo, m->todo_index = index, m->depth = 0; }
static void back(OhbMenu *m);
/* Where the program sends him from one of its own screens. */
static void leaves(OhbMenu *m, int where) {
    if (where > 0) go(m, S_OWN, 0, where);
    else if (where == OHB_GO_SETTINGS) go(m, S_SETTINGS, 0, 0);
    else if (where == OHB_GO_FLY) done(m, OHB_DO_RESUME, 0);
    else if (where == OHB_GO_PART || where == OHB_GO_END) go(m, S_ASK, where == OHB_GO_PART ? ASK_PART : ASK_END, 0);
    else if (where == OHB_GO_BACK && m->depth > 1) back(m);
}
static void back(OhbMenu *m) {
    if (m->binding >= 0) { m->binding = -1; return; }
    if (m->naming) { m->naming = 0; build(m); return; }
    if (m->depth > 1) {
        m->depth--, m->drawn = 0, m->dragging = -1;
        memset(m->glow, 0, sizeof m->glow);
        build(m);
    } else if (m->kind == OHB_MENU_LOBBY) m->host->set(m->host->ctx, OHB_OWN_BACK, 0), leaves(m, m->host->where(m->host->ctx));
    else if (m->kind == OHB_MENU_PAUSE || m->kind == OHB_MENU_SETTINGS || m->kind == OHB_MENU_OTHERS) m->todo = OHB_DO_RESUME, m->depth = 0;
}

void ohb_menu_open(OhbMenu *m, const OhbMenuHost *host, OhbMenuKind kind) {
    OhbWith with = m->with;                              /* the same hands as before */
    int mission = m->mission, mouse = m->mouse;
    memset(m, 0, sizeof *m);
    m->host = host, m->kind = kind, m->with = with, m->mission = mission, m->mouse = mouse;
    m->binding = m->dragging = -1;
    go(m, kind == OHB_MENU_TITLE ? S_TITLE : kind == OHB_MENU_PAUSE ? S_PAUSE : kind == OHB_MENU_LOST || kind == OHB_MENU_FAILED ? S_LOST : kind == OHB_MENU_WON || kind == OHB_MENU_EJECTED ? S_WON : S_SETTINGS, 0, 0);
}
void ohb_menu_open_own(OhbMenu *m, const OhbMenuHost *host, OhbMenuKind kind, int page) {
    ohb_menu_open(m, host, OHB_MENU_TITLE);
    m->kind = kind;
    if (kind != OHB_MENU_TITLE) m->depth = 0;
    else if (page != OHB_OWN) go(m, S_OWN, 0, OHB_OWN);  /* the way back leads over the first of them */
    go(m, S_OWN, 0, page);
}
int ohb_menu_own(const OhbMenu *m) { return m->depth && m->at[m->depth - 1].screen == S_OWN ? m->at[m->depth - 1].page : -1; }
void ohb_menu_go(OhbMenu *m, OhbDo what) {
    if (!m->depth) return;
    if (what == OHB_DO_QUIT) {                           /* asked where something can be lost, and only once */
        int asks = m->kind == OHB_MENU_PAUSE || m->kind == OHB_MENU_SETTINGS || m->kind == OHB_MENU_OTHERS;
        if (!asks || (TOP->screen == S_ASK && TOP->what == ASK_QUIT)) { done(m, what, 0); return; }
    }
    m->depth = 1, m->naming = 0, m->binding = m->dragging = -1;
    if (what == OHB_DO_QUIT) { go(m, S_ASK, ASK_QUIT, 0); return; }
    go(m, what == OHB_DO_NEW ? S_NEW : what == OHB_DO_SAVE ? S_SAVE : what == OHB_DO_LOAD ? S_LOAD : S_SETTINGS, 0, 0);
}
int ohb_menu_page(const OhbMenu *m) { return m->depth && m->at[m->depth - 1].screen == S_SETTINGS ? m->at[m->depth - 1].page : -1; }
int ohb_menu_first(const OhbMenu *m) { return m->depth == 1; }
void ohb_menu_close(OhbMenu *m) { m->depth = 0; }
int  ohb_menu_is_open(const OhbMenu *m) { return m->depth > 0; }
OhbDo ohb_menu_take(OhbMenu *m, int *index, const char **name) {
    OhbDo todo = m->todo;
    if (index) *index = m->todo_index;
    if (name) *name = m->name;
    m->todo = OHB_DO_NOTHING;
    return todo;
}
int ohb_menu_typing(const OhbMenu *m)  { return m->depth && m->naming; }
int ohb_menu_binding(const OhbMenu *m) { return m->depth && m->binding >= 0; }
int ohb_menu_pointer(const OhbMenu *m) { return m->mouse; }

/* The row's value, a step on or back (choices go round; a level stops). */
static void step(OhbMenu *m, int i, int by, int round) {
    const OhbMenuHost *h = m->host;
    OhbRow *r = &m->row[i];
    int to = r->value + by;
    if (r->off || r->count < 1) return;
    if (r->kind == K_LEVEL) to = to < 0 ? 0 : to > r->count ? r->count : to;
    else if (to < 0 || to >= r->count) {
        if (!round) return;
        to = to < 0 ? r->count - 1 : 0;
    }
    if (to == r->value) return;
    if (r->id == R_DIFFICULTY) (void)h->difficulty(h->ctx, to, NULL);
    else if (r->id == R_MISSION) m->mission = to;
    else h->set(h->ctx, r->id - R_THEIRS, to);
    build(m);
}
/* A line of the program's own is typed from here on; and what becomes of it. */
static void types(OhbMenu *m, int i) {
    const OhbRow *r = &m->row[i];
    snprintf(m->name, sizeof m->name, "%s", r->shown);
    m->naming = r->id, m->fresh = m->name[0] != 0, m->most = r->count > 0 && r->count < (int)sizeof m->name ? r->count : (int)sizeof m->name - 1;
    build(m);
}
static void typed(OhbMenu *m) {
    const int id = m->naming, on = TOP->focus >= 0 && m->row[TOP->focus].id == id && m->row[TOP->focus].value;
    m->naming = 0, m->host->typed(m->host->ctx, id - R_THEIRS, m->name);
    const int where = m->host->where(m->host->ctx);
    build(m);
    if (where) leaves(m, where);
    else if (on && m->name[0]) types(m, TOP->focus);     /* and the next one */
}
static void choose(OhbMenu *m, int i) {
    const OhbMenuHost *h = m->host;
    if (!fits(m, i)) return;
    OhbRow *r = &m->row[i];
    if (r->off) return;
    if (r->kind == K_CHOICE) { step(m, i, 1, 1); return; }
    if (r->kind == K_KEY) { m->binding = i; return; }
    if (r->kind == K_TEXT) { types(m, i); return; }
    if (r->id >= R_THEIRS && TOP->screen == S_OWN) {
        h->set(h->ctx, r->id - R_THEIRS, 0);
        const int where = h->where(h->ctx);
        if (where) leaves(m, where); else build(m);
        return;
    }
    if (r->kind == K_BUTTON) { h->set(h->ctx, r->id - R_THEIRS, 0); build(m); return; }
    switch (r->id) {
    case R_RESUME:      done(m, OHB_DO_RESUME, 0); break;
    case R_CONTINUE:    done(m, OHB_DO_LOAD, 0); break;
    case R_NEW:         go(m, S_NEW, 0, 0); break;
    case R_SAVE:        go(m, S_SAVE, 0, 0); break;
    case R_LOAD:        go(m, S_LOAD, 0, 0); break;
    case R_MULTIPLAYER: if (h->title) go(m, S_OWN, 0, OHB_OWN); else done(m, OHB_DO_MULTIPLAYER, 0); break;
    case R_DEMO:        done(m, OHB_DO_DEMO, 0); break;
    case R_SETTINGS:    go(m, S_SETTINGS, 0, 0); break;
    case R_RETRY:       done(m, OHB_DO_RETRY, 0); break;
    case R_NEXT:        done(m, OHB_DO_NEXT, 0); break;
    case R_LEAVE:       if (m->kind >= OHB_MENU_LOST) done(m, OHB_DO_LEAVE, 0); else go(m, S_ASK, ASK_LEAVE, 0); break;
    case R_QUIT:        if (m->kind == OHB_MENU_PAUSE) go(m, S_ASK, ASK_QUIT, 0); else done(m, OHB_DO_QUIT, 0); break;
    case R_BEGIN:       done(m, OHB_DO_NEW, m->mission); break;
    case R_FRESH:
        if (m->naming) {
            if (!m->name[0]) break;
            OhbSave save;
            const int old = named_save(h, m->name, &save);
            if (old < 0) done(m, OHB_DO_SAVE, -1);
            else {
                snprintf(m->name, sizeof m->name, "%s", save.name);
                go(m, S_ASK, ASK_REPLACE, old);
            }
            break;
        }
        suggest(h, m->name, 48);
        m->naming = R_FRESH, m->fresh = 1, m->most = 47;
        build(m);
        break;
    case R_YES:
        if (TOP->what == ASK_FORGET) {                   /* and on with the list, while there is one */
            OhbSave left;
            h->forget(h->ctx, TOP->page);
            back(m);
            if (TOP->screen == S_LOAD && !get_save(h, 0, &left)) back(m);
        } else done(m, k_ask[TOP->what].todo, TOP->page);
        break;
    case R_NO:          back(m); if (m->depth && TOP->screen == S_PAUSE) done(m, OHB_DO_RESUME, 0); break;
    default:
        if (r->id < R_SAVES || r->id >= R_THEIRS) break;
        if (TOP->screen == S_SAVE) {
            snprintf(m->name, sizeof m->name, "%.*s", (int)sizeof m->name - 1, r->label);
            go(m, S_ASK, ASK_REPLACE, r->id - R_SAVES);
        } else if (m->kind == OHB_MENU_PAUSE) go(m, S_ASK, ASK_LOAD, r->id - R_SAVES);
        else done(m, OHB_DO_LOAD, r->id - R_SAVES);
    }
}
static int forgets(const OhbMenu *m, int i) {            /* a save, and one can do away with it */
    return i >= 0 && i < m->rows && m->host->forget && m->row[i].kind == K_SAVE && m->row[i].id >= R_SAVES && m->row[i].id < R_THEIRS && !m->row[i].value;
}
static void turn_page(OhbMenu *m, int by) {
    if (TOP->screen != S_SETTINGS || !m->tabs) return;
    int focus = TOP->focus;
    TOP->page = (TOP->page + by + m->tabs) % m->tabs;
    TOP->scroll = TOP->want = 0, m->drawn = 0;
    TOP->focus = focus < 0 ? -1 : 0;
    memset(m->glow, 0, sizeof m->glow);
    build(m);
}
static void stands(OhbMenu *m) { TOP->id = TOP->screen == S_OWN && fits(m, TOP->focus) ? m->row[TOP->focus].id : 0; }   /* on that one, wherever it will be */
static void move_to(OhbMenu *m, int by, int round) {     /* the next row to stand on */
    int least = TOP->screen == S_SETTINGS ? -1 : 0, i = TOP->focus, n = m->rows;
    for (int k = 0; k <= n; k++) {
        i += by;
        if (i < least) { if (!round) return; i = n - 1; }
        if (i >= n) { if (!round) return; i = least; }
        if (i == -1 || fits(m, i)) { TOP->focus = i; return; }
    }
}

void ohb_menu_key(OhbMenu *m, OhbKey key, OhbWith with) {
    if (!m->depth) return;
    m->with = with, m->mouse = 0;
    build(m);
    if (m->binding >= 0) { if (key == OHB_KEY_BACK || key == OHB_KEY_LEAVE) m->binding = -1; return; }
    if (m->naming) {
        size_t n = strlen(m->name);
        if (key == OHB_KEY_BACK || key == OHB_KEY_LEAVE) back(m);
        else if (key == OHB_KEY_CHOOSE) { if (m->naming == R_FRESH) choose(m, 0); else typed(m); }
        else if (m->naming != R_FRESH && (key == OHB_KEY_UP || key == OHB_KEY_DOWN || key == OHB_KEY_TAB || key == OHB_KEY_TAB_BACK)) {
            typed(m), m->naming = 0;
            if (m->depth && TOP->screen == S_OWN) build(m), move_to(m, key == OHB_KEY_UP || key == OHB_KEY_TAB_BACK ? -1 : 1, 1), stands(m);
        }
        else if (key == OHB_KEY_ERASE && n) {
            if (m->fresh) n = 1, m->name[0] = 0;         /* the whole suggestion */
            while (n > 1 && ((unsigned char)m->name[n - 1] & 0xC0) == 0x80) n--;
            m->name[n - 1] = 0, m->fresh = 0;
            build(m);
        }
        return;
    }
    int f = TOP->focus, kind = f >= 0 ? m->row[f].kind : -1;
    const int depth = m->depth;
    switch (key) {
    case OHB_KEY_UP:        move_to(m, -1, 1); break;
    case OHB_KEY_DOWN:      move_to(m, 1, 1); break;
    case OHB_KEY_PAGE_UP:   for (int i = 0; i < 8; i++) move_to(m, -1, 0); break;
    case OHB_KEY_PAGE_DOWN: for (int i = 0; i < 8; i++) move_to(m, 1, 0); break;
    case OHB_KEY_FIRST:     TOP->focus = TOP->id = 0; build(m); break;
    case OHB_KEY_LAST:      TOP->focus = m->rows - 1; break;
    case OHB_KEY_TAB:       turn_page(m, 1); break;
    case OHB_KEY_TAB_BACK:  turn_page(m, -1); break;
    case OHB_KEY_LEFT: case OHB_KEY_RIGHT: {
        int by = key == OHB_KEY_LEFT ? -1 : 1;
        if (f < 0) turn_page(m, by);
        else if (kind == K_CHOICE || kind == K_LEVEL) step(m, f, by, kind == K_CHOICE);
        else if (TOP->screen == S_ASK) move_to(m, by, 1);
        break;
    }
    case OHB_KEY_CHOOSE:    if (f < 0) move_to(m, 1, 0); else choose(m, f); break;
    case OHB_KEY_ERASE:
        if (kind == K_KEY && !m->row[f].off) m->host->bind(m->host->ctx, m->row[f].id - R_THEIRS, 0, -1), build(m);
        else if (forgets(m, f)) go(m, S_ASK, ASK_FORGET, m->row[f].id - R_SAVES);
        break;
    case OHB_KEY_BACK:      back(m); break;
    case OHB_KEY_LEAVE:     if (m->kind == OHB_MENU_TITLE || (m->kind >= OHB_MENU_LOST && m->kind != OHB_MENU_OTHERS)) back(m); else done(m, OHB_DO_RESUME, 0); break;
    }
    if (m->depth == depth) stands(m);
}
void ohb_menu_type(OhbMenu *m, const char *text) {
    if (!ohb_menu_typing(m)) return;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        size_t n = m->fresh ? 0 : strlen(m->name);
        if (*p < ' ' || *p == 127 || (m->naming == R_FRESH && (*p > '~' || strchr("\\/:*?\"<>|.", *p)))) continue;   /* what a file's name takes everywhere */
        if ((int)n >= m->most || (!n && *p == ' ')) continue;
        m->name[n] = (char)*p, m->name[n + 1] = 0, m->fresh = 0;
    }
    build(m);
}
void ohb_menu_bind(OhbMenu *m, int key, int button) {
    int i = m->binding;
    m->binding = -1;
    if (!m->depth || i < 0 || i >= m->rows || (!key && button < 0)) return;
    m->host->bind(m->host->ctx, m->row[i].id - R_THEIRS, key, button);
    build(m);
}

/* ---- the mouse --------------------------------------------------------------- */

static int under(const OhbMenu *m, float x, float y) {   /* the row there, or -1 */
    if (m->list.w > 0 && !ohb_in(&m->list, x, y)) return -1;
    for (int i = 0; i < m->rows; i++) if (fits(m, i) && ohb_in(&m->row[i].box, x, y)) return i;
    return -1;
}
void ohb_menu_mouse(OhbMenu *m, float x, float y) {
    if (!m->depth) return;
    m->mx = x, m->my = y, m->mouse = 1, m->with = OHB_WITH_KEYS;
    m->over_back = ohb_in(&m->back, x, y);
    if (m->naming || m->binding >= 0 || m->dragging >= 0) return;
    int i = under(m, x, y);
    if (i >= 0) TOP->focus = i, stands(m);
}
static void set_level(OhbMenu *m, int i, float x) {
    OhbRow *r = &m->row[i];
    float at = (x - r->less.x) / (r->less.w > 0 ? r->less.w : 1);
    int to = (int)floorf(at * (float)r->count + 0.5f);
    step(m, i, (to < 0 ? 0 : to > r->count ? r->count : to) - r->value, 0);
}
void ohb_menu_press(OhbMenu *m, float x, float y) {
    if (!m->depth) return;
    ohb_menu_mouse(m, x, y);
    if (m->binding >= 0) { m->binding = -1; return; }
    if (ohb_in(&m->back, x, y)) { back(m); return; }
    for (int i = 0; i < m->tabs; i++)
        if (ohb_in(&m->tab[i], x, y)) { int by = i - TOP->page; TOP->focus = -1; if (by) turn_page(m, by); return; }
    int i = under(m, x, y);
    if (m->naming && m->naming != R_FRESH) {             /* it is his now, and the click is for what it is on */
        const int on = i >= 0 ? m->row[i].id : 0;
        if (on == m->naming) return;
        typed(m), m->naming = 0;
        if (!m->depth || TOP->screen != S_OWN) return;
        build(m);
        if (i >= 0 && i < m->rows && m->row[i].id == on) TOP->focus = i, stands(m);
    }
    if (m->naming) { if (i == 0) choose(m, 0); else back(m); return; }
    if (i < 0) return;
    OhbRow *r = &m->row[i];
    if (r->kind == K_LEVEL) { if (!r->off && ohb_in(&r->less, x, r->less.y)) m->dragging = i, set_level(m, i, x); }
    else if (r->kind == K_CHOICE && ohb_in(&r->less, x, y)) step(m, i, -1, 1);
    else choose(m, i);
}
void ohb_menu_drag(OhbMenu *m, float x, float y) {
    ohb_menu_mouse(m, x, y);
    if (m->depth && m->dragging >= 0 && m->dragging < m->rows) set_level(m, m->dragging, x);
}
void ohb_menu_release(OhbMenu *m) { m->dragging = -1; }
void ohb_menu_wheel(OhbMenu *m, float notches) {
    if (!m->depth || m->naming || m->binding >= 0) return;
    m->mouse = 1;
    TOP->want -= notches * m->list.h * 0.2f;
    if (TOP->want > m->tall - m->list.h) TOP->want = m->tall - m->list.h;
    if (TOP->want < 0) TOP->want = 0;
}

/* ---- drawing ----------------------------------------------------------------- */

typedef struct { const OhbCanvas *c; float u, l, r, h, dt; } Page;   /* a unit, the sides, the height, in pixels */
static float unit(const OhbCanvas *c) { return c->h / 720 < c->w / 960 ? c->h / 720 : c->w / 960; }

static float row_height(int kind) {
    return kind == K_SIGN ? 46 : kind == K_SPACE ? 14 : kind == K_SAVE || kind == K_NAME ? 54 : kind == K_HEADING ? 42 : 34;
}
static float ease(float now, float to, float dt, float rate) { return now + (to - now) * (1 - expf(-dt * rate)); }
/* Text that has only so much room: smaller, as far as it can be read, when it is longer. */
static float room_for(const OhbCanvas *c, int font, float size, float room, const char *s) {
    float w = ohb_width(c, font, size, s);
    return w <= room || w <= 0 ? size : room / w < 0.72f ? size * 0.72f : size * room / w;
}

static void draw_value(OhbMenu *m, const Page *p, OhbRow *r, float lit, int focus) {
    const OhbCanvas *c = p->c;
    float u = p->u, size = 17 * u, w = 300 * u, right = r->box.x + r->box.w - 10 * u, x = right - w;
    float mid = r->box.y + r->box.h / 2, base = ohb_middle(OHB_FONT_TEXT, size, r->box.y, r->box.h);
    OhbColor color = r->off ? OHB_FAINT : ohb_mix(OHB_PHOSPHOR, 0xFFB9F2C8u, lit);
    if (r->kind == K_LEVEL) {
        float number = 58 * u;
        r->less = (OhbBox){ x, r->box.y, w - number, r->box.h };
        ohb_gauge(c, (OhbBox){ x, mid - 6 * u, w - number, 12 * u }, u, r->count ? (float)r->value / (float)r->count : 0, color);
        ohb_text_right(c, OHB_FONT_TEXT, size, right, base, color, r->shown);
        return;
    }
    if (r->kind == K_KEY) {
        int waits = m->binding >= 0 && &m->row[m->binding] == r;
        if (waits) {
            if (fmod(m->now, 0.9) < 0.6) ohb_text(c, OHB_FONT_TEXT, size, x, base, OHB_LIT, "Press a key or a button");
            return;
        }
        ohb_text(c, OHB_FONT_TEXT, size, x, base, r->shown[0] ? color : OHB_FAINT, r->shown[0] ? r->shown : "none");
        ohb_text(c, OHB_FONT_TEXT, size, x + w / 2 + 6 * u, base, color, r->button);
        return;
    }
    if (r->kind == K_TEXT) {
        const int here = m->naming == r->id;
        const char *s = r->shown;
        ohb_rect(c, x - 8 * u, r->box.y + 4 * u, w + 8 * u, r->box.h - 8 * u, ohb_fade(OHB_GLASS, 0.9f));
        while (*s && ohb_width(c, OHB_FONT_TEXT, size, s) > w - 12 * u) for (s++; ((unsigned char)*s & 0xC0) == 0x80; s++) {}   /* its end is what he sees */
        const float wide = ohb_width(c, OHB_FONT_TEXT, size, s);
        if (here && m->fresh) ohb_rect(c, x - 2 * u, r->box.y + 7 * u, wide + 4 * u, r->box.h - 14 * u, OHB_PHOSPHOR_DIM);
        ohb_text(c, OHB_FONT_TEXT, size, x, base, here ? 0xFFB9F2C8u : color, s);
        if (here && fmod(m->now, 1.0) < 0.6) ohb_rect(c, x + wide + 2 * u, r->box.y + 7 * u, 2 * u, r->box.h - 14 * u, OHB_PHOSPHOR);
        return;
    }
    if (r->kind != K_CHOICE) return;
    size = room_for(c, OHB_FONT_TEXT, size, w - 60 * u, r->shown), base = ohb_middle(OHB_FONT_TEXT, size, r->box.y, r->box.h);
    float tw = ohb_width(c, OHB_FONT_TEXT, size, r->shown), middle = x + w / 2;
    r->less = (OhbBox){ x - 8 * u, r->box.y, 40 * u, r->box.h };
    r->more = (OhbBox){ right - 32 * u, r->box.y, 42 * u, r->box.h };
    ohb_text(c, OHB_FONT_TEXT, size, middle - tw / 2, base, color, r->shown);
    if (focus && !r->off) {
        int l = m->mouse && ohb_in(&r->less, m->mx, m->my), g = m->mouse && ohb_in(&r->more, m->mx, m->my);
        ohb_chevron(c, x + 12 * u, mid, 11 * u, 0, l ? OHB_LIT : color);
        ohb_chevron(c, right - 12 * u, mid, 11 * u, 1, g ? OHB_LIT : color);
    }
}

static void draw_row(OhbMenu *m, const Page *p, int i, float lit, int focus) {
    const OhbCanvas *c = p->c;
    OhbRow *r = &m->row[i];
    float u = p->u, x = r->box.x + 16 * u;
    OhbColor color = r->off ? ohb_mix(OHB_FAINT, OHB_BONE, 0.25f * lit) : ohb_mix(OHB_BONE, OHB_LIT, lit);
    if (r->kind == K_SPACE) return;
    if (r->kind == K_HEADING) {
        ohb_text(c, OHB_FONT_SIGN, 13 * u, r->box.x, r->box.y + r->box.h - 9 * u, OHB_COPPER, r->label);
        return;
    }
    if (lit > 0.004f) ohb_lamp(c, r->box, u, r->off ? lit * 0.35f : lit);
    if (r->kind == K_SIGN) {
        ohb_text(c, OHB_FONT_SIGN, 21 * u, x, ohb_middle(OHB_FONT_SIGN, 21 * u, r->box.y, r->box.h), color, r->label);
    } else if (r->kind == K_SAVE) {
        int plain = !r->shown[0] && !r->button[0];       /* "New save" */
        float y = plain ? ohb_middle(OHB_FONT_TEXT, 19 * u, r->box.y, r->box.h) : r->box.y + 23 * u;
        ohb_text(c, OHB_FONT_TEXT, 19 * u, x, y, color, r->label);
        ohb_text(c, OHB_FONT_TEXT, 15 * u, x, r->box.y + 43 * u, ohb_mix(OHB_FAINT, OHB_BONE, 0.45f + 0.4f * lit), r->shown);
        ohb_text_right(c, OHB_FONT_TEXT, 15 * u, r->box.x + r->box.w - 12 * u, r->box.y + 23 * u, OHB_PHOSPHOR, r->button);
    } else if (r->kind == K_NAME) {
        float y = ohb_middle(OHB_FONT_TEXT, 19 * u, r->box.y, r->box.h), w = ohb_width(c, OHB_FONT_TEXT, 19 * u, r->label);
        ohb_rect(c, r->box.x + 8 * u, r->box.y + 9 * u, r->box.w - 20 * u, r->box.h - 18 * u, OHB_GLASS);
        if (m->fresh) ohb_rect(c, x - 2 * u, r->box.y + 14 * u, w + 4 * u, r->box.h - 28 * u, OHB_PHOSPHOR_DIM);
        ohb_text(c, OHB_FONT_TEXT, 19 * u, x, y, 0xFFB9F2C8u, r->label);
        if (fmod(m->now, 1.0) < 0.6) ohb_rect(c, x + w + 2 * u, r->box.y + 14 * u, 2 * u, r->box.h - 28 * u, OHB_PHOSPHOR);
    } else {
        ohb_text(c, OHB_FONT_TEXT, 18 * u, x, ohb_middle(OHB_FONT_TEXT, 18 * u, r->box.y, r->box.h), color, r->label);
        draw_value(m, p, r, lit, focus);
    }
}

/* The rows in a box, moved so that the one you are on is seen. */
static void draw_rows(OhbMenu *m, const Page *p, OhbBox list) {
    const OhbCanvas *c = p->c;
    float u = p->u, y = 0, focus_y = 0, focus_h = 0;
    int f = TOP->focus;
    for (int i = 0; i < m->rows; i++) {
        float h = row_height(m->row[i].kind) * u;
        if (i == f) focus_y = i ? y : 0, focus_h = h;
        y += h;
    }
    m->tall = y, m->list = list;
    float most = m->tall > list.h ? m->tall - list.h : 0, margin = 34 * u;
    if (!m->mouse && f >= 0) {                           /* the mouse has its wheel */
        if (focus_y - margin < TOP->want) TOP->want = focus_y - margin;
        if (focus_y + focus_h + margin > TOP->want + list.h) TOP->want = focus_y + focus_h + margin - list.h;
    }
    TOP->want = TOP->want < 0 ? 0 : TOP->want > most ? most : TOP->want;
    TOP->scroll = !m->drawn ? TOP->want : ease(TOP->scroll, TOP->want, p->dt, 18);
    if (fabsf(TOP->scroll - TOP->want) < 0.5f) TOP->scroll = TOP->want;
    if (most > 0) c->clip(c->ctx, list.x - 20 * u, list.y, list.w + 40 * u, list.h);
    y = list.y - TOP->scroll;
    for (int i = 0; i < m->rows; i++) {
        OhbRow *r = &m->row[i];
        float h = row_height(r->kind) * u;
        r->box = (OhbBox){ list.x, y, list.w - (most > 0 ? 18 * u : 0), h };
        r->less = r->more = (OhbBox){ 0, 0, 0, 0 };
        m->glow[i] = ease(m->glow[i], i == f, p->dt, i == f ? 30 : 14);
        if (y + h > list.y && y < list.y + list.h) draw_row(m, p, i, m->glow[i], i == f);
        y += h;
    }
    if (most > 0) {
        float seen = list.h / m->tall, bar = list.h * seen, at = (list.h - bar) * TOP->scroll / most;
        c->clip(c->ctx, 0, 0, 0, 0);
        ohb_rect(c, list.x + list.w - 4 * u, list.y, 3 * u, list.h, ohb_fade(OHB_STEEL, 0.45f));
        ohb_rect(c, list.x + list.w - 4 * u, list.y + at, 3 * u, bar, OHB_COPPER);
    }
}

static const char *const k_keys[4][5] = {                /* choose, back, the pages' two, take a key away */
    { "Enter", "Esc", "Tab", NULL, "Del" }, { "A", "B", "LB", "RB", "X" }, { "Cross", "Circle", "L1", "R1", "Square" }, { "B", "A", "L", "R", "Y" }
};

/* E.V.E.'s line: what the row you are on does, written as she writes it. */
static void draw_said(OhbMenu *m, const Page *p) {
    const OhbCanvas *c = p->c;
    float u = p->u, w = p->r - p->l;
    const char *text = "";
    char keys[120];
    if (m->binding >= 0) text = "Press the new key for this, or the controller's button. Esc leaves it as it is.";
    else if (m->naming && m->naming != R_FRESH) text = TOP->focus >= 0 && m->row[TOP->focus].value ? "Enter sends it. Esc when you have said enough." : "Enter keeps it. Esc leaves it as it was.";
    else if (TOP->focus >= 0 && TOP->focus < m->rows) {
        text = m->row[TOP->focus].help;
        if (!text[0] && m->row[TOP->focus].kind == K_KEY) {
            snprintf(keys, sizeof keys, "%s, then another key or a button of the controller. %s takes them away.", k_keys[m->with][0], k_keys[m->with][4]);
            text = keys;
        }
    } else if (TOP->screen == S_SETTINGS) text = "Left and right turn the pages; down goes into this one.";
    if (strcmp(text, m->said)) snprintf(m->said, sizeof m->said, "%s", text), m->said_at = m->now;
    if (w > 600 * u) w = 600 * u;
    OhbBox b = { p->l, p->h - 104 * u, w, 66 * u };
    ohb_glass(c, b, u, 1);
    int lines = ohb_wrap(c, OHB_FONT_TEXT, 17 * u, 0, 0, w - 40 * u, 22 * u, 0, m->said, -1, 2, 0);
    ohb_wrap(c, OHB_FONT_TEXT, 17 * u, b.x + 16 * u, b.y + (lines > 1 ? 28 : 39) * u, w - 40 * u, 22 * u, OHB_PHOSPHOR, m->said,
             (int)((m->now - m->said_at) * 260) + 1, 2, 1);
}

/* What the keys do here, from the right; the way back can be clicked. */
static float hint(const Page *p, float right, float y, const char *one, const char *two, const char *what, int lit) {
    const OhbCanvas *c = p->c;
    float u = p->u, size = 15 * u, w = ohb_width(c, OHB_FONT_TEXT, size, what), x = right - w;
    OhbColor color = lit ? OHB_LIT : ohb_mix(OHB_FAINT, OHB_BONE, 0.6f);
    ohb_text(c, OHB_FONT_TEXT, size, x, ohb_middle(OHB_FONT_TEXT, size, y, 20 * u), color, what);
    for (int k = 0; k < 2; k++) {
        const char *name = k ? one : two;
        if (!name) continue;
        float cap = ohb_width(c, OHB_FONT_TEXT, 13 * u, name) + 12 * u;
        if (cap < 20 * u) cap = 20 * u;
        x -= cap + 7 * u;
        ohb_keycap(c, x, y, u, name, color);
    }
    return x;
}
static void draw_hints(OhbMenu *m, const Page *p) {
    const char *const *k = k_keys[m->with];
    float u = p->u, y = p->h - 58 * u, right = p->r, x;
    int f = TOP->focus;
    m->back = (OhbBox){ 0, 0, 0, 0 };
    if (m->depth > 1 || m->kind == OHB_MENU_PAUSE || m->kind == OHB_MENU_SETTINGS || m->kind >= OHB_MENU_OTHERS) {
        x = hint(p, right, y, k[1], NULL, m->binding >= 0 || m->naming ? "Cancel" : m->depth == 1 && m->kind == OHB_MENU_OTHERS ? "Fly on" : "Back", m->mouse && m->over_back);
        m->back = (OhbBox){ x - 8 * u, y - 10 * u, right - x + 16 * u, 40 * u };
        right = x - 24 * u;
    }
    if (p->r - p->l < 860 * u && TOP->screen == S_SETTINGS && f >= 0 && m->row[f].kind == K_KEY) return;   /* no room */
    if (TOP->screen == S_SETTINGS && m->binding < 0) {
        if (f >= 0 && m->row[f].kind == K_KEY) right = hint(p, right, y, k[4], NULL, "Clear", 0) - 24 * u;
        else (void)hint(p, right, y, k[2], k[3], "Next page", 0);
    } else if (!m->naming && forgets(m, f)) (void)hint(p, right, y, k[4], NULL, "Delete", 0);
}

void ohb_menu_skip(const OhbCanvas *c, OhbWith with, float alpha) {
    const float u = unit(c), y = c->h - 38 * u;
    const float w = ohb_width(c, OHB_FONT_TEXT, 15 * u, "Skip"), cap = ohb_width(c, OHB_FONT_TEXT, 13 * u, k_keys[with][1]) + 12 * u, x = c->w - 28 * u - w;
    const OhbColor color = ohb_fade(OHB_BONE, alpha);
    ohb_rect(c, x - cap - 17 * u, y - 7 * u, cap + w + 27 * u, 34 * u, ohb_fade(0xFF000000u, 0.6f * alpha));
    ohb_text(c, OHB_FONT_TEXT, 15 * u, x, ohb_middle(OHB_FONT_TEXT, 15 * u, y, 20 * u), color, "Skip");
    ohb_keycap(c, x - cap - 7 * u, y, u, k_keys[with][1], color);
}

static void draw_tabs(OhbMenu *m, const Page *p, float y) {
    const OhbCanvas *c = p->c;
    float u = p->u, x = p->l, size = 15 * u, h = 40 * u;
    float *glow = &m->glow[OHB_MENU_ROWS];
    *glow = ease(*glow, TOP->focus < 0, p->dt, 20);
    for (int i = 0; i < m->tabs; i++) {
        const char *name = m->host->page(m->host->ctx, i);
        float w = ohb_width(c, OHB_FONT_SIGN, size, name) + 28 * u;
        int here = i == TOP->page, over;
        m->tab[i] = (OhbBox){ x, y, w, h };
        over = m->mouse && ohb_in(&m->tab[i], m->mx, m->my);
        if (here) {
            OhbColor low = ohb_fade(OHB_EMBER, 0.12f + 0.42f * *glow), top = ohb_fade(OHB_EMBER, 0);
            c->quad(c->ctx, x, y, w, h, (OhbColor[4]){ top, top, low, low });
            ohb_rect(c, x, y + h - 3 * u, w, 3 * u, ohb_mix(OHB_EMBER, OHB_EMBER_HOT, *glow));
        }
        ohb_text(c, OHB_FONT_SIGN, size, x + 14 * u, ohb_middle(OHB_FONT_SIGN, size, y, h - 2 * u),
                 here ? OHB_LIT : over ? OHB_BONE : ohb_mix(OHB_FAINT, OHB_BONE, 0.45f), name);
        x += w;
    }
    ohb_rect(c, p->l, y + h, p->r - p->l, u < 1 ? 1 : u, ohb_fade(OHB_STEEL, 0.6f));
}

/* The panels beside a list: as high as what is in them, up to the box. */
static void mission_part(const OhbMission *w, char *out, size_t n) {
    if (w->parts > 1) snprintf(out, n, "%s, mission %d of %d", w->name, w->part, w->parts);
    else snprintf(out, n, "%s", w->name);
}
/* Which of n lines there is room for, with the one he is at among them and the next: from *first to before the answer. What is left out
 * at either end takes up a line itself. */
static int in_view(const float *high, int n, int now, float room, float line, int *first) {
    const int wanted = now + 1 < n ? now + 1 : now;
    int last;
    for (*first = 0;; ++*first) {
        float left = room - (*first ? line : 0);
        for (last = *first; last < n && high[last] + (last + 1 < n ? line : 0) <= left; last++) left -= high[last];
        if (last > wanted || *first >= now) return last;
    }
}
static void draw_mission(OhbMenu *m, const Page *p, OhbBox b) {   /* beside the pause, and a mission that is over */
    const OhbCanvas *c = p->c;
    const OhbMenuHost *h = m->host;
    OhbMission w;
    OhbObjective o;
    float u = p->u, x = b.x + 22 * u, wide = b.w - 44 * u, y = b.y + 102 * u, high[64], used = 0;
    char line[96];
    int mission = h->now(h->ctx), n = 0, now = 0, first, last, done = 1;
    if (mission < 0 || !h->mission(h->ctx, mission, &w)) return;
    mission_part(&w, line, sizeof line);
    for (; n < 64 && h->objective(h->ctx, n, &o); n++) {
        if (o.current) now = n;
        high[n] = ((float)ohb_wrap(c, OHB_FONT_TEXT, 16 * u, 0, 0, wide - 24 * u, 20 * u, 0, o.text, -1, 3, 0) * 20 + 9) * u;
    }
    last = in_view(high, n, now, b.h - 93 * u, 29 * u, &first);
    for (int i = first; i < last; i++) used += high[i];
    used += 102 * u + ((first > 0) + (last < n)) * 29 * u;
    if (used < b.h) b.h = used;
    ohb_panel(c, b, u, 0.82f);
    ohb_text(c, OHB_FONT_SIGN, 20 * u, x, b.y + 40 * u, OHB_COPPER, w.planet);
    ohb_text(c, OHB_FONT_TEXT, 17 * u, x, b.y + 65 * u, ohb_mix(OHB_FAINT, OHB_BONE, 0.55f), line);
    for (int i = 0; i < first; i++) done = done && h->objective(h->ctx, i, &o) && o.done;
    if (first) {
        snprintf(line, sizeof line, !done ? "%d more before these" : first > 1 ? "The first %d are done." : "The first is done.", first);
        if (done) ohb_tick(c, x, y - 5 * u, 13 * u, OHB_PHOSPHOR);
        ohb_text(c, OHB_FONT_TEXT, 16 * u, x + 24 * u, y, OHB_FAINT, line), y += 29 * u;
    }
    for (int i = first; i < last && h->objective(h->ctx, i, &o); y += high[i++]) {
        OhbColor color = o.done ? OHB_FAINT : o.current ? OHB_LIT : OHB_BONE;
        if (o.current && !o.done) ohb_rect(c, b.x, y - 14 * u, 4 * u, 20 * u, OHB_EMBER_HOT);
        if (o.done) ohb_tick(c, x, y - 5 * u, 13 * u, OHB_PHOSPHOR);
        else ohb_rect(c, x + 4 * u, y - 8 * u, 5 * u, 5 * u, ohb_fade(color, 0.8f));
        ohb_wrap(c, OHB_FONT_TEXT, 16 * u, x + 24 * u, y, wide - 24 * u, 20 * u, color, o.text, -1, 3, 1);
    }
    if (last < n) snprintf(line, sizeof line, "%d more after these", n - last), ohb_text(c, OHB_FONT_TEXT, 16 * u, x + 24 * u, y, OHB_FAINT, line);
}
static void draw_briefing(OhbMenu *m, const Page *p, OhbBox b) {  /* beside a new game: the game's own words */
    const OhbCanvas *c = p->c;
    OhbMission w;
    float u = p->u, x = b.x + 22 * u, line = 20.5f * u;
    char part[96];
    if (!m->host->mission(m->host->ctx, m->mission, &w)) return;
    mission_part(&w, part, sizeof part);
    int most = (int)((b.h - 112 * u) / line) + 1;
    int lines = w.briefing ? ohb_wrap(c, OHB_FONT_TEXT, 16 * u, 0, 0, b.w - 44 * u, line, 0, w.briefing, -1, most, 0) : 0;
    b.h = lines ? 96 * u + (float)lines * line + 4 * u : 82 * u;
    ohb_glass(c, b, u, 0.94f);
    ohb_text(c, OHB_FONT_SIGN, 18 * u, x, b.y + 38 * u, OHB_PHOSPHOR, w.planet);
    ohb_text(c, OHB_FONT_TEXT, 16 * u, x, b.y + 62 * u, ohb_mix(OHB_PHOSPHOR_DIM, OHB_PHOSPHOR, 0.7f), part);
    if (lines) ohb_wrap(c, OHB_FONT_TEXT, 16 * u, x, b.y + 96 * u, b.w - 44 * u, line, OHB_PHOSPHOR, w.briefing, -1, most, 1);
}

/* Beside a screen of the program's own: what it has to say there. */
static void draw_beside(OhbMenu *m, const Page *p, OhbBox b) {
    const OhbCanvas *c = p->c;
    const OhbMenuHost *h = m->host;
    const float u = p->u, in = 22 * u, wide = b.w - 2 * in, most = b.h;
    const int on = TOP->focus >= 0 && TOP->focus < m->rows ? m->row[TOP->focus].id - R_THEIRS : 0;
    OhbBeside l;
    float y = 12 * u;
    if (!h->beside || b.w < 200 * u) return;
    for (int draw = 0; draw < 2; draw++) {
        if (draw) { if (y < 24 * u) return; b.h = y + 14 * u < most ? y + 14 * u : most, ohb_panel(c, b, u, 0.82f); }
        y = 12 * u;
        for (int i = 0; memset(&l, 0, sizeof l), h->beside(h->ctx, TOP->page, on, i, &l); i++) {
            const int sign = l.of == OHB_BESIDE_HEADING, font = sign ? OHB_FONT_SIGN : OHB_FONT_TEXT;
            const float size = (sign ? 18 : l.of == OHB_BESIDE_FAINT ? 14 : 16.5f) * u, line = size * 1.3f, past = l.mark ? 12 * u : 0, end = l.end[0] ? ohb_width(c, OHB_FONT_TEXT, 14 * u, l.end) + 10 * u : 0;
            if (l.of == OHB_BESIDE_ROOM) { y += 12 * u; continue; }
            if (l.of == OHB_BESIDE_DRAWN) {
                if (y + l.high * u > most - 12 * u) break;
                if (draw && h->draws) h->draws(h->ctx, TOP->page, c, (OhbBox){ b.x + in, b.y + y, wide, l.high * u }, m->now);
                y += l.high * u;
                continue;
            }
            const int room = l.whole ? (int)((most - 12 * u - y) / line) : 4;
            const char *text = l.whole ? l.whole : l.text;
            const int lines = room > 0 ? ohb_wrap(c, font, size, 0, 0, wide - past - end, line, 0, text, -1, room, 0) : 1;
            if (y + (float)lines * line > most - 12 * u) break;
            if (draw) {
                const OhbColor color = sign ? OHB_COPPER : l.of == OHB_BESIDE_SAID ? OHB_PHOSPHOR : l.of == OHB_BESIDE_FAINT ? ohb_mix(OHB_FAINT, OHB_BONE, 0.3f) : OHB_BONE;
                if (l.mark) ohb_rect(c, b.x + in, b.y + y + 3 * u, 3 * u, line - 5 * u, l.mark);
                ohb_wrap(c, font, size, b.x + in + past, b.y + y + size, wide - past - end, line, color, text, -1, room, 1);
                ohb_text_right(c, OHB_FONT_TEXT, 14 * u, b.x + b.w - in, b.y + y + size, ohb_mix(OHB_FAINT, OHB_BONE, 0.4f), l.end);
            }
            y += (float)lines * line + (sign ? 8 : 3) * u;
        }
    }
}

static void heading(const Page *p, float y, const char *s) { ohb_text(p->c, OHB_FONT_SIGN, 26 * p->u, p->l, y, OHB_COPPER, s); }

void ohb_menu_draw(OhbMenu *m, const OhbCanvas *c, double seconds) {
    if (!m->depth) return;
    float w = c->w, h = c->h, u = unit(c);
    float wide = w / u, side = wide >= 1200 ? 72 : 44, room = wide > 1500 ? 1500 : wide, dt = (float)(seconds - m->now);
    dt = dt < 0 || dt > 0.25f ? 0.016f : dt;
    m->now = seconds;
    Page p = { c, u, ((wide - room) / 2 + side) * u, 0, h, dt };
    p.r = w - p.l;
    build(m);
    int s = TOP->screen, title = m->kind == OHB_MENU_TITLE || m->kind == OHB_MENU_LOBBY;
    if (title) {
        ohb_rect(c, 0, 0, w, h, 0xFF000000u);
        ohb_stars(c, u, seconds);
        float size = (wide >= 1200 ? 500 : 450) * u, x = p.r - size + (wide >= 1200 ? 0 : 26 * u), y = (wide >= 1200 ? 88 : 104) * u;
        m->emblem = !m->drawn && m->depth == 1 && s == S_TITLE ? 1 : ease(m->emblem, s == S_TITLE, dt, 12);
        if (m->emblem > 0.01f) c->picture(c->ctx, OHB_PICTURE_EMBLEM, x, y, size, size, m->emblem);
    }
    float top = 96 * u, bottom = h - 128 * u;            /* what is between the name and E.V.E.'s line */
    int beside = s == S_PAUSE || s == S_LOST || s == S_WON || s == S_NEW;
    float half = beside || s == S_TITLE ? 372 * u : p.r - p.l;
    if (half > p.r - p.l) half = p.r - p.l;
    if (s == S_SETTINGS || s == S_LOAD || s == S_SAVE) {
        float most = 780 * u, in = 22 * u;
        if (half > most) half = most;
        OhbBox b = { p.l, 30 * u, half, h - 150 * u };
        ohb_panel(c, b, u, title ? 0.72f : 0.80f);
        Page q = p;
        q.l = p.l + in, q.r = p.l + half - in;
        if (s == S_SETTINGS) {
            draw_tabs(m, &q, 44 * u);
            draw_rows(m, &q, (OhbBox){ q.l, 96 * u, q.r - q.l, bottom - 100 * u });
        } else {
            heading(&q, 78 * u, s == S_LOAD ? "Load game" : "Save game");
            draw_rows(m, &q, (OhbBox){ q.l, 100 * u, q.r - q.l, bottom - 104 * u });
            const int id = TOP->focus >= 0 && TOP->focus < m->rows ? m->row[TOP->focus].id - R_SAVES : -1;
            const float x = b.x + b.w + 28 * u, shot = p.r - x, high = shot * 9 / 16, line = 2 * u;
            if (id >= 0 && OHB_PICTURE_SAVE + id < OHB_PICTURE_COCKPIT && wide >= 1200 && c->picture(c->ctx, OHB_PICTURE_SAVE + id, x, b.y, shot, high, 1)) {
                ohb_rect(c, x, b.y, shot, line, OHB_STEEL), ohb_rect(c, x, b.y + high - line, shot, line, OHB_STEEL);
                ohb_rect(c, x, b.y, line, high, OHB_STEEL), ohb_rect(c, x + shot - line, b.y, line, high, OHB_STEEL);
            }
        }
    } else if (s == S_OWN) {
        const char *under = NULL;
        int alarm = 0;
        const float in = 22 * u;
        const char *name = m->host->title(m->host->ctx, TOP->page, &under, &alarm);
        half = p.r - p.l;
        if (wide >= 900) half = half * 0.56f > 700 * u ? 700 * u : half * 0.56f;
        const OhbBox b = { p.l, 30 * u, half, h - 150 * u };
        Page q = p;
        ohb_panel(c, b, u, title ? 0.72f : 0.80f);
        q.l = p.l + in, q.r = p.l + half - in;
        heading(&q, 78 * u, name);
        const float size = 16 * u;
        const int lines = under && under[0] ? ohb_wrap(c, OHB_FONT_TEXT, size, q.l, 104 * u, q.r - q.l, 20 * u, alarm ? OHB_EMBER_HOT : ohb_mix(OHB_FAINT, OHB_BONE, 0.6f), under, -1, 3, 1) : 0;
        const float from = (lines ? 98 + 20 * (float)lines : 100) * u;
        draw_rows(m, &q, (OhbBox){ q.l, from + 6 * u, q.r - q.l, bottom - from - 10 * u });
        if (wide >= 900) draw_beside(m, &p, (OhbBox){ b.x + b.w + 28 * u, b.y, p.r - b.x - b.w - 28 * u, b.h });
    } else if (s == S_ASK) {
        char ask[96];
        snprintf(ask, sizeof ask, k_ask[TOP->what].ask, m->asked);
        top = h * 0.30f;
        heading(&p, top, ask);
        ohb_text(c, OHB_FONT_TEXT, 19 * u, p.l, top + 34 * u, OHB_BONE, TOP->what == ASK_QUIT && m->kind >= OHB_MENU_OTHERS ? OTHERS : has(m, OHB_PART_SAVES) || TOP->what >= ASK_PART ? k_ask[TOP->what].why : NO_SAVES);
        draw_rows(m, &p, (OhbBox){ p.l, top + 64 * u, 372 * u, 100 * u });
    } else {
        float tall = 0;
        for (int i = 0; i < m->rows; i++) tall += row_height(m->row[i].kind) * u;
        if (s == S_PAUSE) heading(&p, top, "Paused");
        if (s == S_LOST) heading(&p, top, m->kind == OHB_MENU_FAILED ? "Mission failed" : "Your ship is lost");
        if (s == S_WON) {
            char line[96] = "";
            heading(&p, top, m->kind == OHB_MENU_EJECTED ? "You got out in time" : m->rows > 1 ? "Mission accomplished" : "The war is won");
            if (m->host->count) m->host->count(m->host->ctx, line, sizeof line);
            ohb_text(c, OHB_FONT_TEXT, 17 * u, p.l, top + 28 * u, OHB_BONE, line);
        }
        if (s == S_NEW) heading(&p, top, "New game");
        if (s == S_NEW) half = (wide >= 1200 ? 560 : 470) * u;
        float y = s == S_TITLE ? h * 0.45f - tall / 2 : top + (s == S_WON ? 52 : 34) * u;
        if (s == S_TITLE && y < 90 * u) y = 90 * u;
        draw_rows(m, &p, (OhbBox){ p.l, y, half, tall });
        float left = p.l + half + (wide >= 1200 ? 56 : 28) * u;
        OhbBox b = { left, 72 * u, p.r - left, bottom - 78 * u };
        if (s == S_PAUSE || s == S_LOST || s == S_WON) draw_mission(m, &p, b);
        if (s == S_NEW) draw_briefing(m, &p, b);
    }
    draw_said(m, &p);
    draw_hints(m, &p);
    if (s == S_TITLE) {
        OhbColor faint = ohb_mix(OHB_FAINT, OHB_BONE, 0.2f);
        ohb_text_right(c, OHB_FONT_TEXT, 13 * u, p.r, h - 76 * u, faint, "Hellbender \xC2\xA9 1995\xE2\x80\x93""1996 Microsoft Corporation");
        ohb_text_right(c, OHB_FONT_TEXT, 13 * u, p.r, h - 60 * u, faint, "and Terminal Reality Inc.");
        ohb_text_right(c, OHB_FONT_TEXT, 13 * u, p.r, h - 40 * u, faint, m->host->version);
    }
    m->drawn = 1;
}
