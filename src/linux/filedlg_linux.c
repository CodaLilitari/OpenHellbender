/*
 * filedlg_linux.c - Win32 GetOpenFileNameA / GetSaveFileNameA for Hellbender.
 *
 * Two modes:
 *   1. Deterministic (--headless or explicit --save NAME): auto-answers
 *      "<dir>\<NAME>.<ext>" (exact parity with automated test runs).
 *   2. Interactive (!headless and no --save override): opens a real Win95
 *      modal dialog built as a standard DLGTEMPLATE via DialogBoxIndirectParamA
 *      (rendered by win32hle's ui_paint compositor) with a sorted *.hel listbox,
 *      editable filename field, and Open/Save + Cancel buttons.
 */
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "win32hle.h"

#define WM_SETTEXT    0x000Cu
#define WM_GETTEXT    0x000Du
#define WM_INITDIALOG 0x0110u
#define WM_COMMAND    0x0111u

#define LB_ADDSTRING  0x0180u
#define LB_SETCURSEL  0x0186u
#define LB_GETCURSEL  0x0188u
#define LB_GETTEXT    0x0189u
#define LBN_SELCHANGE 1u
#define LBN_DBLCLK    2u

#define EM_LIMITTEXT  0x00C5u

#define IDOK_HLE      1u
#define IDCANCEL_HLE  2u
#define IDC_DIR_LBL   1001u
#define IDC_FILE_LIST 1002u
#define IDC_NAME_LBL  1003u
#define IDC_NAME_EDIT 1004u

static const char   *g_save_name = "saved";
static int           g_save_explicit;
static int           g_headless;
static int           g_inited;
static uint32_t      g_dlg_proc_va;
static recomp_func_t g_hle_dialog_box_indirect;
static recomp_func_t g_hle_end_dialog;

/* Active modal file dialog context (one modal dialog at a time). */
static struct {
    int  save;
    char guest_dir[256];
    char host_dir[PATH_MAX];
    char ext[32];
    char initial_name[128];
    char chosen[128];
    int  accepted;
} g_fd;

static recomp_func_t find_shim(const win32hle_shim *t, const char *name) {
    for (; t && t->name; t++)
        if (!strcmp(t->name, name)) return t->fn;
    return NULL;
}

static uint32_t call_stdcall(recomp_func_t fn, int n, const uint32_t *a) {
    g_esp -= 4u + 4u * (uint32_t)n;
    MEM32(g_esp) = 0;
    for (int i = 0; i < n; i++) MEM32(g_esp + 4u + 4u * (uint32_t)i) = a[i];
    fn();
    return g_eax;
}

static int ends_with_ext(const char *name, const char *ext) {
    if (!ext || !ext[0]) return 1;
    const char *dot = strrchr(name, '.');
    if (!dot || dot == name) return 0;
    return !strcasecmp(dot + 1, ext);
}

static void trim_inplace(char *s) {
    char *p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = 0;
}

static void sanitize_filename(char *name, size_t cap, const char *ext) {
    trim_inplace(name);
    /* Strip any directory separators so saves stay inside guest_dir. */
    char *sl = strrchr(name, '\\');
    char *fs = strrchr(name, '/');
    if (fs && (!sl || fs > sl)) sl = fs;
    if (sl) memmove(name, sl + 1, strlen(sl + 1) + 1);
    trim_inplace(name);
    if (!name[0]) return;
    if (ext && ext[0] && !strchr(name, '.')) {
        size_t len = strlen(name);
        snprintf(name + len, cap - len, ".%s", ext);
    }
}

static void dlg_set_edit_text(uint32_t edit, const char *s) {
    if (!edit) return;
    uint32_t mark = hle_scratch_mark();
    uint32_t va = hle_scratch_copy(s, (uint32_t)strlen(s) + 1u);
    hle_send(edit, WM_SETTEXT, 0, va);
    hle_scratch_release(mark);
}

