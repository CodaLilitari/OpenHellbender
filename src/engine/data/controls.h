/*
 * controls.h - the 51 things a key can do in flight, in the order of the
 * original's own table (strings 2000 and 2001 of HELLBEND.EXE; the keys are
 * the 51 numbers from 0x512758 on, each a scan code of a PC keyboard).
 */
#ifndef OHB_CONTROLS_H
#define OHB_CONTROLS_H

#include <stdint.h>

enum {
    OHB_AFTERBURNER, OHB_FIRE, OHB_LEFT, OHB_RIGHT, OHB_NOSE_DOWN, OHB_NOSE_UP, OHB_ROLL_LEFT, OHB_ROLL_RIGHT, OHB_FASTER,
    OHB_SLOWER, OHB_CLOAK, OHB_MISSILE_TARGET, OHB_DROP_BEACON, OHB_HEADLIGHT, OHB_NAV_COMPUTER, OHB_NEXT_OBJECTIVE, OHB_MAP,
    OHB_MAP_CLOSER, OHB_MAP_FARTHER, OHB_TO_WEAPONS, OHB_TO_SHIELDS, OHB_CROSSHAIR, OHB_VALKYRIE, OHB_DISPERSION,
    OHB_SERVO_KINETIC, OHB_RAPID_FIRE, OHB_SLEDGEHAMMER, OHB_SCORCHER, OHB_VIPER, OHB_LEGION, OHB_INDEPENDENCE, OHB_HELLION,
    OHB_MINE, OHB_PREVIOUS_WEAPON, OHB_NEXT_WEAPON, OHB_CHANGE_VIEW, OHB_INSTRUMENTS, OHB_TALK, OHB_TAUNT_1, OHB_TAUNT_7 = 44,
    OHB_END_GAME, OHB_LOOK_LEFT, OHB_LOOK_RIGHT, OHB_LOOK_AHEAD, OHB_LOOK_BACK, OHB_LABELS, OHB_CONTROLS
};

typedef struct {
    const char *name;                                    /* ours, for a settings file: "next_weapon" */
    const char *ini;                                     /* the original's, in HELLBEND.INI's [Control] */
    uint8_t     key;                                     /* as the game comes */
    const char *label, *help;                            /* help: NULL where the label says it all */
} OhbControl;
extern const OhbControl ohb_controls[OHB_CONTROLS];

/* The same in the order of a list to read, with its headings. */
typedef struct { const char *heading; int8_t control[13]; } OhbControlGroup;   /* -1 ends one */
enum { OHB_CONTROL_GROUPS = 6 };
extern const OhbControlGroup ohb_control_groups[OHB_CONTROL_GROUPS];

int ohb_control_named(const char *name);                 /* -1: there is none */

#endif
