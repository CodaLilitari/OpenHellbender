/*
 * pad_linux.c - SDL2 GameController + --fake-pad parity with src/runtime/pad.c.
 *
 * Feeds WINMM joyGetNumDevs / joyGetDevCapsA / joyGetPos via win32hle's
 * hle_joy_set_provider() callback and injects synthetic roll / nav / menu keys
 * via hle_input_key():
 *
 *   left stick   pitch and yaw        (JOYINFO X/Y, 0..65535, center 32767)
 *   A, RT        fire                 (JOY_BUTTON1, buttonFire=1)
 *   B            next weapon          (JOY_BUTTON2, buttonWeapon=2)
 *   LB / RB      throttle down / up   (JOY_BUTTON3=4, JOY_BUTTON4=8)
 *   right stick  roll left / right    (VK_HOME scan 71 / VK_PRIOR scan 73)
 *   Y            Enter                (VK_RETURN, Begin Mission / briefings)
 *   Start        Esc                  (VK_ESCAPE, menu / cancel)
 *
 * CLI parity:
 *   --no-pad
 *   --fake-pad S MS BUTTONS LX LY RX RY LT RT
 *     (BUTTONS in XInput bitmask format matching present.h / src/runtime/pad.c)
 */
#define _GNU_SOURCE
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>

#include "win32hle.h"

/* XInput button bits (exact parity with pcrecomp/runtime/present/present.h) */
enum {
    HB_PAD_UP     = 0x0001u,
    HB_PAD_DOWN   = 0x0002u,
    HB_PAD_LEFT   = 0x0004u,
    HB_PAD_RIGHT  = 0x0008u,
    HB_PAD_START  = 0x0010u,
    HB_PAD_BACK   = 0x0020u,
    HB_PAD_LSTICK = 0x0040u,
    HB_PAD_RSTICK = 0x0080u,
    HB_PAD_LB     = 0x0100u,
    HB_PAD_RB     = 0x0200u,
    HB_PAD_A      = 0x1000u,
    HB_PAD_B      = 0x2000u,
    HB_PAD_X      = 0x4000u,
    HB_PAD_Y      = 0x8000u
};

#define JOY_BTN1 0x0001u
#define JOY_BTN2 0x0002u
#define JOY_BTN3 0x0004u
#define JOY_BTN4 0x0008u

#define VK_RETURN_HLE 0x0Du
#define VK_ESCAPE_HLE 0x1Bu
#define VK_PRIOR_HLE  0x21u
#define VK_HOME_HLE   0x24u

typedef struct {
    float    lx, ly, rx, ry, lt, rt;
    uint32_t buttons;
} hb_pad_state_t;

static struct {
    uint32_t       at, ms;
    hb_pad_state_t p;
} g_script[64];
static int                g_nscript;
static int                g_pad_on = 1;
static int                g_pad_cli_disabled;
static int                g_headless;
static uint32_t           g_t0;
static SDL_GameController *g_gc;
static int                g_sdl_tried;
static int                g_was_key[4];

int pad_linux_arg(int argc, char **argv, int *i) {
    if (!strcmp(argv[*i], "--no-pad")) {
        g_pad_on = 0;
        g_pad_cli_disabled = 1;
        return 1;
    }
    if (strcmp(argv[*i], "--fake-pad") || *i + 9 >= argc || g_nscript >= 64) return 0;
    char **a = argv + *i + 1;
    hb_pad_state_t *p = &g_script[g_nscript].p;
    g_script[g_nscript].at = (uint32_t)(atof(a[0]) * 1000.0);
    g_script[g_nscript].ms = (uint32_t)strtoul(a[1], NULL, 0);
    p->buttons = (uint32_t)strtoul(a[2], NULL, 0);
    p->lx = (float)atof(a[3]);
    p->ly = (float)atof(a[4]);
    p->rx = (float)atof(a[5]);
    p->ry = (float)atof(a[6]);
    p->lt = (float)atof(a[7]);
    p->rt = (float)atof(a[8]);
    g_nscript++;
    *i += 9;
    return 1;
}

