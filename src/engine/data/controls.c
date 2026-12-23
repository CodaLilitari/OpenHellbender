/* controls.c - see controls.h */
#include "controls.h"

#include <string.h>

const OhbControl ohb_controls[OHB_CONTROLS] = {
    { "afterburner", "weaponKey", 0x21, "Afterburner", "A burst of speed, as long as the turbo fuel lasts." },
    { "fire", "fireKey", 0x39, "Fire", "Fires the weapon you have chosen." },
    { "left", "leftKey", 0x4B, "Turn left", NULL },
    { "right", "rightKey", 0x4D, "Turn right", NULL },
    { "nose_down", "upKey", 0x48, "Nose down", NULL },
    { "nose_up", "downKey", 0x50, "Nose up", NULL },
    { "roll_left", "rollLeftKey", 0x47, "Roll left", NULL },
    { "roll_right", "rollRightKey", 0x49, "Roll right", NULL },
    { "faster", "throttleUpKey", 0x2D, "Faster", "Opens the throttle. The ship keeps its speed when you let go." },
    { "slower", "throttleDownKey", 0x2C, "Slower", "Closes the throttle, till the ship hangs still." },
    { "cloak", "keyCloak", 0x2E, "Cloak", "Hides the ship, and shows it again." },
    { "missile_target", "keyMissileLock", 0x2F, "Missile target", "Chooses what the missiles go for." },
    { "beacon", "keyBeacon", 0x30, "Drop a beacon", "Leaves a mark here, to find the way back to." },
    { "headlight", "keyHeadlight", 0x26, "Headlight", NULL },
    { "nav_computer", "keyNaviComp", 0x31, "Navigation computer", "The objective in words, in a corner of the view." },
    { "next_objective", "keyNavChoose", 0x0F, "Next objective", "Points the compass to another objective." },
    { "map", "keyMap", 0x32, "Map", NULL },
    { "map_closer", "keyMapZoomIn", 0x1A, "Map closer", NULL },
    { "map_farther", "keyMapZoomOut", 0x1B, "Map farther", NULL },
    { "energy_to_weapons", "keyTransferWeapon", 0x33, "Energy to weapons", "Moves some of the ship's energy to the weapons." },
    { "energy_to_shields", "keyTransferShields", 0x34, "Energy to shields", "Moves some of the ship's energy to the shields." },
    { "crosshair", "keyCrosshair", 0x14, "Crosshair", "Hides it, and shows it again." },
    { "valkyrie", "keyVulcanCannon", 0x29, "Valkyrie cannon", NULL },
    { "dispersion", "keyDispersionCannon", 0x02, "Dispersion cannon", NULL },
    { "servo_kinetic", "keySKL", 0x03, "Servo kinetic laser", NULL },
    { "rapid_fire", "keyRFL20", 0x04, "Rapid fire laser", NULL },
    { "sledgehammer", "keyDOM", 0x05, "Sledgehammer rockets", NULL },
    { "scorcher", "keyCruiseMissile", 0x06, "Scorcher missile", NULL },
    { "viper", "keyViperMissile", 0x07, "Viper missile", NULL },
    { "legion", "keyClusterMissile", 0x08, "Legion missile", NULL },
    { "independence", "keyMIRVMissile", 0x09, "Independence missile", NULL },
    { "hellion", "keyGuidedMIRV", 0x0A, "Hellion missile", NULL },
    { "mine", "keyMine", 0x0B, "Mine", NULL },
    { "previous_weapon", "keySelectPrevWeapon", 0x0C, "Previous weapon", NULL },
    { "next_weapon", "keySelectNextWeapon", 0x0D, "Next weapon", NULL },
    { "change_view", "keyChangeViews", 0x18, "Change view", "The cockpit, behind the ship, or outside." },
    { "instruments", "keyInstrument", 0x17, "Instruments", "The whole cockpit, the gauges alone, or nothing." },
    { "talk", "keyMultiTalk", 0x3F, "Talk", "Type a message to the others." },
    { "taunt_1", "keyMultiTaunt1", 0x40, "Taunt 1", NULL },
    { "taunt_2", "keyMultiTaunt2", 0x41, "Taunt 2", NULL },
    { "taunt_3", "keyMultiTaunt3", 0x42, "Taunt 3", NULL },
    { "taunt_4", "keyMultiTaunt4", 0x43, "Taunt 4", NULL },
    { "taunt_5", "keyMultiTaunt5", 0x57, "Taunt 5", NULL },
    { "taunt_6", "keyMultiTaunt6", 0x58, "Taunt 6", NULL },
    { "taunt_7", "keyMultiTaunt7", 0x44, "Taunt 7", NULL },
    { "end_game", "keyEndGame", 0x01, "End game", NULL },
    { "look_left", "keyViewLeft", 0x52, "Look left", NULL },
    { "look_right", "keyViewRight", 0x53, "Look right", NULL },
    { "look_ahead", "keyViewForward", 0x4A, "Look ahead", NULL },
    { "look_back", "keyViewBack", 0x4E, "Look back", NULL },
    { "labels", "keyCockpitLabel", 0x35, "Names of the gauges", "Shows what each gauge is, for a while." },
};

/* All but the end of the game, which is a menu's. */
const OhbControlGroup ohb_control_groups[OHB_CONTROL_GROUPS] = {
    { "Flying", { OHB_LEFT, OHB_RIGHT, OHB_NOSE_DOWN, OHB_NOSE_UP, OHB_ROLL_LEFT, OHB_ROLL_RIGHT, OHB_FASTER, OHB_SLOWER,
                  OHB_AFTERBURNER, OHB_CLOAK, OHB_HEADLIGHT, -1 } },
    { "Fighting", { OHB_FIRE, OHB_NEXT_WEAPON, OHB_PREVIOUS_WEAPON, OHB_MISSILE_TARGET, OHB_TO_WEAPONS, OHB_TO_SHIELDS, -1 } },
    { "Finding the way", { OHB_NEXT_OBJECTIVE, OHB_NAV_COMPUTER, OHB_MAP, OHB_MAP_CLOSER, OHB_MAP_FARTHER, OHB_DROP_BEACON, -1 } },
    { "Seeing", { OHB_CHANGE_VIEW, OHB_INSTRUMENTS, OHB_CROSSHAIR, OHB_LABELS, OHB_LOOK_AHEAD, OHB_LOOK_LEFT, OHB_LOOK_RIGHT,
                  OHB_LOOK_BACK, -1 } },
    { "One weapon", { OHB_VALKYRIE, OHB_DISPERSION, OHB_SERVO_KINETIC, OHB_RAPID_FIRE, OHB_SLEDGEHAMMER, OHB_SCORCHER,
                      OHB_VIPER, OHB_LEGION, OHB_INDEPENDENCE, OHB_HELLION, OHB_MINE, -1 } },
    { "Multiplayer", { OHB_TALK, OHB_TAUNT_1, 39, 40, 41, 42, 43, OHB_TAUNT_7, -1 } },
};

int ohb_control_named(const char *name) {
    for (int i = 0; i < OHB_CONTROLS; i++) if (!strcmp(ohb_controls[i].name, name)) return i;
    return -1;
}
