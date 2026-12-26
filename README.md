# OpenHellbender

A reverse-engineering and reimplementation project for **Hellbender**
(Terminal Reality / Microsoft, 1996), with the goal of running it natively and
well on modern PCs, in the spirit of
[OpenJKDF2](https://github.com/shinyquagsire23/OpenJKDF2) and
[OpenOutwars](https://github.com/CodaLilitari/OpenOutwars).

It starts from [sp00nznet's static recompilation](https://github.com/sp00nznet/hellbender)
of the game's `HELLBEND.EXE`: every function of the game, lifted to C by the
[pcrecomp](https://github.com/sp00nznet/pcrecomp) toolchain, running in a
64-bit program on Linux and Windows (on SDL3 and pcrecomp's own Win32 layer,
with no Wine), or a 32-bit one through Windows' own DLLs. OpenHellbender keeps
that game running while its code is replaced, piece by piece, with readable C, and
modernised: SDL3, a renderer on the graphics card with higher resolutions and
HD texture packs, in-game menus, and new netcode. Next to it grows a program of its
own that will not need the original executable at all. The
[roadmap](docs/roadmap.md) has the plan.

## Then and now

The same moments of the same flights. Open a picture to see it in full.

<table>
<tr>
<th width="43%">The original, 640 × 480</th>
<th width="57%">OpenHellbender, 1920 × 1080</th>
</tr>
<tr>
<td><img src="docs/screenshots/chimera-1996.png" alt="Chimera in the original's picture: a ship between two volcanoes under an orange sky, in large blocks"></td>
<td><img src="docs/screenshots/chimera.jpg" alt="The same moment in widescreen: cracked rock, lava and clouds are sharp, and edges are smooth"></td>
</tr>
<tr>
<td><img src="docs/screenshots/morbos-1996.png" alt="Morbos in the original's picture: the ship fires over a landing field, beside a hillside of coarse blocks"></td>
<td><img src="docs/screenshots/morbos.jpg" alt="The same moment in widescreen, with a whole tower in view and the field's pattern in clear lines"></td>
</tr>
<tr>
<td><img src="docs/screenshots/iowah-1996.png" alt="Iowah in the original's picture: the ship over an island with buildings, in the rain"></td>
<td><img src="docs/screenshots/iowah.jpg" alt="The same moment in widescreen, with more of the island, its totem and the sea in view"></td>
</tr>
</table>

On the left is the game's own software picture. On the right is the 64-bit
program's widescreen, on the graphics card, with 8 samples of antialiasing and
the [HD textures](docs/textures.md#an-hd-pack-in-one-step) that it makes out of your
own copy.

**[New menus](docs/usage.md#menus)**, for the keyboard, the mouse and a controller,
are in the place of the Windows 95 windows:

<table>
<tr>
<td width="43%"><img src="docs/screenshots/menu-settings-1996.png" alt="The original's settings: a gray Windows 95 dialog with tabs and drop-down lists"></td>
<td width="57%"><img src="docs/screenshots/menu-settings.png" alt="The new settings: large rows on a dark panel, with a line below that explains the one chosen"></td>
</tr>
</table>
<table>
<tr>
<td width="50%"><img src="docs/screenshots/menu-title.png" alt="The new title: Continue, New game, Load game, Multiplayer, Demo, Settings and Quit beside the game's emblem"></td>
<td width="50%"><img src="docs/screenshots/menu-pause.png" alt="The new pause: Resume, Save, Load, Settings, Leave and Quit beside the mission's objectives, over the blurred flight"></td>
</tr>
</table>

[How the pictures were taken](docs/screenshots/README.md)

## Project status

- **Runs today (the recomp, extended):** from a fresh clone it catalogs and
  lifts the game (9,362 functions, 0 errors) and builds natively on Windows
  and Linux. Every mission and the ending can be reached (checked by skipping
  ahead with the game's own cheat), and movies, Redbook CD audio from a disc
  image (or the game's `.MOD` music), saves, scaling to any window size,
  controllers, mouse flying and two-player DirectPlay 1.0 on a LAN
  work. [docs/bringup.md](docs/bringup.md) logs every wall hit on Windows and
  Linux and its fix.
- **Phase 2, replacing the lifted code, has begun.** Replays on a virtual
  clock repeat exactly, traces record each frame's picture and the game's
  data, and a replaced function must give the same trace as the lifted one
  ([ledger](docs/replacements.md)). Ninety-seven game functions now have
  handwritten implementations, including the [camera](docs/projection.md),
  [polygon path](docs/polygons.md), [textured span drawer](docs/spans.md),
  all that [shoots and explodes](docs/replacements.md#the-battle), and what the
  [enemies](docs/things.md) and the [objectives](docs/objectives.md) do.
  Four of these also participate in the eleven coordinated widescreen
  hooks. A first [repair](docs/replacements.md#repairs) shows
  [two hidden photographs](docs/textures.md#two-hidden-photographs) of the game's
  makers, which the original garbles. See [the handoff](docs/handoff.md) for the
  next steps.
- **Phase 3, modernising, has begun:** higher resolutions, widescreen and
  texture packs, on the graphics card, and [new menus](docs/usage.md#menus), in a
  64-bit program on SDL3 for Linux and Windows, whose
  replays match each other byte for byte. The Windows one is new: it has flown
  the replays on a PC, on its graphics card too, and is still to be played
  there, so the 32-bit program is still there beside it.
- **Phase 4, [OpenHellbender's own program](docs/standalone.md), has begun:** it reads
  your copy's files and needs no `HELLBEND.EXE`. All 23 missions are there to fly
  and to win, with the original's flight, collisions, weapons,
  [enemies](docs/things.md), [objectives](docs/objectives.md), [sound](docs/sound.md), [films](docs/films.md) and [cockpit](docs/cockpit.md), and its own drawing, on Linux
  and Windows, and one sees [four times as far](docs/standalone.md). With [saved games](docs/saves.md)
  [the campaign is whole](docs/roadmap.md#phase-4-standalone-started), and up to eight can
  [fight each other](docs/multiplayer.md) or [fly it together](docs/multiplayer.md#missions-together), in the house or over the internet. On a real Windows it has been
  built and has drawn three missions; nobody has played it there yet, or between two real machines.
- **Upstream:** fixes the faithful recomp needs also go to
  [sp00nznet/hellbender](https://github.com/sp00nznet/hellbender) and
  [sp00nznet/pcrecomp](https://github.com/sp00nznet/pcrecomp) as pull requests.

## Build OpenHellbender's own program

<img src="docs/screenshots/own-eyrie.jpg" alt="OpenHellbender's own program: the player's ship from behind, firing, over a green sea and a lake, with two islands of rock in the air ahead and bases on top of them" width="100%">

[docs/standalone.md](docs/standalone.md#build-and-run) has the few lines for Linux and Windows.
It needs a compiler, CMake, Ninja, git, and your copy's `GAME.POD` and `STARTUP.POD`.

Choose **[Multiplayer](docs/multiplayer.md#playing)** at the title to host a game, find one in the house
or join one by its address. Up to eight pilots can fight in an arena or fly
[the campaign together](docs/multiplayer.md#missions-together). In either, the host can fill empty seats with bots.

<table>
<tr>
<td width="50%"><img src="docs/screenshots/own-fight.jpg" alt="A fight from behind the player's ship: rockets fly between large steel boxes at two ships ahead, with the names Ada and Clio over them, under a violet sky"></td>
<td width="50%"><img src="docs/screenshots/own-lobby.png" alt="The room before a fight: arena, teams, how it is won and bots on the left; on the right the pilots with the colors of their teams, and the chosen ship as lines of green light"></td>
</tr>
</table>

## Build just the geometry library

The camera, projection, polygon and span code builds on its own with CMake 3.20+
and a C11 compiler, with tests of it, of the menus and of the world's collisions.
This also works on a 64-bit machine without game files, SDL or pcrecomp. Use a
fresh directory for this build.

```sh
cmake -S . -B ../ohb-geometry -DHELLBENDER_GEOMETRY_ONLY=ON
cmake --build ../ohb-geometry --config Release
ctest --test-dir ../ohb-geometry -C Release --output-on-failure
```

The [standalone API](src/engine/renderer/polygon.h) takes an indexed face,
camera and texture mapping and returns vertices ready for scan conversion.
The [software scan API](src/engine/renderer/scan.h) turns those vertices
into pairs of edges for each row. The [comparison test](docs/polygons.md#standalone-geometry)
checks vertices, signed screen coordinates and software spans against
the running recompilation. The [span API](src/engine/renderer/span.h)
draws command 37 into an indexed row using a supplied texture page and
color tables. The game host still binds materials and selects drawers.

## Bring your own copy

This repository contains **code, documentation, hashes** and a few
[screenshots](docs/screenshots/README.md). It never ships the game's executable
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

## Getting started

### The setup scripts

Both setup scripts clone `CodaLilitari/pcrecomp` (`win32hle-d3d-dx3` by
default: `hellbender-linux-needs` and the DirectX 2 and 3 layer; override with
`PCRECOMP_URL` / `PCRECOMP_BRANCH`), verify required
runtime symbols, link the game folder, catalog, lift, build, and create a
launcher shortcut. Setup reuses the function catalog and lift after a successful
run with matching inputs. It always runs incremental CMake configuration and
build. Use `--force` on Linux or `-Force` on Windows to regenerate both steps.
If the two Hellbender projects are neighbours, set `PCRECOMP` separately for
each one so they use the intended toolkit branches.

Run `python -B tools/test_setup.py` to test recovery after a failed lift
with synthetic inputs. This check requires only Python. On Linux,
`tools/test_config.c` checks that writing the host settings preserves
Windows options and custom sections. Its header gives the build command.

**Windows:**

1. Clone or download this repository into a folder with ~2 GB free.
2. Double-click one of these, or both (they share the game and the lift):
   - **`Setup-64bit.cmd`**: the 64-bit program. It starts in widescreen, at your
     window's resolution, if you have a graphics card with Vulkan; **Settings >
     Picture** has the other views. It needs
     no Visual Studio: its compiler is zig, a Python package (about 150 MB
     with CMake and Ninja, for your user only).
   - **`Setup.cmd`**: the 32-bit program, through Windows' own DLLs, compiled
     with Visual Studio's C++ tools (about 3 GB if you have none).

   Either takes `-GameDir D:\HELLBEND -Yes` to ask nothing.
3. Play with the shortcut it leaves in that folder: **`Hellbender 64-bit`**
   or **`Hellbender`**.

**Linux:**

```bash
./setup.sh --game-dir ~/HELLBEND
./Hellbender.sh
```

If any build packages are missing, `setup.sh` prints the exact `apt`, `dnf`,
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
py -3 tools\build_windows.py --install     & rem build-windows\hellbender.exe
build-windows\hellbender.exe --run
```

or the 32-bit one, with Visual Studio 2022 or later and its C++ x86 tools:

```cmd
build.cmd                  & rem build\hellbender.exe
build\hellbender.exe --run
```

Linux (Debian 13, or Ubuntu 25.04 and later; `setup.sh` lists the packages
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

The last line of `run_lift.py` should read `9362 functions in the dispatch
table, lift errors 0, unimplemented instructions 0`. Running any of them
without `--run` maps and binds the image (0 unresolved imports), then exits.

Where the system has no SDL3 packages (Windows, Ubuntu 24.04), the build fetches
SDL3 3.4.22 and SDL3_ttf 3.2.2 from their repositories and builds them in
(`cmake/sdl3.cmake`; `-DOHB_SDL=build` asks for that anywhere).
`BITS=32 ./build-linux.sh` builds the Linux program in 32 bits, to compare
with. `python3 tools/build_windows.py` builds the Windows one on Linux too, and
`cmake/mingw-w64.cmake` does it with GCC.

Common trip-ups:

- On Windows, `python` may open the Microsoft Store; `py -3` does not.
- A Python installed just now needs a new terminal window before it is on
  PATH.
- A small install leaves `GAME.POD` on the CD: copy `system\GAME.POD` into
  the game folder or keep the CD mounted.

Every option, the in-game controls and the scripted test options are in
[docs/usage.md](docs/usage.md).

## What it adds today

- **Shared presenter & scaling:** resizable window at any
  size with sharp, smooth, CRT, nearest, or integer scaling (`--scale`),
  blur or black sidebars (`--bars`), borderless fullscreen via F11,
  Alt+Enter, or the game's own F4, settings in the game on F10, and
  persistent `hellbender-recomp.ini` ([where](docs/usage.md#settings)).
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
  ([usage](docs/usage.md#direct3d), [direct3d.md](docs/direct3d.md)).
  `--hires 1280x960` (or the window's own size) draws its 3D again at that
  size with the cockpit and instruments laid over it; `--wide` (defaulting to
  `1280x720`, or a wider `--hires WxH` such as `1920x1080`, `1280x800`, or
  `1680x720`) widens the 3D view horizontally with identical vertical FOV,
  keeping the 640-wide cockpit centred with plain metallic side panels and
  full-width 3D in HUD-only/chase views. **Settings > Picture** chooses them without
  options, and the picture follows the window's size then. A graphics card with
  Vulkan draws them, with smoothed edges; without one the processor does
  ([usage](docs/usage.md#on-the-graphics-card)).
- **[HD texture packs](docs/textures.md)** (64-bit, on the graphics card): a
  folder of PNG files with the names of the game's textures, chosen in
  **Settings > Picture** while you fly. `Make-HD-textures.cmd` makes one from your own
  game's, scaled up eight times by Real-ESRGAN on your graphics card, and
  `tools/textures.py` takes all 3,751 out as PNG files to paint over. Without a
  pack the game's textures are smoothed with mipmaps, so the distance no longer
  sparkles.
- **[Claude, Codex or a script can play](docs/agent.md)** (64-bit, Windows and
  Linux): an MCP server and a Python interface step a private, hidden game,
  with the stick, the weapons and the menus, read the ship, the mission and what
  is around, and see the picture. `Setup-64bit.cmd` leaves a bundle that the
  Claude app installs.
- **[Menus of its own](docs/usage.md#menus)** (64-bit), for the keyboard, the mouse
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
  the game's controls ([usage](docs/usage.md#flying)).
- **Mouse flying:** in flight the pointer becomes a cross held in
  the window and the ship turns toward it; left button fire, right button
  next weapon, wheel throttle, middle button back to the crosshair; the
  arrows keep flying the ship alongside. **Settings > Controls** has its
  settings ([usage](docs/usage.md#flying)).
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

## What we know so far

| | |
| --- | --- |
| Executable | `HELLBEND.EXE`, linked 4 September 1996 (PE timestamp `0x322DFC6A`) by MS Link 3.10, with MFC 4 (its window classes, such as `AfxFrameOrView40s`); image base `0x400000`, entry `0x4ADD30` |
| Graphics | 3D drawn in software, from display lists of polygons through 22 span routines, into an 8-bit picture of `gamePIXX` × `gamePIXY` (320×400 by default; 320×200 and 640×480 seen), stretched onto the window through GDI, or DirectDraw in the game's own full screen. A second renderer, Direct3D with DirectX 2 and 3's execute buffers, is there for 3D cards ([docs/renderer.md](docs/renderer.md)); it runs with `--direct3d` in the 64-bit program, at 640 × 480 in the game's own full screen ([docs/direct3d.md](docs/direct3d.md)) |
| Input | the keyboard through window messages; a joystick through WINMM: `joyGetPos`, imported, and `joyGetPosEx`, which `0x45BDE0` looks up on `winmm.dll` and `0x45BF90` reads in flight |
| Audio | one waveOut mix at 11,025 Hz, 8 bits; music from the CD's audio tracks (MCI) or `.MOD` ([docs/sound.md](docs/sound.md)) |
| Movies | Smacker (`SMACKW32.DLL`), 32 `.SMK` files in `system\Story` |
| Multiplayer | DirectPlay 1.0, with `DPWSOCK.DLL`, `DPSOCKET.DLL` and `DPSERIAL.DLL` in `system\` |
| Data | `system\GAME.POD` and `STARTUP.POD`, Terminal Reality's POD archives: textures 64×64 at 8 bits, `.ACT` palettes, a texture list per level; settings in `system\HELLBEND.INI` |

Names and findings go in the [symbol map](symbols/hellbender_retail.csv).

## Roadmap

The plan follows the path that worked for OpenJKDF2 and OpenOutwars: keep the
game running while its code is replaced piece by piece, then drop the
original executable. Details in [docs/roadmap.md](docs/roadmap.md).

| Phase | What it covers | State |
| --- | --- | --- |
| 0. Survey | fingerprint the executable, document the formats, compare the demo with retail | started: the retail executable is fingerprinted |
| 1. Map | name the recomp's functions and the game's data in the [symbol map](symbols/hellbender_retail.csv) | started: the joystick code, the renderer ([survey](docs/renderer.md)) |
| 2. Replace | readable C checked against the lifted implementation ([ledger](docs/replacements.md)) | started: 97 functions, among them the camera, the polygon path, the collisions, the ship's flight, the weapons and the enemies |
| 3. Modernise | SDL3 platform layer; a renderer on the GPU with a classic and an enhanced mode, higher resolutions and HD texture packs; in-game menus in place of the Win95 dialogs; internet play through a lobby beside DirectPlay | started: SDL3; higher resolutions, widescreen and HD texture packs on the graphics card; the menus. Internet play is in phase 4's program |
| 4. Standalone | a 64-bit program without the original executable, on more platforms | started: the whole campaign, and multiplayer; next is playing it on real machines |

## Credits

- **Andrei Kiralv**, who leads the project.
- AI collaborators, also credited in [NOTICE](NOTICE): **Red** (Claude, by
  Anthropic), **Vespera** (Antigravity, Google DeepMind), **Coda Lilitari**
  (Coda, via OpenAI Codex) and **Muse** (Muse Spark, by Meta).
- **sp00nz** ([sp00nznet](https://github.com/sp00nznet)), whose Hellbender
  static recompilation this project starts from, and whose pcrecomp it builds
  with.
- Hellbender was made by Terminal Reality and published by Microsoft.

## License

OpenHellbender is licensed under the Apache License, Version 2.0
([LICENSE](LICENSE)), with the [AI attribution addendum](LICENSE-ADDENDUM.md);
[NOTICE](NOTICE) holds the credits it protects. The project began from
sp00nznet's Hellbender recompilation, under the MIT License
([LICENSE-MIT](LICENSE-MIT), Copyright (c) 2026 sp00nz), whose notice it
keeps. Hellbender is © 1996 Microsoft Corporation and Terminal Reality, Inc.
None of its files is in this repository, nor any code generated from them. The
[screenshots](docs/screenshots/README.md) show its art: they are **not** under the
Apache License, and no license to them is granted.
