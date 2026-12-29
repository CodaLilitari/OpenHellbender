/*
 * app.h - our own program as a whole, for the files that it is made of: main.c
 * has the window, its loop and the menus, options.c the command line, flying.c
 * a flight's beginning and its steps, view.c what is seen and read of it,
 * fight.c a fight with others, stills.c what it does without a window, and
 * server.c a game for others without anything to see.
 */
#ifndef OHB_APP_H
#define OHB_APP_H

#include "audio.h"
#include "cinema.h"
#include "cockpit.h"
#include "display.h"
#include "draw.h"
#include "films.h"
#include "host.h"
#include "others.h"
#include "party.h"
#include "show.h"

enum { STEPS = 60, STEP = 0x10000 / STEPS, HOLDS = 32 };   /* the flight's steps in a second, and how long one is */
enum { THEN_FLY = -1 };

typedef struct {
    const char *game, *level, *load, *shot, *textures, *wav, *film, *frames, *sound_pack, *film_pack;
    int    picture, hd_audio, cinematics;                             /* -1 follows the settings */
    int    w, h, elsewhere, antialias, view, instruments, difficulty, display, placed, objective, map, scene;
    float  sight, tall, run, at[3], look[3], start[4];
    struct { int control; float from, to; } hold[HOLDS];
    int    holds, check_game;
    int    agent, state_only, mission;                    /* a private flight over pipes, mission 1 to OHB_LEVELS */
    const char *host, *serve, *join, *name;              /* a fight with others: a game's name, or where one is */
    int    port, bots, skill, kills, minutes, teams, together, looks, internet, autopilot;
} Args;

typedef struct {
    Args          args;
    OhbPod        game, startup;
    char          folder[1024];                          /* where they are */
    SDL_GPUDevice *card;
    SDL_Window    *window;
    SDL_Renderer  *renderer;
    SDL_Texture   *seen;                                 /* the last picture, as the renderer knows it */
    OhbDraw       *draw;
    OhbAudio      *audio;                                /* or NULL: there is no sound */
    OhbFilms      films;
    int           then;                                  /* what comes after them: a flight, or an OhbMenuKind */
    int           away;                                  /* somebody else has the keyboard */
    int           armed;                                 /* he came with these arms from the mission before */
    OhbArms       arms;
    char          level[16];                             /* being flown */
    int           unseen;                                /* the mouse's pointer: it is for the menus */
    double        skips;                                 /* the key that goes past a film is shown for so many seconds more */
    OhbHost       host;
    OhbMenuHost   answers;
    OhbMenu       menu;
    OhbInput      input;
    OhbWorld      world;                                 /* a mission's, */
    OhbFlight     flight;
    OhbScene      scene;                                 /* its battle, */
    int           alone;                                 /* and they are there */
    OhbParty      party;                                 /* or a fight with others */
    OhbFlight    *now;                                   /* the one of the two that is flown and seen */
    OhbFrame      ship[OHB_PILOTS];                      /* where all of them are seen in this picture, */
    float         tag[OHB_PILOTS];                       /* and how much of their names */
    int           with;                                  /* where the menus think that he is with them: an OhbWithOthers of main.c's */
    int           tracks, scores;                        /* whom the arrow points to, or -1: whoever is nearest; and the list stays there */
    int           talks;                                 /* he is typing a line to the others: */
    char          says[OHB_LINE];
    OhbBot        hand;                                  /* a program's, that flies for him (--autopilot), */
    OhbWays      *ways;                                  /* and what it knows of the ways there */
    OhbCinema     cinema;                                /* the game flies by itself, while there is one */
    OhbShown      shown;                                 /* what is seen of it all */
    int           flying, quit;                          /* a world is there */
    int           goal, tells;                           /* what he was to do in the last step; and he wants to read of it all the time */
    int           eve;                                   /* how E.V.E. holds the stick: ohb_eve_holds */
    int           painted;                               /* the cockpit's pictures are there */
    int           mapped, map_cells;                     /* a bit for each of the level's two maps that is; and how much of it is shown */
    double        goal_since;                            /* the flight's seconds when that began */
    int           typing;
    uint64_t      was;                                   /* what the options held in the last step */
    double        late;                                  /* seconds the flight is behind the clock */
    Uint64        last, opened;
} App;

