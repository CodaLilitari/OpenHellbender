/* input.c - see input.h */
#include "input.h"

#include <math.h>
#include <string.h>

int ohb_scan_code(SDL_Scancode k) {
    /* The keys in the order of SDL's own list, which is USB's. */
    static const uint8_t letters[] = { 0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10,
                                       0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C };                       /* A to Z */
    static const uint8_t row[] = { 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x1C, 0x01, 0x0E, 0x0F, 0x39, 0x0C, 0x0D,
                                   0x1A, 0x1B, 0x2B, 0x2B, 0x27, 0x28, 0x29, 0x33, 0x34, 0x35, 0x3A,                 /* 1 to Caps Lock */
                                   0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x44, 0x57, 0x58 };         /* F1 to F12 */
    static const uint8_t cursor[] = { 0x52, 0x47, 0x49, 0x53, 0x4F, 0x51, 0x4D, 0x4B, 0x50, 0x48, 0x45,              /* Insert to Num Lock */
                                      0x35, 0x37, 0x4A, 0x4E, 0x1C, 0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48, 0x49, 0x52, 0x53 };
    static const uint8_t shifts[] = { 0x1D, 0x2A, 0x38, 0x5B, 0x1D, 0x36, 0x38, 0x5C };
    if (k >= SDL_SCANCODE_A && k <= SDL_SCANCODE_Z) return letters[k - SDL_SCANCODE_A];
    if (k >= SDL_SCANCODE_1 && k <= SDL_SCANCODE_F12) return row[k - SDL_SCANCODE_1];
    if (k >= SDL_SCANCODE_INSERT && k <= SDL_SCANCODE_KP_PERIOD) return cursor[k - SDL_SCANCODE_INSERT];
    if (k >= SDL_SCANCODE_LCTRL && k <= SDL_SCANCODE_RGUI) return shifts[k - SDL_SCANCODE_LCTRL];
    return 0;
}

void ohb_input_begin(OhbInput *in, SDL_Window *window) {
    memset(in, 0, sizeof *in);
    in->window = window, in->mouse = OHB_MOUSE_TOWARD, in->mouse_speed = 100, in->level = 1;
    for (int i = 0; i < OHB_CONTROLS; i++) in->key[i] = ohb_controls[i].key;
}
void ohb_input_end(OhbInput *in) {
    ohb_input_fly(in, 0);
    if (in->pad) SDL_CloseGamepad(in->pad);
    in->pad = NULL;
}

/* All buttons, including Start and movie skip, belong to the pad that steers.
 * A second pad already plugged in gets no new ADDED event on removal. */
int ohb_input_event(OhbInput *in, const SDL_Event *e) {
    if ((e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e->type == SDL_EVENT_GAMEPAD_BUTTON_UP) &&
        (!in->pad || e->gbutton.which != SDL_GetGamepadID(in->pad))) return 0;
    if (e->type == SDL_EVENT_GAMEPAD_ADDED && !in->pad) in->pad = SDL_OpenGamepad(e->gdevice.which);
    else if (e->type == SDL_EVENT_GAMEPAD_REMOVED && in->pad && SDL_GetGamepadID(in->pad) == e->gdevice.which) {
        SDL_CloseGamepad(in->pad);
        in->pad = NULL, in->pad_tapped = 0;
        SDL_JoystickID *pads = SDL_GetGamepads(NULL);
        for (int i = 0; pads && pads[i] && !in->pad; i++)
            if (pads[i] != e->gdevice.which) in->pad = SDL_OpenGamepad(pads[i]);
        SDL_free(pads);
    } else if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) in->tapped[ohb_scan_code(e->key.scancode) & 127] = 1;
    else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN) in->mouse_tapped |= 1u << (e->button.button & 31);
    else if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) in->pad_tapped |= 1u << (e->gbutton.button & 31);
    else if (e->type == SDL_EVENT_MOUSE_MOTION) in->moved_x += e->motion.xrel, in->moved_y += e->motion.yrel;
    else if (e->type == SDL_EVENT_MOUSE_WHEEL && in->flying) {
        const float notch = 0.15f * e->wheel.y;          /* the throttle's key, a while a notch */
        in->wheel = in->wheel * notch < 0 ? notch : SDL_clamp(in->wheel + notch, -0.6f, 0.6f);
    }
    return 1;
}