static int dlg_accept(uint32_t dlg) {
    uint32_t edit = hle_dialog_item(dlg, IDC_NAME_EDIT);
    if (!edit) return 0;
    uint32_t mark = hle_scratch_mark();
    uint32_t buf_va = hle_scratch(256);
    hle_send(edit, WM_GETTEXT, 255, buf_va);
    char name[128];
    snprintf(name, sizeof name, "%s", (const char *)hle_ptr(buf_va));
    hle_scratch_release(mark);

    sanitize_filename(name, sizeof name, g_fd.ext);
    if (!name[0]) return 0;

    if (!g_fd.save) {
        char guest[384], host[PATH_MAX];
        snprintf(guest, sizeof guest, "%s\\%s", g_fd.guest_dir, name);
        if (!hle_host_path(guest, host, sizeof host)) {
            fprintf(stderr, "[filedialog] open: %s not found\n", guest);
            return 0;
        }
    }
    snprintf(g_fd.chosen, sizeof g_fd.chosen, "%s", name);
    g_fd.accepted = 1;
    uint32_t a[2] = { dlg, IDOK_HLE };
    call_stdcall(g_hle_end_dialog, 2, a);
    return 1;
}

static void hb_filedlg_proc(void) {
    uint32_t dlg = A32(0), msg = A32(1), wp = A32(2), lp = A32(3);
    (void)lp;
    uint32_t ret = 0;

    if (msg == WM_INITDIALOG) {
        uint32_t lb   = hle_dialog_item(dlg, IDC_FILE_LIST);
        uint32_t edit = hle_dialog_item(dlg, IDC_NAME_EDIT);
        if (edit) hle_send(edit, EM_LIMITTEXT, 64, 0);

        int count = 0;
        if (lb && g_fd.host_dir[0]) {
            DIR *d = opendir(g_fd.host_dir);
            if (d) {
                struct dirent *de;
                while ((de = readdir(d)) != NULL) {
                    if (de->d_name[0] == '.') continue;
                    if (!ends_with_ext(de->d_name, g_fd.ext)) continue;
                    char full[PATH_MAX];
                    struct stat st;
                    int n = snprintf(full, sizeof full, "%s/%s", g_fd.host_dir, de->d_name);
                    if (n < 0 || (size_t)n >= sizeof full || stat(full, &st) != 0 || !S_ISREG(st.st_mode))
                        continue;
                    uint32_t mark = hle_scratch_mark();
                    uint32_t va = hle_scratch_copy(de->d_name, (uint32_t)strlen(de->d_name) + 1u);
                    hle_send(lb, LB_ADDSTRING, 0, va);
                    hle_scratch_release(mark);
                    count++;
                }
                closedir(d);
            }
        }
        if (lb && count > 0) {
            hle_send(lb, LB_SETCURSEL, 0, 0);
            if (!g_fd.save || !g_fd.initial_name[0]) {
                uint32_t mark = hle_scratch_mark();
                uint32_t va = hle_scratch(256);
                if (hle_send(lb, LB_GETTEXT, 0, va) != 0xFFFFFFFFu)
                    dlg_set_edit_text(edit, (const char *)hle_ptr(va));
                hle_scratch_release(mark);
            } else {
                dlg_set_edit_text(edit, g_fd.initial_name);
            }
        } else if (edit && g_fd.initial_name[0]) {
            dlg_set_edit_text(edit, g_fd.initial_name);
        }
        hle_ui_paint_invalidate();
        ret = 1;
    } else if (msg == WM_COMMAND) {
        uint32_t id   = wp & 0xFFFFu;
        uint32_t code = (wp >> 16) & 0xFFFFu;
        if (id == IDC_FILE_LIST && (code == LBN_SELCHANGE || code == LBN_DBLCLK)) {
            uint32_t lb   = hle_dialog_item(dlg, IDC_FILE_LIST);
            uint32_t edit = hle_dialog_item(dlg, IDC_NAME_EDIT);
            uint32_t sel  = lb ? hle_send(lb, LB_GETCURSEL, 0, 0) : 0xFFFFFFFFu;
            if (sel != 0xFFFFFFFFu) {
                uint32_t mark = hle_scratch_mark();
                uint32_t va = hle_scratch(256);
                if (hle_send(lb, LB_GETTEXT, sel, va) != 0xFFFFFFFFu)
                    dlg_set_edit_text(edit, (const char *)hle_ptr(va));
                hle_scratch_release(mark);
                if (code == LBN_DBLCLK) dlg_accept(dlg);
            }
            ret = 1;
        } else if (id == IDOK_HLE) {
            dlg_accept(dlg);
            ret = 1;
        } else if (id == IDCANCEL_HLE) {
            g_fd.accepted = 0;
            uint32_t a[2] = { dlg, IDCANCEL_HLE };
            call_stdcall(g_hle_end_dialog, 2, a);
            ret = 1;
        }
    }
    RET(ret, 4);
}

