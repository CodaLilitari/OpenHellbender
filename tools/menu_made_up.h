/*
 * menu_made_up.h - a program for the menus to belong to, for tools/test_menu.c
 * and tools/menu_pictures.c: settings that remember, saves, missions. It uses
 * nothing of the game's.
 */
#ifndef OHB_MENU_MADE_UP_H
#define OHB_MENU_MADE_UP_H

#include <stdio.h>
#include <string.h>
#include "menu.h"
#include "campaign.h"

typedef struct { int page, kind; const char *label, *help, *choices; int value, count; const char *off; } MadeUp;
static MadeUp g_made[] = {
    { 0, OHB_SET_CHOICE, "Films", "The films before the campaign and between its worlds.", "Off|On", 1, 2, NULL },
    { 0, OHB_SET_CHOICE, "Briefings", "What the Coalition has to say before each mission.", "Off|On", 1, 2, NULL },
    { 0, OHB_SET_CHOICE, "Demo when idle", "A flight begins by itself when nobody touches the title for a while.", "Off|On", 0, 2, NULL },
    { 1, OHB_SET_CHOICE, "Full screen", "The whole screen, or a window. F11 does the same at any time.", "Off|On", 0, 2, NULL },
    { 1, OHB_SET_CHOICE, "View", "How the worlds are drawn, from the next start on.", "Original, in software|Direct3D, 4:3|Direct3D, widescreen", 2, 3, NULL },
    { 1, OHB_SET_CHOICE, "Detail", "How many lines the 3D view is drawn in.", "As the window has|480 lines|720 lines|1080 lines|1440 lines|2160 lines", 0, 6, NULL },
    { 1, OHB_SET_CHOICE, "Antialiasing", "Smooths the edges of what is drawn.", "Off|2 samples|4 samples|8 samples", 2, 4, NULL },
    { 1, OHB_SET_CHOICE, "Drawn by", "The graphics card, or the processor if the card gives trouble.", "Graphics card|Processor", 0, 2, "There is no graphics card here that can draw it." },
    { 1, OHB_SET_CHOICE, "Textures", "The original's, smoothed, or a pack from the textures folder.", "Original|Smooth|hd", 2, 3, NULL },
    { 1, OHB_SET_HEADING, "The original's own", NULL, NULL, 0, 0, NULL },
    { 1, OHB_SET_CHOICE, "Shadows", "Shadows on the ground below the ships.", "None|Normal|High", 2, 3, NULL },
    { 1, OHB_SET_CHOICE, "Debris", "How much flies about when something blows up.", "None|Normal|Hellacious", 2, 3, NULL },
    { 1, OHB_SET_CHOICE, "Sky", "Clouds and stars, or a plain sky.", "Plain|Textured", 1, 2, NULL },
    { 1, OHB_SET_CHOICE, "Pilot's hand", "The hand on the stick in the cockpit.", "Hidden|Shown", 1, 2, NULL },
    { 1, OHB_SET_HEADING, "The window", NULL, NULL, 0, 0, NULL },
    { 1, OHB_SET_CHOICE, "Scaling", "How the picture is made as large as the window. F12 does the same.", "Sharp|Smooth|CRT lines|Nearest|Whole multiples", 0, 5, NULL },
    { 1, OHB_SET_CHOICE, "Beside the picture", "What is seen where the picture does not reach.", "Black|A blur of it", 1, 2, NULL },
    { 2, OHB_SET_LEVEL, "Effects", "Engines, weapons, explosions.", NULL, 16, 20, NULL },
    { 2, OHB_SET_LEVEL, "Music", "The music in flight.", NULL, 11, 20, NULL },
    { 2, OHB_SET_CHOICE, "Music from", "The disc's own tracks, or the game's synthesizer.", "The disc|The synthesizer", 0, 2, "There are no tracks of the disc in the game's folder." },
    { 2, OHB_SET_CHOICE, "E.V.E.'s voice", "Her warnings and advice, spoken as well as written.", "Off|On", 1, 2, NULL },
    { 2, OHB_SET_CHOICE, "Speakers", "Where a sound comes from, or the same in both.", "Mono|Stereo", 1, 2, NULL },
    { 3, OHB_SET_CHOICE, "Fly with the mouse", "The mouse steers the ship.", "Off|On", 1, 2, NULL },
    { 3, OHB_SET_CHOICE, "The ship turns", "Toward the pointer, the faster the farther it is; or just as the mouse moves.", "Toward the pointer|As the mouse moves", 0, 2, NULL },
    { 3, OHB_SET_LEVEL, "Mouse speed", "How little movement it takes.", NULL, 4, 12, NULL },
    { 4, OHB_SET_HEADING, "Flying", NULL, NULL, 0, 0, NULL },
    { 4, OHB_SET_KEY, "Pitch down", "The ship's nose goes down.", "Up", 0, 0, NULL }, { 4, OHB_SET_KEY, "Pitch up", "The ship's nose goes up.", "Down", 0, 0, NULL },
    { 4, OHB_SET_KEY, "Turn left", "", "Left", 0, 0, NULL }, { 4, OHB_SET_KEY, "Turn right", "", "Right", 0, 0, NULL },
    { 4, OHB_SET_KEY, "Roll left", "", "Home", 0, 0, NULL }, { 4, OHB_SET_KEY, "Roll right", "", "Page Up", 0, 0, NULL },
    { 4, OHB_SET_KEY, "Faster", "", "A", 0, 0, NULL }, { 4, OHB_SET_KEY, "Slower", "", "Z", 0, 0, NULL },
    { 4, OHB_SET_KEY, "Afterburner", "As long as its fuel lasts.", "F", 0, 0, NULL }, { 4, OHB_SET_KEY, "Cloak", "", "C", 0, 0, NULL },
    { 4, OHB_SET_HEADING, "Weapons", NULL, NULL, 0, 0, NULL },
    { 4, OHB_SET_KEY, "Fire", "", "Space", 0, 0, NULL }, { 4, OHB_SET_KEY, "Next weapon", "", "]", 0, 0, NULL },
    { 4, OHB_SET_KEY, "Previous weapon", "", "[", 0, 0, NULL }, { 4, OHB_SET_KEY, "Missile target", "", "T", 0, 0, NULL },
    { 4, OHB_SET_KEY, "Drop a mine", "", "", 0, 0, NULL }, { 4, OHB_SET_KEY, "Energy to weapons", "", "W", 0, 0, NULL },
    { 4, OHB_SET_KEY, "Energy to shields", "", "S", 0, 0, NULL },
    { 4, OHB_SET_BUTTON, "All keys as they were", "Every key and button as the game came with them.", NULL, 0, 0, NULL },
};
enum { MADE_UP = sizeof g_made / sizeof *g_made };
static int g_made_key[MADE_UP], g_made_button[MADE_UP], g_made_saves = 5, g_made_theirs /* after those: another program's */, g_made_now = 8, g_made_difficulty = 1, g_made_sets, g_made_objectives = 6, g_made_at = 2;
static OhbCampaign g_made_campaign;

