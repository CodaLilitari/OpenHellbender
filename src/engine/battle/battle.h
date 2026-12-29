/*
 * battle.h - what is shot, what it hits, and what flies about then: the bolts,
 * missiles and mines of a mission, the explosions, and the pieces, flashes and
 * sparks that they throw.
 *
 * The records are the original's, to the byte (its lists are at the addresses
 * given), so that its own memory can be stepped by this code and compared
 * (src/replace, tools/test_both.py). Places, lengths, speeds and seconds are
 * 16.16; angles go 65536 to a turn. Nothing here reads a clock, draws or makes
 * a sound: that is for the host.
 */
#ifndef OHB_BATTLE_H
#define OHB_BATTLE_H

#include "actors.h"
#include "../data/objectives.h"
#include "../data/paths.h"

enum { OHB_SHOTS = 256, OHB_MISSILES = 16, OHB_BLASTS = 16, OHB_PIECES = 32, OHB_PUFFS = 100, OHB_MINES = 100, OHB_FLASHES = 8,
       OHB_BURSTS = 50, OHB_SPARKS = 400, OHB_WEAPONS = 31, OHB_ROUTE = 2800, OHB_GIFTS = 299, OHB_GOALS = 50 };

/* The weapons that the player has, by their numbers in the original's table. The others are for who is against him. */
enum { OHB_ARM_SERVO_KINETIC = 1, OHB_ARM_DISPERSION = 2, OHB_ARM_RAPID_FIRE = 3, OHB_ARM_PLASMA = 17, OHB_ARM_DEAD_ON = 18, OHB_ARM_VIPER = 19, OHB_ARM_TURBO = 22, OHB_ARM_VALKYRIE = 23,
       OHB_ARM_CRUISE = 24, OHB_ARM_CLUSTER = 25, OHB_ARM_MIRV = 26, OHB_ARM_GUIDED_MIRV = 27, OHB_ARM_MINE = 28, OHB_ARM_CLOAK = 29, OHB_ARM_SUPER = 30, OHB_ARM_NONE = 1000 /* somebody has run into it */ };

typedef struct {
    int32_t speed, damage;                               /* a second; hit points */
    int32_t chosen;                                      /* it is one of those that the next and previous weapon keys go through */
    int32_t rate;                                        /* shots a second */
    const char *sound;
} OhbWeapon;
extern const OhbWeapon ohb_weapon[OHB_WEAPONS];

typedef struct {                                         /* 104 bytes, at 0x614570: a bolt. The first half are the player's */
    int32_t damage, life, speed;                         /* speed 0: there is none here */
    int32_t owner;                                       /* 0 the player, else one of the things; and with several who fly, 0, -1, -2 ... */
    int32_t weapon;
    int32_t at[3], angle[3];
    int32_t axis[3][3];                                  /* as a ship's */
    int32_t away;                                        /* how far from the eye, whole units, a step ago */
    int32_t heard;                                       /* it has been heard flying past */
    int32_t fresh;                                       /* 1 until it has been drawn once: it hits nothing of the ground before that */
    int32_t was[3];
} OhbShot;

typedef struct {                                         /* 88 bytes, at 0x613700 */
    int32_t damage, life, speed;                         /* speed 0: there is none here */
    int32_t owner, target, weapon;                       /* -1: after nobody; one of the things, or, from OHB_RIVAL on, of those who fly */
    int32_t at[3], angle[3];
    int32_t agility;                                     /* how fast it turns to its target */
    int32_t full;                                        /* the speed that it gets to */
    int32_t age, puff_in;                                /* seconds; until it leaves the next puff of smoke */
    int32_t puff_at[3], was[3];
} OhbMissile;

typedef enum { OHB_BLAST_GROUND, OHB_BLAST_AIR, OHB_BLAST_AIR_SOON /* its beginning by chance */, OHB_BLAST_WATER } OhbBlastKind;
enum { OHB_BLAST_PIECES = 1, OHB_BLAST_QUIET = 2 };
typedef struct {                                         /* 32 bytes, at 0x612230: an explosion */
    int32_t kind, at[3], size;
    int32_t age, life, pace;                             /* life 0: there is none here */
} OhbBlast;