static const win32hle_shim g_filedlg_shims[] = {
    { "hb.FileDlgProc", hb_filedlg_proc },
    { 0, 0 }
};

static void ensure_init(void) {
    if (g_inited) return;
    g_inited = 1;
    g_hle_dialog_box_indirect = find_shim(win32hle_user32, "DialogBoxIndirectParamA");
    g_hle_end_dialog          = find_shim(win32hle_user32, "EndDialog");
    if (!hle_resolve("hb.FileDlgProc"))
        win32hle_register(g_filedlg_shims);
    g_dlg_proc_va = hle_resolve("hb.FileDlgProc");
}

void filedlg_linux_set_save(const char *name, int explicit_override) {
    if (name && name[0]) g_save_name = name;
    if (explicit_override) g_save_explicit = 1;
}

void filedlg_linux_init(int headless) {
    g_headless = headless;
    ensure_init();
}

/* ---- DLGTEMPLATE builder in guest memory ---- */
typedef struct {
    uint8_t *buf;
    uint32_t off;
    uint32_t cap;
} dlg_buf_t;

static void db_u16(dlg_buf_t *b, uint16_t v) {
    if (b->off + 2 > b->cap) return;
    b->buf[b->off++] = (uint8_t)(v & 0xFFu);
    b->buf[b->off++] = (uint8_t)((v >> 8) & 0xFFu);
}
static void db_u32(dlg_buf_t *b, uint32_t v) {
    db_u16(b, (uint16_t)(v & 0xFFFFu));
    db_u16(b, (uint16_t)((v >> 16) & 0xFFFFu));
}
static void db_wstr(dlg_buf_t *b, const char *s) {
    if (s) for (; *s; s++) db_u16(b, (uint8_t)*s);
    db_u16(b, 0);
}
static void db_align4(dlg_buf_t *b) {
    while (b->off & 3u) b->buf[b->off++] = 0;
}
static void db_item(dlg_buf_t *b, uint32_t style, uint32_t exstyle,
                    int16_t x, int16_t y, int16_t cx, int16_t cy, uint16_t id,
                    const char *cls, const char *text) {
    db_align4(b);
    db_u32(b, style);
    db_u32(b, exstyle);
    db_u16(b, (uint16_t)x);
    db_u16(b, (uint16_t)y);
    db_u16(b, (uint16_t)cx);
    db_u16(b, (uint16_t)cy);
    db_u16(b, id);
    db_wstr(b, cls);
    db_wstr(b, text);
    db_u16(b, 0); /* extra creation data length = 0 */
}

