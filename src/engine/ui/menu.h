/*
 * menu.h - OpenHellbender's menus: the title, the pause, a new game, the
 * saves and the settings, for the mouse, the keyboard and a controller. They
 * take the place of the original's Windows 95 menu bar and dialogs.
 *
 * What there is to choose, and what choosing does, is the program's: it fills
 * in an OhbMenuHost. The recompiled game answers from the original's memory
 * (src/portable/menus.c); the engine to come will from its own.
 */
#ifndef OHB_MENU_H
#define OHB_MENU_H

#include "ui.h"

typedef enum {                                           /* what the player chose, for the program to do */
    OHB_DO_NOTHING,
    OHB_DO_RESUME,                                       /* fly on: the menu is closed */
    OHB_DO_NEW,                                          /* index: the mission to begin with */
    OHB_DO_LOAD,                                         /* index: the save */
    OHB_DO_SAVE,                                         /* name: what the player calls it */
    OHB_DO_MULTIPLAYER,
    OHB_DO_DEMO,
    OHB_DO_RETRY,                                        /* the lost mission, from its beginning */
    OHB_DO_NEXT,                                         /* the mission after the one that is won */
    OHB_DO_LEAVE,                                        /* the mission, for the title */
    OHB_DO_PART,                                         /* from the others that he flies with */
    OHB_DO_QUIT
} OhbDo;

typedef enum {
    OHB_SET_CHOICE,                                      /* value: which, out of count */
    OHB_SET_LEVEL,                                       /* value: 0 to count */
    OHB_SET_KEY,                                         /* a key and a controller's button */
    OHB_SET_BUTTON,                                      /* something to do: set() with 0 */
    OHB_SET_HEADING,                                     /* the name of those below it */
    /* On a screen of the program's own: */
    OHB_SET_TEXT,                                        /* a line that is typed, of at most count bytes; value 1: and another one after it */
    OHB_SET_SIGN,                                        /* something to do, in large letters */
    OHB_SET_ENTRY,                                       /* the same from a list: with shown below it, and button at its end */
    OHB_SET_SPACE
} OhbSetKind;

typedef struct {
    OhbSetKind  kind;
    int         id;                                      /* the program's own */
    const char *label, *help;                            /* help: a sentence or two, for the line below */
    int         value, count;
    char        shown[96];                               /* the value in words; a key's name */
    char        button[48];                              /* a controller's button, for a key */
    const char *off;                                     /* why it cannot be changed now, or NULL */
} OhbSetting;

typedef struct {
    char name[64];                                       /* the player's */
    char place[80];                                      /* "Kresh, mission 2 of 3" */
    char when[48];                                       /* "yesterday, 23:41" */
    int  theirs;                                         /* another program's: one can go on from it, but not save over it or do away with it */
} OhbSave;

typedef struct {
    char planet[40], name[40];                           /* "Kresh", "Pin Point" */
    int  part, parts;                                    /* mission 2 of 3 there */
    const char *briefing;                                /* the game's own, or NULL */
} OhbMission;

typedef struct { char text[96]; int done, current; } OhbObjective;

/* A line of what stands beside the rows of a screen of the program's own. */
typedef enum { OHB_BESIDE_HEADING, OHB_BESIDE_TEXT, OHB_BESIDE_FAINT, OHB_BESIDE_SAID, OHB_BESIDE_ROOM /* half a line of nothing */, OHB_BESIDE_DRAWN /* what draws() puts there */ } OhbBesideOf;
/* whole: in place of text, as much of it as there is room for; end: at its right; mark: a bar of that color before it, or 0; high: of what is drawn, 720 to the screen */
typedef struct { OhbBesideOf of; char text[192], end[48]; const char *whole; OhbColor mark; float high; } OhbBeside;

typedef enum { OHB_PART_SAVES, OHB_PART_MULTIPLAYER, OHB_PART_DEMO, OHB_PART_DIFFICULTY } OhbMenuPart;