/* options.c */
int  app_options(Args *a, int argc, char **argv);        /* 0: it has said what it does not understand */
int  app_find_game(App *a);                              /* its archives: the folder that was named, else this one, the program's, and one called game beside either */

/* flying.c */
void app_land(App *a);                                   /* the mission's flight is over, and its world is gone */
int  app_lay_out(App *a);                                /* the world that is flown in now, to the card */
/* A mission begins. arms: his from the one before, or NULL. kept: a flight to go on with, or NULL; 0 when that cannot be. */
int  app_take_off(App *a, const char *level, const OhbArms *arms, const void *kept, size_t size);
/* On with a save of that list. BEGINS: its mission begins, since there is no flight in it, or one that cannot go on. */
typedef enum { APP_DAMAGED /* the save, and nothing else has changed */, APP_GROUNDED /* nothing flies now */, APP_FLIES_ON, APP_BEGINS } AppLoaded;
AppLoaded app_load(App *a, const OhbSaves *saves, int save);
AppLoaded app_load_file(App *a, const char *path);       /* ... with any one, by its path */
OhbTriggers app_triggers(uint64_t held, uint64_t pressed, int back);   /* of a bit for each control. back: Shift, for the objective before */
int  app_looks(uint64_t held);                           /* where he looks from the ship while he holds one of these: quarter turns to the left */
void app_tell(App *a);                                   /* what he is to do is written out for him */
OhbEnd app_step(App *a, const OhbControls *c, const OhbTriggers *t);   /* and whether the mission is over with it */
OhbTriggers app_hands(App *a, OhbControls *c, uint64_t *asked);        /* what he does in a step; and a bit more for each control that went down */
OhbTriggers app_buttons(App *a, OhbControls *c, uint64_t held, int back);
OhbTriggers app_held(App *a, OhbControls *c, float seconds);           /* or what the options say that is held then */
void app_eve(App *a, const OhbControls *c, const OhbTriggers *t);      /* E.V.E. holds the stick as he does */
void app_switches(App *a, uint64_t asked);               /* what those do that are for the eye alone */

/* view.c */
int  app_in_cockpit(const App *a);                       /* he sits in it, and it is there */
OhbFrame app_eye(const App *a, float part);              /* once the picture is made: where one looks from */
OhbCamera app_camera(const App *a, float part);
SDL_GPUTexture *app_picture(App *a, float part, int w, int h);
/* Whether a place is in a picture of that size, where, and how many pixels a unit is there. */
int  app_in_picture(const OhbCamera *c, const int32_t at[3], float width, float height, float out[2], float *scale);
void app_readings(App *a, const OhbCanvas *c, float part);              /* what he reads while he flies */
void app_crosshair(const OhbCanvas *c, const OhbInput *in, float density, float rise);

/* Timed flight. Only steps actually flown here count toward a capture. */
typedef struct {
    SDL_Surface  *page;
    SDL_Renderer *over;
    SDL_IOStream *frames;
    uint32_t      steps, target;
} OhbCapture;

/* fight.c */
void app_hears(App *a);                                  /* what a fight sounds like */
void app_fight_options(App *a);                          /* who he is, and what he hosts */
void app_fight_opens(App *a);                            /* a game of his own, or on the way to somebody else's; whether it is so, a->party knows */
int  app_fight_begins(App *a);                           /* ... and his own fight begins at once; 0: a->party.why */
int  app_tracked(const App *a);                          /* whom the arrow points to, or -1 */
int  app_with_others(App *a, OhbCapture *run);           /* NULL in a window, 0 on a capture error */
void app_talk(App *a);
int  app_talk_event(App *a, const SDL_Event *e);         /* 1: it was for the line that he is typing */
OhbOthers app_read_others(App *a, OhbDisplay *d, const OhbCamera *c, float width, float height);

/* agent.c */
int  app_agent(App *a);

/* stills.c */
int  app_still(App *a, OhbCapture *p);
int  app_frame_now(App *a, OhbCapture *p, int step);
int  app_without_window(App *a);

/* server.c */
int  app_serve(App *a);

#endif
