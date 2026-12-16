# Usage

Most runtime options are shared across Windows (`build\hellbender.exe`) and
Linux (`build-linux/hellbender`):

```text
--run                              launch the game (omitting it performs a map+bind dry run)
--game DIR                         game folder (default: game/)
--res WxH                          render resolution, e.g. 1280x960 (320x200..3840x2160, multiples of 4)
--scale MODE                       sharp | smooth | crt | nearest | integer
--bars MODE                        blur | black
--fullscreen | --windowed          override fullscreen state (persisted in hellbender-recomp.ini)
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
  only for now. [docs/profile-mission1.md](profile-mission1.md) is one.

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
