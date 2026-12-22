/*
 * Hellbender - the portable host, for Linux and 64-bit Windows.
 *
 * The same lifted C as the 32-bit Windows host (src/recomp/gen), on
 * pcrecomp's runtime/win32hle instead of runtime/native32: every Win32 call
 * the game makes is answered by win32hle (files, the .ini, MFC's windows,
 * drawn Win95 dialogs/controls/menus/PropertySheets, GDI on an SDL3 window,
 * Smacker movies, BIN/CUE Redbook CD audio, WINMM joystick/gamepad,
 * DirectPlay 1.0 TCP/UDP multiplayer, and waveOut), so the game sees the same
 * Win32 on every system, and no Windows or Wine is needed.
 *
 *   build-linux/hellbender --run                 # Quick Configuration dialog
 *   build-linux/hellbender --run --res 1280x960 --scale sharp --fullscreen
 *   build-linux/hellbender --run --headless --start menu --watchdog 60 ...
 */
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <limits.h>
#include <pthread.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <SDL3/SDL.h>

#include "win32hle.h"
#include "pe_loader.h"
#include "host.h"
#include "config.h"
#include "os.h"
#include "pad.h"
#include "replay.h"
#include "agent.h"
#include "d3d_log.h"
#include "d3d_record.h"
#include "widescreen.h"
int ohb_use_lifted(uint32_t va);   /* src/replace/replace.c */
#include "wide_panel.h"
#include "textures.h"
#ifdef RECOMP_TRACE
#include "recomp_trace.h"   /* the build with -DHELLBENDER_TRACE=ON */
#include "profile.h"
#endif

#define IMAGE_BASE   0x00400000u
#define GUEST_EXE    "C:\\HELLBEND.EXE"
#define VGA_PROBE_FN 0x00439EB0u   /* the startup's VGA probe, and the flag it sets */
#define VGA_FLAG     0x0050D740u

#define WM_SIZE       0x0005u
#define WM_PAINT      0x000Fu
#define WM_KEYDOWN    0x0100u
#define WM_SYSKEYDOWN 0x0104u
#define WM_COMMAND    0x0111u
#define WS_VISIBLE    0x10000000u
#define ID_FULLSCR    32787u          /* Hellbender's F4 / View -> Full Screen command */

/* ---- the file dialogs (filedlg.c) ---- */

extern void        filedlg_set_save(const char *name, int explicit_override);
extern void        filedlg_init(int headless);
extern void        hb_GetOpenFileNameA(void);
extern void        hb_GetSaveFileNameA(void);

/* ---- host state ---------------------------------------------------------- */

int g_headless;
/* --direct3d: the game's Direct3D renderer (DirectX 2 and 3, in pcrecomp's d3d.c)
 * in place of its software one. */
static int g_direct3d;
/* --hires WxH: the Direct3D batches drawn at that size (the window's size,
 * for a window made to match), the CPU's 2D laid over them. */
static int g_hires_w, g_hires_h;
/* Where it is drawn: --gpu, --no-gpu, else [display] gpu (never headless, so
 * that replays are the software's). g_card: there is a graphics card for it,
 * and the window's renderer is on it; g_card_on: it draws. */
static int g_gpu = -1, g_card, g_card_on;
static int g_antialias;               /* --antialias N, else [display] antialias */
static const char *g_textures;        /* --textures NAME, else [display] textures */
/* --hires window, and the settings': the picture is as large as the window's,
 * or [display] lines high, and in the wide view as wide as the window is. */
static int g_follow;
/* --wide: Hor+ widescreen with --direct3d (wider view, identical vertical FOV,
 * centred 640-wide cockpit with plain metallic side panels). */
static int g_wide, g_wide_active;
static int g_view_given;              /* one of these, or --software: the saved view is not asked */
static unsigned g_watchdog_s;
static int g_w = 640, g_h = 480;
static uint32_t *g_screen;
static hb_config_t g_cfg_saved, g_cfg;
static int g_menu_bar_shown = -1;
static int g_smack_active;
static int g_cdda_on;
static char g_cue_path[PATH_MAX];
static char g_mp_host[128];
static char g_mp_bind[128];
static uint16_t g_mp_port;
static int g_mp_configured;

static recomp_func_t hle_fn(const win32hle_shim *t, const char *name) {
    for (; t->name; t++) if (!strcmp(t->name, name)) return t->fn;
    return NULL;
}

/* win32hle's own answers, under ours. */
static recomp_func_t g_hle_ini, g_hle_ini_int, g_hle_create, g_hle_show, g_hle_move, g_hle_setpos, g_hle_clientrect,
                     g_hle_invalidate, g_hle_redraw, g_hle_dialog, g_hle_dialog_indirect, g_hle_bitblt, g_hle_stretchblt,
                     g_hle_stretchdib, g_hle_setmenu, g_hle_getmenu, g_hle_dispatch, g_hle_sendmsg,
                     g_hle_translate_accel, g_hle_smack_open, g_hle_smack_close;
static volatile uint32_t g_wnd;    /* the game's frame */
static volatile uint32_t g_view;   /* MFC's view, where it draws */

/* A shim of win32hle's, called from one of ours with arguments of our own. */
static uint32_t call_shim(recomp_func_t fn, int n, const uint32_t *a) {
    g_esp -= 4u + 4u * (uint32_t)n;
    MEM32(g_esp) = 0;
    for (int i = 0; i < n; i++) MEM32(g_esp + 4u + 4u * (uint32_t)i) = a[i];
    fn();                                             /* pops them (stdcall) */
    return g_eax;
}

/* Menu bar visibility: shown only when windowed, no Smacker movie is playing,
 * and the main frame is visible (WS_VISIBLE) with a menu attached. Suppresses
 * the bar behind Quick Configuration (while g_wnd is hidden) and during FMVs. */
static void update_menu_bar_visibility(void) {
    int fs = 0;
    hle_screen_settings(NULL, &fs);
    int vis = g_wnd && (hle_window_style(g_wnd) & WS_VISIBLE);
    uint32_t menu = 0;
    if (vis && g_hle_getmenu) {
        uint32_t a[1] = { g_wnd };
        uint32_t saved_eax = g_eax;
        menu = call_shim(g_hle_getmenu, 1, a);
        g_eax = saved_eax;
    }
    int show = (!fs && !g_smack_active && vis && menu != 0) ? 1 : 0;
    if (show != g_menu_bar_shown) {
        g_menu_bar_shown = show;
        hle_ui_paint_menu_bar_visible(show);
    }
}

/* ---- what the game needs answered its own way ---------------------------- */

static void hb_GetVersion(void) { RET(0xC3B60004u, 0); }   /* Windows 95, as host.c */

/* Message boxes are drawn (user32.c). Where nobody would see one, headless,
 * it goes to the log and is answered the safe way: Cancel, No, Abort. */
static recomp_func_t g_hle_messagebox;
static void hb_MessageBoxA(void) {                          /* (hwnd, text, caption, type) */
    if (!g_headless) { g_hle_messagebox(); return; }
    uint32_t type = A32(3) & 0xFu, r = 1;                   /* IDOK */
    if (type == 1 || type == 5 || type == 3) r = 2;         /* OKCANCEL, RETRYCANCEL, YESNOCANCEL: IDCANCEL */
    else if (type == 4) r = 7;                              /* YESNO: IDNO */
    else if (type == 2) r = 3;                              /* ABORTRETRYIGNORE: IDABORT */
    fprintf(stderr, "[messagebox] %s: %s -> %u\n", ASTR(2) ? ASTR(2) : "", ASTR(1) ? ASTR(1) : "", r);
    RET(r, 4);
}

/* [CD-ROM] names where the game's files are:
 * startupPodName / gamePodName -> C:\SYSTEM\*.POD or C:\*.POD,
 * CDROMPath -> C:\system\Story when <game_dir>/system/Story exists (matching
 * Windows src/runtime/host.c so Smacker movies play), else empty,
 * helpFileName is empty, and the game takes the help file beside the
 * program. It copies the name over MFC's own (0x455AF0), which has room for
 * that path and no more: an .ini from another PC, whose path is longer, wrote
 * over what lay behind it, and the game crashed as it ended. */
static void hb_GetPrivateProfileStringA(void) {             /* (sec, key, def, out, n, file) */
    const char *sec = ASTR(0), *key = A32(1) ? ASTR(1) : NULL, *want = NULL;
    uint32_t out = A32(3), n = A32(4);
    if (key && out && n && !strcasecmp(key, "helpFileName")) { MEM8(out) = 0; RET(0, 6); }
    if (sec && key && out && n && !strcasecmp(sec, "CD-ROM")) {
        if (!strcasecmp(key, "startupPodName")) want = "STARTUP.POD";
        else if (!strcasecmp(key, "gamePodName")) want = "GAME.POD";
        else if (!strcasecmp(key, "CDROMPath")) {
            char h[PATH_MAX];
            if (hle_host_path("C:\\system\\Story", h, sizeof h)) {
                const char *val = "system\\Story";
                snprintf((char *)hle_ptr(out), n, "%s", val);
                fprintf(stderr, "[ini] [CD-ROM] CDROMPath = %s\n", val);
                RET((uint32_t)(strlen(val) < n ? strlen(val) : n - 1), 6);
            }
            MEM8(out) = 0;
            fprintf(stderr, "[ini] [CD-ROM] CDROMPath = (empty: system/Story absent)\n");
            RET(0, 6);
        }
    }
    if (want) {
        static const char *const dirs[] = { "C:\\SYSTEM\\", "C:\\" };
        char g[64], h[PATH_MAX];
        for (int i = 0; i < 2; i++) {
            snprintf(g, sizeof g, "%s%s", dirs[i], want);
            if (!hle_host_path(g, h, sizeof h)) continue;
            snprintf((char *)hle_ptr(out), n, "%s", g);
            fprintf(stderr, "[ini] [CD-ROM] %s = %s\n", key, g);
            RET((uint32_t)(strlen(g) < n ? strlen(g) : n - 1), 6);
        }
    }
    g_hle_ini();
}

/* [Graphics] autoFullScreen is 0 (fullscreen is handled by SDL via F11 / F4).
 * [Help] showQuickHelpFlag is suppressed only in --headless runs so automated
 * flight scripts are not blocked; interactive runs match Windows.
 * [Control] joystickActive is JOYSTICK while the pad or the mouse is the
 * game's stick (pad.c). */
static void hb_GetPrivateProfileIntA(void) {                /* (sec, key, def, file) */
    char sec[48], key[48];
    snprintf(sec, sizeof sec, "%s", A32(0) ? ASTR(0) : "");
    snprintf(key, sizeof key, "%s", A32(1) ? ASTR(1) : "");
    g_hle_ini_int();
    if (!strcasecmp(key, "autoFullScreen")) g_eax = g_direct3d;   /* Direct3D draws only in the game's own full screen */
    if (g_headless && !strcasecmp(key, "showQuickHelpFlag")) g_eax = 0;
    if (g_direct3d && !strcasecmp(key, "useDirect3D")) g_eax = 1;
    if (g_direct3d && !strcasecmp(key, "preferredDisplay")) g_eax = 2;   /* 640 x 480: the game's full screen needs it */
    if (!strcasecmp(key, "joystickActive") && pad_active()) g_eax = JOYSTICK;
    fprintf(stderr, "[ini] [%s] %s = %u\n", sec, key, g_eax);
}

/* The game writes its settings back (system\HELLBEND.INI), and the runtime
 * now changes them in place, as Windows does. A value the host answered in
 * this run (above) is the host's, not the player's, so it is not written:
 * the file keeps the player's own. */
static recomp_func_t g_hle_ini_write;
static int host_answers(const char *sec, const char *key) {
    if (!sec || !key) return 0;
    if (!strcasecmp(sec, "CD-ROM"))
        return !strcasecmp(key, "startupPodName") || !strcasecmp(key, "gamePodName") || !strcasecmp(key, "CDROMPath") ||
               !strcasecmp(key, "helpFileName");
    if (!strcasecmp(key, "autoFullScreen")) return 1;
    if (g_headless && !strcasecmp(key, "showQuickHelpFlag")) return 1;
    if (g_direct3d && (!strcasecmp(key, "useDirect3D") || !strcasecmp(key, "preferredDisplay"))) return 1;
    if (!strcasecmp(key, "joystickActive") && pad_active()) return 1;
    return 0;
}
static void hb_WritePrivateProfileStringA(void) {           /* (sec, key, val, file) */
    if (host_answers(A32(0) ? ASTR(0) : NULL, A32(1) ? ASTR(1) : NULL)) RET(1, 4);
    g_hle_ini_write();
}

