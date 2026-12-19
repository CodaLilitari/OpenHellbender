# Usage

Most runtime options are shared across Windows (`build\hellbender.exe`) and
Linux (`build-linux/hellbender`):

```text
--run                              launch the game (omitting it performs a map+bind dry run)
--game DIR                         game folder (default: game/)
--res WxH                          render resolution, e.g. 1280x960 (320x200..3840x2160, multiples of 4)
--scale MODE                       sharp | smooth | crt | nearest | integer
--bars MODE                        blur | black
--fullscreen | --windowed          override fullscreen state for this run
--classic                          (Windows) use the original 1996 Win32 windows
--start MODE                       (Linux) dialog (default: drawn Quick Config 265) | menu | new |
                                   multiplayer | restore | demo | close
--save NAME                        (Linux) deterministic data/NAME.hel for Save/Restore (interactive
                                   runs without --save open a drawn Win95 file dialog)
--cue FILE.cue                     Redbook BIN/CUE image for CD audio (also auto-detects *.cue in game/)
--no-pad                           disable XInput / SDL2 gamepad provider
--no-mouse                         (Windows) no flying with the mouse (F10 > Mouse; [hellbender] mouse=0)
--mp-host HOST                     DirectPlay 1.0 discovery/join host IP (or env HB_MP_HOST)
--mp-port PORT                     DirectPlay 1.0 TCP port, UDP on port+1 (default 2300; env HB_MP_PORT)
--mp-bind ADDR                     DirectPlay 1.0 host bind address (default 127.0.0.1; use 0.0.0.0 for LAN; env HB_MP_BIND)
--native-dplay                     (Windows) bypass built-in DirectPlay 1.0 SP and load retail dpwsock.dll
--wav FILE.wav                     record game audio to a WAV file (exact RIFF/data headers)
```

In-game controls: `F2` New Game, `Enter` Begin Mission, `Esc` skip movie /
End Game in flight, `Arrows` pitch/yaw, `X`/`Z` throttle, `Space` fire,
`Ctrl+S` save, `F4`/`F11`/`Alt+Enter` fullscreen, `F10` remaster settings,
`F12` cycle scaling filter.

The mouse flies the ship on Windows (the game itself never had mouse
control). In flight the pointer becomes a cross held in the window, and the
ship turns toward it: on the crosshair it flies straight, and the farther the
pointer is from it the faster it turns. The left button fires, the right one
picks the next weapon, the wheel moves the throttle, and the middle button
puts the pointer back on the crosshair. Menus, dialogs, Alt+Tab and the pause
give the pointer back. `F10 > Mouse` turns it off, inverts it, sets its speed,
or switches to turning as the mouse moves, with the pointer hidden (saved in
`hellbender-recomp.ini`'s `[hellbender]`: `mouse`, `mouse_look`,
`mouse_invert`, `mouse_speed` in percent). It works through the game's own
joystick code, together with the pad and the arrows, which keep flying the
ship when the game reads the joystick.

Headless & automated test options (supported on both hosts):

- `--headless`: run on a private desktop (Windows) or dummy SDL driver (Linux).
- `--mute` (or `PCRECOMP_MUTE=1` on Windows): silence audio output.
- `--watchdog S`: stop cleanly after `S` seconds.
- `--shot S FILE`: save a screenshot at second `S` (`.bmp` on Windows, `.ppm` on Linux).
- `--key VK@S[:MS]`: press (or hold for `MS` ms) virtual key `VK` at second `S`.
- `--type TEXT@S`: type characters at second `S` (e.g. cheat codes such as `STEROID`, `IMSTUCK`, `AUNTEM8`).
- `--cmd ID@S`: (Windows) post `WM_COMMAND` `ID` at second `S`.
- `--fake-pad S MS BUTTONS LX LY RX RY LT RT`: inject scripted gamepad input.
- `--fake-mouse S MS VX VY BUTTONS`: (Windows) scripted mouse in flight, moving `VX`,`VY` pixels a second of a 640x480 window, `BUTTONS` held (1 left, 2 right, 4 middle).
- `--windows`, `--trace`: (Linux) log window tree with shots / trace HLE calls.

## Direct3D

`--direct3d` (Linux) draws with the game's own Direct3D renderer, through the
DirectX 2 and 3 layer on pcrecomp's `win32hle-d3d-dx3` branch, instead of its
software renderer. The game uses Direct3D only in its own full screen at 640
× 480 ([direct3d.md](direct3d.md#when-it-is-used)), so the option sets the
runtime's flag (`hle_d3d_dx3`) and answers three of the game's settings as it
reads them: `useDirect3D` 1, `autoFullScreen` 1 and `preferredDisplay` 2 (640
× 480). `system\HELLBEND.INI` itself is not changed: the host does not write
back the values it answers. The window shows the game's full
screen scaled; F11 still toggles the window's own full screen.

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
- The Linux host accepts `--hires` dimensions from 1 to 8192 per side.
  Actual allocations depend on the available 32-bit address space. The
  widescreen projection caps the half-width at 1280 for a height of 480,
  so `--wide` rejects ratios above 16:3. Widening also needs all ten
  [widescreen hooks](replacements.md). Omit `--wide` when comparing
  against `OHB_LIFTED=1`. A 4:3 target still allows that comparison.

On the cloud machine (two cores, no graphics card) mission 1 flies at about
15 to 25 frames a second this way, a frame mostly three or four batches, drawn
by the runtime's software rasteriser (its Vulkan back end is not turned on by
this host yet).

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
are the same run, frame for frame (Linux host, any build):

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
- **Memory**: the game's heap is one of its own (`src/linux/replay_heap.c`),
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
- **Addresses**: the host restarts itself without address randomisation, so
  the rest of memory (thread stacks, the runtime's own mappings) lands in the
  same places each run too.
- **`--frame-log FILE`**: a line a frame with its virtual time, a hash of the
  picture (the window's, or the game's full screen when it has one), a hash of the game's data and the dwords `--trace-dword`
  watches; `--state-dump F FILE` writes the game's data at frame `F`.
  `tools/trace_compare.py` compares two logs or two dumps; the format and the
  checks are in [traces.md](traces.md). Use the same settings, game files
  and movies for both runs. Moving host pointers can affect data hashes
  across builds.
- **Settings**: the game reads and writes `system\HELLBEND.INI`, the only
  HELLBEND.INI it opens. The runtime writes it in place, as Windows does
  (it used to append every write, and the file grew each run), and the
  host does not write back the values it answers itself: `autoFullScreen`
  and the `[CD-ROM]` paths always, `showQuickHelpFlag` when headless,
  `joystickActive` with a pad, and `useDirect3D` and `preferredDisplay`
  under `--direct3d`. A run leaves the file as it found it unless an option
  is changed in the game; start comparable runs from the same copy.
- `OHB_REPLAY_LOG=1` logs every message the game's thread takes, with its
  virtual time.

With all 32 Story movies, the script above gives 512 frames in 25 virtual seconds, about 40 seconds on
a two-core cloud machine, flying in mission 1 from the 16th second.
