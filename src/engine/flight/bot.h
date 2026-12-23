/*
 * bot.h - a pilot for a fight of several (match.h) who is a program: for
 * practice, and for the tests. He asks for what a player could ask for, and
 * goes by what flies and stands about him; whoever is cloaked he does not see.
 * In a mission flown together he goes straight for what he is to do next, and
 * so gets no farther than to the first cave.
 */
#ifndef OHB_BOT_H
#define OHB_BOT_H

#include "match.h"

typedef struct {
    uint32_t chance;                                     /* not 0: where his begin */
    int32_t  skill;                                      /* 0 to 3 */
    int32_t  after, since;                               /* whom he is after, or -1, and for how many steps */
    int32_t  veers, veer[2];                             /* so many steps more he flies off that way */
    float    aim[2];                                     /* how far off he aims just now */
} OhbBot;

void   ohb_bot_begin(OhbBot *bot, uint32_t chance, int32_t skill);
OhbAsk ohb_bot_asks(OhbBot *bot, const OhbFlight *f, int pilot);

#endif