int pad_linux_cli_disabled(void) { return g_pad_cli_disabled; }
int pad_linux_enabled(void)      { return g_pad_on; }

void pad_linux_set_enabled(int on) {
    g_pad_on = on != 0;
    if (!g_pad_on) {
        /* Release any synthetic keys currently held so none stick. */
        static const uint32_t vk[4]   = { VK_HOME_HLE, VK_PRIOR_HLE, VK_RETURN_HLE, VK_ESCAPE_HLE };
        static const uint32_t scan[4] = { 0x47u, 0x49u, 0x1Cu, 0x01u };
        for (int k = 0; k < 4; k++) {
            if (g_was_key[k]) {
                hle_input_key(0, vk[k], scan[k]);
                g_was_key[k] = 0;
            }
        }
    }
}

static int pad_ensure_sdl(void) {
    if (g_headless || !g_pad_on) return 0;
    if (!g_sdl_tried) {
        g_sdl_tried = 1;
        if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
            fprintf(stderr, "[pad] SDL_INIT_GAMECONTROLLER failed: %s\n", SDL_GetError());
            return 0;
        }
    }
    SDL_GameControllerUpdate();
    if (g_gc && !SDL_GameControllerGetAttached(g_gc)) {
        fprintf(stderr, "[pad] controller disconnected\n");
        SDL_GameControllerClose(g_gc);
        g_gc = NULL;
    }
    if (!g_gc) {
        int n = SDL_NumJoysticks();
        for (int i = 0; i < n; i++) {
            if (SDL_IsGameController(i)) {
                g_gc = SDL_GameControllerOpen(i);
                if (g_gc) {
                    const char *name = SDL_GameControllerName(g_gc);
                    fprintf(stderr, "[pad] controller connected: %s\n", name ? name : "SDL GameController");
                    break;
                }
            }
        }
    }
    return g_gc != NULL;
}

static float apply_deadzone(float v, float dz) {
    if (fabsf(v) < dz) return 0.0f;
    float sign = v < 0.0f ? -1.0f : 1.0f;
    float mag = (fabsf(v) - dz) / (1.0f - dz);
    if (mag > 1.0f) mag = 1.0f;
    return sign * mag;
}

/* Read current pad state. Returns 1 if a pad (scripted or hardware) is active. */
static int pad_read(hb_pad_state_t *out) {
    memset(out, 0, sizeof *out);
    if (!g_pad_on) return 0;
    if (g_nscript > 0) {
        uint32_t t = hle_ticks_ms() - g_t0;
        for (int i = 0; i < g_nscript; i++) {
            if (t >= g_script[i].at && t < g_script[i].at + g_script[i].ms) {
                *out = g_script[i].p;
                break;
            }
        }
        return 1;
    }
    if (!pad_ensure_sdl()) return 0;
    SDL_Window *win = hle_screen_sdl_window();
    if (win && !(SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS))
        return 1; /* present, but neutral while unfocused */

    out->lx = apply_deadzone(SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f, 0.16f);
    out->ly = apply_deadzone(SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f, 0.16f);
    out->rx = apply_deadzone(SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_RIGHTX) / 32767.0f, 0.16f);
    out->ry = apply_deadzone(SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_RIGHTY) / 32767.0f, 0.16f);
    out->lt = SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_TRIGGERLEFT) / 32767.0f;
    out->rt = SDL_GameControllerGetAxis(g_gc, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) / 32767.0f;
    if (out->lt < 0.0f) out->lt = 0.0f;
    if (out->rt < 0.0f) out->rt = 0.0f;

    static const struct { SDL_GameControllerButton b; uint32_t bit; } map[] = {
        { SDL_CONTROLLER_BUTTON_DPAD_UP,       HB_PAD_UP },
        { SDL_CONTROLLER_BUTTON_DPAD_DOWN,     HB_PAD_DOWN },
        { SDL_CONTROLLER_BUTTON_DPAD_LEFT,     HB_PAD_LEFT },
        { SDL_CONTROLLER_BUTTON_DPAD_RIGHT,    HB_PAD_RIGHT },
        { SDL_CONTROLLER_BUTTON_START,         HB_PAD_START },
        { SDL_CONTROLLER_BUTTON_BACK,          HB_PAD_BACK },
        { SDL_CONTROLLER_BUTTON_LEFTSTICK,     HB_PAD_LSTICK },
        { SDL_CONTROLLER_BUTTON_RIGHTSTICK,    HB_PAD_RSTICK },
        { SDL_CONTROLLER_BUTTON_LEFTSHOULDER,  HB_PAD_LB },
        { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, HB_PAD_RB },
        { SDL_CONTROLLER_BUTTON_A,             HB_PAD_A },
        { SDL_CONTROLLER_BUTTON_B,             HB_PAD_B },
        { SDL_CONTROLLER_BUTTON_X,             HB_PAD_X },
        { SDL_CONTROLLER_BUTTON_Y,             HB_PAD_Y },
    };
    for (unsigned k = 0; k < sizeof map / sizeof *map; k++)
        if (SDL_GameControllerGetButton(g_gc, map[k].b)) out->buttons |= map[k].bit;
    return 1;
}

