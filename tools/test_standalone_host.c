/* Exercise the real SDL controller and save paths. No game archives or GPU. */
#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>
#include "hel.h"
#include "input.h"
#include "replace.h"
#include "saves.h"

#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s (%s)\n", __FILE__, __LINE__, #x, SDL_GetError()); return 0; } } while (0)

static void poll_pads(OhbInput *in, SDL_JoystickID a, SDL_JoystickID b) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_GAMEPAD_ADDED || e.type == SDL_EVENT_GAMEPAD_REMOVED) {
            if (e.gdevice.which == a || e.gdevice.which == b) ohb_input_event(in, &e);
        } else if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
            if (e.gbutton.which == a || e.gbutton.which == b) ohb_input_event(in, &e);
        }
    }
}
static int controls(void) {
    OhbInput in;
    OhbControls c;
    const int step = 1092;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    CHECK(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD));
    SDL_Window *w = SDL_CreateWindow("Control checks", 640, 480, SDL_WINDOW_HIDDEN);
    CHECK(w);
    ohb_input_begin(&in, w);
    ohb_input_fly(&in, 1);
    ohb_input_step(&in, step, &c);

    SDL_Event e = { 0 };
    e.key.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = SDL_SCANCODE_L;
    ohb_input_event(&in, &e);
    ohb_input_step(&in, step, &c);
    CHECK(ohb_input_pressed(&in, OHB_HEADLIGHT) && !ohb_input_pressed(&in, OHB_HEADLIGHT));
    e.key.repeat = true;
    ohb_input_event(&in, &e);
    ohb_input_step(&in, step, &c);
    CHECK(!ohb_input_pressed(&in, OHB_HEADLIGHT));

    SDL_zero(e);
    e.motion.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.xrel = 320;
    e.motion.yrel = 0;
    ohb_input_event(&in, &e);
    e.wheel.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.y = 1;
    ohb_input_event(&in, &e);
    ohb_input_step(&in, step, &c);
    CHECK(c.turn == OHB_FULL && c.faster && !c.slower);
    e.wheel.y = -1;
    ohb_input_event(&in, &e);
    ohb_input_step(&in, step, &c);
    CHECK(c.slower && !c.faster);

    SDL_zero(e);
    e.key.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = SDL_SCANCODE_LEFT;
    ohb_input_event(&in, &e);
    ohb_input_step(&in, step, &c);
    CHECK(c.held[OHB_SHIP_LEFT] > 0);
    ohb_input_fly(&in, 0);
    CHECK(!in.way[OHB_SHIP_LEFT]);
    ohb_input_fly(&in, 1);
    ohb_input_step(&in, step, &c);
    CHECK(!c.turn && !c.faster && !c.slower);

    int physical = 0;
    SDL_free(SDL_GetGamepads(&physical));
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.naxes = SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    const SDL_JoystickID a = SDL_AttachVirtualJoystick(&d), b = SDL_AttachVirtualJoystick(&d);
    CHECK(a && b && a != b);
    poll_pads(&in, a, b);
    CHECK(in.pad && SDL_GetGamepadID(in.pad) == a);
    SDL_Joystick *stick = SDL_GetGamepadJoystick(in.pad);
    CHECK(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, 2000));
    poll_pads(&in, a, b);
    ohb_input_step(&in, step, &c);
    CHECK(!c.turn);
    CHECK(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, 0));
    CHECK(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTY, 32767));
    CHECK(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 32767));
    CHECK(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767));
    poll_pads(&in, a, b);
    ohb_input_step(&in, step, &c);
    CHECK(c.nose_up == OHB_FULL && c.boost == 3 && ohb_input_held(&in, OHB_FIRE));
    in.pad_invert = 1;
    ohb_input_step(&in, step, &c);
    CHECK(c.nose_up == -OHB_FULL);
    SDL_Gamepad *other = SDL_OpenGamepad(b);
    CHECK(other && SDL_SetJoystickVirtualButton(SDL_GetGamepadJoystick(other), SDL_GAMEPAD_BUTTON_NORTH, true));
    poll_pads(&in, a, b);
    ohb_input_step(&in, step, &c);
    CHECK(!ohb_input_held(&in, OHB_CLOAK));
    CHECK(SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_EAST, true));
    poll_pads(&in, a, b);
    CHECK(in.pad_tapped);
    CHECK(SDL_DetachVirtualJoystick(a));
    poll_pads(&in, a, b);
    CHECK(!in.pad_tapped);
    if (!physical) {
        CHECK(in.pad && SDL_GetGamepadID(in.pad) == b);
        ohb_input_step(&in, step, &c);
        CHECK(!ohb_input_held(&in, OHB_NEXT_WEAPON) && ohb_input_held(&in, OHB_CLOAK));
        CHECK(SDL_SetJoystickVirtualButton(SDL_GetGamepadJoystick(other), SDL_GAMEPAD_BUTTON_EAST, true));
        poll_pads(&in, a, b);
        CHECK(SDL_SetJoystickVirtualButton(SDL_GetGamepadJoystick(other), SDL_GAMEPAD_BUTTON_EAST, false));
        poll_pads(&in, a, b);
        ohb_input_step(&in, step, &c);
        CHECK(ohb_input_pressed(&in, OHB_NEXT_WEAPON));
    }
    SDL_CloseGamepad(other);
    CHECK(SDL_DetachVirtualJoystick(b));
    poll_pads(&in, a, b);
    if (!physical) CHECK(!in.pad);
    ohb_input_end(&in);
    SDL_DestroyWindow(w);
    return 1;
}

