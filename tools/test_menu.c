/*
 * test_menu.c - the menus' logic (src/engine/ui/menu.c) with a made-up program
 * behind them, and what they read (src/engine/data). It uses no game files and
 * no SDL: the canvas only counts.
 *
 *   cc -Isrc/engine/ui -Isrc/engine/data tools/test_menu.c src/engine/ui/menu.c src/engine/ui/ui.c src/engine/data/?*.c -lm
 */
#undef NDEBUG
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include "controls.h"
#include "menu_made_up.h"

static OhbMenu m;
static int g_words, g_shapes, g_clipped;

/* ---- a canvas that counts, and wants sense ---- */
static void c_quad(void *x, float a, float b, float w, float h, const OhbColor k[4]) {
    (void)x, (void)k;
    assert(isfinite(a) && isfinite(b) && isfinite(w) && isfinite(h) && w >= 0 && h >= 0);
    g_shapes++;
}
static void c_poly(void *x, const float *xy, int n, OhbColor k) {
    (void)x, (void)k;
    assert(n > 2);
    for (int i = 0; i < 2 * n; i++) assert(isfinite(xy[i]));
    g_shapes++;
}
static const char *g_look_for;                           /* a line of text, and whether it was there */
static int g_seen;
static void c_text(void *x, int font, float size, float a, float b, OhbColor k, const char *s, int n) {
    (void)x, (void)k;
    assert(font >= 0 && font < OHB_FONTS && size > 0 && isfinite(a) && isfinite(b) && n >= 0);
    g_words++;
    g_seen += g_look_for && (size_t)n == strlen(g_look_for) && !memcmp(s, g_look_for, (size_t)n);
}
static float c_width(void *x, int font, float size, const char *s, int n) {
    (void)x, (void)font, (void)s;
    return size * 0.5f * (float)n;
}
static void c_clip(void *x, float a, float b, float w, float h) { (void)x, (void)a, (void)b, (void)h; g_clipped = w != 0; }
static int c_picture(void *x, int p, float a, float b, float w, float h, float k) { (void)x, (void)p, (void)a, (void)b, (void)w, (void)h, (void)k; return 0; }

static void draw(float w, float h) {
    static double t;
    const OhbCanvas c = { NULL, w, h, c_quad, c_poly, c_text, c_width, c_clip, c_picture, NULL, NULL };
    g_words = g_shapes = 0;
    ohb_menu_draw(&m, &c, t += 0.05);
    assert(!g_clipped);
}
static void key(OhbKey k, int times) { while (times--) ohb_menu_key(&m, k, OHB_WITH_KEYS); }
static const char *label(void) {                         /* of the row you are on */
    int f = m.at[m.depth - 1].focus;
    return f < 0 ? "(pages)" : m.row[f].label;
}
static int on(const char *s) { return !strcmp(label(), s); }
static const OhbRow *row(const char *s) {
    for (int i = 0; i < m.rows; i++) if (!strcmp(m.row[i].label, s)) return &m.row[i];
    assert(!"no such row");
    return NULL;
}
static void click(const OhbBox *b) {
    ohb_menu_press(&m, b->x + b->w / 2, b->y + b->h / 2);
    ohb_menu_release(&m);
}
static OhbDo take(int *index, const char **name) {
    OhbDo d = ohb_menu_take(&m, index, name);
    assert(!d || !ohb_menu_is_open(&m));                 /* closed by then */
    assert(!ohb_menu_take(&m, NULL, NULL));              /* and only once */
    return d;
}
static void open(OhbMenuKind kind) { ohb_menu_open(&m, &g_made_up, kind); assert(ohb_menu_is_open(&m)); }

