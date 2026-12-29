# Recompiled edition

To [play the standalone game](install.md), you need only the two archives.
This page covers the optional reference host that runs the lifted game. Use a
separate working copy for these instructions. The legacy scripts link game data and
generate a large catalog and C files inside that working copy. Keep them out of
your normal source checkout and out of any package.

Both build wrappers set `-DOHB_STANDALONE=OFF` explicitly. Pass that option if
configuring the recompiled host by hand with CMake.

## Bring your own copy

This repository contains **code, documentation, hashes** and a few
[screenshots](screenshots/README.md). It never ships the game's executable
or DLLs, its data files, art, sound, music, movies or levels. The lifted C is
generated on your machine, from your own copy, into the gitignored
`src/recomp/gen/`. You need your own
Hellbender CD, or its files copied out:

- `HELLBEND.EXE` (and `SMACKW32.DLL` for the 32-bit Windows program);
- `system\GAME.POD`, `STARTUP.POD`, `HELLBEND.INI` and `HELLBEND.INF`;
- `system\Story\` for the movies (optional);
- a Redbook `.cue`/`.bin` disc image for CD audio (optional; the game's
  `.MOD` music plays without one).

The reference executable is the retail CD's `HELLBEND.EXE`: 1,685,504 bytes,
SHA-256 `0044f711594744450040cefe7fee14a1e0f2c1136434fe54a680e99ea9424a5b`.

## Build the recompiled edition

### The setup scripts

The recompiled setup scripts clone `CodaLilitari/pcrecomp` (its branch
`win32hle-d3d-dx3`: sp00nznet's toolkit with the DirectX 2 and 3 layer) at the commit
that this version was tested with, which [launcher.json](../launcher/launcher.json) names. The
branch moves on by itself; `PCRECOMP_URL` / `PCRECOMP_BRANCH` take the newest of
theirs. A pcrecomp that is there already is only checked, for being too old. Then
the scripts link the game folder, catalog, lift, build, and create a
launcher shortcut. Setup reuses the function catalog and lift after a successful
run with matching inputs, the toolkit's own scripts among them. It always runs incremental CMake configuration and
build. Use `--force` on Linux or `-Force` on Windows to regenerate both steps.
If the two Hellbender projects are neighbours, set `PCRECOMP` separately for
each one so they use the intended toolkit branches.

Run `python -B tools/test_setup.py` to test recovery after a failed lift
with synthetic inputs. This check requires only Python. On Linux,
`tools/test_config.c` checks that writing the host settings preserves
Windows options and custom sections. Its header gives the build command.

**Windows:**

1. Use a dedicated external source copy with about 2 GB free for the lift and build.
2. Double-click one of these, or both (they share the game and the lift):
   - **`Setup-64bit.cmd`**: the 64-bit program. It starts in widescreen, at your
     window's resolution, if you have a graphics card with Vulkan; **Settings >
     Picture** has the other views. It needs
     no Visual Studio: its compiler is zig, a Python package (about 150 MB
     with CMake and Ninja, for your user only).
   - **`Setup-Recompiled.cmd`**: the 32-bit program, through Windows' own DLLs, compiled
     with Visual Studio's C++ tools (about 3 GB if you have none).

   Either takes `-GameDir D:\HELLBEND -Yes` to ask nothing.
3. Play with the shortcut it leaves in that folder: **`Hellbender 64-bit`**
   or **`Hellbender`**.

**Linux:**

```bash
./setup.sh --recompiled --game-dir ~/HELLBEND
./Hellbender.sh
```

If any build packages are missing, `setup-recompiled.sh` prints the exact `apt`, `dnf`,
or `pacman` install command and exits cleanly.

### Step by step

Windows needs git and Python 3.10+ with `pefile` and `capstone`. Clone pcrecomp
next to this folder, or set `PCRECOMP`:

```cmd
git clone -b win32hle-d3d-dx3 https://github.com/CodaLilitari/pcrecomp ..\pcrecomp
mklink /J game D:\HELLBEND
py -3 tools\catalog.py     & rem the function catalog
py -3 run_lift.py          & rem the lifted C
```

Then the 64-bit program, with zig, CMake and Ninja from Python's packages:

```cmd
py -3 tools\build_windows.py --recompiled --install     & rem build-windows\hellbender.exe
build-windows\hellbender.exe --run
```

or the 32-bit one, with Visual Studio 2022 or later and its C++ x86 tools:

```cmd
build.cmd                  & rem build\hellbender.exe
build\hellbender.exe --run
```

Linux (Debian 13, or Ubuntu 25.04 and later; `setup-recompiled.sh` lists the packages
for Ubuntu 24.04, Fedora and Arch):

```bash
sudo apt install gcc cmake ninja-build pkg-config git python3-pefile python3-capstone \
     fonts-liberation libsdl3-dev libsdl3-ttf-dev