typedef struct {                                         /* 64 bytes, at 0x613CD0: a piece of something, thrown */
    int32_t life, at[3], velocity[3], pull;
    int32_t angle[3], spin[3];
    int32_t unused, model;                               /* one of four */
} OhbPiece;

typedef struct {                                         /* 48 bytes, at 0x612430: a puff of a missile's smoke, between two places */
    int32_t from[3], to[3];
    int32_t pitch, heading;                              /* the way from one to the other */
    int32_t look, age, delay, life;                      /* it is seen after the delay */
} OhbPuff;

typedef struct { int32_t life, at[3], size; } OhbFlash;  /* 20 bytes, at 0x6144D0 */

typedef struct {                                         /* 48 bytes, at 0x61BDE0 */
    int32_t on, at[3], angle[2];
    int32_t reach, owner, damage, life, age;
    int32_t armed;                                       /* the ship has been farther away from it than its reach; with several, a bit for each */
} OhbMine;

typedef struct { int32_t on, at[3], velocity[3], age, life, look; } OhbSpark;
typedef struct {                                         /* 16040 bytes, at 0x7B3550: sparks that fly from one place */
    int32_t unused, at[3], size, age, life, sparks;
    int32_t stopped;                                     /* by the ground and by what is above: where something of it moves just then */
    int32_t bright;                                      /* it lights up what is near */
    OhbSpark spark[OHB_SPARKS];
} OhbBurst;

/* What one can pick up. Of its table's 31 kinds, the original itself calls some "not used". */
typedef enum {
    OHB_GIFT_RAPID_FIRE = 0, OHB_GIFT_DISPERSION = 2, OHB_GIFT_DEAD_ON = 3, OHB_GIFT_VIPER = 4, OHB_GIFT_BION_FURY = 5, OHB_GIFT_CLOAK = 7, OHB_GIFT_GUIDED_MIRV = 9, OHB_GIFT_TURBO = 10,
    OHB_GIFT_CAN = 11, OHB_GIFT_CRUISE = 12, OHB_GIFT_CLUSTER = 13, OHB_GIFT_MIRV = 14, OHB_GIFT_MINES = 15, OHB_GIFT_HULL = 16, OHB_GIFT_HULL_HALF = 17, OHB_GIFT_HULL_WHOLE = 18,
    OHB_GIFT_ENERGY = 19, OHB_GIFT_ENERGY_HALF = 20, OHB_GIFT_ENERGY_FULL = 21, OHB_GIFT_MESSAGE = 22,
    OHB_GIFT_PART = 23 /* and the seven after it: the super weapon's */, OHB_GIFT_KINDS = 31
} OhbGiftKind;
typedef struct {                                         /* 24 bytes, at 0x66FD60 */
    int32_t at[3];
    int32_t kind;                                        /* below 0 once somebody has it */
    int32_t size;                                        /* from so near one gets it */
    int32_t taken_for;                                   /* with others in the game: how long ago; together: a bit for each who has had it */
} OhbGift;

typedef struct {                                         /* 256 bytes, at 0x625140: one of the things to do in a mission */
    int32_t at[3];
    int32_t aim;                                         /* an OhbAim (data/objectives.h) */
    char    text[80];
    int32_t optional;                                    /* the mission is won without it */
    int32_t time;                                        /* how long he has for it; 0: as long as he likes */
    int32_t done;
    char    done_sound[20], done_text[40], near_sound[20];   /* E.V.E. says so when it is done, and once when it is near; the text is never shown */
    int32_t number[17];                                  /* its things, after how many they are; or the one */
} OhbGoal;

typedef struct {                                         /* what the player has */
    int32_t hull, energy, weapon_energy, shield;         /* 0 to 0x10000 */
    int32_t weapon, weapon_before;                       /* the one before the turbo */
    int32_t target;                                      /* one of the things, or -1 */
    int32_t charge;                                      /* the next shot goes at 0x10000 */
    int32_t ammunition[32][2];                           /* by weapon: how many, -1 without end; and above 1, that it has no end after those */
    int32_t cloak_costs;                                 /* what it took of the energy in the last step, below 0 */
    int32_t side, rack, spread, pick;                    /* which of its places the next shot comes from; and whom the next missile of many goes after */
    int32_t parts;                                       /* a bit for each of the super weapon's that he has */
} OhbArms;