/* The game's windows, in the log: the frame (no parent) and MFC's view. */
static void hb_CreateWindowExA(void) {
    uint32_t parent = A32(8), st = A32(3);
    int w = (int)A32(6), h = (int)A32(7);
    g_hle_create();
    const char *cls = g_eax ? hle_window_class(g_eax) : NULL;
    fprintf(stderr, "[window] class %s %dx%d style %08X parent %08X -> %08X\n", cls ? cls : "?", w, h, st, parent, g_eax);
    if (g_eax && !g_wnd && !parent && (!cls || strcmp(cls, "#32770") != 0)) {
        g_wnd = g_eax;
        update_menu_bar_visibility();
    }
    if (g_eax && parent && cls && !strcmp(cls, "AfxFrameOrView40s")) g_view = g_eax;
}

static void hb_SetMenu(void) {                              /* (hwnd, hmenu) */
    uint32_t h = A32(0);
    g_hle_setmenu();
    if (h && h == g_wnd) update_menu_bar_visibility();
}

/* Intercept F4 / View -> Full Screen (WM_COMMAND 32787) before it reaches
 * Hellbender's DirectDraw exclusive fullscreen handler, matching Windows host.c.
 * Under --direct3d the game draws only in that full screen, and leaves it for
 * Resume Game: when it is in its window, the command is the game's, which
 * brings its picture back. */
static int fullscreen_is_ours(void) { return !g_direct3d || MEM32(0x57976Cu) != 0; }   /* the game's own full screen */
static void toggle_fullscreen_cmd(void) {
    int fs = 0;
    hle_screen_settings(NULL, &fs);
    hle_screen_fullscreen(!fs);
    update_menu_bar_visibility();
}

static void hb_TranslateAcceleratorA(void) {                /* (hwnd, haccel, MSG*) */
    uint32_t t = A32(1), mp = A32(2);
    if (t && t != 0x1C000005u && mp) {
        uint32_t m = MEM32(mp + 4), k = MEM32(mp + 8);
        if ((m == WM_KEYDOWN || m == WM_SYSKEYDOWN) && k == 0x73u /* VK_F4 */ &&
            !(hle_input_vk(0x10) & 0x80) && !(hle_input_vk(0x11) & 0x80) && !(hle_input_vk(0x12) & 0x80) && fullscreen_is_ours()) {
            toggle_fullscreen_cmd();
            RET(1, 3);
        }
    }
    g_hle_translate_accel();
}

static void hb_DispatchMessageA(void) {                     /* (const MSG*) */
    uint32_t mp = A32(0);
    if (mp && MEM32(mp + 4) == WM_COMMAND && (MEM32(mp + 8) & 0xFFFFu) == ID_FULLSCR && fullscreen_is_ours()) {
        toggle_fullscreen_cmd();
        RET(0, 1);
    }
    g_hle_dispatch();
}

static void hb_SendMessageA(void) {                         /* (hwnd, msg, wParam, lParam) */
    if (A32(1) == WM_COMMAND && (A32(2) & 0xFFFFu) == ID_FULLSCR && fullscreen_is_ours()) {
        toggle_fullscreen_cmd();
        RET(0, 4);
    }
    g_hle_sendmsg();
}

/* Hidden view paint forwarding (until frame is shown after Quick Configuration). */
static int shown(uint32_t h) {
    for (; h; h = hle_window_parent(h)) if (!(hle_window_style(h) & WS_VISIBLE)) return 0;
    return 1;
}
static void hb_InvalidateRect(void) {                       /* (hwnd, rect, erase) */
    uint32_t h = A32(0);
    g_hle_invalidate();
    if (h && h == g_view && !shown(h)) hle_post_message(h, WM_PAINT, 0, 0);
}
static void hb_RedrawWindow(void) {                         /* (hwnd, rect, rgn, flags) */
    uint32_t h = A32(0), fl = A32(3);
    g_hle_redraw();
    uint32_t r = g_eax;
    if (h && h == g_view && (fl & 1u) && !shown(h)) {
        if (fl & 0x100u) hle_send(h, WM_PAINT, 0, 0);
        else hle_post_message(h, WM_PAINT, 0, 0);
    }
    g_eax = r;
}

static void hb_ret0_2(void) { RET(0, 2); }        /* DragAcceptFiles */
static void hb_ret1_2(void) { RET(1, 2); }        /* SetWindowContextHelpId; SetMapMode, SetStretchBltMode */
static void hb_arg0_1(void) { RET(A32(0), 1); }   /* GetLastActivePopup */
static void hb_ret0_0(void) { RET(0, 0); }        /* CommDlgExtendedError */
static void hb_ret0_1(void) { RET(0, 1); }        /* IsIconic */
static void hb_ret1_1(void) { RET(1, 1); }        /* GetMapMode: MM_TEXT */

/* Dynamic g_w x g_h geometry for the frame and MFC view. */
static void hb_ShowWindow(void) {                     /* (hwnd, cmd) */
    uint32_t h = A32(0), cmd = A32(1);
    const char *cls = h ? hle_window_class(h) : NULL;
    fprintf(stderr, "[show] %08X %u\n", h, cmd);
    if (cmd == 3 && (!cls || strcmp(cls, "#32770") != 0)) {
        uint32_t a[6] = { h, 0, 0, (uint32_t)g_w, (uint32_t)g_h, 1 };
        call_shim(g_hle_move, 6, a);
    }
    g_hle_show();
    if (h && h == g_wnd) {
        uint32_t r = g_eax;
        update_menu_bar_visibility();
        g_eax = r;
    }
}

static void hb_SmackOpen(void) {
    g_hle_smack_open();
    if (g_eax) {
        uint32_t r = g_eax;
        g_smack_active++;
        update_menu_bar_visibility();
        g_eax = r;
    }
}

static void hb_SmackClose(void) {
    uint32_t h = A32(0);
    g_hle_smack_close();
    if (h && g_smack_active > 0) {
        uint32_t r = g_eax;
        g_smack_active--;
        update_menu_bar_visibility();
        g_eax = r;
    }
}

static void hb_MoveWindow(void) {                     /* (hwnd, x, y, w, h, repaint) */
    if (A32(0) && A32(0) == g_wnd) {
        MEM32(g_esp + 8) = 0;
        MEM32(g_esp + 12) = 0;
        MEM32(g_esp + 16) = (uint32_t)g_w;
        MEM32(g_esp + 20) = (uint32_t)g_h;
    }
    g_hle_move();
}

static void hb_SetWindowPos(void) {                   /* (hwnd, after, x, y, cx, cy, flags) */
    if (A32(0) && A32(0) == g_wnd && (A32(6) & 3u) != 3u) {
        MEM32(g_esp + 12) = 0;
        MEM32(g_esp + 16) = 0;
        MEM32(g_esp + 20) = (uint32_t)g_w;
        MEM32(g_esp + 24) = (uint32_t)g_h;
        MEM32(g_esp + 28) = A32(6) & ~3u;
    }
    g_hle_setpos();
}

static void hb_GetClientRect(void) {                  /* (hwnd, &RECT) */
    uint32_t h = A32(0), r = A32(1);
    if (h && h == g_view && r) {
        MEM32(r) = 0;
        MEM32(r + 4) = 0;
        MEM32(r + 8) = (uint32_t)g_w;
        MEM32(r + 12) = (uint32_t)g_h;
        RET(1, 2);
    }
    g_hle_clientrect();
}

/* Match Windows host.c's view_side: MFC's view always hears WM_SIZE = g_w x g_h. */
static uint32_t on_proc_filter(uint32_t hwnd, uint32_t msg, uint32_t wParam, uint32_t lParam) {
    (void)wParam;
    if (hwnd && hwnd == g_view && msg == WM_SIZE)
        return ((uint32_t)(g_h & 0xFFFF) << 16) | (uint32_t)(g_w & 0xFFFF);
    return lParam;
}

/* How it draws: the first blits of each kind and size, in the log. */
static void blitlog(const char *f, uint32_t d, int w, int h, int sw, int sh) {
    static struct { const char *f; int w, h, sw, sh; } seen[32];
    static int n;
    for (int i = 0; i < n; i++)
        if (seen[i].f == f && seen[i].w == w && seen[i].h == h && seen[i].sw == sw && seen[i].sh == sh) return;
    if (n < 32) seen[n].f = f, seen[n].w = w, seen[n].h = h, seen[n].sw = sw, seen[n].sh = sh, n++;
    fprintf(stderr, "[blit] %s to %08X %dx%d from %dx%d\n", f, d, w, h, sw, sh);
}
/* ---- the size Direct3D is drawn at ----
 * lines: how many, or 0 for the window's. */
static void picture_size(int lines, int *w, int *h) {
    int ww = 1280, wh = 720, aw = 4, ah = 3;
    SDL_Window *win = hle_screen_sdl_window();
    if (win) SDL_GetWindowSizeInPixels(win, &ww, &wh);
    if (ww < 64 || wh < 48) ww = 64, wh = 48;            /* minimised */
    if (g_wide_active && ww * 3 > wh * 4) aw = ww, ah = wh;
    if (aw * 3 > ah * 16) aw = 16, ah = 3;               /* as far as the game's projection goes */
    if (!lines) lines = ww * ah < wh * aw ? ww * ah / aw : wh;
    *w = (int)((double)lines * aw / ah + 0.5), *h = lines;
}
static void wide_shape(int w, int h) {                   /* the game's view, for a picture of that shape */
    double wide_w = 480.0 * (double)w / (double)h;
    if (wide_w <= 640.0) wide_w = 640.001;               /* no wings, but still this way of drawing */
    ohb_wide_set(1, wide_w, (640.0 - wide_w) * 0.5, 640.0 - (640.0 - wide_w) * 0.5);
}
/* Between two frames: the picture grows and shrinks with the window. */
static void follow_window(void) {
    if (!g_follow) return;
    int w, h, lines = g_cfg.lines ? g_cfg.lines : g_card_on ? 0 : 720;   /* the processor draws no more than that by itself */
    picture_size(lines, &w, &h);
    if (!g_wide_active && lines == 480) w = h = 0;       /* the game's own picture */
    if (w == g_hires_w && h == g_hires_h) return;
    g_hires_w = w, g_hires_h = h;
    hle_d3d_render_size(w, h);
    if (g_wide_active) wide_shape(w, h);
    if (w) fprintf(stderr, "[hires] the Direct3D batches at %dx%d\n", w, h);
    else fprintf(stderr, "[hires] the game's own picture\n");
}

/* The game's own full screen (DirectDraw, as Direct3D draws): its frames
 * reach the screen by IDirectDrawSurface::Flip, not GDI's blits. The
 * presenter's hook (screen.c) runs first. */
static void (*g_screen_primary_hook)(void);
static int g_primary_log = -1;                              /* OHB_PRIMARY_LOG=1: each change of the primary */
static void on_primary(void) {
    if (g_screen_primary_hook) g_screen_primary_hook();
    int flip = hle_dd_flipping();
    if (g_primary_log < 0) g_primary_log = getenv("OHB_PRIMARY_LOG") != NULL;
    if (g_primary_log) fprintf(stderr, "[primary] %s\n", flip ? "flip" : "changed");
    if (flip) {
        replay_frame();
        d3d_log_frame();
        d3d_record_frame();
        if (g_wide_active) ohb_wide_on_flip();
        follow_window();
        if (g_card) textures_frame();
    }
}

static void hb_BitBlt(void) {
    blitlog("BitBlt", A32(0), (int)A32(3), (int)A32(4), (int)A32(3), (int)A32(4));
    g_hle_bitblt();
    replay_frame();
}
static void hb_StretchBlt(void) {
    blitlog("StretchBlt", A32(0), (int)A32(3), (int)A32(4), (int)A32(8), (int)A32(9));
    g_hle_stretchblt();
    replay_frame();
}
static void hb_StretchDIBits(void) {
    blitlog("StretchDIBits", A32(0), (int)A32(3), (int)A32(4), (int)A32(7), (int)A32(8));
    g_hle_stretchdib();
    replay_frame();
}

/* MFC's dialogs: Quick Configuration (265) defaults to --start dialog (real
 * drawn dialog, matching Windows). Passing --start menu|new|restore|... auto-
 * clicks the requested button for scripted/headless flows. */
