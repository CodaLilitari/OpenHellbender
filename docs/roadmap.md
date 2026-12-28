# Roadmap

The plan follows the path that worked for OpenJKDF2 and OpenOutwars: keep the game running while its code is replaced piece by piece, then drop the original executable entirely.

**28 December 2026.** The [standalone engine](install.md) is the default for installation,
play and fresh CMake builds. The [agent interface](agent.md) can now drive either engine.
The [recompiled edition](recompiled.md) remains the reference for behavioral comparisons
and inspection of the original game's memory.

**The original order** (22 December 2026)

1. **The new menus**, as a piece of their own that both programs can use. Done on 23 December ([usage](usage.md#menus)).
2. **[OpenHellbender's own program](#phase-4-standalone-started)**, beside the recomp. Its first milestone, flying through any of the 23 worlds without `HELLBEND.EXE`, was reached on 23 December ([standalone.md](standalone.md)), and its second and third, a mission from start to finish and the campaign, the same day.
3. **[Netcode](#phase-3-modernise-started)**, on that program: [multiplayer.md](multiplayer.md). Up to eight can fight each other in it since the evening of 23 December. The recompiled game keeps its own LAN play.

OpenHellbender starts further along that path than OpenOutwars did. OpenOutwars runs its C inside the original 32-bit program through a hook DLL. Here, sp00nznet's static recompilation already runs every function of `HELLBEND.EXE` as C on Windows and Linux ([bringup.md](bringup.md)), so the game is already ours to change, function by function, and the recomp's own builds are the reference to check each change against.

## Phase 0: survey (started)

- The retail CD's `HELLBEND.EXE` is fingerprinted: 1,685,504 bytes, SHA-256 `0044f711594744450040cefe7fee14a1e0f2c1136434fe54a680e99ea9424a5b`, linked 4 September 1996 by MS Link 3.10, MFC 4, image base `0x400000`, entry `0x4ADD30` ([README](../README.md#what-we-know-so-far)).
- To do: document the game's files (`.POD` archives, `HELLBEND.INI` and `.INF`, missions, models and textures) with a read-only tool for each; hashes for other builds.
- To do: compare the Hellbender demo with retail. It may hold things the retail game does not.

## Phase 1: map the executable (started)

The recomp's catalog finds every function (9,362 entries in the dispatch table, from 620 seeds in the RTTI of the game's C++ classes and the code they reach) and lifts each to C. What it does not do is name them: that is the [symbol map](../symbols/hellbender_retail.csv), in OpenOutwars' five-field format ([AGENTS.md](../AGENTS.md#symbols)). It starts with the joystick code found while adding mouse flying: `0x45BDE0` looks up `joyGetPosEx` on `winmm.dll`, and `0x45BF90` reads the stick through it in flight.

Next: the renderer's functions (Phase 3 needs them first), the input and the mission loop, then the rest by subsystem.

## Phase 2: replace (started)

Readable C takes the place of lifted functions one batch at a time. The build keeps each lifted body available under a different name for comparisons. Native engine code in [src/engine/math](../src/engine/math) uses ordinary C types. Adapters in [src/replace](../src/replace) translate between those types and the registers and memory of the 32-bit host.

- **Traces:** scripted, headless runs of the unmodified recomp (`--key`, `--fake-pad`, `--fake-mouse`, `--shot`) recorded tick by tick, so a run with replacements can be compared with them, as OpenOutwars does with traces of its original game. Done on Linux: `--replay` and its frame logs ([traces.md](traces.md)).
- [The ledger](replacements.md) records display list command 1, five [camera and projection](projection.md) entries, 23 [polygon, queue and scan](polygons.md) entries and the [software textured span drawer](spans.md). The geometry library builds independently on 32-bit and 64-bit systems. The game still needs the executable, the generated code and the 32-bit host.

## Phase 3: modernise (started)

Each subsystem moves behind a portable platform layer, as in OpenOutwars' Phase 3:

- **Platform:** SDL3 for the window, the keyboard and raw mouse, controllers and rebinding, and audio; it takes the place of the Win32 the game runs on today (`native32` on Windows, `win32hle` on Linux). Started on 21 December: the host in `src/portable` is a 64-bit program on SDL3, for Linux and Windows alike. The 32-bit Windows host stays until that one has proved itself on real PCs. Keys and controller buttons are set in the new menus.
- **Renderer:** the game draws its 3D in software into 8-bit pictures no larger than 640×480, or, with a 3D card, through its own Direct3D renderer. That one now runs on the runtime (`--direct3d`, [direct3d.md](direct3d.md)), and it is the road taken onto the graphics card (the SDL3 GPU API, since 22 December; the processor draws where there is no card for it). Its batches are drawn at higher resolutions there, with the 2D the CPU draws between them laid over them. [Texture packs](textures.md) replace its textures, by their file names, with bigger ones. Widescreen widens the game's own projection and view rectangle, so the view grows instead of stretching. A classic mode keeps the software look; an enhanced mode is the new one.
- **Interface:** in-game menus in place of the Windows 95 dialogs (Quick Configuration, New Game, the Options property sheet, the file dialogs). Done on 23 December, but for the recompiled game's multiplayer, which has its own windows. The menus know nothing of the recomp (`src/engine/ui`), so the standalone program takes them over as they are.
- **Network:** internet play through a lobby. It is in the [standalone program](multiplayer.md) since 23 December, which could change how the game stays in sync and hide lag: a host settles every step, and each machine flies ahead of him. The host's router is asked for [the way in](multiplayer.md#the-way-in). The [cooperative campaign](multiplayer.md#missions-together) is playable. A way in for those whose router refuses remains open. A DirectPlay-compatible transport beside it would keep the recomp's players together with it.
- **Sound:** the 11 kHz mix and the CD music, with room for HD sound packs, as OpenOutwars plans them. The standalone program has [a mixer of its own](sound.md) since 23 December: 48 kHz, the original's places, tunes and voice.

## Phase 4: standalone (started)

A 64-bit program that needs no `HELLBEND.EXE`, reading the player's own game files, on Windows, Linux and more: what OpenJKDF2 and OpenOutwars are. It grows beside the recomp and not after it, and the recomp is what it is measured with.

**How a piece gets there:**

1. It is written once, in plain C, in `src/engine`: no guest memory, no registers, no Windows.
2. An adapter in `src/replace` puts it into the running recomp, where a replay has to give the same trace as the lifted function ([traces.md](traces.md)).
3. The standalone program uses the same file.

The camera, the polygon path and the textured span drawer went this way first, then the menus, the heights of the ground, the collisions, the ship's flight, all that is shot, what the [things of a mission](things.md) do, and what [there is to do](objectives.md) in it. [standalone.md](standalone.md) has what the program does and how it is made.

**How far it is.** The game's own code is 2,331 functions, 590,789 bytes (`0x401000` to `0x4ABA10`); the rest of the executable is the C library and MFC. Two flights through all 23 missions, one in software and one in Direct3D, entered 800 of them, 287,630 bytes, so a campaign needs about half. The 97 replacements so far, with the 131 functions that only they called, stand for 114,464 bytes, 19.4% of all and 27.0% of what those flights ran. Drawing does not have to be repeated byte for byte, since the graphics card has its own way of it, and neither does loading: the readers in `src/engine/data` are compared with the original's memory instead.

**Milestones:**

1. **Fly through any of the 23 worlds**: the terrain, the sky, what stands in them, and the ship with the game's own flight model, from the player's files, on the graphics card. Done on 23 December, with doors, ground that moves and [texture packs](textures.md).
2. **Mission 1 from start to finish**: weapons, what its things do, what one picks up, objectives, winning and losing, sound and E.V.E., [the cockpit](cockpit.md). Done on 23 December, for all missions.
3. **The campaign**: all 23 missions, [films](films.md), saves. Done on 23 December: the films and the scenes between the missions, and [saved games](saves.md) of a flight as it is.
4. **Multiplayer**, with the [netcode](#phase-3-modernise-started): the three arenas, in the house or over the internet, with bots, teams and a server without a window. Done on 23 December ([multiplayer.md](multiplayer.md)), and not yet tried between two real machines.
5. **What 1996 did not have**. [The campaign with several](multiplayer.md#missions-together) began on 23 December. The host can now choose bots for missions too. A way to play over the internet independent of the router remains open.

## Alongside

- **Upstream:** fixes the faithful recomp needs go to [sp00nznet/hellbender](https://github.com/sp00nznet/hellbender) and [sp00nznet/pcrecomp](https://github.com/sp00nznet/pcrecomp) as pull requests.