typedef struct {                                         /* ... and how he is */
    int32_t struck;                                      /* nothing else hurts him for so long */
    int32_t safe;                                        /* ... nor for that long, after a gift */
    int32_t unhurt;                                      /* never at all: a word he typed */
    int32_t easy;                                        /* he feels half of it */
    int32_t gone;                                        /* since when the ship has been lost, */
    int32_t falls;                                       /* and that it still comes down */
    int32_t look[2];                                     /* the camera's own angles, 0 again then */
    int32_t dry;                                         /* how long the turbo has had nothing left */
    int32_t *rate;                                       /* his ship's: pitch, bank and heading in a second */
} OhbPlayer;

/* With several who fly (../flight/match.h), each is the player of all that is above in his turn, and is kept in one of these when it is about
 * another one: ohb_as. While nobody is, all of them are here. */
enum { OHB_PILOTS = 8, OHB_RIVAL = 0x10000 };            /* OHB_RIVAL + his number: the target that he is for a missile */
typedef enum { OHB_EACH, OHB_BY_TEAMS, OHB_TOGETHER } OhbSides;   /* who is against whom: each against all, a team against the others, nobody, and they fly a mission */
typedef struct {
    int32_t here;                                        /* he flies with them: 1, and the number of his ship's looks; 0: nobody */
    int32_t team;
    int32_t size;                                        /* a shot of another's hits his ship from so near */
    int32_t kills, deaths;                               /* whom he has destroyed, or, together, how many of the things; and how often it was he */
    int32_t shield;                                      /* how long the others see that he was hit */
    int32_t turbo, headlight;                            /* they are on */
    int32_t now, there[3], distance, bearing, close;     /* what he is after of what all of them have to do, and where that is */
    int32_t hit;                                         /* the battle's, by its number and one more; 0: none */
    OhbBody ship, quarry;                                /* the battle's, for him */
    int32_t ahead, velocity[3], hidden;
    OhbArms arms;
    OhbPlayer player;
} OhbPilot;

/* What he asks of his weapons, in this step. */
typedef struct {
    int fire, turbo, cloak;                              /* held down */
    uint32_t chosen;                                     /* a bit for each weapon whose key went down */
    int next, previous, target;                          /* ... and for these: another weapon, another target, */
    int to_weapons, to_shield;                           /* an eighth of the ship's energy there */
    int next_goal, previous_goal, beacon;                /* another of the things to do; and a mark where he is */
    int headlight;                                       /* on, or off again */
} OhbTriggers;