static void title(void) {
    int i;
    open(OHB_MENU_TITLE);
    assert(on("Continue") && ohb_menu_first(&m));
    key(OHB_KEY_CHOOSE, 1);
    assert(take(&i, NULL) == OHB_DO_LOAD && i == 0);     /* the newest save */
    open(OHB_MENU_TITLE);
    key(OHB_KEY_BACK, 1);
    assert(ohb_menu_is_open(&m));                        /* there is nothing behind the title */
    key(OHB_KEY_UP, 1);
    assert(on("Quit"));                                  /* round the end */
    key(OHB_KEY_CHOOSE, 1);
    assert(take(NULL, NULL) == OHB_DO_QUIT);

    int saves = g_made_saves;
    g_made_saves = 0;
    open(OHB_MENU_TITLE);
    assert(on("New game"));
    key(OHB_KEY_DOWN, 1);
    assert(on("Load game") && m.row[m.at[0].focus].off);
    key(OHB_KEY_CHOOSE, 1);
    assert(ohb_menu_is_open(&m) && ohb_menu_first(&m) && !take(NULL, NULL));
    g_made_saves = saves;
}

static void new_game(void) {
    int i;
    open(OHB_MENU_TITLE);
    ohb_menu_go(&m, OHB_DO_NEW);
    assert(on("Difficulty") && !ohb_menu_first(&m));
    g_made_difficulty = 1;
    key(OHB_KEY_RIGHT, 2);
    assert(g_made_difficulty == 3);
    key(OHB_KEY_RIGHT, 1);
    assert(g_made_difficulty == 0);                      /* choices go round */
    key(OHB_KEY_DOWN, 1);
    assert(on("Begin at"));
    key(OHB_KEY_LEFT, 1);
    assert(m.mission == OHB_LEVELS - 1);
    key(OHB_KEY_RIGHT, 9);
    key(OHB_KEY_DOWN, 1);
    assert(on("Begin mission"));                         /* past the gap */
    draw(1920, 1080);
    key(OHB_KEY_CHOOSE, 1);
    assert(take(&i, NULL) == OHB_DO_NEW && i == 8);
    open(OHB_MENU_TITLE);
    ohb_menu_go(&m, OHB_DO_NEW);
    assert(m.mission == 8);                              /* as it was left */
}

static void settings(void) {
    open(OHB_MENU_SETTINGS);
    assert(on("(pages)") && ohb_menu_page(&m) == 0);
    key(OHB_KEY_LEFT, 1);
    assert(ohb_menu_page(&m) == 4);
    key(OHB_KEY_TAB, 3);
    assert(ohb_menu_page(&m) == 2 && on("(pages)"));
    key(OHB_KEY_DOWN, 1);
    assert(on("Effects"));
    int was = g_made[17].value;
    key(OHB_KEY_LEFT, 1);
    assert(g_made[17].value == was - 1);
    key(OHB_KEY_RIGHT, 40);
    assert(g_made[17].value == g_made[17].count);        /* a level stops */
    draw(1280, 720);
    const OhbRow *r = row("Effects");
    ohb_menu_press(&m, r->less.x + r->less.w * 0.25f, r->less.y + r->less.h / 2);
    assert(g_made[17].value == 5);
    ohb_menu_drag(&m, r->less.x + r->less.w * 2, 0);
    assert(g_made[17].value == 20);
    ohb_menu_release(&m);
    ohb_menu_drag(&m, r->less.x, r->less.y);
    assert(g_made[17].value == 20);                      /* let go */
    int sets = g_made_sets;
    r = row("Music from");
    assert(r->off);
    click(&r->box);
    key(OHB_KEY_RIGHT, 1);
    assert(g_made_sets == sets);                         /* it says why, and does nothing */

    key(OHB_KEY_TAB, 2);
    key(OHB_KEY_FIRST, 1);
    assert(on("Pitch down"));                            /* a heading is nowhere to stand */
    key(OHB_KEY_CHOOSE, 1);
    assert(ohb_menu_binding(&m));
    key(OHB_KEY_DOWN, 1);
    assert(ohb_menu_binding(&m) && on("Pitch down"));
    key(OHB_KEY_BACK, 1);
    assert(!ohb_menu_binding(&m) && ohb_menu_is_open(&m) && !g_made_key[26]);
    key(OHB_KEY_CHOOSE, 1);
    ohb_menu_bind(&m, 0x1E, -1);
    assert(!ohb_menu_binding(&m) && g_made_key[26] == 0x1E && !strcmp(row("Pitch down")->shown, "Key 30"));
    key(OHB_KEY_CHOOSE, 1);
    ohb_menu_bind(&m, 0, 5);
    assert(g_made_button[26] == 5 && g_made_key[26] == 0x1E);
    key(OHB_KEY_CHOOSE, 1);
    ohb_menu_bind(&m, 0, -1);                            /* none after all */
    assert(!ohb_menu_binding(&m) && g_made_button[26] == 5);
    key(OHB_KEY_UP, 1);
    assert(on("(pages)"));
    key(OHB_KEY_LAST, 1);
    assert(on("All keys as they were"));
    draw(1280, 720);
    draw(1280, 720);
    r = row("All keys as they were");
    assert(ohb_in(&m.list, r->box.x + 1, r->box.y + 1));   /* the list has gone down to it */
    ohb_menu_wheel(&m, 100);
    for (int i = 0; i < 60; i++) draw(1280, 720);
    assert(m.at[0].scroll == 0 && row("Pitch down")->box.y > m.list.y);
    click(&m.back);
    assert(take(NULL, NULL) == OHB_DO_RESUME);
}