typedef struct {
    void *ctx;
    const char *version;                                 /* "OpenHellbender 0.3", for a corner of the title */
    /* The lists: 0 past the end. The newest save comes first. */
    const char *(*page)(void *ctx, int page);            /* the settings' pages, by name; NULL past the end */
    int  (*setting)(void *ctx, int page, int index, OhbSetting *out);
    int  (*save)(void *ctx, int index, OhbSave *out);
    int  (*mission)(void *ctx, int index, OhbMission *out);
    int  (*objective)(void *ctx, int index, OhbObjective *out);
    int  (*now)(void *ctx);                              /* the mission being flown, or -1 */
    void (*set)(void *ctx, int id, int value);
    /* A key (its scan code, or 0) or a button (its number, or -1) for a
     * function of the game's. */
    void (*bind)(void *ctx, int id, int key, int button);
    void (*suggest)(void *ctx, char *name, size_t size); /* a name for a new save; NULL: "kresh 2", from the mission and the saves there are */
    int  (*difficulty)(void *ctx, int set, const char **shown);   /* set -1: only asked; the names in order, NULL past the end */
    /* Whether the program has this at all: what it has not is not in the menus.
     * NULL for one that has all of it. */
    int  (*has)(void *ctx, OhbMenuPart part);
    /* What he has destroyed in the mission that is over, in a line; NULL where that is not known. */
    void (*count)(void *ctx, char *out, size_t size);
    void (*forget)(void *ctx, int index);                /* does away with a save; NULL: that is not to be had here */
    /* Screens of the program's own, with numbers from OHB_OWN on, whose rows setting() has like the settings': the first is multiplayer's. NULL: it has none. */
    const char *(*title)(void *ctx, int page, const char **under, int *alarm);   /* its name; a line below it or NULL, and whether that is no good news */
    int  (*beside)(void *ctx, int page, int on, int index, OhbBeside *out);      /* on: the row that he is on */
    void (*draws)(void *ctx, int page, const OhbCanvas *c, OhbBox b, double seconds);
    void (*typed)(void *ctx, int id, const char *text);
    int  (*where)(void *ctx);                            /* after something was done there: on to another of them, or an OhbWhere */
} OhbMenuHost;
enum { OHB_OWN = 64, OHB_OWN_BACK = -1 };                /* set() with this: he goes back from the first of them, where nothing lies below it */
typedef enum { OHB_STAY = 0, OHB_GO_BACK = -1, OHB_GO_SETTINGS = -2, OHB_GO_FLY = -3, OHB_GO_PART = -4 /* asks first */, OHB_GO_END = -5 /* the same for who hosts */ } OhbWhere;

typedef enum { OHB_KEY_UP, OHB_KEY_DOWN, OHB_KEY_LEFT, OHB_KEY_RIGHT, OHB_KEY_PAGE_UP, OHB_KEY_PAGE_DOWN, OHB_KEY_FIRST,
               OHB_KEY_LAST, OHB_KEY_TAB, OHB_KEY_TAB_BACK, OHB_KEY_CHOOSE, OHB_KEY_BACK, OHB_KEY_ERASE,
               OHB_KEY_LEAVE /* Start, or Esc held: out of all of it */ } OhbKey;
typedef enum { OHB_WITH_KEYS, OHB_WITH_PAD, OHB_WITH_PLAYSTATION, OHB_WITH_SWITCH } OhbWith;   /* what the hints are for */

typedef enum { OHB_MENU_TITLE, OHB_MENU_PAUSE, OHB_MENU_SETTINGS, OHB_MENU_LOST, OHB_MENU_FAILED, OHB_MENU_WON, OHB_MENU_EJECTED,
               OHB_MENU_OTHERS /* over a fight with others, which goes on */, OHB_MENU_LOBBY /* and before one */ } OhbMenuKind;   /* the ship is lost; the mission has failed, or is won; he got out, and goes on */

