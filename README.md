# OpenHellbender

OpenHellbender is a standalone engine for **Hellbender** (Terminal Reality / Microsoft, 1996)
on 64-bit Windows and Linux. Fly all 23 missions from your own game files, save in mid-flight,
or [fly together](docs/multiplayer.md#missions-together) with friends and bots.

<img src="docs/screenshots/own-eyrie.jpg" alt="A ship firing over the green sea of Eyrie in the standalone engine" width="100%">

## Getting started

You need **GAME.POD** and **STARTUP.POD** from your game or its CD, and a graphics driver
with Vulkan support. The movies in `system/Story` are optional. The engine works without
`HELLBEND.EXE`. Neither the packages nor this repository include the game's data.

**Windows**

1. Open **OpenHellbender-Setup.exe** from a [standalone build](docs/install.md#windows-package).
   For a portable copy, extract **OpenHellbender-Windows-x64.zip** and open **Play OpenHellbender.exe**.
2. Select your Hellbender folder or mounted CD. If the original installer left part of the
   game on the disc, add the CD drive in the second box. Choose a separate folder for OpenHellbender.
3. Select **Install**, then **Play**. Next time, use the shortcut or **Play OpenHellbender.exe**.
   Packaged play is offline and needs no Python, compiler or administrator access.

**Linux**

From a [source checkout with the build dependencies](docs/install.md#linux), run

```sh
./setup.sh --game-dir "$HOME/HELLBEND"
"../build-standalone-linux/Play OpenHellbender.sh"
```

**Building from source on Windows**

`Setup.cmd` builds the standalone package and opens its installer.
[Build instructions, updates and troubleshooting](docs/install.md) cover both systems.

Choose **New game** at the title. Steer with the mouse or arrows, use **X** and **Z** for the throttle,
and **Esc** to skip a film or pause. **F5** makes a quick save and **F9** restores it.
Flights that you saved in 1996 are in **Load game**, too.
See [controls and options](docs/standalone.md#build-and-run), [saves](docs/saves.md) and
[multiplayer](docs/multiplayer.md).

Three optional settings work with the original game files. Under **Picture > [Final picture](docs/standalone.md#final-picture)**,
choose **Clear** for steadier detail in flight or **Lifted** to brighten shadows too.
**Sound > [HD audio](docs/sound.md#hd-audio)** covers voices, effects, music and films.
**Picture > [Cinematics](docs/films.md#cinematics)** offers a live filter or your own 4× movie pack.
All three leave the original presentation selected by default.
Try `--picture clear --audio hd --cinematics enhanced` for one session.

<table>
<tr>
<td width="50%"><img src="docs/screenshots/own-fight.jpg" alt="A fight from behind the player's ship: rockets fly between large steel boxes at two ships ahead, with the names Ada and Clio over them, under a violet sky"></td>
<td width="50%"><img src="docs/screenshots/own-lobby.png" alt="The room before a fight: arena, teams, how it is won and bots on the left; on the right the pilots with the colors of their teams, and the chosen ship as lines of green light"></td>
</tr>
</table>

## Two ways to run Hellbender

The [standalone engine](docs/standalone.md) is the default for players and new builds.
It runs the campaign, the three arenas and up to eight pilots on its own C code.
The [Windows package checks](tools/test_package_windows.py) cover installation, portable play,
updates and rollback. [Campaign tests](tools/test_own_campaign.py) check every mission with bots.
Those tests leave human playtesting, especially real controllers and different machines, open.

The [standalone agent and MCP server](docs/agent.md#standalone) can start a private flight,
step it at 60 Hz, inspect the ship and mission, take pictures and replay recorded controls.
Use `--no-gpu` on the server for state-only flight. The player needs no Python to run normally.

The [optional recompiled edition](docs/recompiled.md) keeps the original game running for
comparison, DirectPlay and [retail memory inspection](docs/agent.md#recompiled-edition). It needs the original executable.
Use **Setup-64bit.cmd**, **Setup-Recompiled.cmd** (32-bit), or **./setup.sh --recompiled**.
It has its own settings and saves as the game of 1996 does. The standalone engine
[goes on from those saves](docs/saves.md#from-the-original-game), but not the other way round.

## How the engine is being recovered

In the spirit of [OpenJKDF2](https://github.com/shinyquagsire23/OpenJKDF2) and
[OpenOutwars](https://github.com/CodaLilitari/OpenOutwars), this project started with
[sp00nznet's static recompilation](https://github.com/sp00nznet/hellbender) and
[pcrecomp](https://github.com/sp00nznet/pcrecomp). We check handwritten C against the
original game's behavior. The same engine code runs on its own and in the reference
build. The [roadmap](docs/roadmap.md) and [replacement ledger](docs/replacements.md)
track those two kinds of progress separately.

## Then and now

These comparisons show the original game and the **recompiled edition** with its modern renderer. Open a picture to see it in full.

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

## Recompilation and replacement status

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
- **Upstream:** fixes the faithful recomp needs also go to
  [sp00nznet/hellbender](https://github.com/sp00nznet/hellbender) and
  [sp00nznet/pcrecomp](https://github.com/sp00nznet/pcrecomp) as pull requests.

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
| 4. Standalone | a 64-bit program without the original executable, on more platforms | default for play, with Windows setup, a full campaign and multiplayer |

## Credits

- **Andrei Kiralv**, who leads the project.
- AI collaborators, also credited in [NOTICE](NOTICE): **Red** (Claude, by
  Anthropic), **Vespera** (Antigravity, Google DeepMind), **Coda Lilitari**
  (Coda, via OpenAI Codex) and **Muse** (Muse Spark, by Meta).
- **sp00nz** ([sp00nznet](https://github.com/sp00nznet)), whose Hellbender
  static recompilation started this project, and whose pcrecomp builds the reference host.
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