static int damage(const OhbSaves *s, int index) {
    char path[1200];
    SDL_snprintf(path, sizeof path, "%s%s", s->folder, s->save[index].file);
    size_t n = 0;
    Uint8 *data = SDL_LoadFile(path, &n);
    CHECK(data && n > 8);
    data[n - 1] ^= 1;
    CHECK(SDL_SaveFile(path, data, n));
    SDL_free(data);
    return 1;
}

/* A file as the original's saves are, as far as the list goes: a head, and as many bytes. */
static int original(const char *folder, const char *name, Sint32 mission, size_t size) {
    char path[1200];
    Uint8 *b = (Uint8 *)SDL_calloc(1, size);
    CHECK(b);
    SDL_strlcpy((char *)b, "John Doe", 20), SDL_strlcpy((char *)b + 20, "Ice Man", 20), SDL_strlcpy((char *)b + 40, "hellbender", 20), SDL_strlcpy((char *)b + 60, "cyber.vox", 40);
    SDL_memcpy(b + 100, &mission, 4);
    SDL_snprintf(path, sizeof path, "%s%s", folder, name);
    CHECK(SDL_SaveFile(path, b, size));
    SDL_free(b);
    return 1;
}
/* The original's: after ours, and only to be read. */
static int originals(const char *dir, const char *folder) {
    static OhbCampaign campaign;
    static OhbSaves s;
    char game[1100], system[1200], data[1200], path[1300];
    void *bytes;
    size_t n;
    SDL_snprintf(game, sizeof game, "%s/game", dir), SDL_snprintf(system, sizeof system, "%s/system", game), SDL_snprintf(data, sizeof data, "%s/DATA/", game);
    CHECK(SDL_CreateDirectory(system));
    s.campaign = &campaign;
    for (int i = 0; i < OHB_LEVELS; i++) SDL_snprintf(campaign.level[i].level, sizeof campaign.level[i].level, "LEVEL%d", i);
    ohb_saves_data(&s, game);
    CHECK(!s.data[0]);                                   /* it has saved nothing yet */
    CHECK(SDL_CreateDirectory(data) && original(data, "eyrie 1.HEL", 3, OHB_HEL_SIZE) && original(data, "too short.hel", 3, OHB_HEL_SIZE - 1) && original(data, "no mission.hel", 23, OHB_HEL_SIZE));
    CHECK(original(folder, "from a disc.hel", 22, OHB_HEL_SIZE));
    ohb_saves_data(&s, system);                          /* the archives were found in there */
    CHECK(s.data[0]);
    ohb_saves_data(&s, game);
    CHECK(s.data[0]);
    OhbSaved item = { .name = "eyrie 1", .level = "MORBOS", .when = SDL_NS_PER_SECOND };
    ohb_saves_find(&s, folder);
    CHECK(s.saves == 2 && ohb_saves_named(&s, "eyrie 1") < 0);
    CHECK(ohb_saves_write(&s, &item, NULL, NULL, 0) && s.saves == 3 && s.save[0].by == OHB_SAVED_HERE && ohb_saves_named(&s, "eyrie 1") == 0);   /* older than they are, and yet the first */
    const int there = s.save[1].by == OHB_ORIGINAL_THERE ? 1 : 2, here = 3 - there;
    CHECK(s.save[there].by == OHB_ORIGINAL_THERE && !SDL_strcmp(s.save[there].name, "eyrie 1") && !SDL_strcmp(s.save[there].level, "LEVEL3") && !s.save[there].armed);
    CHECK(s.save[here].by == OHB_ORIGINAL_HERE && !SDL_strcmp(s.save[here].name, "from a disc") && !SDL_strcmp(s.save[here].level, "LEVEL22"));
    CHECK(!ohb_saves_forget(&s, there) && !ohb_saves_forget(&s, here) && !ohb_saves_picture(&s, there));
    CHECK(ohb_saves_read(&s, there, &bytes, &n) && n == OHB_HEL_SIZE && !SDL_strcmp((char *)bytes, "John Doe"));
    SDL_free(bytes);
    CHECK(original(data, "eyrie 1.HEL", 4, OHB_HEL_SIZE) && !ohb_saves_read(&s, there, &bytes, &n) && !bytes);   /* another one by now */

    static OhbSaves one;
    one.campaign = &campaign;
    SDL_snprintf(path, sizeof path, "%s%s", data, "eyrie 1.HEL");
    CHECK(ohb_saves_take(&one, path) == 1 && one.saves == 1 && !SDL_strcmp(one.save[0].level, "LEVEL4") && ohb_saves_read(&one, 0, &bytes, &n) && n == OHB_HEL_SIZE);
    SDL_free(bytes);
    SDL_snprintf(path, sizeof path, "%s%s", folder, s.save[0].file);
    CHECK(ohb_saves_take(&one, path) == 1 && !SDL_strcmp(one.save[0].name, "eyrie 1") && one.save[0].by == OHB_SAVED_HERE && ohb_saves_read(&one, 0, &bytes, &n) && !bytes);
    SDL_snprintf(path, sizeof path, "%s%s", data, "too short.hel");
    CHECK(!ohb_saves_take(&one, path) && !one.saves && !ohb_saves_take(&one, "nothing.ohb"));

    CHECK(ohb_saves_forget(&s, 0));
    const char *const made[] = { "DATA/eyrie 1.HEL", "DATA/too short.hel", "DATA/no mission.hel", "DATA", "system", "" };
    for (size_t i = 0; i < SDL_arraysize(made); i++) SDL_snprintf(path, sizeof path, "%s/%s", game, made[i]), SDL_RemovePath(path);
    SDL_snprintf(path, sizeof path, "%s%s", folder, "from a disc.hel");
    CHECK(SDL_RemovePath(path) && !SDL_GetPathInfo(game, NULL));
    return 1;
}