#define QUICK_CONFIGURATION 265u
static uint32_t g_start = 0;                          /* dialog by default */
static void hb_CreateDialogIndirectParamA(void) {     /* (hinst, template, parent, proc, lParam) */
    uint32_t t = A32(1), id = hle_dialog_resource_id(t);
    char cap[96] = "";
    if (t) {
        const uint8_t *p = (const uint8_t *)hle_ptr(t);
        p += p[0] == 1 && p[1] == 0 && p[2] == 0xFF && p[3] == 0xFF ? 26 : 18;
        for (int k = 0; k < 2; k++) {
            if (p[0] == 0xFF && p[1] == 0xFF) p += 4;
            else { while (p[0] | p[1]) p += 2; p += 2; }
        }
        for (int i = 0; i < 95 && (p[0] | p[1]); i++, p += 2)
            cap[i] = p[1] || p[0] > 0x7E ? '?' : (char)p[0], cap[i + 1] = 0;
    }
    g_hle_dialog_indirect();
    uint32_t dlg = g_eax;
    fprintf(stderr, "[dialog] %u \"%s\" -> %08X\n", id, cap, dlg);
    hle_ui_paint_invalidate();
    if (id == QUICK_CONFIGURATION && dlg && g_start) {
        fprintf(stderr, "[dialog] Quick Configuration: button %u pressed (--start)\n", g_start);
        hle_post_message(dlg, WM_COMMAND, g_start, hle_dialog_item(dlg, g_start));
    }
    g_eax = dlg;
}
static void hb_DialogBoxParamA(void) {                /* (hinst, name, parent, proc, lParam) */
    uint32_t id = A32(1);
    fprintf(stderr, "[dialog] %u\n", id);
    g_hle_dialog();
    fprintf(stderr, "[dialog] %u -> %d\n", id, (int)g_eax);
    hle_ui_paint_invalidate();
}

/* ---- --wav FILE: waveOut + movie/CDDA stream tap with exact RIFF flush --- */

static recomp_func_t g_hle_waveopen, g_hle_wavewrite;
static pthread_mutex_t g_wav_mx = PTHREAD_MUTEX_INITIALIZER;
static FILE *g_wav;
static uint8_t g_wav_fmt[16];
static int g_wav_fmt_ready;
static uint32_t g_wav_data, g_wav_said, g_wav_out;
static int g_wav_raw_ok;
static volatile int g_in_waveout_write;

static void wav_init_default_fmt_locked(void) {
    if (g_wav_fmt_ready) return;
    /* Hellbender's standard mix format: PCM, 2ch, 11025 Hz, 22050 B/s, align 2, 8-bit */
    uint16_t tag = 1, ch = 2, align = 2, bits = 8;
    uint32_t rate = 11025, avg = 22050;
    memcpy(g_wav_fmt + 0,  &tag,   2);
    memcpy(g_wav_fmt + 2,  &ch,    2);
    memcpy(g_wav_fmt + 4,  &rate,  4);
    memcpy(g_wav_fmt + 8,  &avg,   4);
    memcpy(g_wav_fmt + 12, &align, 2);
    memcpy(g_wav_fmt + 14, &bits,  2);
    g_wav_fmt_ready = 1;
}

static void wav_header_locked(void) {
    uint32_t fsize = 16, riff = 4u + 8u + fsize + 8u + g_wav_data;
    fseek(g_wav, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, g_wav);
    fwrite(&riff, 4, 1, g_wav);
    fwrite("WAVEfmt ", 1, 8, g_wav);
    fwrite(&fsize, 4, 1, g_wav);
    fwrite(g_wav_fmt, 16, 1, g_wav);
    fwrite("data", 1, 4, g_wav);
    fwrite(&g_wav_data, 4, 1, g_wav);
    fseek(g_wav, 0, SEEK_END);
    fflush(g_wav);
}

static void wav_close(void) {
    pthread_mutex_lock(&g_wav_mx);
    if (g_wav) {
        if (g_wav_data > 0) wav_header_locked();
        fflush(g_wav);
        fclose(g_wav);
        g_wav = NULL;
        uint32_t bps = 0;
        memcpy(&bps, g_wav_fmt + 8, 4);
        fprintf(stderr, "[snd] wav closed: %u bytes (%.2f s)\n",
                g_wav_data, bps ? (double)g_wav_data / (double)bps : 0.0);
    }
    pthread_mutex_unlock(&g_wav_mx);
}

/* Capture non-waveOut audio streams (Smacker movies & CDDA) resampled cleanly
 * into the active WAV format so RIFF/data headers and PCM format remain valid. */
static void on_audio_stream_tap(int id, int rate, int channels, const int16_t *pcm, int frames) {
    (void)id;
    if (g_in_waveout_write || !pcm || frames <= 0 || rate <= 0 || channels <= 0) return;
    pthread_mutex_lock(&g_wav_mx);
    if (!g_wav) { pthread_mutex_unlock(&g_wav_mx); return; }
    wav_init_default_fmt_locked();

    uint16_t dst_ch = 2, dst_bits = 8;
    uint32_t dst_rate = 11025, dst_bps = 22050;
    memcpy(&dst_ch,   g_wav_fmt + 2,  2);
    memcpy(&dst_rate, g_wav_fmt + 4,  4);
    memcpy(&dst_bps,  g_wav_fmt + 8,  4);
    memcpy(&dst_bits, g_wav_fmt + 14, 2);
    if (!dst_rate || !dst_ch || (dst_bits != 8 && dst_bits != 16)) {
        pthread_mutex_unlock(&g_wav_mx);
        return;
    }

    int out_frames = (int)(((int64_t)frames * (int64_t)dst_rate + rate / 2) / rate);
    if (out_frames <= 0) { pthread_mutex_unlock(&g_wav_mx); return; }

    if (!g_wav_data) wav_header_locked();
    uint8_t buf[2048];
    uint32_t frame_bytes = (uint32_t)dst_ch * (uint32_t)(dst_bits / 8);
    int pos = 0;
    while (pos < out_frames) {
        int chunk = (int)(sizeof buf / frame_bytes);
        if (chunk > out_frames - pos) chunk = out_frames - pos;
        for (int i = 0; i < chunk; i++) {
            int sf = (int)(((int64_t)(pos + i) * rate) / (int64_t)dst_rate);
            if (sf >= frames) sf = frames - 1;
            int16_t l = pcm[sf * channels];
            int16_t r = pcm[sf * channels + (channels > 1 ? 1 : 0)];
            if (dst_bits == 8) {
                if (dst_ch == 1) {
                    int m = ((int)l + (int)r) / 2;
                    buf[i] = (uint8_t)((m >> 8) + 128);
                } else {
                    buf[i * 2 + 0] = (uint8_t)((l >> 8) + 128);
                    buf[i * 2 + 1] = (uint8_t)((r >> 8) + 128);
                }
            } else {
                if (dst_ch == 1) {
                    int16_t m = (int16_t)(((int)l + (int)r) / 2);
                    memcpy(buf + i * 2, &m, 2);
                } else {
                    memcpy(buf + i * 4 + 0, &l, 2);
                    memcpy(buf + i * 4 + 2, &r, 2);
                }
            }
        }
        uint32_t nbytes = (uint32_t)chunk * frame_bytes;
        fwrite(buf, 1, nbytes, g_wav);
        g_wav_data += nbytes;
        pos += chunk;
    }
    if (dst_bps && g_wav_data - g_wav_said >= dst_bps) {
        wav_header_locked();
        g_wav_said = g_wav_data;
    }
    pthread_mutex_unlock(&g_wav_mx);
}

static void hb_waveOutOpen(void) {                        /* (&hwo, dev, &WAVEFORMATEX, cb, inst, flags) */
    uint32_t ph = A32(0), f = A32(2), cb = A32(3), fl = A32(5);
    g_hle_waveopen();
    uint32_t r = g_eax;
    if (!r && ph) replay_wave_open(MEM32(ph), cb, fl);
    if (f) fprintf(stderr, "[snd] waveOutOpen %u Hz, %u-bit, %u channel(s), flags %X -> %u\n",
                   MEM32(f + 4), MEM16(f + 14), MEM16(f + 2), fl, r);
    if (!r && f && ph && !(fl & 1u)) {
        pthread_mutex_lock(&g_wav_mx);
        g_wav_out = MEM32(ph);
        if (!g_wav_data) {
            memcpy(g_wav_fmt, hle_ptr(f), 16);
            g_wav_fmt_ready = 1;
            g_wav_raw_ok = 1;
        } else {
            g_wav_raw_ok = (memcmp(g_wav_fmt, hle_ptr(f), 16) == 0);
        }
        pthread_mutex_unlock(&g_wav_mx);
    }
    g_eax = r;
}

static void hb_waveOutWrite(void) {                       /* (hwo, &WAVEHDR, size) */
    uint32_t hwo = A32(0), wh = A32(1);
    int raw = 0;
    if (g_wav && hwo == g_wav_out && g_wav_raw_ok && wh && MEM32(wh)) {
        pthread_mutex_lock(&g_wav_mx);
        if (g_wav && g_wav_raw_ok) {
            wav_init_default_fmt_locked();
            if (!g_wav_data) wav_header_locked();
            uint32_t len = MEM32(wh + 4);
            fwrite(hle_ptr(MEM32(wh)), 1, len, g_wav);
            g_wav_data += len;
            raw = 1;
            uint32_t bps = 0;
            memcpy(&bps, g_wav_fmt + 8, 4);
            if (bps && g_wav_data - g_wav_said >= bps) {
                wav_header_locked();
                g_wav_said = g_wav_data;
            }
        }
        pthread_mutex_unlock(&g_wav_mx);
    }
    if (replay_wave_done(hwo, wh)) RET(0, 3);              /* --replay: done at once, nothing plays */
    g_in_waveout_write = raw;
    g_hle_wavewrite();
    g_in_waveout_write = 0;
}

/* Settings, Controls, Calibrate... opens Windows 95's joystick panel, and
 * without one goes back to the keyboard. This stick is always in order. */
static void hb_ShowJoyCPL(void) { RET(0, 1); }

static const win32hle_shim g_shims[] = {
    { "GetVersion", hb_GetVersion }, { "MessageBoxA", hb_MessageBoxA }, { "ShowJoyCPL", hb_ShowJoyCPL },
    { "GetPrivateProfileStringA", hb_GetPrivateProfileStringA }, { "GetPrivateProfileIntA", hb_GetPrivateProfileIntA },
    { "WritePrivateProfileStringA", hb_WritePrivateProfileStringA },
    { "CreateWindowExA", hb_CreateWindowExA }, { "ShowWindow", hb_ShowWindow },
    { "MoveWindow", hb_MoveWindow }, { "SetWindowPos", hb_SetWindowPos }, { "GetClientRect", hb_GetClientRect },
    { "SetMenu", hb_SetMenu }, { "TranslateAcceleratorA", hb_TranslateAcceleratorA },
    { "DispatchMessageA", hb_DispatchMessageA }, { "SendMessageA", hb_SendMessageA },
    { "InvalidateRect", hb_InvalidateRect }, { "RedrawWindow", hb_RedrawWindow },
    { "BitBlt", hb_BitBlt }, { "StretchBlt", hb_StretchBlt }, { "StretchDIBits", hb_StretchDIBits },
    { "CreateDialogIndirectParamA", hb_CreateDialogIndirectParamA }, { "DialogBoxParamA", hb_DialogBoxParamA },
    { "DragAcceptFiles", hb_ret0_2 }, { "SetWindowContextHelpId", hb_ret1_2 },
    { "GetLastActivePopup", hb_arg0_1 }, { "IsIconic", hb_ret0_1 }, { "GetMapMode", hb_ret1_1 },
    { "SetMapMode", hb_ret1_2 }, { "SetStretchBltMode", hb_ret1_2 }, { "CommDlgExtendedError", hb_ret0_0 },
    { "GetOpenFileNameA", hb_GetOpenFileNameA }, { "GetSaveFileNameA", hb_GetSaveFileNameA },
    { "waveOutOpen", hb_waveOutOpen }, { "waveOutWrite", hb_waveOutWrite },
    { "smackw32.dll#22", hb_SmackOpen }, { "SmackOpen", hb_SmackOpen },
    { "smackw32.dll#14", hb_SmackClose }, { "SmackClose", hb_SmackClose },
    { 0, 0 }
};

/* ---- F10 Settings Menu & Presenter Hooks --------------------------------- */

