# Usage

This is about the recompiled game, which has two programs; most options are shared.
[OpenHellbender's own](standalone.md), which needs no `HELLBEND.EXE`, has its own page.

- **64-bit**, on SDL3 (`src/portable`): `build-linux/hellbender` on Linux and
  `build-windows\hellbender.exe` on Windows. Everything new goes here:
  Direct3D, higher resolutions, widescreen, replays.
- **32-bit Windows** (`src/runtime`): `build\hellbender.exe`, through Windows'
  own DLLs.

```text
--run                              launch the game (omitting it performs a map+bind dry run)
--game DIR                         game folder (default: game/)
--res WxH                          render resolution, e.g. 1280x960 (320x200..3840x2160, multiples of 4)
--scale MODE                       sharp | smooth | crt | nearest | integer
--bars MODE                        blur | black
--fullscreen | --windowed          override fullscreen state for this run
--classic                          (32-bit) use the original 1996 Win32 windows
--direct3d | --software            (64-bit) the game's own Direct3D renderer, or its software one
--hires WxH | window, --wide       (64-bit) Direct3D's 3D at that size, and widescreen (below)
--gpu | --no-gpu, --antialias N    (64-bit) those on the graphics card or not; 1, 2, 4 or 8 samples a pixel there
--menus new | original             (64-bit) OpenHellbender's menus (default), or the game's own windows of 1996
--start MODE                       (64-bit) menu (the title, the default) | new | multiplayer | restore | demo |
                                   close | dialog (Quick Configuration; the default with --menus original)
--save NAME                        (64-bit) deterministic data/NAME.hel for the game's own Save and Resume (an
                                   interactive run without it opens a drawn Win95 file dialog for them)
--cue FILE.cue                     Redbook BIN/CUE image for CD audio (also auto-detects *.cue in game/)
--no-pad                           no gamepad
--no-mouse                         no flying with the mouse (Settings > Controls; [hellbender] mouse=0)
--mp-host HOST                     DirectPlay 1.0 discovery/join host IP (or env HB_MP_HOST)
--mp-port PORT                     DirectPlay 1.0 TCP port, UDP on port+1 (default 2300; env HB_MP_PORT)
--mp-bind ADDR                     DirectPlay 1.0 host bind address (default 127.0.0.1; use 0.0.0.0 for LAN; env HB_MP_BIND)
--native-dplay                     (32-bit) bypass built-in DirectPlay 1.0 SP and load retail dpwsock.dll
--agent                            (64-bit) played by the program that starts it (docs/agent.md)
--wav FILE.wav                     record game audio to a WAV file (exact RIFF/data headers)
```

## Menus

The 64-bit program opens at a title of its own, for the keyboard, the mouse and a
controller. The game's Windows 95 windows are still there: **Settings > Game >
Menus > Original**, from the next start on, or `--menus original` for one.

- **New game** begins at any of the 23 missions, with the game's own briefing for
  each, and with the difficulty beside it.
- **Continue** goes on from the newest save, **Load game** from any. The saves are
  the game's own, `data\*.hel`. `Del` in the list deletes one, after a question.
- **The pause** is on `Esc`, `F3`, `Pause` and a controller's Start, and opens by
  itself when another window comes to the front. The flight stands still, its clock
  and its sound too. Beside the list is what the mission wants now. Save and load
  from there, or with `Ctrl+S` and `Ctrl+R`.
- **When the ship is lost** it asks whether to try again, load or leave.
- **Multiplayer** goes on in the game's own windows, and a flight against others
  does not stop for a menu.
- `Esc`, or closing the window, never loses a flight without a question.

| Key | |
| --- | --- |
| `Esc` | the pause; past a film or a briefing; back, in a menu |
| `F10` | the settings, anywhere, a film included |
| `Ctrl+S`, `Ctrl+R` | save and load, paused or in flight; there not while one of the ship's controls is on `Ctrl` |
| `F2` | a new game, at the title |
| `Ctrl+M` | no sound, and sound again |
| `F11`, `F4`, `Alt+Enter` | full screen |
| `F12` | the next scaling filter, of the game's own picture; in the bigger one from the graphics card only `Nearest` counts, which keeps the cockpit's pixels whole |

An agent, a replay and any other `--headless` run have the game's own windows.

## Flying

**The keys** are the game's, all in **Settings > Keys**, and can be changed there.
The arrows turn the ship, `X` and `Z` are the throttle, `Space` fires, `-` and `=`
choose the weapon, or a number key does. On the number pad, `7` and `9` roll, `0` and
`.` look left and right, and `-` and `+` ahead and back.

**A controller** flies with the left stick and rolls with the right one. Its buttons
hold any of the game's controls: choose one in **Settings > Keys** and press the
button.

| Button | In flight, at first | In a menu |
| --- | --- | --- |
| A, or the right trigger | fire | A: choose |
| B | next weapon | back |
| X | missile target | clear a key, or a letter of a name |
| Y | cloak | |
| the left trigger | afterburner | |
| Right and left bumper | faster and slower | the next and the last page |
| D-pad up, down | change view, next objective | up and down |
| D-pad left, right | energy to shields, to weapons | left and right |
| Left and right stick pressed | headlight, look back | |
| Back | map | |
| Start | the pause | out of the menu |

**The mouse** flies the ship too (the retail game has no mouse control). In flight
the pointer becomes a cross held in the window, and the
ship turns toward it: on the crosshair it flies straight, and the farther the
pointer is from it the faster it turns. The left button fires, the right one
picks the next weapon, the wheel moves the throttle, and the middle button
puts the pointer back on the crosshair. Menus, dialogs, Alt+Tab and the pause
give the pointer back. **Settings > Controls** turns it off, inverts it, sets its
speed, or switches to turning as the mouse moves, with the pointer hidden.

The mouse and the pad fly through the game's own joystick code, as its
Joystick controls (`[Control] joystickActive` 2), so the ship turns as far as
the stick is: 50 degrees a second at half way, 100 at the whole. Its Gamepad
controls (1), which the hosts used before 21 December, take a stick as four
keys, with nothing up to half way and the whole turn past it. The arrows fly
the ship beside either, with their own way of growing: the whole turn after
half a second.

## Settings

**Settings** is in the title's and the pause's menu, and `F10` opens it anywhere. A
line below says what each does, and why one cannot be changed just now. The game's
own settings are kept where it always had them, in `system\HELLBEND.INI`. The
program's are in `hellbender-recomp.ini`: in the folder the 64-bit program is started
from (its shortcut starts it in the repository's), and beside `build\hellbender.exe`
for the 32-bit one, whose `F10` has a list of its own. Options on the command line
count for that run only.

- **The picture**: `[display] scale`, `bars`, `fullscreen` and `resolution`, for the
  window.
- **The view** (64-bit): `[display] view=classic` (the game's software
  renderer), `direct3d` (4:3) or `wide` (as wide as the window), from the next
  run. Until you choose, it is `auto`: widescreen where a [graphics
  card](#on-the-graphics-card) can draw it, else classic. The rest acts at once:
  `lines`, the height Direct3D draws at, `window` unless set (as many as the
  window has, whatever its size becomes) or a number from 480 to 4320; `gpu`, 1
  for the graphics card; `antialias`, 1, 2, 4 or 8 samples a pixel there, 4
  unless set; `textures`, `game`, `smooth` or a [texture pack](textures.md)'s
  name, and `auto` until you choose: the pack `hd` if there is one, else
  `smooth`.
- **The mouse**: `[hellbender] mouse`, `mouse_look`, `mouse_invert` and
  `mouse_speed`, in percent.
- **A controller**: `[pad] pad` for whether it flies, `invert`, and a line for each
  button, such as `a=fire` or `back=none`: `a`, `b`, `x`, `y`, `lb`, `rb`, `lt`,
  `rt`, `ls` and `rs` (a stick pressed), `up`, `down`, `left`, `right` and `back`,
  with the names of the controls in [controls.c](../src/engine/data/controls.c).
- **The menus**: `[hellbender] menus`, `new` or `original`.

Double-clicked, or started from its shortcut, the 64-bit Windows program has
no console: it writes its log to `hellbender.log` in the folder it starts in,
and shows a message when it cannot start. The log starts with the Windows
functions the runtime does not have (`[pe] not implemented`, 88 of the 507 the
game names, for printing, metafiles and the like). The game does not call them
in any path tried; one that is called ends the program, and the log's last
lines say which.

## Scripted runs

Both programs take these:

- `--headless`: run on a private desktop (32-bit) or SDL's dummy driver (64-bit).
  In 64 bits a message box is not shown then: it goes to the log and is
  answered Cancel, No or Abort where it can be.
- `--mute` (or `PCRECOMP_MUTE=1`, 32-bit): silence audio output.
- `--watchdog S`: stop cleanly after `S` seconds, exit code 4. (3 is a crash,
  with the place in the log. When the game leaves by itself the code is the
  game's own, whatever its last message carried: 0 and 65 have been seen.)
- `--shot S FILE`: save a screenshot at second `S` (`.bmp`, 32-bit; `.ppm`, 64-bit).
- `--key VK@S[:MS]`: press (or hold for `MS` ms) virtual key `VK` at second `S`.
- `--type TEXT@S`: type characters at second `S` (e.g. cheat codes such as `STEROID`, `IMSTUCK`, `AUNTEM8`).
- `--cmd ID@S`: (32-bit) post `WM_COMMAND` `ID` at second `S`.
- `--fake-pad S MS BUTTONS LX LY RX RY LT RT`: inject scripted gamepad input.
- `--fake-mouse S MS VX VY BUTTONS`: scripted mouse in flight, moving `VX`,`VY` pixels a second of a 640x480 window, `BUTTONS` held (1 left, 2 right, 4 middle).
- `--windows`, `--trace`: (64-bit) log window tree with shots / trace HLE calls.

## Direct3D

`--direct3d` (64-bit) draws with the game's own Direct3D renderer, through the
DirectX 2 and 3 layer on pcrecomp's `win32hle-d3d-dx3` branch, instead of its
software renderer. The game uses Direct3D only in its own full screen at 640
× 480 ([direct3d.md](direct3d.md#when-it-is-used)), so the option sets the
runtime's flag (`hle_d3d_dx3`) and answers three of the game's settings as it
reads them: `useDirect3D` 1, `autoFullScreen` 1 and `preferredDisplay` 2 (640
× 480). `system\HELLBEND.INI` itself is not changed: the host does not write
back the values it answers. The window shows the game's full
screen scaled; F11 still toggles the window's own full screen. After `F1` the game
stays in its window, as the original does, and draws in software, in 4:3: `F4`
brings Direct3D and the wide view back. With `--menus original` the same goes for a
cancelled Resume Game.

- Shots (`--shot`) and replays' pictures are the game's full screen when it
  has one: a Flip is a frame.
- `--d3d-log FILE` writes a line for each batch the renderer runs (each
  `IDirect3DDevice::Execute`): the frame, the batch, its vertices and
  triangles, the ranges of its depth, `rhw`, fog and texture coordinates,
  and the render states it sets; at the end, each state's values over the
  run. With `--replay`, two runs give the same log.
- `--d3d-record F FILE` (up to 8) records frame F's batches for drawing
  elsewhere: the execute buffers as written, the textures they name, the
  state and processed vertices the frame starts with, and the target's
  picture as each batch found it and just after it ran. Frames are
  frame-log frames. `tools/d3d_draw` (a standalone OpenGL 3.3 program:
  `cmake -S tools/d3d_draw -B tools/d3d_draw/build`) draws a record off
  screen, and `tools/d3d_record_compare.py RECORD DRAWDIR` sets its
  pictures against the runtime's, batch by batch. A record holds the
  game's own textures and pictures: never commit one (`*.d3dframes` and
  `*.d3dblob` are ignored for it).
- `--hires WxH` (with `--direct3d`) draws the batches at that size —
  the window's size, for a window made to match — with the CPU's 2D
  (the cockpit, instruments, text) laid over them upscaled; the
  game's own picture is unchanged. `--hires-shot S FILE` writes that
  enhanced picture where a `--shot` writes the game's
  ([direct3d.md](direct3d.md#drawn-bigger-higher-resolutions)).
  `--hires window` follows the window: it opens at two thirds of the screen's
  height, the picture has as many lines as it, and with `--wide` it is as wide.
  **Settings > Picture** does the same.
- `--wide` (with `--direct3d`) enables true Hor+ widescreen: wider horizontal
  3D view with identical vertical FOV and zero stretching, the 640-wide
  cockpit centred with plain dark-steel side panels in full cockpit view,
  unobstructed full-screen 3D in HUD-only (`I`), HUD-off (`I`), and chase/external
  (`O`) views, and centred 4:3 with black pillars on 2D menus, briefings, and
  movies ([direct3d.md](direct3d.md#wider-view-hor-widescreen)). Pair with a
  wider `--hires WxH` (e.g. `1280x720`, `1920x1080`, `1280x800`, `1680x720`);
  without `--hires` it defaults to `1280x720` (or a wider `--res` /
  `hellbender-recomp.ini` size). A 4:3 or narrower `--hires WxH` keeps the 4:3
  view cleanly without distortion, and omitting `--wide` leaves all 4:3 paths
  unchanged. Non-headless windows open sized to `W × H` (clamped to the desktop
  if larger) with matching aspect scaling.
- `--hires` takes dimensions from 1 to 8192 per side.
  Actual allocations depend on the machine's memory. The
  widescreen projection caps the half-width at 1280 for a height of 480,
  so `--wide` rejects ratios above 16:3. Widening also needs all eleven
  [widescreen hooks](replacements.md). Omit `--wide` when comparing
  against `OHB_LIFTED=1`. A 4:3 target still allows that comparison.

### On the graphics card

What `--hires` and `--wide` draw goes to the graphics card when there is one
with Vulkan, on Linux and Windows. The first lines of the log say so:
`[gpu]`, the card, its driver and the samples a pixel. Edges are smoothed
(`--antialias`, **Settings > Picture**), and dark tones are finer than
the game's 16 bits have them. The game's own 640 × 480 picture is still the
processor's work, so the game, its replays and a `--shot` are the same either
way ([how](direct3d.md#on-the-graphics-card)).

- Without one the processor draws all of it, as `--no-gpu` asks for. When the
  picture follows the window it has 720 lines then, unless `lines` says more:
  on two cores mission 1 flies at about 15 to 25 frames a second.
- On Linux it needs SDL 3.4. Where the system's is older, CMake says so, and
  `CMAKE_ARGS=-DOHB_SDL=build ./build-linux.sh` builds one in.
- `--textures NAME`: how the textures look there, and [packs of bigger
  ones](textures.md).
- `--headless` runs leave the card alone unless `--gpu` is there.
- For tests: `HLE_GPU_ANY=1` in the environment takes a Vulkan that is itself
  software (Mesa's lavapipe), which is slower than the runtime's own drawing,
  and `HLE_GPU_DEBUG=1` turns on Vulkan's validation layer, if installed.

## Tracing

A build with pcrecomp's function tracing writes down which lifted functions
the game enters, for finding where something happens and, later, for checking
a replacement against the original. Each lifted function's entry costs a few
checks more, so it is a separate build:

```sh
BUILD_DIR=build-linux-trace CMAKE_ARGS=-DHELLBENDER_TRACE=ON ./build-linux.sh
```

On Windows, add `-DHELLBENDER_TRACE=ON` to the CMake line `build.cmd` runs.
The options are the same on both hosts (`--help` lists them):

- `--calltrace FILE`: every lifted function's entry, one line each with the
  thread: `260 004ADD30`. A run into mission 1's flight (26 seconds) writes
  about 17 million lines, 220 MB.
- `--firsthit LO HI`: the first entry to each function between `LO` and `HI`,
  in order, on stderr: did the game ever get here, and in what order.
- `--argtrace VA`: one line for each entry to `VA`, with its first three
  stack arguments.
- `--watch VA` (and `--watchspan LO HI`): the registers, the arguments and the
  object `ecx` points at, on each entry to `VA`.
- `--argobj VA N`, `--chase VA OFFSETS`: the object an argument points at; a
  chain of pointers from `ecx`.
- `--poison ADDR` (and `--poisonval V`): every change to the dword at `ADDR`,
  with the function it changed in.
- `--poke ADDR VAL VA`: write one byte at `ADDR` on the first entry to `VA`.

- `--profile FILE` (and `--profile-every MS`): how often each lifted
  function is entered, an interval at a time (default a second), apart for
  the game's first thread and the others. `tools/profile.py` reads it:
  phases, the busiest functions, the ones a phase starts entering, and
  steady rates (`--steady`), which show the frame and tick rates. Linux
  only for now. During replay, the virtual clock writes each interval
  on the main thread. Real-time profiling uses a separate thread.
  [Mission 1 profile](profile-mission1.md) gives an example.

`tools/callgraph.py` needs no special build: it reads the call graph from
the lifted C (`src/recomp/gen`), naming imports from the exe's import table,
and takes a profile for rates (`callees`, `callers`, `imports`,
`who-imports`, `info`; `--help`).

A fault prints the last 1024 functions entered, too. For example, the
functions the game enters, in order, from the start into mission 1:

```sh
K=""; for t in 6 8 10 12 14 16 18; do K="$K --key 0x1B@$t"; done
build-linux-trace/hellbender --run --headless --mute --start new \
    --key 0x0D@3 $K --watchdog 26 --firsthit 0x401000 0x4E0000
```

## Replays

`--replay` runs the game on a virtual clock, so that two runs of one script
are the same run, frame for frame (the 64-bit program, on Linux and Windows,
any build):

```sh
K=""; for t in 6 8 10 12 14 16 18; do K="$K --key 0x1B@$t"; done
build-linux/hellbender --run --headless --mute --start new --key 0x0D@3 $K \
    --watchdog 25 --replay --frame-log run.frames
```

- **What moves the clock**: a picture reaching the window (`--replay-step
  MS`, default 16.667; a GDI blit, or a Flip in the game's own full screen
  under `--direct3d`), the game's thread finding its message queue empty
  (1 ms), reading the time (20 µs: `0x41F510` waits for the clock to move,
  reading it in a loop), or sleeping. `timeGetTime`, `GetTickCount`, the
  date (1 November 1996 at noon, plus the virtual time) and the runtime's
  own clock read it.
- **Threads**: the game's other thread, the sound thread, runs only when the
  clock passes the end of its 50 ms sleep, while the game's thread waits.
- **Sound**: each waveOut buffer is done as soon as it is written; nothing
  plays.
- **Memory**: the game's heap is one of its own (`src/portable/replay_heap.c`),
  at `0x40000000`, its blocks handed out in the order the game asks and
  zeroed. The runtime's heap is the host's `malloc`, where a block lands and
  what it held before depend on the host's own allocations, its environment
  and its build: one more environment variable, or a replaced function, used
  to move every pointer in the game's data, and the game reads some blocks
  before writing them. The game's own thread has an arena of the heap to
  itself, and every other thread shares a second one: a thread entering the
  game's code for the first time takes its thread block at a moment that
  varies, and with one arena it reordered the game's next blocks of that
  size (in about one run in three on the cloud machine, three of the files
  `0x431110` loads came back in another order; more often under WSL).
- **The script**: `--key`, `--type`, `--shot` and `--watchdog` take virtual
  seconds, and happen on the game's thread; the run ends at the watchdog's
  second, exit code 4. The real watchdog stays, 20 times longer plus a
  minute, as a guard.
- **Addresses**: in 64 bits all the game can point at is in one block of
  4 GB, always at the same place. A 32-bit build restarts itself without
  address randomisation for the same end.
- **Sines**: the FPU's sine, cosine and arctangent, which every C library
  rounds in its own way, are the project's own (`src/engine/math/trig.c`), so
  Linux and Windows give the same log, byte for byte.
- **`--frame-log FILE`**: a line a frame with its virtual time, a hash of the
  picture (the window's, or the game's full screen when it has one), a hash of the game's data and the dwords `--trace-dword`
  watches; `--state-dump F FILE` writes the game's data at frame `F`.
  `tools/trace_compare.py` compares two logs or two dumps; the format and the
  checks are in [traces.md](traces.md). Use the same settings, game files
  and movies for both runs.
- **Settings**: the game reads and writes `system\HELLBEND.INI`, the only
  HELLBEND.INI it opens. The runtime writes it in place, as Windows does
  (it used to append every write, and the file grew each run), and the
  host does not write back the values it answers itself: `autoFullScreen`
  and the `[CD-ROM]` paths always, `showQuickHelpFlag` when headless,
  `joystickActive` with a pad, and `useDirect3D` and `preferredDisplay`
  under `--direct3d`. A run leaves the file as it found it unless an option
  is changed in the game, or there is a stick, whose range the game writes
  down (`xStickMax` and the like); start comparable runs from the same copy.
- `OHB_REPLAY_LOG=1` logs every message the game's thread takes, with its
  virtual time.

With all 32 Story movies, the script above gives 512 frames in 25 virtual seconds, about 40 seconds on
a two-core cloud machine, flying in mission 1 from the 16th second.