/* What the battle cannot do itself. */
typedef enum { OHB_SOUND_BLAST = 0, OHB_SOUND_FIRED = 1, OHB_SOUND_THEIRS = 2, OHB_SOUND_PASSES = 3, OHB_SOUND_NEAR = 4, OHB_SOUND_TURBO = 5 } OhbSoundOf;
typedef enum { OHB_SEEN_SHOT, OHB_SEEN_MISSILE, OHB_SEEN_BLAST, OHB_SEEN_PIECE, OHB_SEEN_PUFF, OHB_SEEN_FLASH, OHB_SEEN_BURST, OHB_SEEN_MINE, OHB_SEEN_GIFT } OhbSeen;
typedef struct {
    void *who;
    int32_t (*chance)(void *who);                        /* 0 to 0x7FFF, by chance */
    int  (*sound)(void *who, const char *name, OhbSoundOf of, const int32_t at[3]);   /* NULL: in the cockpit. The channel, or -1 */
    void (*seen)(void *who, OhbSeen what, const void *record);                        /* as it is stepped; NULL where they are drawn afterwards */
    void (*light)(void *who, const int32_t at[3], int32_t reach, int32_t bright);     /* for this frame, may be NULL */
    void (*shaken)(void *who);                           /* the player was hit: the picture shows it (0x483D60) */
    void (*trace)(void *who, const int32_t from[3], const int32_t to[3], uint32_t look_at, OhbHit *hit);
    void (*struck)(void *who, const int32_t at[3], int32_t weapon);                   /* the ground or a box: what it opens (ohb_quakes_shot) */
    int  (*moving)(void *who, const int32_t at[3]);                                   /* the ground or a box moves there (ohb_quakes_moving) */
    int  (*lamp)(void *who, const int32_t at[3], const int32_t was[3]);               /* 1 when that has broken a lamp */
    void (*corner)(void *who, const OhbActorType *type, int32_t corner, int32_t out[3]);   /* of its model, in its own axes, 16.16 */
    int  (*has_parts)(void *who, const OhbActorType *type);                           /* its model is one of parts */
    int  (*parts_hit)(void *who, OhbActor *a, const int32_t at[3], int32_t damage);   /* ... 1 when a part of it was hit; it has less left then */
    void (*say_of)(void *who, const char *sound);        /* E.V.E. says what goes with a sound's name */
    int32_t (*gift_size)(void *who, int32_t kind);       /* its model's */
    void (*begins)(void *who, int32_t goal);             /* what waits for that one to be done: a gate opens (ohb_quakes_objective) */
    void (*music)(void *who, const char *name);          /* a guardian's; NULL: what was played before it */
    void (*say)(void *who, int32_t number);              /* E.V.E. says one of her sentences (0x454730) */
    void (*show)(void *who, const char *text, int32_t seconds);                       /* a line on the display (0x480EE0) */
    void (*followed)(void *who);                         /* a missile that was after the player is not any more, or there is a new one (0x44ECF0) */
    void (*turbo)(void *who, int on);                    /* it burns, for this step (0x47D6A0); or does not */
    void (*armed)(void *who);                            /* he has chosen another weapon: the display shows it (0x420490) */
    int  (*in_sight)(void *who, const int32_t at[3]);    /* the player's view has that place in it (0x42F710) */
    int32_t (*flicker)(void *who);                       /* as chance, for what is only seen and heard; NULL: it is the same */
    void (*lost)(void *who, int32_t pilot, int32_t by);  /* one of several has lost his ship, by one of them or by nobody (-1) */
} OhbBattleHost;

typedef struct {
    OhbShot *shot;
    OhbMissile *missile;
    int32_t shots, ours, missiles;                       /* how many places those have; the first of the shots are for whoever flies */
    OhbBlast *blast;
    OhbPiece *piece;
    OhbPuff  *puff;
    OhbMine  *mine, *laid;                               /* his, and those that are meant for him (at 0x5C00E0) */
    OhbFlash *flash;
    OhbBurst *burst;
    int32_t next_piece, next_puff, next_burst;           /* the oldest, which goes for a new one */
    int32_t pieces;                                      /* 0: none are thrown, 2: twice as many ([Graphics] parts) */
    OhbBody ship;                                       /* the player's */
    int32_t  ahead, velocity[3];                         /* how fast it flies: ahead, and in the world */
    int32_t  outside;                                    /* one looks from somewhere else than from its cockpit */
    int32_t  hidden;                                     /* it is cloaked */
    OhbBody *quarry;                                    /* where the others think that he is: ohb_quarry */
    int32_t  clouds;                                     /* how high they are */
    int32_t alone;                                       /* nobody else plays */
    OhbPilot *pilot;                                     /* several who fly: OHB_PILOTS of them, or NULL; */
    int32_t me;                                          /* which of them is the player just now, or -1; 0 when he is alone */
    int32_t by;                                          /* ... who does him the harm, or, together, the things; or -1 */
    OhbSides sides;
    OhbArms arms;
    OhbPlayer player;
    int32_t lit;                                         /* every fourth bolt lights up what is near: how many there were */
    int32_t aside;                                       /* which way the next two flyers push off that come too close */
    int32_t swarm;                                       /* how many of one have gathered about him in this frame */
    int32_t eye_heading;                                 /* which way one looks */
    OhbActors actors;
    const OhbActor *hit;                                 /* the last that a shot has hit */
    int32_t destroyed[3];                                /* how many on the ground, in the air and on water */
    int32_t wards_lost;                                  /* friends of his among them */
    int32_t failed;                                      /* 1: three of those, or the one that he was to keep safe, or he was too late */
    int32_t won;                                         /* he is at the jump zone; */
    int32_t all_done;                                    /* or there is none, and all else is done */
    OhbGift *gift;
    int32_t  gifts;
    OhbGoal *goal;                                       /* OHB_GOALS of them, those after the last empty */
    int32_t  goals, now;                                 /* how many there are, and the one that he is after */
    int32_t  there[3], distance, bearing;                /* where that is; whole units to it; and which way: 0x8000 is straight ahead, more is to the right */
    int32_t  close;                                      /* it is within 60 */
    OhbHeights ground;
    const OhbPath *path;                                 /* the level's, OHB_PATHS of them */
    const uint8_t *cells;                                /* which cells of the caves one can fly through: ohb_caves */
    uint8_t *route;                                      /* OHB_ROUTE of them, for whoever looks for a way through them */
    const int32_t *eye;                                  /* where one looks from */
    int32_t seconds;                                     /* how long a step this is */
    OhbBattleHost host;
} OhbBattle;