enum {
    F10_SCALE_SHARP = 101,
    F10_SCALE_SMOOTH,
    F10_SCALE_CRT,
    F10_SCALE_NEAREST,
    F10_SCALE_INTEGER,
    F10_BARS_BLUR = 201,
    F10_BARS_BLACK,
    F10_FULLSCREEN = 301,
    F10_RES_640 = 401,
    F10_RES_960,
    F10_RES_1280,
    F10_RES_1600,
    F10_PAD_TOGGLE = 501,
    F10_MOUSE_FLY = 551,
    F10_MOUSE_POINT,
    F10_MOUSE_LOOK,
    F10_MOUSE_INVERT,
    F10_MOUSE_SLOW,
    F10_MOUSE_NORMAL,
    F10_MOUSE_FAST,
    F10_RESUME = 601,
    F10_VIEW_CLASSIC = 701,
    F10_VIEW_DIRECT3D,
    F10_VIEW_WIDE,
    F10_GPU = 751,
    F10_ANTIALIAS = 760,              /* and so many samples */
    F10_TEXTURES = 800,               /* the game's, smooth, and the packs */
    F10_LINES = 10000                 /* and so many lines */
};

static const struct { int id; const char *name; const char *label; } k_f10_scales[] = {
    { F10_SCALE_SHARP,   "sharp",   "Sharp bilinear" },
    { F10_SCALE_SMOOTH,  "smooth",  "Smooth" },
    { F10_SCALE_CRT,     "crt",     "CRT scanlines" },
    { F10_SCALE_NEAREST, "nearest", "Nearest" },
    { F10_SCALE_INTEGER, "integer", "Integer" }
};
static const struct { int id; int w, h; const char *label; } k_f10_res[] = {
    { F10_RES_640,  640,  480,  "640x480 (classic)" },
    { F10_RES_960,  960,  720,  "960x720" },
    { F10_RES_1280, 1280, 960,  "1280x960 (2x)" },
    { F10_RES_1600, 1600, 1200, "1600x1200" }
};

static hle_menu_item_t g_f10_scale[5];
static hle_menu_item_t g_f10_bars[2];
static hle_menu_item_t g_f10_res[4];
static const char *const k_f10_views[] = { "classic", "direct3d", "wide" };
static const struct { int lines; const char *label; } k_f10_lines[] = {
    { 0, "As many lines as the window" }, { 480, "480 lines (the game's own)" }, { 720, "720 lines" },
    { 1080, "1080 lines" }, { 1440, "1440 lines" }, { 2160, "2160 lines" }
};
static const struct { int samples; const char *label; } k_f10_antialias[] = {
    { 1, "Off" }, { 2, "2 samples" }, { 4, "4 samples" }, { 8, "8 samples" }
};
static hle_menu_item_t g_f10_mouse[9];
static hle_menu_item_t g_f10_view[14];
enum { F10_PACKS = 12 };                                 /* as many as the menu lists */
static char g_f10_pack[2 + F10_PACKS][TEXTURES_NAME] = { "game", "smooth" };
static hle_menu_item_t g_f10_textures[3 + F10_PACKS];
static hle_menu_item_t g_f10_antialias[4];
static hle_menu_item_t g_f10_root[9];

static void on_settings_changed(const char *scale, int bars, int fullscreen) {
    if (scale && hb_config_valid_scale(scale) && strcmp(scale, g_cfg.scale)) {
        snprintf(g_cfg.scale, sizeof g_cfg.scale, "%s", scale);
        snprintf(g_cfg_saved.scale, sizeof g_cfg_saved.scale, "%s", scale);
    }
    /* F11/F12 report all fields, including unrelated CLI overrides. */
    if (g_cfg.bars_blur != (bars != 0))
        g_cfg_saved.bars_blur = g_cfg.bars_blur = bars != 0;
    if (g_cfg.fullscreen != (fullscreen != 0))
        g_cfg_saved.fullscreen = g_cfg.fullscreen = fullscreen != 0;
    update_menu_bar_visibility();
    if (!g_headless) hb_config_save(&g_cfg_saved);
}

static void on_f10_chosen(int id) {
    for (unsigned k = 0; k < sizeof k_f10_scales / sizeof *k_f10_scales; k++) {
        if (id == k_f10_scales[k].id) {
            hle_screen_scale(k_f10_scales[k].name);
            snprintf(g_cfg.scale, sizeof g_cfg.scale, "%s", k_f10_scales[k].name);
            snprintf(g_cfg_saved.scale, sizeof g_cfg_saved.scale, "%s", k_f10_scales[k].name);
            hb_config_save(&g_cfg_saved);
            return;
        }
    }
    if (id == F10_BARS_BLUR || id == F10_BARS_BLACK) {
        int blur = (id == F10_BARS_BLUR);
        hle_screen_bars(blur);
        g_cfg.bars_blur = blur;
        g_cfg_saved.bars_blur = blur;
        hb_config_save(&g_cfg_saved);
        return;
    }
    if (id == F10_FULLSCREEN) {
        int fs = 0;
        hle_screen_settings(NULL, &fs);
        hle_screen_fullscreen(!fs);
        return;
    }
    for (unsigned k = 0; k < sizeof k_f10_res / sizeof *k_f10_res; k++) {
        if (id == k_f10_res[k].id) {
            g_cfg_saved.width = k_f10_res[k].w;
            g_cfg_saved.height = k_f10_res[k].h;
            hb_config_save(&g_cfg_saved);
            fprintf(stderr, "[config] resolution set to %dx%d (takes effect on restart)\n",
                    g_cfg_saved.width, g_cfg_saved.height);
            return;
        }
    }
    if (id == F10_PAD_TOGGLE) {
        int on = !pad_enabled();
        pad_set_enabled(on);
        g_cfg.pad_enabled = on;
        g_cfg_saved.pad_enabled = on;
        hb_config_save(&g_cfg_saved);
        return;
    }
    if (id >= F10_VIEW_CLASSIC && id <= F10_VIEW_WIDE) {
        snprintf(g_cfg_saved.view, sizeof g_cfg_saved.view, "%s", k_f10_views[id - F10_VIEW_CLASSIC]);
        hb_config_save(&g_cfg_saved);
        fprintf(stderr, "[config] 3D view: %s (takes effect on restart)\n", g_cfg_saved.view);
        return;
    }
    if (id >= F10_TEXTURES && id < F10_TEXTURES + 2 + F10_PACKS) {
        const char *name = g_f10_pack[id - F10_TEXTURES];
        textures_use(name);
        snprintf(g_cfg.textures, sizeof g_cfg.textures, "%s", name);
        snprintf(g_cfg_saved.textures, sizeof g_cfg_saved.textures, "%s", name);
        g_textures = NULL;
        hb_config_save(&g_cfg_saved);
        return;
    }
    if (id >= F10_LINES || id == F10_GPU || (id > F10_ANTIALIAS && id <= F10_ANTIALIAS + 8)) {   /* at the next frame */
        if (id >= F10_LINES) g_cfg_saved.lines = g_cfg.lines = id - F10_LINES, g_follow = g_direct3d;
        else if (id == F10_GPU) g_cfg_saved.gpu = !g_card_on, g_card_on = !g_card_on;
        else g_cfg_saved.antialias = g_antialias = id - F10_ANTIALIAS;
        if (id < F10_LINES && g_card) hle_d3d_enhanced_gpu(g_card_on ? g_antialias : 0);
        hb_config_save(&g_cfg_saved);
        return;
    }
    if (id >= F10_MOUSE_FLY && id <= F10_MOUSE_FAST) {
        pad_mouse_free();   /* taken again, the new way, at the game's next look at the stick */
        if (id == F10_MOUSE_FLY) g_mouse_on = !g_mouse_on;
        else if (id == F10_MOUSE_INVERT) g_mouse_invert = !g_mouse_invert;
        else if (id <= F10_MOUSE_LOOK) g_mouse_look = id == F10_MOUSE_LOOK;
        else g_mouse_speed = id == F10_MOUSE_SLOW ? 50 : id == F10_MOUSE_FAST ? 200 : 100;
        g_cfg_saved.mouse = g_cfg.mouse = g_mouse_on;
        g_cfg_saved.mouse_look = g_cfg.mouse_look = g_mouse_look;
        g_cfg_saved.mouse_invert = g_cfg.mouse_invert = g_mouse_invert;
        g_cfg_saved.mouse_speed = g_cfg.mouse_speed = g_mouse_speed;
        hb_config_save(&g_cfg_saved);
    }
}

static void open_f10_menu(void) {
    int bars = 1, fs = 0;
    const char *cur_scale = hle_screen_settings(&bars, &fs);
    for (unsigned k = 0; k < 5; k++) {
        g_f10_scale[k] = (hle_menu_item_t){
            k_f10_scales[k].label, NULL, k_f10_scales[k].id,
            cur_scale && !strcmp(cur_scale, k_f10_scales[k].name), NULL, 0
        };
    }
    g_f10_bars[0] = (hle_menu_item_t){ "Blurred", NULL, F10_BARS_BLUR,  bars != 0, NULL, 0 };
    g_f10_bars[1] = (hle_menu_item_t){ "Black",   NULL, F10_BARS_BLACK, bars == 0, NULL, 0 };
    for (unsigned k = 0; k < 4; k++) {
        g_f10_res[k] = (hle_menu_item_t){
            k_f10_res[k].label, NULL, k_f10_res[k].id,
            (g_cfg_saved.width == k_f10_res[k].w && g_cfg_saved.height == k_f10_res[k].h), NULL, 0
        };
    }
    static const char *const views[2][3] = {
        { "Classic, in software", "Direct3D, 4:3", "Direct3D, widescreen" },
        { "Classic, in software (next run)", "Direct3D, 4:3 (next run)", "Direct3D, widescreen (next run)" }
    };
    int running = !g_direct3d ? 0 : g_wide_active ? 2 : 1;
    const char *next = strcmp(g_cfg_saved.view, "auto") ? g_cfg_saved.view : k_f10_views[running];
    for (int k = 0; k < 3; k++)
        g_f10_view[k] = (hle_menu_item_t){ views[k != running][k], NULL, F10_VIEW_CLASSIC + k, !strcmp(next, k_f10_views[k]), NULL, 0 };
    g_f10_view[3] = g_f10_view[10] = (hle_menu_item_t){ NULL, NULL, 0, 0, NULL, 0 };
    for (int k = 0; k < 6; k++)
        g_f10_view[4 + k] = (hle_menu_item_t){ k_f10_lines[k].label, NULL, g_direct3d ? F10_LINES + k_f10_lines[k].lines : 0,
                                               g_cfg_saved.lines == k_f10_lines[k].lines, NULL, 0 };
    for (int k = 0; k < 4; k++)
        g_f10_antialias[k] = (hle_menu_item_t){ k_f10_antialias[k].label, NULL, g_card_on ? F10_ANTIALIAS + k_f10_antialias[k].samples : 0,
                                                g_cfg_saved.antialias == k_f10_antialias[k].samples, NULL, 0 };
    g_f10_view[11] = (hle_menu_item_t){ "Drawn by the graphics card", NULL, g_card ? F10_GPU : 0, g_card_on, NULL, 0 };
    g_f10_view[12] = (hle_menu_item_t){ "Antialiasing", NULL, 0, 0, g_f10_antialias, 4 };
    int packs = textures_packs(g_f10_pack + 2, F10_PACKS), rows = 0;
    for (int k = 0; k < 2 + packs; k++) {
        if (k == 2) g_f10_textures[rows++] = (hle_menu_item_t){ NULL, NULL, 0, 0, NULL, 0 };
        g_f10_textures[rows++] = (hle_menu_item_t){ k == 0 ? "The game's own" : k == 1 ? "Smooth" : g_f10_pack[k], NULL, g_card_on ? F10_TEXTURES + k : 0,
                                                    !strcmp(g_textures ? g_textures : g_cfg.textures, g_f10_pack[k]), NULL, 0 };
    }
    g_f10_view[13] = (hle_menu_item_t){ "Textures", NULL, 0, 0, g_f10_textures, rows };
    /* The game asks for its controls once, as it starts: a mouse turned on after that flies the next run. */
    g_f10_mouse[0] = (hle_menu_item_t){ pad_active() ? "Fly with the mouse" : "Fly with the mouse (next run)",
                                        NULL, F10_MOUSE_FLY, g_mouse_on, NULL, 0 };
    g_f10_mouse[1] = (hle_menu_item_t){ NULL,                      NULL, 0,                0, NULL, 0 };
    g_f10_mouse[2] = (hle_menu_item_t){ "Steer toward the pointer", NULL, F10_MOUSE_POINT,  !g_mouse_look, NULL, 0 };
    g_f10_mouse[3] = (hle_menu_item_t){ "Turn as the mouse moves", NULL, F10_MOUSE_LOOK,   g_mouse_look, NULL, 0 };
    g_f10_mouse[4] = (hle_menu_item_t){ "Mouse up is nose down",   NULL, F10_MOUSE_INVERT, g_mouse_invert, NULL, 0 };
    g_f10_mouse[5] = (hle_menu_item_t){ NULL,                      NULL, 0,                0, NULL, 0 };
    g_f10_mouse[6] = (hle_menu_item_t){ "Speed: slow",             NULL, F10_MOUSE_SLOW,   g_mouse_speed < 100, NULL, 0 };
    g_f10_mouse[7] = (hle_menu_item_t){ "Speed: normal",           NULL, F10_MOUSE_NORMAL, g_mouse_speed == 100, NULL, 0 };
    g_f10_mouse[8] = (hle_menu_item_t){ "Speed: fast",             NULL, F10_MOUSE_FAST,   g_mouse_speed > 100, NULL, 0 };
    g_f10_root[0] = (hle_menu_item_t){ "Scaling",            "F12",      0,              0, g_f10_scale, 5 };
    g_f10_root[1] = (hle_menu_item_t){ "Sidebars",           NULL,       0,              0, g_f10_bars,  2 };
    g_f10_root[2] = (hle_menu_item_t){ "Fullscreen",         "F11 / F4", F10_FULLSCREEN, fs != 0, NULL, 0 };
    g_f10_root[3] = (hle_menu_item_t){ "Resolution (next run)", NULL,    0,              0, g_f10_res,   4 };
    g_f10_root[4] = (hle_menu_item_t){ "3D view",            NULL,       0,              0, g_f10_view, 14 };
    g_f10_root[5] = (hle_menu_item_t){ "Gamepad as joystick", NULL,      F10_PAD_TOGGLE, pad_enabled(), NULL, 0 };
    g_f10_root[6] = (hle_menu_item_t){ "Mouse",              NULL,       0,              0, g_f10_mouse, 9 };
    g_f10_root[7] = (hle_menu_item_t){ NULL,                 NULL,       0,              0, NULL, 0 };
    g_f10_root[8] = (hle_menu_item_t){ "Resume",             "Esc",      F10_RESUME,     0, NULL, 0 };
    hle_screen_menu(g_f10_root, 9, on_f10_chosen);
}

