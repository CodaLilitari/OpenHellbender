/*
 * session.h - up to eight machines that fly the same fight (../flight/match.h).
 *
 * One of them is the host. For every step he settles what each pilot asks, from
 * what has come in by then, and tells all of them; whoever is late asks for
 * what he asked before. So nobody waits for anybody. Each of the others flies
 * twice: one flight goes by what is settled, and is the truth, the same on every
 * machine to the last bit; the other one is ahead of it, by as much as it takes
 * for his own asks to come to the host in time, and is what he sees. His own
 * ship answers at once there, and the others go on as they did. When one of them
 * did something else, it begins again from the truth and flies those few
 * steps once more, before the next picture.
 *
 * It knows no sockets and no clock: packets and the time are handed to it.
 */
#ifndef OHB_SESSION_H
#define OHB_SESSION_H

#include "../flight/bot.h"
#include "../flight/match.h"
#include "post.h"

enum { OHB_STEPS = 60 /* in a second */, OHB_PACKET = 1200 /* bytes, at most */, OHB_PAST = 512 /* steps that are remembered */, OHB_AHEAD = 60 /* ... and the most that one flies ahead */,
       OHB_NAME = 24, OHB_LINE = 120, OHB_FLIGHTS_VERSION = 4 /* another one flies otherwise: they cannot fly together */ };

typedef struct { uint8_t size, is[30]; } OhbAddress;     /* as the program writes them: two are the same when their bytes are */

typedef enum { OHB_SEAT_FREE, OHB_SEAT_PLAYER, OHB_SEAT_BOT } OhbSeatOf;
typedef struct {
    OhbSeatOf of;
    char    name[OHB_NAME];
    uint8_t looks, team, ready, skill;                   /* 1 to 9, his ship's; 0 to 3; he has said so in the lobby; a program's, 0 to 3 */
    uint8_t flies;                                       /* he is in the fight; else he still loads it */
    int32_t ping;                                        /* in milliseconds; -1: not known; 0: he is the host */
} OhbSeat;
typedef struct {                                         /* what the host has chosen */
    char     name[OHB_NAME];                             /* the game's */
    char     level[16];                                  /* "NETLVL1" */
    uint8_t  sides;                                      /* an OhbSides */
    int32_t  kills, seconds;                             /* a fight is over after so many, or after so long; 0: never */
    uint8_t  difficulty;                                 /* 0 to 3, of a mission flown together */
} OhbSetUp;

typedef enum { OHB_KNOCKS /* at the host's door */, OHB_LOBBY, OHB_LOADS, OHB_FIGHTS, OHB_GONE /* why says why */ } OhbPhase;
typedef enum { OHB_TOLD_LINE, OHB_TOLD_TAUNT /* number: which */, OHB_TOLD_COMES, OHB_TOLD_GOES, OHB_TOLD_LOST /* by: who did it, or -1 */ } OhbTold;

/* What it needs of the program that it is in. */
typedef struct {
    void *ctx;
    void (*send)(void *ctx, const OhbAddress *to, const uint8_t *bytes, int size);
    /* A fight in that level, by those rules: two flights of it, both from its beginning (ohb_match_begin). The host needs only the first. 0: it cannot be. */
    int  (*begin)(void *ctx, const char *level, const OhbRules *rules, OhbFlight *flight[2]);
    /* The flight that one sees has gone a step on; again: 0, or, since somebody did something else than was thought, which time it is that some steps are flown once more. May be NULL. */
    void (*flown)(void *ctx, const OhbFlight *f, uint32_t step, int again);
    void (*told)(void *ctx, OhbTold what, int who, int number, const char *text);
} OhbSessionHost;

typedef struct { float at[3], axis[3][3]; } OhbOff;      /* how far a ship is still shown from where it is */

/* The other end of a line: for the host each of the others, for each of them the host. */
typedef struct {
    int        used;
    OhbAddress at;
    uint32_t   token;                                    /* in every packet of theirs, so that nobody else speaks for them */
    int64_t    heard, told;                              /* when something came from there, and went there, last */
    uint32_t   step_told;                                /* ... and up to which step that was */
    uint32_t   stamp;                                    /* the time that was in it, for him to know how long it took */
    int64_t    ping;                                     /* there and back, microseconds; 0: not known yet */
    OhbPost    post;
    /* The host's, for one of the others: */
    int        loaded;                                   /* he has the level, */
    int        settled;                                  /* ... and gets what is settled */
    uint32_t   has;                                      /* the last step that he has of that */
    uint32_t   newest;                                   /* the last step that he has asked something for, with all before it */
    OhbAsk     asks[OHB_PAST], last;                     /* by the step; and what was settled for him last */
    uint32_t   asked[OHB_PAST];                          /* for which step that is; 0: none */
    OhbAsk     late;                                     /* what he pressed in asks that came too late: it counts for the next one */
    uint32_t   lates;                                    /* asks of his that were not there in time */
    int32_t    least, slack, windows, steps;             /* how many steps his asks came too early, at the least: in this half second, and in the last one; and which one it is */
    uint8_t   *state;                                    /* a flight on its way to him: */
    uint32_t   state_size, state_sent;
} OhbLine;