static uint32_t axis_u16(float v) {
    if (v < -1.0f) v = -1.0f;
    if (v >  1.0f) v =  1.0f;
    int r = 32767 + (int)(v * 32767.0f);
    return (uint32_t)(r < 0 ? 0 : r > 65535 ? 65535 : r);
}

int pad_linux_active(void) {
    if (!g_pad_on) return 0;
    if (g_nscript > 0) return 1;
    return pad_ensure_sdl();
}

static int joy_present_cb(int id) {
    return id == 0 && pad_linux_active();
}

static int joy_poll_cb(int id, hle_joy_state_t *out) {
    if (id != 0 || !out) return 0;
    hb_pad_state_t p;
    if (!pad_read(&p)) return 0;
    out->x = axis_u16(p.lx);
    out->y = axis_u16(p.ly);
    out->z = 32767u;
    out->r = 32767u;
    out->u = 32767u;
    out->v = 32767u;
    out->pov = 0xFFFFu;
    out->buttons = 0;
    if ((p.buttons & HB_PAD_A) || p.rt > 0.5f) out->buttons |= JOY_BTN1;
    if (p.buttons & HB_PAD_B)                  out->buttons |= JOY_BTN2;
    if (p.buttons & HB_PAD_LB)                 out->buttons |= JOY_BTN3;   /* buttonThrottleDown=4 */
    if (p.buttons & HB_PAD_RB)                 out->buttons |= JOY_BTN4;   /* buttonThrottleUp=8 */
    return 1;
}

void pad_linux_init(uint32_t t0, int headless) {
    g_t0 = t0;
    g_headless = headless;
    if (!g_headless && g_pad_on && g_nscript == 0)
        pad_ensure_sdl();
    hle_joy_set_provider(joy_present_cb, joy_poll_cb);
    if (g_nscript > 0)
        fprintf(stderr, "[pad] scripted --fake-pad active (%d segment(s))\n", g_nscript);
}

void pad_linux_poll(void) {
    static const uint32_t vk[4]   = { VK_HOME_HLE, VK_PRIOR_HLE, VK_RETURN_HLE, VK_ESCAPE_HLE };
    static const uint32_t scan[4] = { 0x47u, 0x49u, 0x1Cu, 0x01u };
    hb_pad_state_t p;
    int now[4] = { 0, 0, 0, 0 };
    if (pad_read(&p)) {
        now[0] = p.rx < -0.5f;
        now[1] = p.rx >  0.5f;
        now[2] = !!(p.buttons & HB_PAD_Y);
        now[3] = !!(p.buttons & HB_PAD_START);
    }
    for (int k = 0; k < 4; k++) {
        if (now[k] != g_was_key[k]) {
            hle_input_key(now[k], vk[k], scan[k]);
            g_was_key[k] = now[k];
        }
    }
}

void pad_linux_shutdown(void) {
    if (g_gc) {
        SDL_GameControllerClose(g_gc);
        g_gc = NULL;
    }
}