/* blasts.c. An explosion of a size: the ground's or in the air (0x476F90). */
OhbBlast *ohb_blast(OhbBattle *b, const int32_t at[3], int32_t size, OhbBlastKind kind, int how);
void ohb_blast_noise(OhbBattle *b, const int32_t at[3]);                              /* 0x476EF0: one of five */
void ohb_blast_cloud(OhbBattle *b, const int32_t at[3], int32_t size, int more);      /* 0x47F4E0, 0x47F3F0: one, and so many more about it */
void ohb_piece(OhbBattle *b, const int32_t at[3], int any_way);                       /* 0x47E860: up, or any way */
void ohb_flash(OhbBattle *b, const int32_t at[3], int32_t size);                      /* 0x47EED0 */
void ohb_puff(OhbBattle *b, const int32_t from[3], const int32_t to[3], int32_t life, int32_t delay, int32_t look);   /* 0x478F00 */
/* So many sparks from a place, about a way, 16.16, up to a speed (0x401240); and all round it, in one colour or two (0x4017D0, 0x401590). */
void ohb_burst(OhbBattle *b, const int32_t at[3], const int32_t way[3], int32_t sparks, int32_t speed, int32_t life, int32_t bright);
void ohb_burst_round(OhbBattle *b, const int32_t at[3], int two_colours);
/* A step of each kind, in the order of the original's (0x4777C0, 0x47ED50, in 0x47E790, 0x479480, 0x401ED0). */
void ohb_blasts_step(OhbBattle *b);
void ohb_pieces_step(OhbBattle *b);
void ohb_flashes_step(OhbBattle *b);
void ohb_puffs_step(OhbBattle *b);
void ohb_bursts_step(OhbBattle *b);

/* shots.c. */
OhbShot *ohb_shot(OhbBattle *b, const int32_t at[3], const int32_t angle[3], const int32_t axis[3][3], int32_t damage, int32_t speed, int32_t owner, int32_t weapon);   /* 0x476780 */
OhbMissile *ohb_missile(OhbBattle *b, const int32_t at[3], const int32_t angle[3], int32_t target, int32_t damage, int32_t full, int32_t owner, int32_t speed,
                        int32_t weapon, int32_t agility);                              /* 0x477890 */
const OhbMissile *ohb_missile_after(const OhbBattle *b, int32_t one);                 /* the first that is after one of the things, or 0, the player; not its own (0x47F6D0) */
void ohb_shots_step(OhbBattle *b);                       /* 0x476AC0 */
void ohb_missiles_step(OhbBattle *b);                    /* 0x4779B0 */
void ohb_mines_step(OhbBattle *b);                       /* 0x479670 */
void ohb_mine_laid(OhbBattle *b, const int32_t at[3], int32_t reach, int32_t damage); /* one for him; he feels it from so far away */
void ohb_laid_step(OhbBattle *b);                        /* 0x495DE0 */
/* weapons.c. The weapons' keys, once a step (0x47DAE0); one shot of the one he has (0x47D520); more or less energy for the weapons, and what of it was too much (0x465910). */
void ohb_weapons_step(OhbBattle *b, const OhbTriggers *t);
void ohb_fire(OhbBattle *b);
/* Whether a weapon can go after what is chosen as its target: Viper missiles after what flies, Scorchers after the rest, and others after both or none (0x47BBD0). */
int  ohb_target_fits(const OhbBattle *b, int32_t weapon);
void ohb_target_step(OhbBattle *b, int another);         /* once a frame: he has one if he can, and another one when he asks (0x47B700) */
int32_t ohb_weapon_energy(OhbBattle *b, int32_t more);
int32_t ohb_ship_energy(OhbBattle *b, int32_t more);     /* 0x4659F0 */
void ohb_energy_moves(OhbBattle *b, int to_shield);      /* an eighth of the ship's goes to its weapons (0x465BA0), or to its shield (0x465A70) */