static void pause(void) {
    int i;
    const char *name;
    open(OHB_MENU_PAUSE);
    key(OHB_KEY_BACK, 1);
    assert(take(NULL, NULL) == OHB_DO_RESUME);
    for (int quit = 0; quit < 2; quit++) {
        open(OHB_MENU_PAUSE);
        key(OHB_KEY_UP, 2 - quit);
        assert(on(quit ? "Quit" : "Leave mission"));
        key(OHB_KEY_CHOOSE, 1);
        assert(on("Fly on"));                            /* asked, the one that loses nothing */
        key(OHB_KEY_CHOOSE, 1);
        assert(take(NULL, NULL) == OHB_DO_RESUME);
        open(OHB_MENU_PAUSE);
        key(OHB_KEY_UP, 2 - quit);
        key(OHB_KEY_CHOOSE, 1);
        key(OHB_KEY_LEFT, 1);
        key(OHB_KEY_CHOOSE, 1);
        assert(take(NULL, NULL) == (quit ? OHB_DO_QUIT : OHB_DO_LEAVE));
    }
    /* The window is closed: asked; and closed again: yes. */
    open(OHB_MENU_SETTINGS);
    ohb_menu_go(&m, OHB_DO_QUIT);
    assert(on("Fly on"));
    key(OHB_KEY_CHOOSE, 1);
    assert(ohb_menu_page(&m) == 0);
    ohb_menu_go(&m, OHB_DO_QUIT);
    ohb_menu_go(&m, OHB_DO_QUIT);
    assert(take(NULL, NULL) == OHB_DO_QUIT);
    open(OHB_MENU_LOST);
    ohb_menu_go(&m, OHB_DO_QUIT);                        /* there is nothing to lose */
    assert(take(NULL, NULL) == OHB_DO_QUIT);

    /* A new save: its name is suggested, and the first letter begins another. */
    open(OHB_MENU_PAUSE);
    ohb_menu_go(&m, OHB_DO_SAVE);
    assert(on("New save"));
    key(OHB_KEY_CHOOSE, 1);
    assert(ohb_menu_typing(&m) && !strcmp(m.name, "kresh 2 b"));
    key(OHB_KEY_CHOOSE, 1);
    assert(take(&i, &name) == OHB_DO_SAVE && i == -1 && !strcmp(name, "kresh 2 b"));
    open(OHB_MENU_PAUSE);
    ohb_menu_go(&m, OHB_DO_SAVE);
    key(OHB_KEY_CHOOSE, 1);
    ohb_menu_type(&m, " ../my: \xC3\xA9 one");
    assert(!strcmp(m.name, "my  one"));                  /* only what any file may be called */
    key(OHB_KEY_ERASE, 3);
    assert(!strcmp(m.name, "my  "));
    key(OHB_KEY_ERASE, 9);
    key(OHB_KEY_CHOOSE, 1);
    assert(ohb_menu_typing(&m));                         /* no name, no save */
    for (int k = 0; k < 90; k++) ohb_menu_type(&m, "w");
    assert(strlen(m.name) == sizeof m.name - 1);
    key(OHB_KEY_BACK, 1);
    assert(!ohb_menu_typing(&m) && on("New save"));
    key(OHB_KEY_DOWN, 2);
    key(OHB_KEY_CHOOSE, 1);
    assert(on("Keep it") && !strcmp(m.asked, "before the big one"));
    key(OHB_KEY_UP, 1);
    key(OHB_KEY_CHOOSE, 1);
    assert(take(&i, &name) == OHB_DO_SAVE && i == 1 && !strcmp(name, "before the big one"));

    /* Away with one, but not at once; and out of the list when it was the last. */
    const int saves = g_made_saves;
    open(OHB_MENU_TITLE);
    ohb_menu_go(&m, OHB_DO_LOAD);
    key(OHB_KEY_DOWN, 1), key(OHB_KEY_ERASE, 1);
    assert(on("Keep it") && !strcmp(m.asked, "before the big one"));
    key(OHB_KEY_CHOOSE, 1);
    assert(on("before the big one") && g_made_saves == saves);
    key(OHB_KEY_ERASE, 1), key(OHB_KEY_UP, 1), key(OHB_KEY_CHOOSE, 1);
    assert(g_made_gone == 1 && g_made_saves == saves - 1 && ohb_menu_is_open(&m) && m.rows == saves - 1);
    g_made_saves = 1, key(OHB_KEY_FIRST, 1), key(OHB_KEY_ERASE, 1), key(OHB_KEY_UP, 1), key(OHB_KEY_CHOOSE, 1);
    assert(!g_made_saves && row("Load game")->off);
    g_made_saves = saves;
    open(OHB_MENU_PAUSE);
    ohb_menu_go(&m, OHB_DO_SAVE);
    key(OHB_KEY_ERASE, 1);
    assert(on("New save"));                              /* there is nothing there to delete */
    ohb_menu_close(&m);

    open(OHB_MENU_PAUSE);
    ohb_menu_go(&m, OHB_DO_LOAD);
    key(OHB_KEY_CHOOSE, 1);
    assert(on("Fly on"));
    key(OHB_KEY_BACK, 2);
    assert(ohb_menu_first(&m));
    key(OHB_KEY_LEAVE, 1);                               /* Start: out of all of it */
    assert(take(NULL, NULL) == OHB_DO_RESUME);
}