static int on_screen_key(int sdl_scancode, int down) {
    if (sdl_scancode == SDL_SCANCODE_F10) {
        if (down && !hle_screen_menu_open()) open_f10_menu();
        return 1;
    }
    /* All other keys pass to screen.c (F11/F12/Alt+Enter) and user32's
     * hle_input_key (which updates g_keys[] and routes through hle_ui_paint_handle_key). */
    return 0;
}

static int want_cursor(void) {
    if (pad_mouse_taken()) return !g_mouse_look;             /* the cross it steers toward */
    return hle_ui_paint_has_dialog() || hle_cursor_shown();
}
void host_picture_size(int *w, int *h) {                     /* the game's own full screen, else its window */
    const uint8_t *px;
    const uint32_t *pal;
    int pitch, bpp;
    if (!hle_dd_frame(&px, w, h, &pitch, &bpp, &pal, NULL)) *w = g_w, *h = g_h;
}
/* How wide one of those pixels is on the screen, in its heights: more than 1
 * when the widescreen picture is shown in place of the game's 640 x 480. */
float host_pixel_width(void) {
    return g_wide_active ? (float)g_hires_w * 480.0f / ((float)g_hires_h * 640.0f) : 1.0f;
}
/* The game's crosshair in a picture of that size, where the ship's nose
 * points: the middle of the 3D view (proj_center_x and _y), which the cockpit
 * moves up from the picture's own, to line 216 of 480. */
void host_crosshair(int w, int h, int *x, int *y) {
    uint32_t gw = MEM32(0x00512640u), gh = MEM32(0x00512644u);   /* picture_width, picture_height */
    uint32_t cx = MEM32(0x005B3658u) >> 16, cy = MEM32(0x005B365Cu) >> 16;
    *x = w / 2, *y = h / 2;
    if (cx <= gw / 4 || cx >= gw - gw / 4 || cy <= gh / 4 || cy >= gh - gh / 4) return;
    *x = (int)(cx * (uint32_t)w / gw), *y = (int)(cy * (uint32_t)h / gh);
}

static void on_screen_poll(void) {
    pad_poll();
    if (g_cdda_on) hle_cdda_tick();
    update_menu_bar_visibility();
    hle_ui_paint_flush();
}

static void on_host_exit(int code) {
    (void)code;
    replay_close();
    d3d_log_close();
    d3d_record_close();
#ifdef RECOMP_TRACE
    recomp_trace_flush();
    profile_stop();
#endif
    wav_close();
    if (g_cdda_on) hle_cdda_close();
    pad_shutdown();
}

/* ---- faults, the watchdog, scripted keys and shots ----------------------- */

static __thread recomp_ehframe_t *t_frames;
void recomp_eh_push(recomp_ehframe_t *f) { f->prev = t_frames; t_frames = f; }
void recomp_eh_pop(recomp_ehframe_t *f) {
    for (recomp_ehframe_t *p = t_frames; p; p = p->prev)
        if (p == f) { t_frames = f->prev; return; }
}

void recomp_not_lifted(uint32_t va) {
    fprintf(stderr, "\n[not-lifted] sub_%08X  (called from 0x%08X)\n", va, g_cur_func);
    hle_exit(2);
}