void ohb_input_fly(OhbInput *in, int on) {
    on = on && in->mouse != OHB_MOUSE_OFF;
    if (on != in->flying && in->window) SDL_SetWindowRelativeMouseMode(in->window, on);
    in->flying = on;
    in->mx = in->my = in->moved_x = in->moved_y = in->wheel = 0;
    in->was = ~(uint64_t)0;                              /* what is held already was not meant for the ship */
    memset(in->tapped, 0, sizeof in->tapped);
    SDL_zeroa(in->way);
    in->mouse_tapped = in->pad_tapped = 0, in->pressed = 0;
}

/* A stick from the middle: nothing up to dead, the whole at full, slower near the middle. */
static float shaped(float x, float y, float dead, float full, float *out_y) {
    const float far = sqrtf(x * x + y * y), way = far <= dead ? 0 : SDL_min((far - dead) / (full - dead), 1.0f);
    const float s = far > 0 ? way * (0.4f + 0.6f * way) / far : 0;
    *out_y = y * s;
    return x * s;
}

void ohb_input_mouse(OhbInput *in, int h, int32_t seconds, int center, float *x, float *y) {
    const float tall = (float)SDL_max(h, 120), speed = 100.0f / (float)SDL_max(in->mouse_speed, 10), dt = (float)seconds / 65536.0f;
    if (in->mouse == OHB_MOUSE_TOWARD) {             /* mx and my are the pointer, from the crosshair */
        const float full = SDL_max(tall * 0.30f * speed, tall * 0.08f);
        if (center) in->mx = in->my = 0;
        in->mx += in->moved_x, in->my += in->moved_y;
        const float far = sqrtf(in->mx * in->mx + in->my * in->my);
        if (far > full) in->mx *= full / far, in->my *= full / far;
        float py;
        *x += shaped(in->mx, in->my, tall * 0.04f, full, &py), *y += in->mouse_invert ? -py : py;
    } else {
        const float full = tall * 0.5f * speed, a = 1.0f - expf(-dt / 0.08f);
        in->mx += (in->moved_x / dt / full - in->mx) * a, in->my += (in->moved_y / dt / full - in->my) * a;
        *x += in->mx, *y += in->mouse_invert ? -in->my : in->my;
    }
}

