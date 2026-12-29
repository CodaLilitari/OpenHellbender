# Bring-up: Hellbender on pcrecomp main

This file logs each wall the bring-up hit and its fix, in order. Hellbender
uses the same engine as [Fury3](https://github.com/sp00nznet/fury3), one year
newer, so Fury3's [bring-up](https://github.com/sp00nznet/fury3/blob/main/docs/bringup.md)
is the model. This file covers only where Hellbender differs.

## The copy

- **The disc:** `Hellbender.iso` is a retail disc image (volume
  `ELEKTROSON`, 1995/1996).
- **The exe:** `HELLBEND.EXE` (1,685,504 bytes) matches the one on the disc,
  byte for byte. It is not patched and has no copy protection in the file.
- **The game folder:** taken from the disc, as its setup would lay it out:
  - `HELLBEND.EXE`, `SMACKW32.DLL`, `HELLBEND.HLP`;
  - `system\GAME.POD`, `STARTUP.POD`, `HELLBEND.INI`, `HELLBEND.INF`;
  - `system\Story\`, the movies (`MSLOGO.SMK`, `HELL.SMK`, `Intro.smk`).

## 1. The lift

The old pipeline needed IDA's function list and a 507-entry import bridge
generator, `gen_imports.py`. Both are gone. pcrecomp main does it all:

- `tools/catalog.py` runs `cpp/rtti.py`, then `disasm/disasm32.py`. Hellbender
  is MFC 4 C++ (94 RTTI type descriptors), so the vtable slots go in as seeds.
- `run_lift.py` runs `drive32.lift_image`.

The first catalog had no seeds: 9,368 dispatch entries (6,442 lifted, 2,926
aliases), 87.9% byte coverage and 0 lift errors. The first run then hit
`ICALL: unresolved` at 0x0043FF70, 0x00440C00, 0x0044D530 and 0x0043B350.

- **What they are:** the CRT's static constructors. Their only references
  are the `__xc_a..__xc_z` table at the start of `.data` (0x0050002C on).
- **Why disasm32 missed them:** each one follows a C++ EH funclet that ends
  in `ret`, then MSVC's padding (`lea ecx,[ecx]`, `lea esp,[esp]`,
  `lea ebx,[ebx]`). The function before runs on through the padding and
  swallows the constructor as its own tail.
- **RTTI seeds alone did not fix it:** 620 vtable slots, but none of these
  four.
- **The fix:** `catalog.py` also seeds every pointer in data that lands just
  past such padding (1,105 of them).

With both seed sets, the initial lift had 9,361 dispatch entries, 87.9%
coverage and 0 errors, and no unresolved ICALL was left at startup. A later
exhaustive `.reloc` audit (section L17) added `0xc2 xx 00` (`ret imm16`)
boundary detection, bringing the catalog to **9,362** functions (`1,631`
padded data pointers) and **100% live callable coverage**.

Since 29 December it is **9,070**. pcrecomp's `disasm32` no longer takes the
executable's own tables for pointers, nor starts anything inside a
switch's table. 296 starts went and 4 came. Nobody calls any of those 296, and
only one has an address pointing at it, `0x4C3BAF`, from a function that nobody
calls either. [`tools/check_catalog.py`](../tools/check_catalog.py) looks at
all 35,013 direct calls and jumps and at every address in the executable:
nothing that can be called is missing, before or after.

## 2. The host (Windows)

`src/runtime/host.c` is a small `runtime/native32` host. The engine's own
imports are called as themselves, and `SMACKW32.DLL` loads from the game
folder. Two link walls:

- **`eh32.c`:** Fury3 lists `runtime/native32/eh32.c`, but that file does not
  build on main. The game's C++ EH runs through the lifted CRT, so the host
  leaves `eh32.c` out.
- **`recomp_lookup_manual`:** the generated dispatch calls it, so the host
  must define it. It returns NULL, because there are no hand-written
  functions.

The game's windows are MFC's: an `Afx:` frame titled "Hellbender", an
`MDIClient` and an `AfxFrameOrView` child.

## 3. The VGA probe

On Windows 95, `sub_00439EB0` sets a "VGA memory works" flag (0x0050D740),
then tests it with `test byte [0xA0000], 0` inside a C++ `try`. On NT the
read faults, and the `catch(...)` clears the flag. native32 does not pass
hardware faults to the guest's handlers, so the fault ended the process.

The host does the catch's work instead. On that one fault, from that one
function, it:

- clears the flag;
- commits a zeroed read-only page at 0xA0000;
- re-runs the read, which now succeeds.

`GetVersion` answers Windows 95, as Fury3's host does. The NT answer takes the
engine's DISPDIB path (`LoadModule("DISPDIB.DLL")`), which today's Windows
never draws.

## 4. Nothing activates it

On `--headless`'s private desktop no window is ever activated, so the game
never left its startup. It then read the PODs and idled. The same wall as
Fury3. When a top-level window is shown, the host posts the
`WM_ACTIVATEAPP` and `WM_ACTIVATE` that a user's click would.

## 5. The title screen

The game draws in `WM_PAINT`, after `InvalidateRect`. On the headless desktop
Windows makes no `WM_PAINT`, so nothing was drawn. The title is a 640x480
8-bit DIB, `StretchBlt`ed to MFC's view. `--shot` first saved a 32-bit shadow
of each blit to a window, because a copy of a window on that desktop is
black (section 8 replaces it with the presenter's screen).

## 6. The mission loop drew no frame

F2 opens MFC's "New Game" dialog (`CreateDialogIndirect`, logged as
`[dialog]`). Enter is "Begin Mission". The game then ran its mission loop
but never drew a frame. Speed was not the wall: a build with the generated C
at `/O2` ran three times the indirect calls per second and still showed
nothing.

- **How it was found:** `--native-trace-at 38` logs every native call for
  one second, mid-mission. The loop makes almost no native call but one:
  `RedrawWindow(view, NULL, NULL, RDW_INVALIDATE | RDW_NOERASE | RDW_UPDATENOW)`
  from `sub_0043ACD0`, once a frame.
- **The cause:** a mission frame is drawn in the view's `WM_PAINT`, which
  `RDW_UPDATENOW` sends at once on a desktop that is shown. On
  `native32_headless`'s desktop, which is never shown, every window's visible
  region is empty, so Windows sends no paint and the frame is never drawn.
  The title (section 5) was the same wall through `InvalidateRect`, and Fury3
  hit it too.
- **The fix is in the toolkit:** pcrecomp#254. In the headless child,
  `InvalidateRect`/`InvalidateRgn` post the paint and `RedrawWindow` with
  `RDW_INVALIDATE` sends it (`RDW_UPDATENOW`) or posts it. The host's own
  copies of this were dropped. The paint's clip is empty, which the game
  ignores: it blits the whole picture.

With it, the mission draws: the cockpit, the terrain and the HUD, a 320x400
8-bit picture stretched to the view.

## 7. The movies

The movies are named bare (`mslogo.smk`, `hell.smk`, `intro.smk`) and joined
to `[CD-ROM] CDROMPath` in `system\HELLBEND.INI`. The CD's setup writes the
CD's `system\Story` there; a copied game folder has it empty, so the game
skipped them. `startupPodName` and `gamePodName` are the same kind of path
(a small install leaves `GAME.POD` on the CD).

The host answers all three: when the value is empty, or names a path that is
gone, and the game folder has its own copy (`system\Story`,
`system\STARTUP.POD`, `system\GAME.POD`), that is the answer. No hand edit
of the .ini, and a real CD still wins when it is in the drive. The movies
then play after Begin Mission, logged as `[smack] SmackOpen`.

One wall on the way, in the host itself: its log hook for `SmackOpen`
(ordinal 22, set in the import table after the bind, because
`native32_redirect` sees names only) was declared `WINAPI`. This SMACKW32
(1995) exports it undecorated, as cdecl, so the hook unbalanced the stack and
the next return went to a stack address. It is cdecl now.

## 8. "Fatal error: corrupt save game file"

Some runs stopped at the title with this message, from the save game reader
`sub_0041E9E0` (a short `fread` of one of its registered blocks). It was not
the attract demo, and not the reader:

- The reader is only reached by Load Game: the file dialog, the in-game load
  menu, or MFC's "open this document" at startup, all through the path at
  0x00579888.
- At startup MFC's `ProcessShellCommand` (`sub_00455D10` is the game's
  `CCommandLineInfo` handling) takes any word of the command line that is not
  a flag as a document to open, and the game opens documents as saved games.
- The guest saw the host's own command line. In a run like
  `--shot 32 C:\netlab\hellbender-run\k32.bmp`, the last such word is the
  shot's path. When that file was left from an earlier run, the game opened
  the bitmap as a saved game, and stopped. Hence "some runs".

The fix: the host gives the game its own command line (`HELLBEND.EXE`, with
`native32_set_command_line`), as Windows would. A run whose arguments end
with an existing file's path reproduces the message without the fix, and
not with it.

## 9. The remaster

Hellbender is MFC: a frame, its MDI client, one MDI child, and the view in it
where the game draws. The presenter is pcrecomp's shared one, as for Fury3,
but on the frame, not the window the game draws in:

- **The screen:** the view's DC (`GetDC`, `BeginPaint`) is a 32-bit DIB of
  `--res` (640x480 by default). The game's 8-bit blits to it are GDI's own, so
  its palette is converted as on a real window, and so is Smacker's movie
  blit. The presenter draws it in the frame at any size.
- **Hidden children:** the MDI client is created hidden, so the frame's client
  area is the presenter's. A hidden view gets no `WM_PAINT` from Windows, so
  the host delivers it, as #254 does on the headless desktop.
- **Size:** the view hears it is `g_w` x `g_h` (`GetClientRect`, `WM_SIZE`).
- **Keys:** the view has the focus, so the presenter's keys (F9-F12,
  Alt+Enter) are handed to the frame at the message pump. The game's F4 (Full
  Screen, DirectDraw exclusive mode on a 1996 card) is the presenter's
  fullscreen, and `[Graphics] autoFullScreen` answers 0.
- **The mouse:** the presenter maps it to frame pixels, and it goes to the
  view.
- **Movies:** Smacker blits to the screen itself, past the host's hooks, so
  the presenter also draws every 33 ms with nothing new.
- **The pad and sound:** Fury3's `pad.c` and `sound.c`; the [Control]
  section is the same. The pad's keys go to the window with the focus.

`--classic` leaves the windows to the game, with the shadow for `--shot`.

## Linux: `runtime/win32hle`

The same lifted C on pcrecomp's own Win32 (`src/portable/main.c`,
`build-linux.sh`), as [Fury3's](https://github.com/sp00nznet/fury3) Linux
host: no Windows and no Wine. 350 of the game's 507 imports had an answer in
win32hle when this began; the rest bind to stubs that name themselves when
called, and most are MFC's printing and metafile calls, which the game never
makes. The walls, in order. "The toolkit" is a change to win32hle; the rest
is in the host.

### L1. The VGA probe

Section 3's wall. Here a guest fault is a host fault, so `SIGSEGV` at
0xA0000 from `sub_00439EB0` does what the game's `catch(...)` does: the flag
at 0x0050D740 is cleared, a zeroed read-only page is mapped there, and the
read runs again.

### L2. What had no answer

Each stopped the run with `unimplemented import`:

- **The toolkit:** `mciSendCommandA` (no CD audio, as `mciSendStringA`
  beside it), `GetDIBColorTable` (the colours `SetDIBColorTable` keeps, read
  back), `CharNextA`, `CharPrevA`, `CharToOemA` and `OemToCharA`,
  `SystemParametersInfoA` (`SPI_GETWORKAREA`, which MFC's `CenterWindow`
  asks before every dialog) and `TranslateMDISysAccel` (nothing taken).
- **The host:** `DragAcceptFiles` and `SetWindowContextHelpId`, with the few
  Fury3's host answers the same way (`GetLastActivePopup`, `IsIconic`,
  `GetMapMode` and the rest).

### L3. No view

The game came up with a frame, an MDI client and an MDI child, and no view:
it read the PODs and idled, with nothing to draw in.

- **The cause:** MFC's `CMDIChildWnd::OnCreate` takes the child's
  `CREATESTRUCT.lpCreateParams` as the `MDICREATESTRUCT` the frame sent with
  `WM_MDICREATE`, and reads its `CCreateContext` (the view to make) from that
  structure's `lParam`. Windows passes the structure itself; win32hle's MDI
  client passed its `lParam`. MFC then read a context from the wrong place,
  found no view class and made none.
- **The fix is in the toolkit:** the MDI client hands the child the
  `MDICREATESTRUCT`. The view (`AfxFrameOrView40s`) is then made in the
  child.

### L4. Quick Configuration

The game's start is dialog 265, "Microsoft Hellbender: Quick Configuration":
six owner-drawn buttons (New Game, Multiplayer, Restore Game, Demo, Main Menu
and Close) on a picture the game paints on the dialog, with the controls and
the difficulty beside them. `sub_00455480` opens it unless the command line
named a saved game (the path at 0x00579888, section 8) or the game was
started for a multiplayer session (0x0050D784). The frame stays hidden until
it is answered.

win32hle keeps windows and dialogs without drawing them: there is one window
surface, the SDL window's picture. So the dialog works and cannot be seen,
and the host presses one of its buttons for it (`WM_COMMAND` with the
button's id, posted as the dialog is made): `--start menu` by default, or
`new`, `multiplayer`, `restore`, `demo`, `close`; `--start dialog` leaves it
up.

### L5. The title

Section 5's wall. Under the dialog the view is hidden with its frame, and a
hidden window gets no `WM_PAINT`, in win32hle as on Windows. The host posts
the paint when the game invalidates the view (`InvalidateRect`), or sends it
for `RedrawWindow` with `RDW_UPDATENOW`, as the Windows host does. The title
is then drawn: `StretchBlt` of the 640x480 8-bit picture to the view.

### L6. Where the frame is

After the dialog the game moved its frame to a place in the tens of
millions, different each run.

- **The cause:** it centres the frame in the desktop's rectangle,
  `GetWindowRect(GetDesktopWindow())`. win32hle's desktop window was a
  handle with no rectangle, and the call failed without writing one.
- **The fix is in the toolkit:** the desktop window's rectangle is the
  screen.

On a desktop of its own 640x480 the game then takes the borderless layout
(the frame at -1,-1, 642x482, no caption and no menu bar). The host keeps the
frame at 0,0, the screen's size, and the view hears it is 640x480
(`GetClientRect`), whatever MFC's layout made it: a maximized MDI child hangs
its border over the edge, 643x483.

### L7. Enter did not begin the mission

F2 opened "New Game" (dialog 502), and Enter did nothing.

- **The keys went to the frame.** Fury3's host posts a scripted key to the
  game's window when no `DialogBoxParam` is up, and MFC's dialogs are not
  made that way (`CreateDialogIndirect` and a modal loop of its own). The
  host now gives every key to win32hle as the keyboard's
  (`hle_input_key`): it goes to the focus, the view or a dialog's control.
- **Enter pressed IDOK.** The focus is on the difficulty's combo box, and
  the default push button, "Begin Mission", has the id 6102. Windows sends
  the default button's id; win32hle sent IDOK unless the focus was on a
  button. **The fix is in the toolkit:** Enter presses the dialog's
  `BS_DEFPUSHBUTTON` when the focus is not on a push button.

With both, the mission runs: the cockpit, the terrain and the HUD, and the
ship flies by the keyboard (X and Z the throttle, the arrows, Space).

### L8. Dialogs that would wait unseen

- **Quick Help** opens over a mission when `[Help] showQuickHelpFlag` is 1,
  as the CD's .ini has it. The host answers 0.
- **The movies** are Smacker's, and `SMACKW32.DLL` is a Windows DLL: its 13
  imports are stubs here. The host answers `[CD-ROM] CDROMPath` empty, as a
  copied game folder has it, and the game plays no movie (section 7).

### L9. Save Game and Restore Game

Ctrl+S, and Restore Game, ask for a file through the file dialog
(`GetSaveFileNameA`, `GetOpenFileNameA`: `C:\data`, `*.hel`), which is not
shown either. The host answers with one file, `data\saved.hel` in the game
folder (`--save NAME` for another), and for Restore Game only when it is
there.

- Ctrl+S in mission 1 writes `data/saved.hel` (1,342,616 bytes), and the HUD
  says "Game is saved".
- A fresh run with `--start restore` opens that file and is in the mission,
  in flight, where it was saved.

### L10. Sound

win32hle's waveOut was a silent device that gave every buffer back at once,
so the game's mixer ran as fast as it could mix: a 30 s run wrote 119.5 s of
sound, and in mono, because `waveOutGetDevCapsA` wrote no capabilities to
read the channels from. **In the toolkit**
waveOut now plays through dsound.c's host streams, and each header comes
back when its buffer has been played (`waveout_selftest.c`). The game then
opens 11025 Hz, 8-bit, stereo, with a window for its `MM_WOM_DONE`
(`CALLBACK_WINDOW`).

`--wav FILE` is the Windows host's tap: a 43 s muted run into mission 1 gave
39.8 s of sound (the device opens 3 s in), the title's music and then the
mission's.

### L11. The missions, one after another

`--type TEXT@S` types letters in flight, which is how the game's cheat codes
are entered: `IMSTUCK` ends the mission as won. A run that types it every 45
seconds goes from mission to mission (the fly-out, the next world loaded,
the fly-in), with a `--shot` of each:

```
build-linux/hellbender --run --headless --mute --key 0x71@8 --key 0x0D@12 \
    --shot 30 m01.ppm --type IMSTUCK@31 --shot 75 m02.ppm --type IMSTUCK@76 ...
```

Twenty minutes of that, 26 skips: 22 missions came up one after another
and flew, each world's terrain, sky and HUD drawn, with no fault and no
message box in 1.2 billion indirect calls. In the 23rd (the enemy ship, in
space: `AUNTEM8` warps straight to it) the code brings up "Retry Mission
(Y/N)" instead, and the run went back to the title.

### In a window

The runs above are headless (SDL's dummy drivers). On an X display (Xvfb,
SDL's x11 driver and OpenGL renderer) the window shows the title and the
mission the same. The host does not hold the mouse in the window
(`hle_screen_confine(0)`): the game flies by the keyboard or a joystick, and
under Xvfb SDL's mouse rectangle ended the run with an XFIXES `BadValue`.

### L12. Drawn Win95 Dialogs, Controls, Menu Bar & `PropertySheetA`

Instead of running dialogs unseen, `win32hle` now provides an opt-in Win95 UI
compositor (`hle_ui_paint_enable(1)` in `ui_paint.c`, `comctl32_ps.c`,
`gdidc.c`, `user32.c`). Scoped window DCs (`hle_gdi_window_dc_for` /
`release`) carry immutable window origin (`base_ox/base_oy`) and clip bounds
(`wclip`) so guest `SetViewportOrgEx` / `SelectClipRgn(NULL)` never escape
their dialog or control; `owner_draw_as()` supplies a real scoped `hDC`
instead of `0x0DC00001`; `u_DrawTextA()` rasterizes text via
`hle_gdi_draw_text_rect()`; and `ui_paint.c` composites Z-ordered dialogs,
all 9 control classes (including newly registered `msctls_updown32`),
topmost ComboBox dropdowns, and the 20px Win95 Menu Bar over a saved clean
backdrop.

Live shakeout on Hellbender's real dialogs exposed six subtle walls, all
fixed in `pcrecomp/runtime/win32hle` with regression tests in
`ui_paint_selftest.c`:

- **Blank owner-draw ComboBoxes (`6002`, `6004`) on Quick Configuration `265`:**
  `CQuickCombo::DrawItem` (`sub_00442380`) called `SelectObject(hdc, &br)`,
  drew its white `Rectangle`, restored `old = stock(WHITE_BRUSH)`, and called
  `DrawTextA`. Because `g_DeleteObject()` previously allowed guest code to
  free stock handles, `g_obj[0]` (`WHITE_BRUSH`) had been reused by an 8-bpp
  Hellbender DIB; restoring `old` selected that 8-bpp bitmap into the 32-bpp
  window DC (`d->bpp = 8`), causing `draw_text_at()` to bail out. **Fix:**
  mark stock and sys-color objects `immortal` in `gdidc.c` (no-op on
  `DeleteObject`) and reject `GO_BITMAP` selection into window DCs
  (`d->win != 0`), matching Win32. Both combos now render crisp royal blue
  `Keyboard` and `Normal` text.
- **Menu Bar stuck on MFC shell Menu `128` (`File | View | Help`):** MFC
  activates its MDI child by sending `WM_MDIACTIVATE` (`0x0222`) to
  `MDICLIENT`, and `CMDIChildWnd::OnMDIActivate` then sends `WM_MDISETMENU`
  (`0x0230`) to install Hellbender's Menu `129` (`Game | View | Options |
  Help`). **Fix:** forward `WM_MDIACTIVATE(prev, child)` in `p_MDIClient`,
  track the active child for `WM_MDIGETACTIVE` (`0x0229`), and handle
  `WM_MDISETMENU` / `WM_MDIREFRESHMENU` (`0x0234`).
- **Crash clicking `Options -> Settings...`:** MFC 4.0 `_AfxGetPropSheetFont`
  (`sub_004E6DB7`) called `FindResourceA(LoadLibraryA("COMCTL32.DLL"), 1006,
  RT_DIALOG)` against a synthetic unmapped system module (`0x7E0E0000`,
  `g_mod[m].system = 1`), and `module.c:ensure_rsrc()` dereferenced
  `MEM16(base)` -> `SIGSEGV`. **Fix:** skip synthetic `g_mod[m].system`
  modules in `ensure_rsrc()`.
- **Empty 4-tab `PropertySheetA` & orphaned tab outline on Cancel:** MFC
  `CPropertyPage::PropPageCallback` relies on `PSP_USECALLBACK` (`0x80`)
  firing `PSPCB_CREATE (2)` via `PROPSHEETPAGEA.pfnCallback` (`+0x20`) to
  call `AfxHookWindowCreate` (`WH_CBT`) before `create_dialog()` runs, so
  `OnInitDialog()` populates `Game`, `Graphics`, `Sound`, and `Controls`.
  Out-of-band `WM_PAINT` on the sheet also wrote tab borders before
  `backdrop_save()`. **Fix:** invoke `PSPCB_CREATE` / `PSPCB_RELEASE` in
  `comctl32_ps.c` and restrict `sheet_paint_tabs()` to `hle_ui_in_paint_pass()`
  (`0 / 307,200` pixel diff after `Cancel` vs pre-dialog title screen).
- **Subclassed `CQuickStatic` coordinate leak, `Tab` trap, Menu Bar overlap
  & `\t` tofu glyphs:** `hle_ui_static_paint_dispatch()` lets custom
  `OnPaint` statics draw without overdrawing raw `#15,290,150,305` captions
  while chaining plain MFC `CStatic`s to default paint; `edit_proc` /
  `listbox_proc` dropped `DLGC_WANTTAB` (`0x02`) so `Tab` cycles controls;
  `hle_ui_present_frame()` prepends the 20px Win95 Menu Bar above client
  `y = 0` (`w x (h+20)` when windowed; zero-copy `w x h` when hidden,
  fullscreen, or playing an FMV) so it never covers the top 20px of Title
  artwork or cockpit HUD; `is_dialog_message()` supports `WS_GROUP`-scoped
  arrow-key cycling for radio buttons and `comctl32_ps.c` supports `Ctrl+Tab`
  / `Ctrl+Shift+Tab` tab switching; `ShowOwnedPopups` + `WM_MDIDESTROY`
  (merged from `win32hle-mfc-quit`) allow clean `Game -> Exit` and `[X]`
  shutdown; `comctl32_ps`/`smack`/`dplay1` registrations are opt-in per-title
  in `src/portable/main.c`; and `expand_tabs_clean()` expands `\t` to spaces in
  `gdidc.c`.

### L13. Clean-Room Smacker (`SMK2`/`SMK4`) Movies

`pcrecomp/runtime/win32hle/smack.c` implements all 13 `__cdecl`
`SMACKW32.DLL` ordinals (`#1,#3,#7,#8,#9,#10,#14,#15,#17,#21,#22,#28,#32`)
and undecorated names with zero external video dependencies: dynamic 16-bit
Huffman trees (`MMap`, `MClr`, `Full`, `Type`) with 3-entry MRU escape
caches, `MONO`/`FULL`/`VOID`/`SOLID` 4x4 blocks, 6-bit VGA (`0..63`) delta
palettes preloaded ahead of `SmackDoFrame` (matching `HELLBEND.EXE`'s
pre-frame `NewPalette` check), Huffman DPCM and raw PCM audio tracks routed
through `hle_audio_stream_*`, and scaled `SmackBufferBlit` onto the window
surface. Validated across all 32 retail `.SMK` files in `system/Story/`
(`21,379` frames, 0 failures) and verified live on `MSLOGO.SMK`, `TRI.SMK`,
`HELL.SMK`, `Intro.smk`, `MORBBRF.SMK`, `SHIV1IN.SMK`, `SHIV1OUT.SMK`,
`SHIV2OUT.SMK`, `ENDING.SMK`, and `CREDITS.SMK`.

### L14. Redbook CD Audio (`--cue`) & `.MOD` Fallback

Both Linux (`win32hle/winmm.c` + `runtime/cdda/cdda.c`) and Windows
(`native32/mcicd32.c` + `runtime/cdda/cdda.c`) support `--cue FILE.cue` and
automatic `*.cue` discovery in the game folder. When no disc image is
present, `mciSendCommandA` returns `MCIERR_HARDWARE` (`262`, `MCIERR_BASE + 6`) so the game falls back
cleanly to its bundled `.MOD` soundtrack. With a `.cue` loaded, `MCI_OPEN`,
`MCI_SET` (`TMSF`/`MSF`/`MILLISECONDS`), `MCI_STATUS`, `MCI_PLAY` (with
`MM_MCINOTIFY`), `MCI_STOP`, `MCI_PAUSE`, `MCI_RESUME`, and `MCI_SEEK`
stream 44.1 kHz stereo PCM cleanly (verified via DFT of Track 2's 261.63 Hz
tone in Linux `--wav` capture and live `[cdaudio] play track 2` on Windows).

### L15. Linux Remaster Parity: Pad, High-Res, F10/INI, File Dialog & WAV Flush

- **Gamepad (`src/portable/pad.c`):** `SDL_GameController` with hotplug,
  16% deadzone, focus-neutral polling, `--no-pad`, and `--fake-pad`, wired
  through `hle_joy_set_provider()` to `winmm.c` (`joyGetNumDevs`,
  `joyGetDevCapsA`, `joyGetPos`, `joyGetPosEx`) with exact parity against
  Windows `src/runtime/pad.c`.
- **Display & Settings (`src/portable/config.c` + `main.c`):** dynamic
  `--res WxH` (`320x200..3840x2160`), `--scale`, `--bars`, `--fullscreen` /
  `--windowed`, `WM_COMMAND 32787` (F4) fullscreen toggle, F10
  `hle_screen_menu()`, and `hellbender-recomp.ini` persistence.
- **Interactive File Dialog (`src/portable/filedlg.c`):** deterministic
  `--save` / `--headless` auto-answer preserved, while interactive runs open
  a drawn Win95 modal `Open Saved Game` / `Save Game As` dialog listing
  `data/*.hel`.
- **Exact `--wav` Header Flush:** `hle_exit()` calls `_exit()` on Linux, so
  `wav_close()` is now wired through `hle_on_exit` (in addition to `atexit`
  and the watchdog) with mutex protection and `hle_audio_stream_tap`
  resampling for Smacker/CDDA streams, giving exact `RIFF`/`data` byte parity.

### L16. Mission 23 (`SHIP2.LVL`) "Retry Mission (Y/N)" Root Cause & Victory

The `"Retry Mission (Y/N)"` noted in L11 was authentic original game
behavior, not a lift or runtime bug:

- Decoding the 31-entry cheat table (`0x500D68`, `sub_0040ED70`) showed
  `AUNTEM8` warps to Mission 22 (`SHIP.LVL`, Shiva 1), not Mission 23
  (`SHIP2.LVL`, Shiva 2).
- On spawning into Mission 23 motionless at 0 throttle, Shiva's point-blank
  Tall Twin Turret Gun and Bion Fighter deplete the player's shields in ~12
  seconds (`MEM32(0x5B39EC) <= 0`), exiting `sub_004816C4` via `L_00482630`,
  playing `sex.mod`, and displaying `"Retry Mission (Y/N)"` (`sub_0049A2E0`)
  — well before L11's 45-second `IMSTUCK` cadence arrived.
- With `STEROID` (invulnerability `0x5126A0`) or a fast `IMSTUCK` within 10s
  of entering `SHIP2.LVL`, the victory fly-out (`sub_0045A2A0`) completes
  cleanly through `SHIV2OUT.SMK`, `ENDING.SMK`, `CREDITS.SMK`, high score,
  and back to Title on both Linux and Windows.

### L17. 100% Live Callable Lift Coverage (`0x0049E0E0`)

An exhaustive audit of all `10,676` PE HIGHLOW `.reloc` targets into `.text`
confirmed `0` missing dispatch entries in covered `.text`, `25/25`
`IDirectPlay` proxy vtable slots present, and only **1** missed callable
function in uncovered `.text`: `0x0049E0E0` (MFC `CMDIFrameWnd`
`ID_WINDOW_NEW` command handler). It immediately followed a function ending
in `ret 4` (`c2 04 00`) with zero padding bytes, which `tools/catalog.py`'s
`_after_pad` did not recognize. Adding 4-byte-aligned `0xc2 xx 00` detection
raised seeded pointers from `1,105` to `1,631` and lifted `sub_0049E0E0`
(`9,362` functions, 0 lift errors, 0 unimplemented instructions).

### L18. Cross-Platform DirectPlay 1.0 Multiplayer (`dpwsock.dll` / `dpsocket.dll`)

`HELLBEND.EXE` embeds a static DirectPlay 1.0 proxy (`0x4efd50`, 25 outer
slots) that loads `dpwsock.dll` / `dpsocket.dll` and calls `__cdecl
CreateNewDirectPlay(LPGUID)` to obtain a shifted 24-slot inner
`CImpIDirectPlay` vtable (`+0x00..+0x5c`, where e.g. `Close` takes 2 args,
`CreatePlayer`/`CreateGroup` share slot 5 with a `bPlayer` arg, `Open` takes
3 args, and `LPDPENUMSESSIONSCALLBACK` uses DirectPlay 1.0's `(lpSDesc,
lpCtx, lpdwTimeout, dwFlags)` parameter order).

Both `pcrecomp/runtime/win32hle/dplay1_sp.c` (POSIX `poll` + `pthread`) and
`pcrecomp/runtime/native32/dplay1_sp.c` (Winsock2 `select` + `CreateThread`)
implement this exact ABI over an identical wire protocol (`DP1Q`/`DP1A` UDP
discovery on `port+1`, 16-byte LE framed TCP star on `port`, default `2300`),
hardened so UDP `DP1A` replies never leak session passwords, TCP join validates
passwords (`DPERR_INVALIDPASSWORD`), the host verifies sender player-ID
ownership per peer, all wire strings are explicitly NUL-terminated, and
listening sockets bind `127.0.0.1` loopback by default (`--mp-bind 0.0.0.0` or
`HB_MP_BIND=0.0.0.0` to opt into LAN/cross-OS hosting).

Live 2-instance testing caught a critical cross-platform bug in `Receive()`:
Hellbender passes `&g_myPlayerId` directly as `lpidTo` in
`Receive(&from, &g_myPlayerId, DPRECEIVE_TOPLAYER, ...)`. System messages
(`DPSYS_ADDPLAYER` / `DPSYS_DELETEPLAYER`) carry `m->to = 0`, which
unconditionally overwrote `g_myPlayerId` with `0`, stranding all subsequent
`DP1_W_DATA` messages. Preserving `want_to` when `m->to == 0` fixed both
platforms immediately; both Linux and Windows now run full 2-instance
loopback matches through `EnumSessions` -> `Gathering Players` + live TCP
chat -> `Receive Player Information` (3D ship selection) -> live 2-player
3D flight in `Box Forest` (`Obj: PLY | Dist: 164` with reciprocal radar
bearings on both HUDs).

## 10. Windows Parity & Win11 Fixes (`native32.c` & `src/runtime/host.c`)

Testing every feature end-to-end on Windows 11 (MSVC 19.51 / VS 18 Pro)
uncovered and fixed five Windows-specific walls:

- **W1 (`pcrecomp/runtime/native32/native32.c` `in_place_call` stack
  overflow):** scanning 24 bridge slots for any self-relative pointer
  false-positived on normal saved `ebp` / stack out-params during nested
  Win32 callbacks (`CallWindowProcA`), deducting `IN_PLACE_ROOM = 1 MB` per
  call from the 4 MB guest stack until the 4th nested callback faulted with
  `0xC0000005`. Tightened `is_in_place_arg()` to require a 4-byte-aligned
  backward self-pointer (`0x10..0x38` bytes back) pointing to a readable
  non-stack vtable of 3 valid code pointers (preserving MSVC `std::function`),
  clamped `in_place_room` against `StackLimit`, and saved/restored the x87
  control word (`fnstcw`/`fldcw`).
- **W2 (`native32.c` `native32_headless()` `-1` relaunch):** mid-mission
  `Game -> Exit` exits `-1` (`0xFFFFFFFF`), colliding with
  `native32_headless()`'s `-1` child-launch-error sentinel and relaunching a
  second copy on the real desktop. Remapped negative child exit codes into
  positive non-zero values after successful child launch.
- **W3 (`src/runtime/host.c` Win11 `UAC_InputIndicatorOverlayWnd` key
  steal):** `EnumWindows(find_window)` matched Windows 11's visible UAC
  input overlay in the process before `g_wnd`, dropping post-Quick-Config
  keys. Added `IsWindowVisible` checks in `find_dialog` and prioritized
  visible `g_wnd`.
- **W4 (`src/runtime/host.c` CLI shadowing, F4 INI save & Save/Open CWD
  drift):** intercepted `--windowed` and `--no-pad` before `present_arg()`,
  called `present_save_settings()` on F4 fullscreen toggle, and added
  `OFN_NOCHANGEDIR` + CWD save/restore in `GetOpenFileNameA` /
  `GetSaveFileNameA` (preventing `Unable to open POD file` after saving to
  `game\data\`).
- **W5 (`src/runtime/host.c` `CreateSemaphoreA` single-instance guard):**
  `HELLBEND.EXE @ 0x004398FB` enforces a single-instance named semaphore on
  real Windows, causing a second local loopback multiplayer instance to exit
  immediately. `hb_CreateSemaphoreA` scopes non-empty semaphore names by PID
  (`_%lu`), matching Linux `win32hle` and unlocking 2-instance loopback on
  Windows.

## Testing on netlab

- **Build:** on the farm, `netlab build hellbender --slot hellbender`.
- **Catalog and lift:** run in the slot's workspace on the builder.
- **Test runs:** `tools/vm.sh NAME SECS ARGS` runs the build on the test VM,
  headless and muted, under the machine's lock.
  - The game folder is `C:\netlab\hellbendergame`.
  - The log comes back to `work/runs/`.