static const char *made_page(void *ctx, int page) {
    static const char *const names[] = { "Game", "Picture", "Sound", "Controls", "Keys" };
    (void)ctx;
    return page >= 0 && page < 5 ? names[page] : NULL;
}
static int made_setting(void *ctx, int page, int index, OhbSetting *out) {
    (void)ctx;
    for (int i = 0; i < MADE_UP; i++) {
        const MadeUp *s = &g_made[i];
        if (s->page != page || index--) continue;
        out->kind = (OhbSetKind)s->kind, out->id = i, out->label = s->label, out->help = s->help, out->off = s->off;
        out->value = s->value, out->count = s->count;
        if (s->kind == OHB_SET_LEVEL) snprintf(out->shown, sizeof out->shown, "%d%%", s->value * 100 / s->count);
        else if (s->kind == OHB_SET_KEY) {
            if (g_made_key[i]) snprintf(out->shown, sizeof out->shown, "Key %d", g_made_key[i]);
            else snprintf(out->shown, sizeof out->shown, "%s", s->choices);
            if (g_made_button[i]) snprintf(out->button, sizeof out->button, "Button %d", g_made_button[i]);
            else if (i % 3 == 0) snprintf(out->button, sizeof out->button, "RT");
        } else if (s->choices) {
            const char *c = s->choices;
            for (int k = 0; k < s->value; k++) c = strchr(c, '|') + 1;
            snprintf(out->shown, sizeof out->shown, "%.*s", (int)strcspn(c, "|"), c);
        }
        return 1;
    }
    return 0;
}
static void made_set(void *ctx, int id, int value) { (void)ctx, g_made_sets++; if (g_made[id].kind != OHB_SET_BUTTON) g_made[id].value = value; }
static void made_bind(void *ctx, int id, int key, int button) {
    (void)ctx;
    if (key) g_made_key[id] = key;
    if (button >= 0) g_made_button[id] = button;
}
static int made_mission(void *ctx, int index, OhbMission *out) {
    (void)ctx;
    if (index < 0 || index >= OHB_LEVELS) return 0;
    const OhbLevel *l = &g_made_campaign.level[index];
    const OhbPlace *p = &g_made_campaign.place[l->place];
    snprintf(out->planet, sizeof out->planet, "%s", p->planet);
    snprintf(out->name, sizeof out->name, "%s", p->name);
    out->part = l->part, out->parts = l->parts, out->briefing = p->briefing;
    return 1;
}
static int made_save(void *ctx, int index, OhbSave *out) {
    static const char *const names[] = { "kresh 2", "before the big one", "iowah 3", "eyrie", "morbos" };
    static const char *const when[] = { "today, 21:14", "yesterday, 23:41", "20 December, 18:02", "14 December, 09:30", "14 December, 08:55" };
    static const int level[] = { 9, 9, 7, 4, 1 };
    OhbMission m;
    if (index < 0 || index >= g_made_saves + g_made_theirs) return 0;
    out->theirs = index >= g_made_saves;
    made_mission(ctx, level[index % 5], &m);
    snprintf(out->name, sizeof out->name, "%s", names[index % 5]);
    snprintf(out->place, sizeof out->place, "%s, mission %d of %d", m.planet, m.part, m.parts);
    snprintf(out->when, sizeof out->when, "%s", when[index % 5]);
    return 1;
}
static int made_objective(void *ctx, int index, OhbObjective *out) {
    static const char *const text[] = { "Destroy the transport hub at the northern base.", "Go to checkpoint Alpha 7.", "Go to checkpoint Delta 21.",
        "Go to checkpoint Gamma 13.", "The storage at this underground base must be destroyed.", "Find the way out near these coordinates." };
    (void)ctx;
    if (index < 0 || index >= g_made_objectives) return 0;
    if (index < 6) snprintf(out->text, sizeof out->text, "%s", text[index]);
    else snprintf(out->text, sizeof out->text, "Go to checkpoint %d.", index + 1);
    out->done = index < g_made_at, out->current = index == g_made_at;
    return 1;
}
static int  made_now(void *ctx) { (void)ctx; return g_made_now; }
static void made_suggest(void *ctx, char *name, size_t size) { (void)ctx; snprintf(name, size, "kresh 2 b"); }
static int  made_difficulty(void *ctx, int set, const char **shown) {
    static const char *const names[] = { "Easy", "Normal", "Hard", "Hellbent" };
    (void)ctx;
    if (set >= 0) g_made_difficulty = set;
    if (shown) *shown = names[g_made_difficulty];
    return g_made_difficulty;
}
static void made_count(void *ctx, char *out, size_t size) { (void)ctx; snprintf(out, size, "Destroyed: 12 on the ground, 7 in the air."); }
static int g_made_gone = -1;
static void made_forget(void *ctx, int index) { (void)ctx; g_made_gone = index, g_made_saves--; }
static const OhbMenuHost g_made_up = { NULL, "OpenHellbender", made_page, made_setting, made_save, made_mission, made_objective, made_now,
                                       made_set, made_bind, made_suggest, made_difficulty, NULL, made_count, made_forget, NULL, NULL, NULL, NULL, NULL };
#endif