static int saves(void) {
    CHECK(SDL_Init(SDL_INIT_EVENTS));
    char dir[1024], folder[1050], path[1200], renamed[1200];
    SDL_Time now;
    CHECK(SDL_GetCurrentTime(&now));
    CHECK(SDL_snprintf(dir, sizeof dir, "%sohb-test-%" SDL_PRIs64, SDL_GetBasePath(), now) < (int)sizeof dir);
    CHECK(!SDL_GetPathInfo(dir, NULL) && SDL_CreateDirectory(dir));
    SDL_snprintf(folder, sizeof folder, "%s/", dir);
    static OhbSaves s;
    ohb_saves_find(&s, folder);
    CHECK(!s.saves);
    CHECK(originals(dir, folder));
    OhbSaved item = { .name = OHB_AUTOMATIC, .level = "MORBOS", .difficulty = 3, .when = SDL_NS_PER_SECOND };
    void *bytes;
    size_t n;
    CHECK(ohb_saves_write(&s, &item, NULL, NULL, 0));
    CHECK(s.saves == 1 && s.save[0].difficulty == 3);
    CHECK(ohb_saves_read(&s, 0, &bytes, &n) && !bytes && !n);
    CHECK(damage(&s, 0) && !ohb_saves_read(&s, 0, &bytes, &n));
    CHECK(ohb_saves_write(&s, &item, NULL, NULL, 0));
    SDL_strlcpy(item.name, OHB_QUICK, sizeof item.name);
    item.when++;
    const char payload[] = "flight";
    CHECK(ohb_saves_write(&s, &item, NULL, payload, sizeof payload));
    CHECK(ohb_saves_named(&s, OHB_QUICK) == 0 && s.save[0].when == item.when);
    CHECK(ohb_saves_read(&s, 0, &bytes, &n) && n == sizeof payload && !memcmp(bytes, payload, n));
    SDL_free(bytes);
    CHECK(damage(&s, 0) && !ohb_saves_read(&s, 0, &bytes, &n) && !bytes && !n);
    SDL_snprintf(path, sizeof path, "%s%s", folder, s.save[0].file);
    SDL_snprintf(renamed, sizeof renamed, "%smoved.ohb", folder);
    CHECK(SDL_RenamePath(path, renamed));
    ohb_saves_find(&s, folder);
    CHECK(ohb_saves_write(&s, &item, NULL, payload, sizeof payload));
    CHECK(s.saves == 2 && !SDL_GetPathInfo(path, NULL) && !strcmp(s.save[0].file, "moved.ohb"));

    for (int i = 0; i < OHB_RECENT + 6; i++) {
        SDL_snprintf(item.name, sizeof item.name, "Save %02d", i);
        item.when++;
        CHECK(ohb_saves_write(&s, &item, NULL, NULL, 0));
    }
    CHECK(s.saves == OHB_RECENT + 2 && !strcmp(s.save[0].name, item.name));
    CHECK(ohb_saves_named(&s, "Save 00") < 0);
    CHECK(ohb_saves_named(&s, OHB_QUICK) >= 0 && ohb_saves_named(&s, OHB_AUTOMATIC) >= 0);
    SDL_strlcpy(item.name, "Save 00", sizeof item.name);
    CHECK(!ohb_saves_write(&s, &item, NULL, NULL, 0));    /* no silent replacement off the list */

    /* A cancelled or incomplete write leaves the previous file intact. */
    OhbReplacement to;
    CHECK(!ohb_replace_begin(&to, dir));               /* never replace a directory */
    SDL_IOStream *f = ohb_replace_begin(&to, renamed);
    CHECK(f && SDL_WriteU8(f, 1) && !ohb_replace_end(&to, 0));
    CHECK(ohb_saves_read(&s, ohb_saves_named(&s, OHB_QUICK), &bytes, &n) && n == sizeof payload);
    SDL_free(bytes);
    int removed = 0;
    while (s.saves) {
        for (int i = 0; i < s.saves; i++) { CHECK(ohb_saves_forget(&s, i)); removed++; }
        ohb_saves_find(&s, folder);
    }
    CHECK(removed == OHB_RECENT + 8 && SDL_RemovePath(dir));
    return 1;
}

int main(int argc, char **argv) {
    SDL_SetMainReady();
    int ok = 0;
    if (argc == 2 && !strcmp(argv[1], "saves")) ok = saves();
    if (argc == 2 && !strcmp(argv[1], "controls")) ok = controls();
    SDL_Quit();
    return !ok;
}