git clone -b win32hle-d3d-dx3 https://github.com/CodaLilitari/pcrecomp ../pcrecomp
ln -s ~/HELLBEND game
python3 tools/catalog.py
python3 run_lift.py
./build-linux.sh           # build-linux/hellbender
build-linux/hellbender --run
```

The last line of `run_lift.py` should read `9070 functions in the dispatch
table, lift errors 0, unimplemented instructions 0`, with the pcrecomp that this version was
tested with ([launcher.json](../launcher/launcher.json) has the commit). `python3 tools/check_catalog.py`
says whether anything that the game can call is missing. Running any of them
without `--run` maps and binds the image (0 unresolved imports), then exits.

Where the system has no SDL3 packages (Windows, Ubuntu 24.04), the build fetches
SDL3 3.4.22 and SDL3_ttf 3.2.2 from their repositories and builds them in
(`cmake/sdl3.cmake`; `-DOHB_SDL=build` asks for that anywhere).
`BITS=32 ./build-linux.sh` builds the Linux program in 32 bits, to compare
with. `python3 tools/build_windows.py --recompiled` builds the Windows one on Linux too, and
`cmake/mingw-w64.cmake` does it with GCC.

Common trip-ups:

- On Windows, `python` may open the Microsoft Store; `py -3` does not.
- A Python installed just now needs a new terminal window before it is on
  PATH.
- A small install leaves `GAME.POD` on the CD: copy `system\GAME.POD` into
  the game folder or keep the CD mounted.

Every option, the in-game controls and the scripted test options are in
[docs/usage.md](usage.md).

## Recompiled features

- **Shared presenter & scaling:** resizable window at any
  size with sharp, smooth, CRT, nearest, or integer scaling (`--scale`),
  blur or black sidebars (`--bars`), borderless fullscreen via F11,
  Alt+Enter, or the game's own F4, settings in the game on F10, and
  persistent `hellbender-recomp.ini` ([where](usage.md#settings)).
  In the 64-bit program, toggling fullscreen or cycling
  filters saves the changed setting and keeps unrelated command-line
  overrides temporary.
- **High resolution:** `--res 1280x960` (any multiple-of-4 size up to
  `3840x2160`, or `[display] resolution` in `hellbender-recomp.ini`) for the
  picture the window shows. In software the game still draws its 3D at its
  own resolution; with `--direct3d --hires WxH` (below) the 3D is drawn at W × H.
- **The game's Direct3D renderer, higher resolutions, and Hor+ widescreen (64-bit):**
  `--direct3d` runs Hellbender's own 1996 Direct3D renderer, at 640 × 480 in
  the game's full screen, on pcrecomp's DirectX 2 and 3 layer
  ([usage](usage.md#direct3d), [direct3d.md](direct3d.md)).
  `--hires 1280x960` (or the window's own size) draws its 3D again at that
  size with the cockpit and instruments laid over it; `--wide` (defaulting to
  `1280x720`, or a wider `--hires WxH` such as `1920x1080`, `1280x800`, or
  `1680x720`) widens the 3D view horizontally with identical vertical FOV,
  keeping the 640-wide cockpit centred with plain metallic side panels and
  full-width 3D in HUD-only/chase views. **Settings > Picture** chooses them without
  options, and the picture follows the window's size then. A graphics card with
  Vulkan draws them, with smoothed edges; without one the processor does
  ([usage](usage.md#on-the-graphics-card)).
- **[HD texture packs](textures.md)** (64-bit, on the graphics card): a
  folder of PNG files with the names of the game's textures, chosen in
  **Settings > Picture** while you fly. `Make-HD-textures.cmd` makes one from your own
  game's, scaled up eight times by Real-ESRGAN on your graphics card, and
  `tools/textures.py` takes all 3,751 out as PNG files to paint over. Without a
  pack the game's textures are smoothed with mipmaps, so the distance no longer
  sparkles.
- **[Claude, Codex or a script can play](agent.md)** (64-bit, Windows and
  Linux): an MCP server and a Python interface step a private, hidden game,
  with the stick, the weapons and the menus, read the ship, the mission and what
  is around, and see the picture. `Setup-64bit.cmd` leaves a bundle that the
  Claude app installs.
- **[Menus of its own](usage.md#menus)** (64-bit), for the keyboard, the mouse
  and a controller: the title, a new game from any of the 23 missions, the saves, a
  pause in which the flight stands still, and every setting of the game's and the
  program's, the keys and the controller's buttons among them.
- **Settings that stick (64-bit):** options changed in the game are written
  back into `system\HELLBEND.INI` in place, as on Windows.
- **The game's Windows 95 dialogs, drawn (64-bit):** for multiplayer, and for the
  rest too with `--menus original`: a `win32hle` Win95 compositor drawing
  Quick Configuration (`265`, with full background artwork, owner-draw
  metallic buttons, and owner-draw combos), New Game (`502`), the
  `Game | View | Options | Help` menu bar, the 4-tab `Options -> Settings...`
  `PropertySheetA`, multiplayer setup/lobby/ship-selection dialogs, an
  interactive Save/Open file dialog, and the game's message boxes.
- **Gamepad support:** SDL3's gamepads with hotplug (64-bit) or XInput
  (32-bit) drive the game's own joystick code, so its analog flight model applies.
  In the 64-bit program they work in the menus too, and each button can hold any of
  the game's controls ([usage](usage.md#flying)).
- **Mouse flying:** in flight the pointer becomes a cross held in
  the window and the ship turns toward it; left button fire, right button
  next weapon, wheel throttle, middle button back to the crosshair; the
  arrows keep flying the ship alongside. **Settings > Controls** has its
  settings ([usage](usage.md#flying)).
- **Movies & CD audio:** automatic `system\Story` discovery when
  `HELLBEND.INI`'s `[CD-ROM] CDROMPath` is empty or points to a missing
  drive (through the game's `SMACKW32.DLL` in the 32-bit program and a
  clean-room pure-C `SMK2`/`SMK4` decoder in the 64-bit one), plus optional Redbook CD audio via
  `--cue FILE.cue` (or auto-detected `*.cue` in the game folder) with clean
  `.MOD` music fallback when no disc image is present.
- **LAN / loopback multiplayer:** cross-platform DirectPlay 1.0 Service
  Provider (`dpwsock.dll` / `dpsocket.dll`) using UDP session discovery
  (`port+1`) and a framed TCP star (`port`, default `2300`), working out of
  the box on both Linux and Windows (`--mp-host` / `--mp-port` / `--mp-bind`).
  Listening sockets bind `127.0.0.1` (loopback) by default; pass
  `--mp-bind 0.0.0.0` (or `HB_MP_BIND=0.0.0.0`) to host on LAN or cross-OS.
  A Linux and a Windows program have flown in one game, on one machine.
- **`--classic` (Windows):** the game in its original Win32 windows.