enum { OHB_MENU_ROWS = 96, OHB_MENU_DEEP = 6 };
typedef struct {
    int kind, id, value, count, off;
    char label[96], shown[96], button[48];
    char help[240];
    OhbBox box, less, more;                              /* where it was drawn last */
} OhbRow;

typedef struct {
    const OhbMenuHost *host;
    OhbMenuKind kind;
    struct { int screen, focus, page, what, id; float scroll, want; } at[OHB_MENU_DEEP];   /* the screens open, each over the last; id: the row's that he is on */
    int     depth;                                       /* 0: the menu is closed */
    OhbRow  row[OHB_MENU_ROWS];
    int     rows;
    OhbBox  tab[12], back, list;
    int     tabs;
    float   glow[OHB_MENU_ROWS + 1], emblem;             /* how lit each row is, the pages' names, and the emblem */
    int     drawn;                                       /* this screen has been, once */
    float   mx, my, tall;                                /* the mouse; the rows' height in all */
    int     over_back, mouse, dragging;
    OhbWith with;
    int     binding;                                     /* a row waiting for its key */
    char    name[96], asked[64];                         /* being typed; a save that is asked about */
    int     naming, fresh, most;                         /* the row's id; fresh: the next letter begins a new one; and how long it may be */
    int     mission, chosen_difficulty;
    char    said[240];
    double  said_at, now;
    OhbDo   todo;                                        /* what the player chose, till ohb_menu_take */
    int     todo_index;
} OhbMenu;

void  ohb_menu_open(OhbMenu *m, const OhbMenuHost *host, OhbMenuKind kind);
void  ohb_menu_close(OhbMenu *m);
int   ohb_menu_is_open(const OhbMenu *m);
/* On to one of its screens, for a key of its own: OHB_DO_NEW, _LOAD or _SAVE; the settings for OHB_DO_NOTHING.
 * OHB_DO_QUIT asks, where a flight would be lost; where none is, and when it is asked already, it is chosen. */
void  ohb_menu_go(OhbMenu *m, OhbDo what);
/* One of the program's own is the first now, or lies over the title. */
void  ohb_menu_open_own(OhbMenu *m, const OhbMenuHost *host, OhbMenuKind kind, int page);
int   ohb_menu_own(const OhbMenu *m);                    /* which of those is shown, or -1 */
int   ohb_menu_page(const OhbMenu *m);                   /* the settings' page that is shown, or -1 */
int   ohb_menu_first(const OhbMenu *m);                  /* it is where it began: on the title, nobody has chosen anything */
/* What the player chose since the last call; the menu is closed by then. */
OhbDo ohb_menu_take(OhbMenu *m, int *index, const char **name);

void  ohb_menu_key(OhbMenu *m, OhbKey key, OhbWith with);
void  ohb_menu_skip(const OhbCanvas *c, OhbWith with, float alpha);   /* over a film: which key goes past it */
void  ohb_menu_type(OhbMenu *m, const char *text);       /* UTF-8, for a name */
int   ohb_menu_typing(const OhbMenu *m);                 /* it is a name being typed: letters are letters */
int   ohb_menu_binding(const OhbMenu *m);                /* the next key or button is for ohb_menu_bind */
void  ohb_menu_bind(OhbMenu *m, int key, int button);    /* 0 and -1: none after all */
void  ohb_menu_mouse(OhbMenu *m, float x, float y);
void  ohb_menu_press(OhbMenu *m, float x, float y);
void  ohb_menu_drag(OhbMenu *m, float x, float y);
void  ohb_menu_release(OhbMenu *m);
void  ohb_menu_wheel(OhbMenu *m, float notches);
int   ohb_menu_pointer(const OhbMenu *m);                /* the arrow is of use: the mouse was moved last */

void  ohb_menu_draw(OhbMenu *m, const OhbCanvas *c, double seconds);

#endif