static uint8_t *build_file_dialog_template(const char *caption, const char *dir_label, int save) {
    uint8_t *mem = (uint8_t *)hle_alloc(2048);
    if (!mem) return NULL;
    dlg_buf_t b = { mem, 0, 2048 };
    /* DS_MODALFRAME (0x80) | DS_CENTER (0x800) | WS_POPUP (0x80000000) | WS_CAPTION (0xC00000) | WS_SYSMENU (0x80000) | WS_VISIBLE (0x10000000) */
    db_u32(&b, 0x90C80880u);
    db_u32(&b, 0u);
    db_u16(&b, 6u);           /* 6 controls */
    db_u16(&b, 0u);           /* x */
    db_u16(&b, 0u);           /* y */
    db_u16(&b, 220u);         /* cx (330 px) */
    db_u16(&b, 156u);         /* cy (253 px) */
    db_u16(&b, 0u);           /* menu */
    db_u16(&b, 0u);           /* default #32770 class */
    db_wstr(&b, caption);

    /* 1. Directory label */
    db_item(&b, 0x50000000u /* WS_CHILD|WS_VISIBLE */, 0,
            8, 6, 204, 10, (uint16_t)IDC_DIR_LBL, "Static", dir_label);
    /* 2. File list box: WS_CHILD|WS_VISIBLE|WS_BORDER|WS_VSCROLL|WS_TABSTOP|LBS_NOTIFY|LBS_SORT */
    db_item(&b, 0x50A10003u, 0,
            8, 18, 204, 86, (uint16_t)IDC_FILE_LIST, "ListBox", "");
    /* 3. Filename label */
    db_item(&b, 0x50000000u, 0,
            8, 109, 44, 12, (uint16_t)IDC_NAME_LBL, "Static", "File name:");
    /* 4. Filename edit box: WS_CHILD|WS_VISIBLE|WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL */
    db_item(&b, 0x50810080u, 0,
            54, 107, 158, 14, (uint16_t)IDC_NAME_EDIT, "Edit", "");
    /* 5. OK (Open / Save) button: BS_DEFPUSHBUTTON */
    db_item(&b, 0x50010001u, 0,
            112, 132, 48, 16, (uint16_t)IDOK_HLE, "Button", save ? "Save" : "Open");
    /* 6. Cancel button: BS_PUSHBUTTON */
    db_item(&b, 0x50010000u, 0,
            164, 132, 48, 16, (uint16_t)IDCANCEL_HLE, "Button", "Cancel");
    return mem;
}

static int write_ofn_result(uint32_t o, uint32_t file_va, uint32_t max_chars,
                            const char *dir, const char *filename, int save) {
    char g[384], d[PATH_MAX];
    int n = snprintf(g, sizeof g, "%s\\%s", dir, filename);
    if (!file_va || n < 0 || (uint32_t)n >= max_chars || n >= (int)sizeof g) return 0;
    if (save && hle_host_path(dir, d, sizeof d) == 0 && d[0]) {
        mkdir(d, 0755);
        hle_path_changed();
    }
    strcpy((char *)hle_ptr(file_va), g);
    const char *slash = strrchr(g, '\\');
    const char *name = slash ? slash + 1 : g;
    const char *dot  = strrchr(name, '.');
    MEM16(o + 56) = (uint16_t)(name - g);                             /* nFileOffset */
    MEM16(o + 58) = (uint16_t)(dot ? (dot + 1 - g) : (int)strlen(g)); /* nFileExtension */
    if (MEM32(o + 36) && MEM32(o + 40) > strlen(name))
        strcpy((char *)hle_ptr(MEM32(o + 36)), name);                 /* lpstrFileTitle */
    fprintf(stderr, "[filedialog] %s -> %s\n", save ? "save" : "open", g);
    return 1;
}