static void lost(void) {
    int i;
    open(OHB_MENU_LOST);
    key(OHB_KEY_BACK, 1);
    key(OHB_KEY_LEAVE, 1);
    assert(ohb_menu_is_open(&m) && on("Try again"));     /* there is no flight to go back to */
    key(OHB_KEY_CHOOSE, 1);
    assert(take(NULL, NULL) == OHB_DO_RETRY);
    open(OHB_MENU_LOST);
    key(OHB_KEY_DOWN, 1);
    key(OHB_KEY_CHOOSE, 1);
    key(OHB_KEY_DOWN, 1);
    key(OHB_KEY_CHOOSE, 1);
    assert(take(&i, NULL) == OHB_DO_LOAD && i == 1);     /* nothing is lost by it: not asked */
    open(OHB_MENU_LOST);
    key(OHB_KEY_LAST, 1);
    key(OHB_KEY_CHOOSE, 1);
    assert(take(NULL, NULL) == OHB_DO_LEAVE);
    open(OHB_MENU_FAILED);                               /* the same, but for the words */
    key(OHB_KEY_BACK, 1);
    assert(ohb_menu_is_open(&m) && on("Try again"));
    key(OHB_KEY_CHOOSE, 1);
    assert(take(NULL, NULL) == OHB_DO_RETRY);
}
static void won(void) {
    open(OHB_MENU_WON);
    key(OHB_KEY_BACK, 1);
    assert(ohb_menu_is_open(&m) && on("Next mission"));
    key(OHB_KEY_CHOOSE, 1);
    assert(take(NULL, NULL) == OHB_DO_NEXT);
    open(OHB_MENU_WON);
    key(OHB_KEY_LAST, 1);
    key(OHB_KEY_CHOOSE, 1);
    assert(take(NULL, NULL) == OHB_DO_LEAVE);
    open(OHB_MENU_EJECTED);                              /* the same, but for the words */
    assert(on("Next mission"));
    key(OHB_KEY_CHOOSE, 1);
    assert(take(NULL, NULL) == OHB_DO_NEXT);
    g_made_now = 22;                                     /* the last one: there is nothing to go on to */
    open(OHB_MENU_WON);
    for (int i = 0; i < m.rows; i++) assert(strcmp(m.row[i].label, "Next mission"));
    g_made_now = 8;
}
/* Of a long list, the part is there where he is, and the next, and how many are left out. */
static void long_list(void) {
    OhbObjective o;
    char words[64];
    g_made_objectives = 24;
    for (g_made_at = 0; g_made_at < 24; g_made_at++) for (int next = 0; next < 2 && g_made_at + next < 24; next++) {
        open(OHB_MENU_PAUSE);
        made_objective(NULL, g_made_at + next, &o);
        g_look_for = o.text, g_seen = 0, draw(1280, 720);
        assert(g_seen == 1);
    }
    g_made_at = 23, snprintf(words, sizeof words, "The first %d are done.", 11);
    g_look_for = words, g_seen = 0, draw(1280, 720);
    assert(g_seen == 1);
    g_made_at = 0, g_look_for = "11 more after these", g_seen = 0, draw(1280, 720);
    assert(g_seen == 1);
    g_look_for = NULL, g_made_objectives = 6, g_made_at = 2;
}