void ohb_input_step(OhbInput *in, int32_t seconds, OhbControls *out) {
    const bool *keys = SDL_GetKeyboardState(NULL);
    uint8_t down[128];
    uint64_t held = 0;
    float x = 0, y = 0;                                  /* right, down as on the screen */
    memset(out, 0, sizeof *out);
    memcpy(down, in->tapped, sizeof down), memset(in->tapped, 0, sizeof in->tapped);
    for (int k = 0; k < SDL_SCANCODE_COUNT; k++) if (keys[k]) down[ohb_scan_code((SDL_Scancode)k) & 127] = 1;
    down[0] = 0;
    for (int i = 0; i < OHB_CONTROLS; i++) if (down[in->key[i] & 127]) held |= (uint64_t)1 << i;

    if (in->pad) {
        #define AXIS(a) ((float)SDL_GetGamepadAxis(in->pad, SDL_GAMEPAD_AXIS_##a) / 32767.0f)
        #define BUTTON(b, control) if (SDL_GetGamepadButton(in->pad, SDL_GAMEPAD_BUTTON_##b) || in->pad_tapped >> SDL_GAMEPAD_BUTTON_##b & 1) held |= (uint64_t)1 << (control)
        float py;
        x += shaped(AXIS(LEFTX), AXIS(LEFTY), 0.16f, 1.0f, &py), y += in->pad_invert ? py : -py;   /* back is nose up */
        const float roll = AXIS(RIGHTX);
        if (roll < -0.5f) held |= (uint64_t)1 << OHB_ROLL_LEFT;
        if (roll > 0.5f) held |= (uint64_t)1 << OHB_ROLL_RIGHT;
        if (AXIS(LEFT_TRIGGER) > 0.4f) held |= (uint64_t)1 << OHB_AFTERBURNER;
        if (AXIS(RIGHT_TRIGGER) > 0.4f) held |= (uint64_t)1 << OHB_FIRE;
        BUTTON(SOUTH, OHB_FIRE); BUTTON(EAST, OHB_NEXT_WEAPON); BUTTON(WEST, OHB_MISSILE_TARGET); BUTTON(NORTH, OHB_CLOAK);
        BUTTON(LEFT_SHOULDER, OHB_SLOWER); BUTTON(RIGHT_SHOULDER, OHB_FASTER);
        BUTTON(LEFT_STICK, OHB_HEADLIGHT); BUTTON(RIGHT_STICK, OHB_LOOK_BACK);
        BUTTON(DPAD_UP, OHB_CHANGE_VIEW); BUTTON(DPAD_DOWN, OHB_NEXT_OBJECTIVE); BUTTON(BACK, OHB_MAP);
    }
    if (in->flying) {
        int w = 640, h = 480;
        SDL_GetWindowSize(in->window, &w, &h);
        const float dt = (float)seconds / 65536.0f;
        const SDL_MouseButtonFlags b = SDL_GetMouseState(NULL, NULL);
        ohb_input_mouse(in, h, seconds, (b & SDL_BUTTON_MMASK) != 0, &x, &y);
        if (b & SDL_BUTTON_LMASK || in->mouse_tapped >> SDL_BUTTON_LEFT & 1) held |= (uint64_t)1 << OHB_FIRE;
        if (b & SDL_BUTTON_RMASK || in->mouse_tapped >> SDL_BUTTON_RIGHT & 1) held |= (uint64_t)1 << OHB_NEXT_WEAPON;
        if (in->wheel != 0) {
            held |= (uint64_t)1 << (in->wheel > 0 ? OHB_FASTER : OHB_SLOWER);
            in->wheel = fabsf(in->wheel) <= dt ? 0 : in->wheel - (in->wheel > 0 ? dt : -dt);
        }
    }
    in->moved_x = in->moved_y = 0, in->mouse_tapped = in->pad_tapped = 0;
    static const uint8_t turns[OHB_TURN_KEYS] = { OHB_LEFT, OHB_RIGHT, OHB_NOSE_DOWN, OHB_NOSE_UP, OHB_ROLL_LEFT, OHB_ROLL_RIGHT };
    for (int i = 0; i < OHB_TURN_KEYS; i++)
        in->way[i] = ohb_key_way(in->way[i], (int)(held >> turns[i] & 1), seconds), out->held[i] = in->way[i];
    out->turn = (int32_t)(SDL_clamp(x, -1.0f, 1.0f) * OHB_FULL), out->nose_up = (int32_t)(SDL_clamp(y, -1.0f, 1.0f) * -OHB_FULL);
    out->faster = (int)(held >> OHB_FASTER & 1), out->slower = (int)(held >> OHB_SLOWER & 1);
    out->boost = held >> OHB_AFTERBURNER & 1 ? 3 : 1, out->level = in->level;
    in->pressed |= held & ~in->was, in->was = held;
}
int ohb_input_pressed(OhbInput *in, int control) {
    const uint64_t bit = (uint64_t)1 << control;
    const int was = (in->pressed & bit) != 0;
    in->pressed &= ~bit;
    return was;
}
int ohb_input_held(const OhbInput *in, int control) { return (int)(in->was >> control & 1); }
