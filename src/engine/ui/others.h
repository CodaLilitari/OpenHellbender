/*
 * others.h - what the player reads of the others when several fly: their names
 * over their ships, what has happened and what they say, and who is how far.
 */
#ifndef OHB_OTHERS_H
#define OHB_OTHERS_H

#include "ui.h"

enum { OHB_TAGS = 8, OHB_NEWS = 6, OHB_RANKS = 8, OHB_TEAMS = 4 };
extern const char *const ohb_team_name[OHB_TEAMS];
OhbColor ohb_team_color(int team);                       /* -1: there are none, and he is a rival */

typedef struct { const char *name; int team, mate; float at[2]; float seen; } OhbTag;            /* where in the picture, in pixels; seen: 0 to 1 */
typedef struct { const char *text; int kind; float seen; } OhbNews;                              /* 0 said, 1 happened, 2 to him or by him */
typedef struct { const char *name, *ship; int team, kills, deaths, score, ping, me, gone; } OhbRank;   /* ping: 0 the host, -1 not known, -2 a program; gone: he has no ship just now */
typedef struct {
    OhbTag  tag[OHB_TAGS];
    int     tags;
    OhbNews news[OHB_NEWS];                              /* the newest last */
    int     newses;
    const char *typing;                                  /* what he is about to say, or NULL */
    double  now;                                         /* seconds, for what blinks */
    OhbRank rank[OHB_RANKS];                             /* the first first */
    int     ranks, shown;                                /* the list is to be seen */
    int     by_teams, sum[OHB_TEAMS];                    /* each team's */
    int     together;                                    /* nobody is against anybody: there is no score */
    const char *title, *under;                           /* over it, "Killed by Eve"; and what comes next, or NULL */
    const char *rules;                                   /* "Each against all, to 10", for its last line */
    int     time_left;                                   /* seconds, or -1 */
    const char *trouble;                                 /* the line to the host is not well; or NULL */
    int     cockpit;                                     /* its frame is about the picture */
} OhbOthers;

void ohb_others_draw(const OhbOthers *o, const OhbCanvas *c);

#endif