/* Every screen in every shape: something is drawn, and a click on each row
 * is a click on that row. */
static void everywhere(void) {
    static const float sizes[][2] = { { 640, 480 }, { 320, 200 }, { 800, 1200 }, { 1920, 1080 }, { 3840, 2160 }, { 3440, 1440 }, { 64, 48 } };
    for (unsigned s = 0; s < sizeof sizes / sizeof *sizes; s++)
        for (int kind = 0; kind <= OHB_MENU_WON; kind++)
            for (int screen = 0; screen < 6; screen++) {
                static const OhbDo to[] = { OHB_DO_NOTHING, OHB_DO_NOTHING, OHB_DO_NEW, OHB_DO_LOAD, OHB_DO_SAVE, OHB_DO_QUIT };
                open((OhbMenuKind)kind);
                if (screen) ohb_menu_go(&m, to[screen]);
                if (!ohb_menu_is_open(&m)) continue;
                draw(sizes[s][0], sizes[s][1]);
                assert(g_words > 3 && g_shapes > 3);
                for (int i = 0; i < m.rows; i++) {
                    const OhbBox *b = &m.row[i].box;
                    if (m.row[i].kind == OHB_SET_HEADING || !m.row[i].label[0]) continue;
                    if (!ohb_in(&m.list, b->x + b->w / 2, b->y + b->h / 2)) continue;
                    ohb_menu_mouse(&m, b->x + b->w / 2, b->y + b->h / 2);
                    assert(m.at[m.depth - 1].focus == i && ohb_menu_pointer(&m));
                }
            }
    ohb_menu_close(&m);
    draw(640, 480);
    assert(!g_words && !g_shapes);
}