/* others.c, for several who fly. That one is the player from here on; -1: nobody, and all of them are in their places. */
void ohb_as(OhbBattle *b, int32_t pilot);
int  ohb_against(const OhbBattle *b, int32_t one, int32_t other);                      /* they shoot at each other */
int  ohb_flies(const OhbBattle *b, int32_t pilot);       /* he is there, and has a ship */
void ohb_pilot_hurt(OhbBattle *b, int32_t who, int32_t damage, int32_t by);           /* ohb_player_hurt for that one, and whose doing it is, or -1 */
void ohb_pilot_lost(OhbBattle *b);                       /* the player has lost his ship: that counts, for him and for b->by */
/* A shot of one of them is there: 1 when it has hit somebody that he is against (0x435770). One of the things': 1 when it has hit any. */
int  ohb_rival_at(OhbBattle *b, const int32_t at[3], int32_t damage, int32_t by);
int  ohb_pilots_at(OhbBattle *b, const int32_t at[3], int32_t damage);
/* Everybody within so much of a place whom he is against (0x435A20). */
void ohb_rivals_about(OhbBattle *b, const int32_t at[3], int32_t reach, int32_t damage, int32_t by);
int32_t ohb_nearest(const OhbBattle *b, const int32_t at[3], int32_t against);         /* the nearest who flies; or whom that one is against and can see; -1 */
const OhbMissile *ohb_missile_after_pilot(const OhbBattle *b, int32_t pilot);         /* the first that is after him */

/* player.c. What he begins with, and after his ship was lost (0x426E90). */
void ohb_player_begin(OhbBattle *b);
void ohb_player_goes_on(OhbBattle *b, const OhbArms *with);                           /* into the next mission with what he has, and a whole ship */
/* So much harm; as much less as the shield has (0x4653A0). Without anything left the ship falls, or is gone at once. */
void ohb_player_hurt(OhbBattle *b, int32_t damage);
int  ohb_player_at(OhbBattle *b, const int32_t at[3], int32_t damage);                /* 1 when that was within two units of him: it has hurt him (0x465650) */
void ohb_player_meets(OhbBattle *b, int32_t to_it, int32_t to_him);                   /* he flies into one of the things: what each feels (0x40D650) */
/* Once a step, after the ship has moved: what he gets back, what he runs into, what the cloak takes. In what is left of 0x4649F0. */
void ohb_player_step(OhbBattle *b, int cloak);
void ohb_player_exhaust(OhbBattle *b);                   /* 0x401000: seen from outside */
int  ohb_player_falls(OhbBattle *b);                     /* a step of a lost ship on its way down (0x464870); 1 when it has met the ground */

/* gifts.c. Something to pick up, there or as near to it as there is room (0x426F80). */
void ohb_gift_left(OhbBattle *b, const int32_t at[3], int32_t kind);
int  ohb_gift_taken(OhbBattle *b, OhbGift *g);           /* 0 when he has enough of that already (0x426760) */
void ohb_gifts_step(OhbBattle *b);                       /* 0x426CF0 */

/* goals.c. The mission's as its file has them, with what the original adds to it: a gate to pass before each way down or up and before the jump
 * zone, and an end (0x470BD0). About two in three of those that he need not do are left out, by chance. */
