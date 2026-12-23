/*
 * match.h - several who fly through one world, each in a ship of his own: who
 * comes and goes, what they ask of their ships in a step, how a fight between
 * them is counted, or a mission that they fly together won or lost, and where
 * one begins again who was shot down.
 *
 * A step goes by nothing but what there was before it and what all of them ask.
 * The same asks, in the same order, give the same flight on every machine to
 * the last bit, so no more than those has to go from one to the other
 * (../net/session.h). What one of them sees and hears of it is left out of
 * that: whose cockpit it is, the weather, sparks and pieces.
 */
#ifndef OHB_MATCH_H
#define OHB_MATCH_H

#include "flight.h"

enum {                                                   /* what he does: held down, */
    OHB_ASKS_FIRE = 1, OHB_ASKS_TURBO = 2, OHB_ASKS_CLOAK = 4, OHB_ASKS_FASTER = 8, OHB_ASKS_SLOWER = 16, OHB_ASKS_LEVEL = 32 /* his ship levels itself */,
    /* ... and pressed in this step */
    OHB_ASKS_NEXT = 64, OHB_ASKS_PREVIOUS = 128, OHB_ASKS_TARGET = 256, OHB_ASKS_TO_WEAPONS = 512, OHB_ASKS_TO_SHIELD = 1024, OHB_ASKS_HEADLIGHT = 2048,
    OHB_ASKS_NEXT_GOAL = 4096, OHB_ASKS_PREVIOUS_GOAL = 8192, OHB_ASKS_BEACON = 16384, OHB_ASKS_ANOTHER = 32768 /* ship: he gives this one up */, OHB_ASKS_HELD = 63
};
enum { OHB_LOOKS = 9 };                                  /* of the ships that one can have */
typedef struct {
    int16_t  turn, up, roll;                             /* right, nose up, right: 32767 for as much as there is */
    uint16_t does;
    uint8_t  chosen;                                     /* the weapon whose key went down, or 0 */
    uint8_t  here;                                       /* 0: nobody flies this one. Else 1 to 9, the ship's looks, and 16 times his team */
} OhbAsk;

/* What a program's own controls ask: with the keys' ramps, but for who is here. */
OhbAsk ohb_ask(const OhbControls *c, const OhbTriggers *t);
/* His next step will be like this one, as far as anyone knows: what is held stays so. */
OhbAsk ohb_ask_on(OhbAsk a);

typedef enum { OHB_SAME_BYTES /* on the same machine: all of it */, OHB_SAME_FLIGHT /* for another's: without what only one of them sees */ } OhbKept;

/* A flight for several, in place of ohb_flight_begin; ohb_scene_end on the scene afterwards. 0 without memory. */
int  ohb_match_begin(OhbFlight *f, OhbWorld *w, OhbScene *s, const OhbRules *rules);
/* A step of a 60th of a second. Afterwards f->ship, the battle's arms and all that a cockpit shows are his whose it is. */
void ohb_match_step(OhbFlight *f, const OhbAsk ask[OHB_PILOTS]);
void ohb_match_look(OhbFlight *f, int pilot);            /* that one's cockpit from now on; -1: nobody's */
OhbFrame ohb_match_ship(const OhbFlight *f, int pilot, float part);                   /* ohb_flight_ship for any of them */
int32_t ohb_match_score(const OhbFlight *f, int pilot);  /* two for each whom he has destroyed, one less for each time that it was he; for a team, all of its */
int  ohb_match_ahead(const OhbFlight *f, int one, int other);                         /* that one comes before the other in the list */
/* A mission flown together is over (several.over): what each of them takes along into the next one, or, when it has failed, into the same one. For
 * several.brings, before the first step of that; and several.bring. */
uint32_t ohb_match_takes(OhbFlight *f, OhbArms with[OHB_PILOTS]);

/* All of it as bytes, and back (keep.h). A flight from bytes needs the same level, begun with the same rules. */
size_t ohb_match_keep(OhbFlight *f, OhbKept what, uint8_t *out, size_t room);
int  ohb_match_keep_back(OhbFlight *f, OhbKept what, const uint8_t *bytes, size_t size);
uint32_t ohb_match_sum(OhbFlight *f, uint8_t *room, size_t size);                     /* the same for all who are in step; room for ohb_match_keep's bytes */
uint32_t ohb_match_level(const OhbFlight *f);            /* and one of what the level itself is, before the first step: the same for all who have the same files */

#endif
