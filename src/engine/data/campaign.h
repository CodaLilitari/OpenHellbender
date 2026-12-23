/*
 * campaign.h - the campaign's 23 missions in their order: eight places, each
 * flown in two to four missions, with its briefing (DATA\<place>.TXT in
 * GAME.POD: the planet's name, the mission's, then the text as it scrolls by).
 */
#ifndef OHB_CAMPAIGN_H
#define OHB_CAMPAIGN_H

#include "pod.h"

enum { OHB_LEVELS = 23, OHB_PLACES = 8 };

typedef struct {
    char level[12];                                      /* its files: LEVELS\<level>.LVL, DATA\<level>.NAV ... */
    int  place, part, parts;                             /* which of the eight; mission 2 of 3 there */
} OhbLevel;
typedef struct {
    char planet[40], name[40];                           /* "Kresh", "Pin Point" */
    char *briefing;                                      /* its paragraphs, a line each with an empty one between */
} OhbPlace;
typedef struct { OhbLevel level[OHB_LEVELS]; OhbPlace place[OHB_PLACES]; } OhbCampaign;

/* From GAME.POD; a place whose text is not there has its files' name. */
void ohb_campaign_load(OhbCampaign *c, const OhbPod *game);
void ohb_campaign_free(OhbCampaign *c);
/* A briefing's file, taken apart (campaign.c's own, for tools/test_menu.c). */
void ohb_place_read(OhbPlace *p, const char *text);

#endif