void ohb_goals_begin(OhbBattle *b, const OhbObjectives *file);
void ohb_goals_step(OhbBattle *b);                       /* once a frame, the last of all: is it done? (0x471DF0) */
void ohb_goals_several(OhbBattle *b);                    /* the same for several who fly together: they have one list, and each goes for what he likes in it. What one of them does is done for all */
void ohb_goal_done(OhbBattle *b);                        /* that one is, and what is next (0x4719D0) */
void ohb_goal_next(OhbBattle *b);                        /* another one that is not done yet, up to the next gate and round again (0x471770, 0x471BA0) */
void ohb_goal_previous(OhbBattle *b);
int  ohb_goal_left(const OhbBattle *b);                  /* 0 when nothing is left of what it wanted destroyed (0x473820) */
void ohb_goal_beacon(OhbBattle *b, int32_t now);         /* he drops one where he is: one more to fly to, or in place of the oldest of ten; now: a clock */
int  ohb_goal_words(const OhbBattle *b, int32_t goal, char out[48]);                  /* what the display says of one: 1, or 0 when it goes on as it was */
int32_t ohb_goal_sought(const OhbBattle *b, int32_t aim);                             /* one of such a kind that somebody is after just now: which, or -1 */
const int32_t *ohb_goal_place(const OhbBattle *b, int32_t goal);                      /* where that is just now: the first of its things that still stands, or its own place */
/* The compass without changing the active objective. Returns the horizontal distance in fixed-point units. */
double ohb_goal_direction(const OhbBattle *b, const int32_t there[3], int32_t *bearing, int32_t *distance);
int32_t ohb_goal_shown(const OhbBattle *b);              /* the one that his arrow points to: what he is after; or, with others, first the way down or up to it */

/* doings.c. What one of those near does in a step, by its kind (0x40BB00); 0 when that is a kind that is not here yet: nothing was done then. */
int  ohb_actor_step(OhbBattle *b, OhbActor *a);
int  ohb_actor_known(int32_t kind);

/* actors.c. Whether a place is within one (0x40CE70); a model of parts feels it at once. */
int  ohb_actor_at(const OhbBattle *b, OhbActor *a, const int32_t at[3], int32_t damage);
/* It is hit by so much of a weapon, there (0x40D2B0). */
void ohb_actor_hurt(OhbBattle *b, OhbActor *a, int32_t damage, int32_t weapon, const int32_t at[3]);
void ohb_actor_blows_up(OhbBattle *b, const OhbActor *a, const OhbActorType *t);      /* 0x407C10 */
/* It has nothing left (0x40CB00): it blows up, and may go on as a ruin or falling. */
void ohb_actor_dies(OhbBattle *b, OhbActor *a);
/* What flew from one place to another has hit it: that turns what flies (0x40D850). */
void ohb_actor_pushed(OhbBattle *b, OhbActor *a, const int32_t at[3], const int32_t was[3]);
/* The one of them that a shot at a place hits, and hurts (0x40D590); the one to keep safe, before any other (0x40D750). NULL for none. */
OhbActor *ohb_actors_hit(OhbBattle *b, const int32_t at[3], int32_t damage, int32_t weapon);
OhbActor *ohb_ward_hit(OhbBattle *b, const int32_t at[3], int32_t damage, int32_t weapon);
void ohb_actor_corner(const OhbBattle *b, const OhbActor *a, const OhbActorType *t, int32_t n, int32_t out[3]);   /* where a corner of its model is (0x406BF0) */
/* The box about it, as it stands there, whole or a ruin; and whether that is in the way of whoever flies there. */
OhbObstacle ohb_actor_box(const OhbActor *a, const OhbActorType *t);
int  ohb_actor_solid(const OhbActorType *t);
/* Where a missile or a gun aims at one (0x40CD70). */
void ohb_actor_aim_at(const OhbBattle *b, const OhbActor *a, int32_t out[3]);
/* Whom the others are after, once the ship has moved: it, where one last saw it; or the one that it is to keep safe (0x424EC0). */
void ohb_quarry(OhbBattle *b);
/* All within so much of a place (0x47D3B0). */
void ohb_actors_about(OhbBattle *b, const int32_t at[3], int32_t reach, int32_t damage, int32_t weapon);

_Static_assert(sizeof(OhbShot) == 104 && sizeof(OhbMissile) == 88 && sizeof(OhbBlast) == 32 && sizeof(OhbPiece) == 64 && sizeof(OhbPuff) == 48, "the original's");
_Static_assert(sizeof(OhbFlash) == 20 && sizeof(OhbMine) == 48 && sizeof(OhbBurst) == 16040, "the original's");
_Static_assert(sizeof(OhbGift) == 24 && sizeof(OhbGoal) == 256, "the original's");

#endif