/* ---- what the menus read ---- */
static void archive(void) {
    char file[] = "/tmp/ohb-pod-XXXXXX";
#ifdef _WIN32
    strcpy(file, "ohb-test.pod");
    FILE *f = fopen(file, "wb");
#else
    FILE *f = fdopen(mkstemp(file), "wb");
#endif
    static const char text[] = "Planet: Nowhere\r\nMission: A Try \r\n\r\nOne line\r\nand   the next.\r\n\r\nMore.\r\n.\r\nNot this.\r\n";
    uint32_t count = 2, size = sizeof text - 1, at = 4 + 80 + 2 * 40, small = 3, behind = at + size;
    char comment[80] = "made up", name[32] = "DATA\\MORBOS.TXT", other[32] = "UI\\A.BIN";
    assert(f);
    fwrite(&count, 4, 1, f), fwrite(comment, 80, 1, f);
    fwrite(name, 32, 1, f), fwrite(&size, 4, 1, f), fwrite(&at, 4, 1, f);
    fwrite(other, 32, 1, f), fwrite(&small, 4, 1, f), fwrite(&behind, 4, 1, f);
    fwrite(text, size, 1, f), fwrite("abc", 3, 1, f);
    assert(!fclose(f));
    OhbPod pod;
    size_t n;
    assert(ohb_pod_open(&pod, file) && pod.count == 2);
    assert(ohb_pod_find(&pod, "a.bin") && ohb_pod_find(&pod, "ui/a.BIN") && !ohb_pod_find(&pod, "bos.txt") && !ohb_pod_find(&pod, "x/a.bin"));
    uint8_t *b = ohb_pod_read(&pod, "A.BIN", &n);
    assert(b && n == 3 && !memcmp(b, "abc", 4));
    free(b);
    OhbCampaign c;
    ohb_campaign_load(&c, &pod);
    assert(!strcmp(c.place[0].planet, "Nowhere") && !strcmp(c.place[0].name, "A Try"));
    assert(!strcmp(c.place[0].briefing, "One line and the next.\n\nMore."));
    assert(!strcmp(c.place[2].planet, "Iowah") && !c.place[2].briefing);   /* no text there: its files' name */
    assert(!strcmp(c.level[0].level, "morbos") && !strcmp(c.level[2].level, "morbos3") && !strcmp(c.level[OHB_LEVELS - 1].level, "ship2"));
    ohb_campaign_free(&c);
    ohb_pod_close(&pod);
    remove(file);
    assert(!ohb_pod_open(&pod, file));
}
static void controls(void) {
    int seen[OHB_CONTROLS] = { 0 };
    for (int g = 0; g < OHB_CONTROL_GROUPS; g++)
        for (int i = 0; ohb_control_groups[g].control[i] >= 0; i++) seen[ohb_control_groups[g].control[i]]++;
    for (int i = 0; i < OHB_CONTROLS; i++) {
        assert(seen[i] == (i != OHB_END_GAME));          /* each once; the end of the game is the pause menu's */
        assert(ohb_control_named(ohb_controls[i].name) == i);
        for (int k = 0; k < i; k++) assert(ohb_controls[k].key != ohb_controls[i].key);
    }
    assert(ohb_control_named("nothing") == -1);
}

/* A program that has less: what it has not is not there to choose. */
static int has_none(void *ctx, OhbMenuPart part) { (void)ctx, (void)part; return 0; }
static int is_there(const char *s) {
    for (int i = 0; i < m.rows; i++) if (!strcmp(m.row[i].label, s)) return 1;
    return 0;
}
static void less(void) {
    OhbMenuHost host = g_made_up;
    int i;
    host.has = has_none;
    ohb_menu_open(&m, &host, OHB_MENU_TITLE);
    draw(1280, 720);
    assert(is_there("New game") && is_there("Settings") && is_there("Quit"));
    assert(!is_there("Load game") && !is_there("Multiplayer") && !is_there("Demo"));
    ohb_menu_go(&m, OHB_DO_NEW);
    draw(1280, 720);
    assert(!is_there("Difficulty") && on("Begin at"));
    const int was = m.mission;
    key(OHB_KEY_RIGHT, 1), key(OHB_KEY_DOWN, 1), key(OHB_KEY_CHOOSE, 1);
    assert(take(&i, NULL) == OHB_DO_NEW && i == was + 1);
    ohb_menu_open(&m, &host, OHB_MENU_PAUSE);
    draw(1280, 720);
    assert(is_there("Resume") && is_there("Leave mission") && !is_there("Save game") && !is_there("Load game"));
}

int main(void) {
    ohb_campaign_load(&g_made_campaign, NULL);
    title(), new_game(), settings(), pause(), lost(), won(), long_list(), less(), everywhere(), archive(), controls();
    puts("menu: ok");
    return 0;
}
