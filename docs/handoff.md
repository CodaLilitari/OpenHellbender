# Handoff

Where the work stands and what to pick up next. The [roadmap](roadmap.md) says why; this file says what, in order. Update it in the same commit as the work it describes.

## The goal

**First milestone set: a measured harness, the renderer mapped, and the first replacements.** By the end of it, any change to the game's code can be checked against the unmodified recomp, tick by tick, and the software renderer is understood well enough to put it on the graphics card (Phase 3), which is what higher resolutions and HD texture packs need.

## Ordered worklist

Each item lists what "done" means. Work them in order; an item may start before the one above it is finished when it does not depend on it.

1. **Tracing on Linux.** The Windows host can be built with pcrecomp's function tracing (`HELLBENDER_TRACE`, `-DRECOMP_TRACE`: `--calltrace`, `--argtrace`, `--watch`, `--poison` ...); the Linux host cannot yet. Done: `build-linux.sh` takes the same option, `src/linux/main.c` passes the options to `recomp_trace_arg`, and a traced headless run into mission 1 writes a call trace.
2. **A function profile of the game.** Done: a tool in `tools/` that turns a call trace into counts per function, per phase of a scripted run (menus, movies, flight), and a profile of a mission-1 flight committed as a doc (counts and addresses only).
3. **Renderer survey.** Done: `docs/renderer.md` describes the frame from the mission loop to the picture on screen (3D world, cockpit and HUD, the blit), the rasterizer's functions, the frame buffer and palette, and the texture formats, each claim pointing at an address or a log; the functions named in the [symbol map](../symbols/hellbender_retail.csv).
4. **The Direct3D renderer.** Done from reading: [direct3d.md](direct3d.md) maps the interfaces and methods it calls, the device features and texture formats it requires, and its execute buffers: it hands Direct3D pre-transformed, pre-lit triangles, so `IDirect3DDevice::Execute` is the seam. Seeing it run needs the runtime to answer DirectX 2 and 3, which is new code in pcrecomp's Linux layer or in this repository's host: **ask Andrei where it should live before writing it**; that run answers the doc's open questions (the cockpit in this mode, the batches of a mission frame).
5. **Deterministic replay.** The game reads the clock (`timeGetTime`, in `0x46F160` and `0x439CE0`), so two runs of one input script drift. Done: a host option that runs the game on a virtual clock advancing a fixed step per frame, with scripted input on frame numbers instead of seconds; two runs of the same script give the same frames and the same state, tick for tick.
6. **Traces.** Done: a per-tick record of the game's state (the player's position and heading at first, more as the symbol map grows) and a hash of each frame, written by a host option; a compare tool that names the first tick two traces differ at; `docs/traces.md`.
7. **The replacement mechanism.** Done: a way to build a hand-written C function in place of a lifted one (the lifter leaving it out, or the link preferring ours), documented in [replacements.md](replacements.md), with one small function replaced and its trace matching the original's. The survey's knockouts (a check at a lifted function's entry) are a start.
8. **The renderer seam.** Done: the renderer's input captured at one stable boundary for a frame (Direct3D's execute buffers, or the polygon commands, as item 4 decides), and a test tool that draws it off screen with OpenGL 3.3 or SDL3's GPU API and compares the picture with the software frame.

After 8, the next milestones come from the roadmap's Phase 3: the SDL3 platform layer, and the renderer on the graphics card at higher resolutions.

## How the work is done

- **Where:** the Linux build, in a cloud session, from the player's own game files (not in the repository). Windows runs need Andrei's PC; leave them for when he is there.
- **Checks:** every change is checked with scripted, headless runs before and after it ([usage.md](usage.md)), and later against traces.
- **Git:** one branch per worklist item, a pull request into `main` with what was done and how it was checked, merged once the checks pass. No force-pushes to `main`, no tags or releases.
- **Stop and ask Andrei** before anything outside this repository (sp00nznet's repositories, the forks' existing branches, anything on his PC), before releases, and when a choice would be hard to undo or could reasonably go either way.
- **Report** at the end of each worklist item: what was done, how it was checked, the pull request.

## Done so far

- Item 4, the Direct3D renderer, from reading: `docs/direct3d.md`, 24 names in the symbol map. Its run waits on where the DirectX 2 and 3 layer lives (asked).
- Item 3, the renderer survey: `docs/renderer.md`, 41 names in the symbol map, `tools/callgraph.py`. It found the game's Direct3D renderer, so the worklist gained item 4 (the old items 4 to 7 are now 5 to 8).
- Item 2, a function profile: `--profile` and `tools/profile.py`; `docs/profile-mission1.md` (flight is about 300 functions; the leads for the frame, a second thread's 58-a-second group, the sound and the blit are listed there).
- Item 1, tracing on Linux: `-DHELLBENDER_TRACE=ON` builds the Linux host with the tracer; a traced run reaches mission 1's flight and writes its call trace (16.9 million entries in 26 seconds).

- 15 December 2026: the repository, from sp00nznet's recomp, Vespera's Windows and Linux parity, and mouse flying; licence, `AGENTS.md`, roadmap, ledger, symbol map (the joystick code), usage.