/* The start's look at the VGA's memory: a page that reads as nothing. */
static int fix_fault(void *addr) {
    static const char msg[] = "[vga] the 0xA0000 probe faulted, as on NT: no direct VGA\n";
    if ((uintptr_t)addr - ADDR(0xA0000u) >= 0x10000u || g_cur_func != VGA_PROBE_FN ||
        mmap((void *)ADDR(0xA0000u), 0x1000, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED) return 0;
    MEM32(VGA_FLAG) = 0;
    if (write(2, msg, sizeof msg - 1)) {}
    return 1;
}
static void on_fault(const char *what, void *addr) {
    fprintf(stderr, "\n=== fault: %s, address %p ===\n  in lifted sub_%08X, last import %s\n", what, addr,
            g_cur_func, g_cur_import ? g_cur_import : "(none)");
#ifdef RECOMP_TRACE
    recomp_dump_trace("fault");   /* the last lifted functions entered */
    recomp_trace_flush();
    profile_stop();
#endif
}

#define MAX_EVENTS 256
typedef struct { double t; uint32_t vk, ms; char text[32], file[PATH_MAX]; } ev_t;
static ev_t g_ev[MAX_EVENTS];
static int g_nev;
static uint32_t g_t0;

static int g_log_windows;
static void windows_log(void) {
    for (uint32_t h = 0x00010000u; h < 0x00011000u; h += 0x10) {
        int l, t, r, b;
        if (!hle_is_window(h) || !hle_window_screen_rect(h, &l, &t, &r, &b)) continue;
        fprintf(stderr, "[windows] %08X parent %08X style %08X %-18s %d,%d %dx%d\n", h, hle_window_parent(h),
                hle_window_style(h), hle_window_class(h) ? hle_window_class(h) : "?", l, t, r - l, b - t);
    }
}

/* A pixel of a frame as 0xRRGGBB: 32-bit, 16-bit (565), or 8-bit through a
 * palette of PALETTEENTRYs. */
static uint32_t frame_rgb(const uint8_t *row, int x, int bpp, const uint32_t *pal) {
    if (bpp == 16) {
        uint16_t v;
        memcpy(&v, row + 2 * x, 2);
        uint32_t r = (v >> 11) & 31u, g = (v >> 5) & 63u, b = v & 31u;
        return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
    }
    if (bpp == 8) {
        uint32_t e = pal ? pal[row[x]] : 0;
        return (e & 0xFFu) << 16 | (e & 0xFF00u) | (e >> 16 & 0xFFu);
    }
    uint32_t v;
    memcpy(&v, row + 4 * x, 4);
    return v & 0xFFFFFFu;
}

/* Are there dialogs, or the menu bar (its height, 0 without), in the picture?
 * The game's own full screen has no bar, and in its window an agent does
 * without while the game draws: a flight's picture is the game's. */
int agent_menu_bar(int *height) {
    const uint8_t *px;
    const uint32_t *pal;
    int w, h, pitch, bpp, dialog = hle_ui_paint_has_dialog();
    update_menu_bar_visibility();
    *height = (dialog || replay_still()) && !hle_dd_frame(&px, &w, &h, &pitch, &bpp, &pal, NULL) ? hle_ui_paint_menu_bar_height() : 0;
    return dialog || *height;
}

/* The picture an agent asks for (agent.c), as the player would see it or, with
 * enhanced, at --hires size where there is one (none before the first 3D
 * frame). Menus and dialogs are painted for it as for a window; in flight it
 * only looks. Made smaller, a pixel is the mean of all it covers. */
const char *agent_picture(const agent_picture_t *ask) {
    int w = g_w, h = g_h, pitch = g_w * 4, bits = 32;
    const uint32_t *large = NULL, *pal = NULL;
    const uint8_t *pixels = (const uint8_t *)g_screen;
    uint32_t source = 0;
    int bar, menus = agent_menu_bar(&bar);
    if (!menus && hle_dd_frame(&pixels, &w, &h, &pitch, &bits, &pal, NULL)) {
        source = 1;
        if (ask->enhanced && hle_d3d_enhanced_frame(&large, &w, &h, NULL))
            source = 2, pixels = (const uint8_t *)large, pitch = w * 4, bits = 32;
    } else {
        pixels = (const uint8_t *)g_screen, w = g_w, h = g_h, pitch = w * 4, bits = 32;
        if (menus) {
            hle_ui_paint_flush();
            hle_ui_present_frame(&pixels, &w, &h, &pitch, &bits, NULL);
        }
    }
    if (!pixels || w < 1 || h < 1 || w > 8192 || h > 8192 || (bits != 8 && bits != 16 && bits != 32)) return "no picture yet";
    if (ask->x >= (uint32_t)w || ask->y >= (uint32_t)h) return "that part is outside the picture";
    int x0 = (int)ask->x, y0 = (int)ask->y, cw = w - x0, ch = h - y0;
    if (ask->w && ask->w < (uint32_t)cw) cw = (int)ask->w;
    if (ask->h && ask->h < (uint32_t)ch) ch = (int)ask->h;
    int ow = ask->out_w && ask->out_w < (uint32_t)cw ? (int)ask->out_w : cw;
    int oh = ow == cw ? ch : (int)((long long)ch * ow / cw);
    if (oh < 1) oh = 1;

    float *sum = calloc((size_t)ow * 3u + 3u, sizeof *sum), *next = calloc((size_t)ow * 3u + 3u, sizeof *next);
    uint8_t *rgb = malloc((size_t)ow * 3u);
    const char *why = !sum || !next || !rgb ? "out of memory" : NULL;
    if (!why) {
        uint32_t head[5] = { (uint32_t)ow, (uint32_t)oh, source, (uint32_t)w, (uint32_t)h };
        agent_send(0, (uint32_t)(sizeof head + (size_t)ow * (size_t)oh * 3u));
        agent_write(head, sizeof head);
        double kx = (double)ow / cw, ky = (double)oh / ch;
        float whole = (float)(kx * ky);
        for (int y = 0, oy = 0; y < ch; y++) {
            const uint8_t *row = pixels + (size_t)(y0 + y) * (size_t)pitch;
            /* The part of this row (of this pixel, below) that falls to the next one out. */
            double edge = (y + 1) * ky - (oy + 1);
            float later = edge > 0 && oy + 1 < oh ? (float)(edge / ky) : 0;
            for (int x = 0, ox = 0; x < cw; x++) {
                uint32_t c = frame_rgb(row, x0 + x, bits, pal);
                float v[3] = { (float)(c >> 16 & 0xFFu), (float)(c >> 8 & 0xFFu), (float)(c & 0xFFu) };
                double over = (x + 1) * kx - (ox + 1);
                float right = over > 0 && ox + 1 < ow ? (float)(over / kx) : 0;
                for (int k = 0; k < 3; k++) {
                    sum[3 * ox + k] += v[k] * (1 - later) * (1 - right), sum[3 * ox + 3 + k] += v[k] * (1 - later) * right;
                    next[3 * ox + k] += v[k] * later * (1 - right), next[3 * ox + 3 + k] += v[k] * later * right;
                }
                if (over > -1e-7 && ox + 1 < ow) ox++;
            }
            if (edge > -1e-7 || y + 1 == ch) {
                for (int i = 0; i < 3 * ow; i++) {
                    float v = sum[i] * whole + 0.5f;
                    rgb[i] = v >= 255.0f ? 255 : (uint8_t)v;
                }
                agent_write(rgb, (unsigned)ow * 3u);
                float *t = sum; sum = next, next = t;
                memset(next, 0, ((size_t)ow * 3u + 3u) * sizeof *next);
                oy++;
            }
        }
    }
    free(sum), free(next), free(rgb);
    return why;
}

/* --hires-shot: the enhanced picture (the batches at --hires size), taken
 * where a --shot of the same file name would take the game's. */
#define MAX_HIRES_SHOTS 16
static char g_hires_shot_files[MAX_HIRES_SHOTS][PATH_MAX];
static int g_nhires_shots;
static int is_hires_shot(const char *file) {
    for (int i = 0; i < g_nhires_shots; i++) if (!strcmp(g_hires_shot_files[i], file)) return 1;
    return 0;
}
static void shot_hires(const char *file) {
    mach_enter();
    const uint32_t *px = NULL;
    int sw = 0, sh = 0;
    if (!hle_d3d_enhanced_frame(&px, &sw, &sh, NULL)) {
        mach_leave();
        fprintf(stderr, "[hires-shot] no enhanced picture yet (needs --direct3d --hires WxH or --wide, and a drawn frame)\n");
        return;
    }
    FILE *f = fopen(file, "wb");
    if (!f) {
        mach_leave();
        fprintf(stderr, "[hires-shot] cannot write %s\n", file);
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", sw, sh);
    for (int i = 0; i < sw * sh; i++) {
        uint8_t rgb[3] = { (uint8_t)(px[i] >> 16), (uint8_t)(px[i] >> 8), (uint8_t)px[i] };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    mach_leave();
    fprintf(stderr, "[hires-shot] %dx%d -> %s\n", sw, sh, file);
}

/* The window's picture: the game's own full screen (a DirectDraw primary,
 * as Direct3D draws), else the GDI window with its menu bar. */
static void shot(const char *file) {
    if (is_hires_shot(file)) { shot_hires(file); return; }
    mach_enter();
    update_menu_bar_visibility();
    hle_ui_paint_flush();
    if (g_log_windows) windows_log();
    const uint8_t *px = (const uint8_t *)g_screen;
    const uint32_t *pal = NULL;
    int sw = g_w, sh = g_h, spitch = g_w * 4, sbpp = 32;
    if (!hle_dd_frame(&px, &sw, &sh, &spitch, &sbpp, &pal, NULL))
        hle_ui_present_frame(&px, &sw, &sh, &spitch, &sbpp, NULL);
    FILE *f = fopen(file, "wb");
    if (!f) {
        mach_leave();
        fprintf(stderr, "[shot] cannot write %s\n", file);
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", sw, sh);
    for (int y = 0; y < sh; y++) {
        const uint8_t *row = px + (size_t)y * (size_t)spitch;
        for (int x = 0; x < sw; x++) {
            uint32_t c = frame_rgb(row, x, sbpp, pal);
            uint8_t rgb[3] = { (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
    mach_leave();
    fprintf(stderr, "[shot] %dx%d -> %s\n", sw, sh, file);
}

static uint32_t scan_of(uint32_t vk) {
    static const uint8_t scan[256] = {
        [0x08] = 0x0E, [0x09] = 0x0F, [0x0D] = 0x1C, [0x10] = 0x2A, [0x11] = 0x1D, [0x12] = 0x38, [0x13] = 0x45,
        [0x1B] = 0x01, [0x20] = 0x39, [0x21] = 0x49, [0x22] = 0x51, [0x23] = 0x4F, [0x24] = 0x47, [0x25] = 0x4B,
        [0x26] = 0x48, [0x27] = 0x4D, [0x28] = 0x50, [0x2D] = 0x52, [0x2E] = 0x53,
        ['1'] = 2, ['2'] = 3, ['3'] = 4, ['4'] = 5, ['5'] = 6, ['6'] = 7, ['7'] = 8, ['8'] = 9, ['9'] = 10, ['0'] = 11,
        ['Q'] = 0x10, ['W'] = 0x11, ['E'] = 0x12, ['R'] = 0x13, ['T'] = 0x14, ['Y'] = 0x15, ['U'] = 0x16, ['I'] = 0x17,
        ['O'] = 0x18, ['P'] = 0x19, ['A'] = 0x1E, ['S'] = 0x1F, ['D'] = 0x20, ['F'] = 0x21, ['G'] = 0x22, ['H'] = 0x23,
        ['J'] = 0x24, ['K'] = 0x25, ['L'] = 0x26, ['Z'] = 0x2C, ['X'] = 0x2D, ['C'] = 0x2E, ['V'] = 0x2F, ['B'] = 0x30,
        ['N'] = 0x31, ['M'] = 0x32,
        [0x70] = 0x3B, [0x71] = 0x3C, [0x72] = 0x3D, [0x73] = 0x3E, [0x74] = 0x3F, [0x75] = 0x40, [0x76] = 0x41,
        [0x77] = 0x42, [0x78] = 0x43, [0x79] = 0x44, [0x7A] = 0x57, [0x7B] = 0x58,
        [0xBA] = 0x27, [0xBB] = 0x0D, [0xBC] = 0x33, [0xBD] = 0x0C, [0xBE] = 0x34, [0xBF] = 0x35, [0xC0] = 0x29,
        [0xDB] = 0x1A, [0xDC] = 0x2B, [0xDD] = 0x1B, [0xDE] = 0x28,
        [0x6A] = 0x37, [0x6B] = 0x4E, [0x6D] = 0x4A };
    return scan[vk & 0xFFu];
}

static void key(uint32_t vk, int down) {
    mach_enter();
    if (down) fprintf(stderr, "[key] 0x%02X at %u ms, focus %08X\n", vk, hle_ticks_ms() - g_t0, hle_focus_window());
    hle_input_key(down, vk, scan_of(vk));
    mach_leave();
}

static void *script_event(void *arg) {
    const ev_t *e = (const ev_t *)arg;
    uint32_t at = (uint32_t)(e->t * 1000.0);
    while (hle_ticks_ms() - g_t0 < at) usleep(20000);
    if (e->file[0]) { shot(e->file); return NULL; }
    for (const char *c = e->text; *c; c++) {
        uint32_t vk = (uint32_t)(*c >= 'a' && *c <= 'z' ? *c - 32 : *c);
        key(vk, 1); usleep(120000); key(vk, 0); usleep(180000);
    }
    if (e->text[0]) return NULL;
    key(e->vk, 1);
    usleep(e->ms * 1000u);
    key(e->vk, 0);
    return NULL;
}

static void *watchdog(void *unused) {
    (void)unused;
    sleep(g_watchdog_s);
    fprintf(stderr, "\n[watchdog] %u s: in sub_%08X, last import %s, %u indirect calls\n", g_watchdog_s, g_cur_func,
            g_cur_import ? g_cur_import : "(none)", g_icall_count);
    wav_close();
    hle_exit(4);
    return NULL;
}

static void start_thread(void *(*fn)(void *), void *arg) {
    pthread_t t;
    pthread_create(&t, NULL, fn, arg);
    pthread_detach(t);
}

/* Where one of the game's imports is. One the runtime does not have ends the
 * run when the game calls it, so the log names each from the start. */
static int g_missing;
static uint32_t import_named(const char *name) {
    uint32_t va = hle_resolve(name);
    if (va) return va;
    fprintf(stderr, "[pe] not implemented: %s\n", name);
    g_missing++;
    return hle_resolve_or_stub(name);
}

/* A start that cannot go on: main's exit code. */
static int stopped(const char *format, const char *name) {
    char text[PATH_MAX + 64];
    snprintf(text, sizeof text, format, name);
    fprintf(stderr, "%s\n", text);
    os_tell(text);
    return 1;
}

static void absolute(const char *p, char *out) {
    char cwd[PATH_MAX];
    int n = os_absolute(p) ? snprintf(out, PATH_MAX, "%s", p)
                        : snprintf(out, PATH_MAX, "%s/%s", getcwd(cwd, sizeof cwd) ? cwd : ".", p);
    if (n < 0 || n >= PATH_MAX) out[0] = 0;
}

/* Script times become 32-bit milliseconds in script_event. Reject a partial
 * event rather than leaving text in the next key's slot. */
static int parse_event(ev_t *ev, const char *s, int key) {
    char *end;
    errno = 0;
    if (key) {
        unsigned long vk = strtoul(s, &end, 0);
        if (errno || end == s || *end != '@' || vk == 0 || vk > 255) return 0;
        ev->vk = (uint32_t)vk;
        ev->ms = 150;
        s = end + 1;
    } else {
        size_t n = strspn(s, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789");
        if (!n || n >= sizeof ev->text || s[n] != '@') return 0;
        memcpy(ev->text, s, n);
        ev->text[n] = '\0';
        s += n + 1;
    }
    ev->t = strtod(s, &end);
    if (errno || end == s || !isfinite(ev->t) || ev->t < 0 || ev->t > UINT32_MAX / 1000.0) return 0;
    if (key && *end == ':') {
        s = end + 1;
        unsigned long ms = strtoul(s, &end, 10);
        if (errno || !isdigit((unsigned char)*s) || ms > UINT32_MAX / 1000u) return 0;
        ev->ms = (uint32_t)ms;
    }
    return *end == '\0';
}

/* Native 32-bit enhanced surfaces. Match the rasterizer's maximum line
 * span, without requiring --res alignment for e.g. 1366x768. */
static int parse_hires(const char *s) {
    char *end;
    if (!strcmp(s, "window")) return g_follow = g_view_given = 1;
    unsigned long w = strtoul(s, &end, 10);
    if (!isdigit((unsigned char)*s) || !w || w > 8192 || (*end != 'x' && *end != 'X')) return 0;
    s = end + 1;
    unsigned long h = strtoul(s, &end, 10);
    if (!isdigit((unsigned char)*s) || !h || h > 8192 || *end) return 0;
    g_hires_w = (int)w;
    g_hires_h = (int)h;
    g_view_given = 1;
    return 1;
}

static int set_start(const char *name) {
    static const struct { const char *name; uint32_t id; } starts[] = {
        { "dialog", 0 }, { "menu", 1240 }, { "new", 6006 }, { "multiplayer", 6007 },
        { "restore", 6008 }, { "demo", 6009 }, { "close", 1238 }
    };
    for (unsigned k = 0; k < sizeof starts / sizeof *starts; k++)
        if (!strcmp(name, starts[k].name)) { g_start = starts[k].id; return 1; }
    return 0;
}

static void usage(void) {
    printf("usage: hellbender [--run] [--game DIR] [--exe PATH] [--headless] [--mute] [--direct3d|--software]\n"
           "                  [--res WxH] [--scale sharp|smooth|crt|nearest|integer]\n"
           "                  [--bars blur|black] [--fullscreen|--windowed]\n"
           "                  [--start dialog|menu|new|multiplayer|restore|demo|close] [--save NAME]\n"
           "                  [--cue FILE.cue] [--mp-host HOST] [--mp-port PORT] [--mp-bind ADDR]\n"
           "                  [--no-pad] [--fake-pad S MS BUTTONS LX LY RX RY LT RT]\n"
           "                  [--no-mouse] [--fake-mouse S MS VX VY BUTTONS]\n"
           "                  [--wav out.wav] [--watchdog S] [--shot S out.ppm]\n"
           "                  [--key VK@S[:MS]] [--type TEXT@S] [--windows] [--trace] [--d3d-log FILE]\n"
           "                  [--d3d-record F FILE (frame F's Direct3D batches, frame-log numbering)]\n"
           "                  [--hires WxH|window (with --direct3d: the batches at that size)] [--hires-shot S out.ppm]\n"
           "                  [--gpu|--no-gpu (--hires and --wide on the graphics card)] [--antialias 1|2|4|8]\n"
           "                  [--textures game|smooth|PACK (there; PACK: a folder in textures, or a path)]\n"
           "                  [--wide (with --direct3d: Hor+ widescreen; defaults to 1280x720 without --hires)]\n"
           "                  [--replay [--replay-step MS] [--frame-log FILE] [--trace-dword ADDR]\n"
           "                            [--state-dump F FILE]]\n");
    replay_help();
    printf("  --agent               played by the program that starts it, over standard input and output (docs/agent.md;\n"
           "                        needs --run --headless --replay --watchdog S)\n");
#ifdef RECOMP_TRACE
    fflush(stdout);
    fprintf(stderr, "function tracing (this build):\n");
    recomp_trace_help();
    profile_help();
#endif
}

/* The view F10's menu saved ([display] view, lines): Direct3D, 4:3 or as wide
 * as the window. Nobody has chosen one yet: wide, if a graphics card can draw
 * it, else the game's software. */
static void saved_view(void) {
    if (!strcmp(g_cfg.view, "auto")) {
        int card = (g_gpu >= 0 ? g_gpu : g_cfg.gpu) && hle_d3d_enhanced_gpu(g_antialias ? g_antialias : g_cfg.antialias) == 0;
        snprintf(g_cfg.view, sizeof g_cfg.view, "%s", card ? "wide" : "classic");
    }
    if (!strcmp(g_cfg.view, "classic")) return;
    g_direct3d = hle_d3d_dx3 = 1;
    g_wide = !strcmp(g_cfg.view, "wide");
    g_follow = 1;
}
/* A window for a picture that follows it: two thirds of the desktop's height,
 * and in the wide view of the desktop's shape. */
static void open_window_wide(SDL_Window *win) {
    int dw = 0, dh = 0;
    if (!hle_screen_desktop(&dw, &dh) || dw < 640 || dh < 480) return;
    int h = dh * 2 / 3, w = g_wide_active && dw * 3 > dh * 4 ? h * dw / dh : h * 4 / 3;
    if (w > dw - 64) w = dw - 64;
    SDL_SetWindowSize(win, w, h);
    SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
}

int main(int argc, char **argv) {
    const char *game = "game", *exe = NULL;
    int run = 0;
    replay_pin_addresses(argc, argv);
    replay_heap_first_thread();
    int logged = 0;                /* what is printed has a place */
    for (int i = 1; i < argc && !logged; i++)
        if (!strcmp(argv[i], "--agent") && !(logged = agent_open())) {
            fprintf(stderr, "[agent] --agent is for a program that starts this one with pipes of its own (docs/agent.md)\n");
            return 1;
        }
    if (!logged) os_log("hellbender.log");
    setvbuf(stderr, NULL, _IONBF, 0);

    /* Load saved settings before chdir(game_dir); CLI flags override active session only. */
    hb_config_defaults(&g_cfg_saved);
    hb_config_load(&g_cfg_saved);
    g_cfg = g_cfg_saved;

    /* Environment defaults for multiplayer host/port/bind (bind defaults to 127.0.0.1). */
    const char *env_mp_host = getenv("HB_MP_HOST");
    const char *env_mp_port = getenv("HB_MP_PORT");
    const char *env_mp_bind = getenv("HB_MP_BIND");
    if (env_mp_host && env_mp_host[0]) {
        snprintf(g_mp_host, sizeof g_mp_host, "%s", env_mp_host);
        g_mp_configured = 1;
    }
    if (env_mp_port && env_mp_port[0]) {
        unsigned long p = strtoul(env_mp_port, NULL, 10);
        if (p > 0 && p <= 65535) g_mp_port = (uint16_t)p, g_mp_configured = 1;
    }
    if (env_mp_bind && env_mp_bind[0]) {
        snprintf(g_mp_bind, sizeof g_mp_bind, "%s", env_mp_bind);
    }

    for (int i = 1; i < argc; i++) {
#ifdef RECOMP_TRACE
        int n = recomp_trace_arg(argc, argv, i);
        if (!n) n = profile_arg(argc, argv, i);
        if (n) { i += n - 1; continue; }
#endif
        int parsed = replay_arg(argc, argv, &i);
        if (parsed < 0) return 1;
        if (parsed) continue;
        if (d3d_log_arg(argc, argv, &i)) continue;
        if (d3d_record_arg(argc, argv, &i)) continue;
        if (pad_arg(argc, argv, &i)) continue;
        if (!strcmp(argv[i], "--run")) run = 1;
        else if (!strcmp(argv[i], "--headless")) g_headless = 1;
        else if (!strcmp(argv[i], "--agent")) continue;            /* taken above */
        else if (!strcmp(argv[i], "--direct3d")) g_direct3d = 1, hle_d3d_dx3 = 1, g_view_given = 1;
        else if (!strcmp(argv[i], "--software")) g_direct3d = 0, hle_d3d_dx3 = 0, g_view_given = 1;
        else if (!strcmp(argv[i], "--hires") && i + 1 < argc) {
            if (!parse_hires(argv[++i])) {
                fprintf(stderr, "--hires wants a size like 1280x960 (1..8192 per side)\n");
                return 1;
            }
        }
        else if (!strcmp(argv[i], "--wide")) g_wide = g_view_given = 1;
        else if (!strcmp(argv[i], "--gpu")) g_gpu = 1;
        else if (!strcmp(argv[i], "--no-gpu")) g_gpu = 0;
        else if (!strcmp(argv[i], "--textures") && i + 1 < argc) g_textures = argv[++i];
        else if (!strcmp(argv[i], "--antialias") && i + 1 < argc) {
            g_antialias = atoi(argv[++i]);
            if (g_antialias != 1 && g_antialias != 2 && g_antialias != 4 && g_antialias != 8) {
                fprintf(stderr, "--antialias wants 1, 2, 4 or 8 samples a pixel\n");
                return 1;
            }
        }
        else if (!strcmp(argv[i], "--mute")) hle_dsound_set_master(0.0f);
        else if (!strcmp(argv[i], "--game") && i + 1 < argc) game = argv[++i];
        else if (!strcmp(argv[i], "--exe") && i + 1 < argc) exe = argv[++i];
        else if (!strcmp(argv[i], "--res") && i + 1 < argc) {
            if (!hb_config_parse_res(argv[++i], &g_cfg.width, &g_cfg.height)) {
                fprintf(stderr, "invalid --res (expect WxH, 320x200..3840x2160, multiples of 4)\n");
                return 1;
            }
        } else if (!strcmp(argv[i], "--scale") && i + 1 < argc) {
            const char *sc = argv[++i];
            if (!hb_config_valid_scale(sc)) {
                fprintf(stderr, "invalid --scale (expect sharp|smooth|crt|nearest|integer)\n");
                return 1;
            }
            for (size_t j = 0; j < sizeof g_cfg.scale - 1 && sc[j]; j++)
                g_cfg.scale[j] = (char)tolower((unsigned char)sc[j]), g_cfg.scale[j + 1] = 0;
        } else if (!strcmp(argv[i], "--bars") && i + 1 < argc) {
            const char *br = argv[++i];
            if (!strcasecmp(br, "blur")) g_cfg.bars_blur = 1;
            else if (!strcasecmp(br, "black")) g_cfg.bars_blur = 0;
            else { fprintf(stderr, "invalid --bars (expect blur|black)\n"); return 1; }
        } else if (!strcmp(argv[i], "--fullscreen")) g_cfg.fullscreen = 1;
        else if (!strcmp(argv[i], "--windowed")) g_cfg.fullscreen = 0;
        else if (!strcmp(argv[i], "--start") && i + 1 < argc && set_start(argv[i + 1])) i++;
        else if (!strcmp(argv[i], "--save") && i + 1 < argc) filedlg_set_save(argv[++i], 1);
        else if (!strcmp(argv[i], "--cue") && i + 1 < argc) absolute(argv[++i], g_cue_path);
        else if (!strcmp(argv[i], "--mp-host") && i + 1 < argc) {
            snprintf(g_mp_host, sizeof g_mp_host, "%s", argv[++i]);
            g_mp_configured = 1;
        } else if (!strcmp(argv[i], "--mp-port") && i + 1 < argc) {
            unsigned long p = strtoul(argv[++i], NULL, 10);
            if (p == 0 || p > 65535) { fprintf(stderr, "invalid --mp-port\n"); return 1; }
            g_mp_port = (uint16_t)p;
            g_mp_configured = 1;
        } else if (!strcmp(argv[i], "--mp-bind") && i + 1 < argc) {
            snprintf(g_mp_bind, sizeof g_mp_bind, "%s", argv[++i]);
        } else if (!strcmp(argv[i], "--wav") && i + 1 < argc) {
            char path[PATH_MAX];
            absolute(argv[++i], path);
            if (!(g_wav = fopen(path, "wb"))) fprintf(stderr, "cannot write %s\n", path);
        } else if (!strcmp(argv[i], "--watchdog") && i + 1 < argc) g_watchdog_s = (unsigned)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--trace")) win32hle_trace = 1;
        else if (!strcmp(argv[i], "--windows")) g_log_windows = 1;
        else if (!strcmp(argv[i], "--shot") && i + 2 < argc && g_nev < MAX_EVENTS) {
            g_ev[g_nev].t = atof(argv[++i]);
            absolute(argv[++i], g_ev[g_nev++].file);
        } else if (!strcmp(argv[i], "--hires-shot") && i + 2 < argc && g_nev < MAX_EVENTS && g_nhires_shots < MAX_HIRES_SHOTS) {
            g_ev[g_nev].t = atof(argv[++i]);
            absolute(argv[++i], g_ev[g_nev++].file);
            strcpy(g_hires_shot_files[g_nhires_shots++], g_ev[g_nev - 1].file);
        } else if ((!strcmp(argv[i], "--key") || !strcmp(argv[i], "--type")) &&
                   i + 1 < argc && g_nev < MAX_EVENTS) {
            if (!parse_event(&g_ev[g_nev], argv[i + 1], !strcmp(argv[i], "--key"))) {
                fprintf(stderr, "invalid %s event: %s\n", argv[i], argv[i + 1]);
                return 1;
            }
            i++;
            g_nev++;
        } else {
#ifndef RECOMP_TRACE
            static const char *const traced[] = {
                "--calltrace", "--firsthit", "--argtrace", "--watch", "--watchspan", "--argobj",
                "--chase", "--poison", "--poisonval", "--poke", "--profile", "--profile-every" };
            for (unsigned k = 0; k < sizeof traced / sizeof *traced; k++)
                if (!strcmp(argv[i], traced[k])) {
                    fprintf(stderr, "%s needs the build with -DHELLBENDER_TRACE=ON (docs/usage.md, Tracing)\n", argv[i]);
                    return 1;
                }
#endif
            usage();
            return !strcmp(argv[i], "--help") || !strcmp(argv[i], "-h") ? 0 : 1;
        }
    }

    (void)ohb_use_lifted(0);   /* a mistyped OHB_LIFTED stops here, not in flight */
    if (agent_active() && (!run || !g_headless || !replay_on() || !g_watchdog_s || g_watchdog_s > 3600)) {
        fprintf(stderr, "[agent] requires --run --headless --replay --watchdog 1..3600\n");
        return 1;
    }
    if (!g_view_given && !g_headless) saved_view();
    if (g_wide) {
        if (!g_direct3d) {
            fprintf(stderr, "[wide] --wide draws the Direct3D batches wider: add --direct3d (ignoring --wide)\n");
        } else {
            if (!g_hires_w) {
                if ((long long)g_cfg.width * 3 > (long long)g_cfg.height * 4) {
                    g_hires_w = g_cfg.width;
                    g_hires_h = g_cfg.height;
                } else {
                    g_hires_w = 1280;
                    g_hires_h = 720;
                }
            }
            if ((long long)g_hires_w * 3 > (long long)g_hires_h * 4) {
                /* The game's widened half-width is capped at 1280 at height 480. */
                if (3 * g_hires_w > 16 * g_hires_h) {
                    fprintf(stderr, "[wide] aspect exceeds the 16:3 projection limit\n");
                    return 1;
                }
                if (!ohb_wide_compatible()) {
                    fprintf(stderr, "[wide] OHB_LIFTED disables required widescreen functions; remove --wide or the override\n");
                    return 1;
                }
                wide_shape(g_hires_w, g_hires_h);
                g_wide_active = 1;
                double wide_w = 480.0 * (double)g_hires_w / (double)g_hires_h;
                fprintf(stderr, "[wide] Hor+ widescreen at %dx%d (virtual %.2fx480, x %.2f..%.2f)\n",
                        g_hires_w, g_hires_h, wide_w, (640.0 - wide_w) * 0.5, 640.0 - (640.0 - wide_w) * 0.5);
            } else {
                fprintf(stderr, "[wide] %dx%d is not wider than 4:3; keeping 4:3 view\n", g_hires_w, g_hires_h);
            }
        }
    }

    if (!pad_cli_disabled())
        pad_set_enabled(g_cfg.pad_enabled);
    if (!pad_mouse_disabled()) g_mouse_on = g_cfg.mouse;
    g_mouse_look = g_cfg.mouse_look, g_mouse_invert = g_cfg.mouse_invert, g_mouse_speed = g_cfg.mouse_speed;

    g_w = g_cfg.width;
    g_h = g_cfg.height;
    g_screen = (uint32_t *)calloc((size_t)g_w * (size_t)g_h, sizeof(uint32_t));
    if (!g_screen) { fprintf(stderr, "out of memory allocating %dx%d screen\n", g_w, g_h); return 1; }

    char game_full[PATH_MAX], exe_full[PATH_MAX], tried[PATH_MAX + 16];
    if (!realpath(game, game_full)) return stopped("There is no game folder at %s (README).", game);
    if (!exe) {
        snprintf(tried, sizeof tried, "%s/HELLBEND.EXE", game_full);
        if (access(tried, R_OK)) snprintf(tried, sizeof tried, "%s/hellbend.exe", game_full);
        exe = tried;
    }
    if (!realpath(exe, exe_full)) return stopped("There is no %s (README).", exe);
    hle_set_drive('C', game_full);

    atexit(wav_close);
    hle_on_exit = on_host_exit;
    if (g_wav) hle_audio_stream_tap = on_audio_stream_tap;

    os_catch_faults(fix_fault, on_fault);

    g_hle_ini             = hle_fn(win32hle_kernel32_ext, "GetPrivateProfileStringA");
    g_hle_ini_int         = hle_fn(win32hle_kernel32_ext, "GetPrivateProfileIntA");
    g_hle_ini_write       = hle_fn(win32hle_kernel32_ext, "WritePrivateProfileStringA");
    g_hle_messagebox      = hle_fn(win32hle_user32, "MessageBoxA");
    g_hle_create          = hle_fn(win32hle_user32, "CreateWindowExA");
    g_hle_show            = hle_fn(win32hle_user32, "ShowWindow");
    g_hle_move            = hle_fn(win32hle_user32, "MoveWindow");
    g_hle_setpos          = hle_fn(win32hle_user32, "SetWindowPos");
    g_hle_clientrect      = hle_fn(win32hle_user32, "GetClientRect");
    g_hle_setmenu         = hle_fn(win32hle_user32, "SetMenu");
    g_hle_getmenu         = hle_fn(win32hle_user32, "GetMenu");
    g_hle_translate_accel = hle_fn(win32hle_user32, "TranslateAcceleratorA");
    g_hle_dispatch        = hle_fn(win32hle_user32, "DispatchMessageA");
    g_hle_sendmsg         = hle_fn(win32hle_user32, "SendMessageA");
    g_hle_invalidate      = hle_fn(win32hle_user32, "InvalidateRect");
    g_hle_redraw          = hle_fn(win32hle_user32, "RedrawWindow");
    g_hle_dialog          = hle_fn(win32hle_user32, "DialogBoxParamA");
    g_hle_dialog_indirect = hle_fn(win32hle_user32, "CreateDialogIndirectParamA");
    g_hle_bitblt          = hle_fn(win32hle_gdidc,  "BitBlt");
    g_hle_stretchblt      = hle_fn(win32hle_gdidc,  "StretchBlt");
    g_hle_stretchdib      = hle_fn(win32hle_gdi32,  "StretchDIBits");
    g_hle_waveopen        = hle_fn(win32hle_winmm,  "waveOutOpen");
    g_hle_wavewrite       = hle_fn(win32hle_winmm,  "waveOutWrite");
    g_hle_smack_open      = hle_fn(win32hle_smack,  "smackw32.dll#22");
    g_hle_smack_close     = hle_fn(win32hle_smack,  "smackw32.dll#14");

    /* Register Hellbender overrides and opt-in title subsystems before core win32hle. */
    replay_register();                                   /* --replay's answers come first */
    win32hle_register(g_shims);
    hle_module_register_synth("joy.cpl");
    hle_comctl32_ps_register();
    hle_smack_register();
    hle_dplay1_register();
    recomp_host_init();
    filedlg_init(g_headless);

    if (g_mp_configured) {
        hle_dplay1_set_config(g_mp_host[0] ? g_mp_host : NULL, g_mp_port);
        fprintf(stderr, "[mp] config host=%s port=%u\n",
                g_mp_host[0] ? g_mp_host : "(default)", (unsigned)g_mp_port);
    }
    if (g_mp_bind[0]) {
        hle_dplay1_set_bind(g_mp_bind);
        fprintf(stderr, "[mp] bind=%s\n", g_mp_bind);
    }

    printf("Hellbender recomp host (portable, %s)\n  lifted functions in dispatch: %u\n  %dx%d, scale=%s, bars=%s, %s\n",
           os_name, recomp_dispatch_count, g_w, g_h, g_cfg.scale, g_cfg.bars_blur ? "blur" : "black",
           g_cfg.fullscreen ? "fullscreen" : "windowed");

    pe_image img;
    if (recomp_pe_map(exe_full, &img) != 0 || img.base != IMAGE_BASE)
        return stopped("%s is not the program this was built from.", exe_full);
    hle_module_add(GUEST_EXE, img.base, img.resource_rva, img.resource_size, 1);
    int unresolved = recomp_pe_bind(&img, import_named) + g_missing;
    printf("  mapped %s: 0x%08X-0x%08X, %d imports not implemented yet\n",
           exe_full, img.base, img.base + img.span, unresolved);

    /* The game's command line is its own, not the host's: MFC opens any word
     * of it that is not a flag as a saved game (docs/bringup.md, 8). */
    hle_set_command_line("\"" GUEST_EXE "\"");
    if (!run) {
        printf("\n(dry run: image mapped and bound; --run enters 0x%08X)\n", img.entry);
        return 0;
    }
    if (!replay_open_outputs()) return 1;
    /* The texture packs are beside the settings; --textures' own path is from here. */
    char packs[PATH_MAX], pack[PATH_MAX];
    snprintf(packs, sizeof packs, "%s", hb_config_path());
    char *slash = strrchr(packs, '/'), *back = strrchr(packs, '\\');
    if (back && (!slash || back > slash)) slash = back;
    snprintf(slash ? slash + 1 : packs, 16, "textures");
    if (g_textures && strpbrk(g_textures, "/\\") && realpath(g_textures, pack)) g_textures = pack;
    if (chdir(game_full) != 0) { fprintf(stderr, "cannot enter %s\n", game_full); return 1; }

    /* Redbook CDDA: explicit --cue or auto-detect *.cue in game folder; else .MOD fallback. */
    if (g_cue_path[0]) {
        g_cdda_on = hle_cdda_open(g_cue_path);
        fprintf(stderr, "[cdda] --cue %s -> %s\n", g_cue_path, g_cdda_on ? "active" : "no audio tracks (.MOD fallback)");
    } else if (hle_cdda_find(game_full)) {
        g_cdda_on = 1;
        fprintf(stderr, "[cdda] auto-detected .cue in %s\n", game_full);
    }

    /* Configure screen, GDI surface, Win95 UI compositor, and presenter hooks. */
    hle_gdi_window_surface((uint8_t *)g_screen, g_w, g_h, g_w * 4, 32);
    hle_set_screen_size(g_w, g_h);
    hle_ui_paint_enable(1);
    hle_ui_paint_menu_bar_visible(0);
    g_menu_bar_shown = 0;

    hle_screen_scale(g_cfg.scale);
    hle_screen_bars(g_cfg.bars_blur);
    hle_screen_confine(0);
    hle_screen_settings_hook = on_settings_changed;
    hle_screen_key_hook      = on_screen_key;
    hle_screen_cursor_hook   = want_cursor;
    hle_screen_poll_hook     = on_screen_poll;
    hle_proc_filter          = on_proc_filter;

    /* The enhanced picture's graphics card: before the window, whose renderer
     * is made on it. */
    if (!g_antialias) g_antialias = g_cfg.antialias;
    if (g_direct3d && (g_hires_w || g_follow) && (g_gpu >= 0 ? g_gpu : !g_headless)) {
#ifndef _WIN32
        if (g_headless) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");   /* the dummy driver has no Vulkan */
#endif
        g_card = hle_d3d_enhanced_gpu(g_antialias) == 0;
        g_card_on = g_card && (g_gpu > 0 || g_cfg.gpu);
        if (g_card && !g_card_on) hle_d3d_enhanced_gpu(0);                  /* there, for F10's menu */
    }
    if (g_card) {
        textures_init(packs, replay_on() || g_headless);
        if (!strcmp(g_textures ? g_textures : g_cfg.textures, "auto")) {
            snprintf(g_cfg.textures, sizeof g_cfg.textures, "%s", g_headless ? "smooth" : textures_usual());
            g_textures = NULL;
        }
        if (!textures_use(g_textures ? g_textures : g_cfg.textures)) g_textures = "smooth";
    } else if (g_textures && strcmp(g_textures, "game")) fprintf(stderr, "[textures] --textures is for the graphics card (--gpu)\n");
    if (hle_screen_open("Hellbender", g_cfg.fullscreen, g_headless) != 0)
        return stopped("No window could be opened (%s).", SDL_GetError());
    hle_screen_title("Hellbender - F10 for settings");
    if ((g_hires_w || g_follow) && !g_direct3d) fprintf(stderr, "[hires] --hires draws the Direct3D batches: add --direct3d\n");
    if (g_wide_active) {
        hle_d3d_render_wide(1);
        hle_d3d_composite_hook(wide_panel_composite);
        hle_d3d_layer_hook(wide_panel_layer);
    }
    if (g_hires_w && !g_follow) {
        hle_d3d_render_size(g_hires_w, g_hires_h);
        fprintf(stderr, "[hires] the Direct3D batches at %dx%d\n", g_hires_w, g_hires_h);
    }
    if (g_follow && !g_headless && !g_cfg.fullscreen && hle_screen_sdl_window()) open_window_wide(hle_screen_sdl_window());
    if (g_follow) g_hires_w = g_hires_h = 0, follow_window();
    if (!g_headless && !g_cfg.fullscreen && g_wide_active && !g_follow) {
        SDL_Window *win = hle_screen_sdl_window();
        if (win) {
            int ww = g_hires_w, wh = g_hires_h, dw = 0, dh = 0;
            if (hle_screen_desktop(&dw, &dh) && dw > 128 && dh > 128) {
                int max_w = dw - 64, max_h = dh - 96;
                if (ww > max_w || wh > max_h) {
                    double sx = (double)max_w / (double)ww;
                    double sy = (double)max_h / (double)wh;
                    double sc = sx < sy ? sx : sy;
                    ww = (int)((double)ww * sc + 0.5);
                    wh = (int)((double)wh * sc + 0.5);
                    if (ww < 320) ww = 320;
                    if (wh < 200) wh = 200;
                }
            }
            SDL_SetWindowSize(win, ww, wh);
            SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
    }
    g_screen_primary_hook = hle_dd_primary_hook, hle_dd_primary_hook = on_primary;
    d3d_log_start();
    d3d_record_start();   /* after the log's: the recorder chains its hook */
    g_t0 = hle_ticks_ms();
    pad_init(g_t0, g_headless);
#ifdef RECOMP_TRACE
    profile_start(g_t0, replay_on());   /* the same clock as the scripted events */
#endif

    if (replay_on()) {
        /* The script runs on the game's thread at virtual times, and the
         * run ends at the watchdog's virtual second; the real watchdog stays
         * as a guard, with room for a slow machine. */
        replay_hooks(key, shot);
        for (int i = 0; i < g_nev; i++) {
            if (g_ev[i].file[0]) replay_add_shot(g_ev[i].t, g_ev[i].file);
            else if (g_ev[i].text[0]) replay_add_text(g_ev[i].text, g_ev[i].t);
            else replay_add_key(g_ev[i].vk, g_ev[i].t, g_ev[i].ms);
        }
        replay_end_at(g_watchdog_s);
        if (g_watchdog_s) g_watchdog_s = g_watchdog_s * 20u + 60u;
        replay_start(g_screen, g_w, g_h);
        if (g_watchdog_s) start_thread(watchdog, NULL);
    } else {
        if (g_watchdog_s) start_thread(watchdog, NULL);
        for (int i = 0; i < g_nev; i++) start_thread(script_event, &g_ev[i]);
    }

    printf("  entering 0x%08X\n\n", img.entry);
    fflush(stdout);
    uint32_t rc = hle_call_guest(img.entry, 0, NULL);
    printf("\nentry returned eax=%08X\n", rc);
    wav_close();
    hle_exit((int)rc);
    return 0;
}