static void run_filedialog(int save) {
    ensure_init();
    uint32_t o        = A32(0);
    uint32_t owner    = o ? MEM32(o + 4)  : 0;
    uint32_t file_va  = o ? MEM32(o + 28) : 0;
    uint32_t max_ch   = o ? MEM32(o + 32) : 0;
    const char *dir   = o && MEM32(o + 44) ? (const char *)hle_ptr(MEM32(o + 44)) : "C:\\data";
    const char *title = o && MEM32(o + 48) ? (const char *)hle_ptr(MEM32(o + 48)) : NULL;
    const char *ext   = o && MEM32(o + 60) ? (const char *)hle_ptr(MEM32(o + 60)) : "hel";

    /* Strip trailing slash from dir so "%s\\%s" never doubles it. */
    char clean_dir[256];
    snprintf(clean_dir, sizeof clean_dir, "%s", (dir && dir[0]) ? dir : "C:\\data");
    size_t dlen = strlen(clean_dir);
    while (dlen > 0 && (clean_dir[dlen - 1] == '\\' || clean_dir[dlen - 1] == '/'))
        clean_dir[--dlen] = 0;

    /* 1. Deterministic mode (--headless or explicit --save NAME). */
    if (g_headless || g_save_explicit || !g_hle_dialog_box_indirect || !g_dlg_proc_va) {
        char fname[160], full_g[384], host[PATH_MAX];
        snprintf(fname, sizeof fname, "%s.%s", g_save_name, ext && ext[0] ? ext : "hel");
        snprintf(full_g, sizeof full_g, "%s\\%s", clean_dir, fname);
        int there = hle_host_path(full_g, host, sizeof host);
        if ((!save && !there) || !write_ofn_result(o, file_va, max_ch, clean_dir, fname, save)) {
            fprintf(stderr, "[filedialog] %s %s: %s\n", save ? "save" : "open", full_g,
                    save ? "cancelled" : "not there, cancelled");
            RET(0, 1);
        }
        RET(1, 1);
    }

    /* 2. Interactive Win95 modal file dialog. */
    memset(&g_fd, 0, sizeof g_fd);
    g_fd.save = save;
    snprintf(g_fd.guest_dir, sizeof g_fd.guest_dir, "%s", clean_dir);
    snprintf(g_fd.ext, sizeof g_fd.ext, "%s", (ext && ext[0]) ? ext : "hel");
    if (hle_host_path(clean_dir, g_fd.host_dir, sizeof g_fd.host_dir) == 0 && save && g_fd.host_dir[0]) {
        mkdir(g_fd.host_dir, 0755);
        hle_path_changed();
    }

    /* Seed filename box from caller's buffer or default saved.hel. */
    if (file_va) {
        const char *cur = (const char *)hle_ptr(file_va);
        if (cur && cur[0]) {
            snprintf(g_fd.initial_name, sizeof g_fd.initial_name, "%s", cur);
            sanitize_filename(g_fd.initial_name, sizeof g_fd.initial_name, g_fd.ext);
        }
    }
    if (!g_fd.initial_name[0] && save)
        snprintf(g_fd.initial_name, sizeof g_fd.initial_name, "%s.%s", g_save_name, g_fd.ext);

    char dir_lbl[128];
    snprintf(dir_lbl, sizeof dir_lbl, "Saved games (*.%s) in %s:", g_fd.ext, clean_dir);
    const char *cap = (title && title[0]) ? title : (save ? "Save Game As" : "Open Saved Game");

    uint8_t *tmpl = build_file_dialog_template(cap, dir_lbl, save);
    if (!tmpl) RET(0, 1);

    uint32_t a[5] = { 0u, hle_va(tmpl), owner, g_dlg_proc_va, 0u };
    uint32_t rc = call_stdcall(g_hle_dialog_box_indirect, 5, a);
    hle_free(tmpl);
    hle_ui_paint_invalidate();

    if (rc == IDOK_HLE && g_fd.accepted && g_fd.chosen[0]) {
        int ok = write_ofn_result(o, file_va, max_ch, clean_dir, g_fd.chosen, save);
        RET((uint32_t)ok, 1);
    }
    fprintf(stderr, "[filedialog] %s cancelled\n", save ? "save" : "open");
    RET(0, 1);
}

void hb_GetOpenFileNameA(void) { run_filedialog(0); }
void hb_GetSaveFileNameA(void) { run_filedialog(1); }