typedef struct {
    OhbSessionHost host;
    int       hosts;                                     /* it is this one */
    int       me;                                        /* my seat, or -1 */
    OhbPhase  phase;
    char      why[96];
    OhbSetUp  set;
    OhbSeat   seat[OHB_PILOTS];
    OhbLine   line[OHB_PILOTS];                          /* the host's: by their seats; else only the first */
    uint32_t  secret[2], anys, id;                       /* what tokens and the like are made of */

    uint32_t  fight;                                     /* how many there have been */
    OhbRules  rules;
    OhbFlight truth, ahead;                              /* the host has only the first */
    uint32_t  step;                                      /* the next one that I ask for: those before it have been flown */
    uint32_t  settled;                                   /* the last one that is settled, and that the truth has flown. Steps begin at 1 */
    OhbAsk    sure[OHB_PAST][OHB_PILOTS], thought[OHB_PAST][OHB_PILOTS], mine[OHB_PAST];   /* by the step: what is settled, what the flight ahead went by, and what I asked */
    uint32_t  is_sure[OHB_PAST];                         /* for which step that is; 0: none */
    uint32_t  have;                                      /* the last step of which I have been told what is settled, with all before it */
    uint32_t  sum_of[8], sum[8], fresh;                  /* the truth's sums, after a second each; and of two seconds that every machine flies by itself first: another program, or other files, have another one */
    uint32_t  his_sum_of, his_sum;                       /* the host's, to compare */
    int       again;                                     /* the flight ahead went by something else than what is settled now */
    int       asks_state;                                /* the truth here is another one than the host's: I have asked for his */
    OhbBot    bot[OHB_PILOTS];
    OhbWays  *ways;                                      /* the host's, for those: through the level's caves */
    OhbOff    off[OHB_PILOTS];

    int64_t   clock, now, roster_told;                   /* when the next step is due; what time it is; and when the host has told all who is there */
    double    shift;                                     /* by so many steps my clock is still to go on, or back, to be as far ahead as it takes */
    int32_t   slack, windows, quiet;                     /* what the host said last of my asks (OhbLine); and until which of his half seconds I wait to see what a shift has done */
    uint32_t  state_step, state_size, state_packed, state_got;
    uint8_t  *state, *room;                              /* a flight that comes in, packed; and room for one as bytes */
    size_t    room_size;
    /* How it goes, for a line on the display and for the tests. */
    uint32_t  redone, agains, lost_steps;                /* steps flown once more, and how many times; times that the truths were not the same */
    uint64_t  bytes_out, bytes_in, packets_out, packets_in;
} OhbSession;

/* now: microseconds, from any beginning. chance: not the same twice, and nobody else's to know. */
void ohb_session_host(OhbSession *s, const OhbSessionHost *h, const OhbSetUp *set, const OhbSeat *me, uint64_t chance, int64_t now);
void ohb_session_join(OhbSession *s, const OhbSessionHost *h, const OhbAddress *to, const OhbSeat *me, uint64_t chance, int64_t now);
void ohb_session_end(OhbSession *s, const char *why);    /* in any case, OHB_GONE too: its memory. The others are told; the flights are the program's to end */

void ohb_session_heard(OhbSession *s, const OhbAddress *from, const uint8_t *bytes, int size, int64_t now);
/* How many steps are due; for each of them ohb_session_fly, with what the player asks for. Then ohb_session_tell, which sends what there is to send. */
int  ohb_session_due(OhbSession *s, int64_t now);
void ohb_session_fly(OhbSession *s, OhbAsk mine);
void ohb_session_tell(OhbSession *s, int64_t now);

/* The host's: what is chosen; a seat for a program, or free again (whoever sat there is sent away); and the fight begins, or ends. */
void ohb_session_set(OhbSession *s, const OhbSetUp *set);
int  ohb_session_bot(OhbSession *s, const char *name, int looks, int team, int skill);     /* its seat, or -1. team -1: the one that has the fewest */
void ohb_session_clear(OhbSession *s, int seat);
int  ohb_session_start(OhbSession *s);
int  ohb_session_goes_on(OhbSession *s, const char *level);   /* a mission flown together is over: that one begins, and each has what he has left from this one (ohb_match_takes) */
void ohb_session_stop(OhbSession *s);                    /* back to the lobby */
/* Everyone's. */
void ohb_session_me(OhbSession *s, const OhbSeat *me);   /* another name, ship or team, or ready */
void ohb_session_says(OhbSession *s, const char *line);
void ohb_session_taunts(OhbSession *s, int number);

static inline const OhbFlight *ohb_session_flight(const OhbSession *s) { return s->hosts ? &s->truth : &s->ahead; }   /* what one sees */
/* One of the ships in it, so much of the way from the last step to this one. What was thought wrongly of it goes over into what is so, and does not jump. */
OhbFrame ohb_session_ship(const OhbSession *s, int pilot, float part);
float ohb_session_part(const OhbSession *s, int64_t now);   /* ... which is this much now */
uint32_t ohb_packet_sum(const uint8_t *bytes, int size); /* the last four bytes of each packet, of those before them: whatever was damaged on its way counts as lost */
int32_t ohb_session_trouble(const OhbSession *s);        /* for how many milliseconds nothing has come from the host, or 0 */

/* Who hosts near by: a question for everybody in the house, and what an answer says. Any packet may be given to ohb_sought: 0 when it is no answer. */
typedef struct { char name[OHB_NAME], level[16]; uint8_t sides, players, fights, same; uint32_t id; } OhbFound;   /* same: his program flies as this one does; id: the same from all of his addresses */
int ohb_seek(uint8_t *out, int room, uint32_t question);
int ohb_sought(const uint8_t *bytes, int size, uint32_t question, OhbFound *found);

#endif
