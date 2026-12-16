# Handoff

Where the work stands and what to pick up next. The [roadmap](roadmap.md) says why; this file says what, in order. Update it in the same commit as the work it describes.

## The goal

**First milestone set: a measured harness, the renderer mapped, and the first replacements.** By the end of it, any change to the game's code can be checked against the unmodified recomp, tick by tick, and the software renderer is understood well enough to put it on the graphics card (Phase 3), which is what higher resolutions and HD texture packs need.

## Ordered worklist

Each item lists what "done" means. Work them in order; an item may start before the one above it is finished when it does not depend on it.

1. **Tracing on Linux.** The Windows host can be built with pcrecomp's function tracing (`HELLBENDER_TRACE`, `-DRECOMP_TRACE`: `--calltrace`, `--argtrace`, `--watch`, `--poison` ...); the Linux host cannot yet. Done: `build-linux.sh` takes the same option, `src/linux/main.c` passes the options to `recomp_trace_arg`, and a traced headless run into mission 1 writes a call trace.
2. **A function profile of the game.** Done: a tool in `tools/` that turns a call trace into counts per function, per phase of a scripted run (menus, movies, flight), and a profile of a mission-1 flight committed as a doc (counts and addresses only).
3. **Renderer survey.** Done: `docs/renderer.md` describes the frame from the mission loop to the picture on screen (3D world, cockpit and HUD, the blit), the rasterizer's functions, the frame buffer and palette, and the texture formats, each claim pointing at an address or a log; the functions named in the [symbol map](../symbols/hellbender_retail.csv).
4. **The Direct3D renderer.** Done from reading: [direct3d.md](direct3d.md) maps the interfaces and methods it calls, the device features and texture formats it requires, and its execute buffers: it hands Direct3D pre-transformed, pre-lit triangles, so `IDirect3DDevice::Execute` is the seam. Seeing it run needs the runtime to answer DirectX 2 and 3. Andrei left where it lives to us (15 December): the generic part (the interfaces, execute buffers, drawing through the GPU back ends) goes on a new branch of the CodaLilitari/pcrecomp fork, and Hellbender's part (HD packs keyed by texture file name, the resolution and look settings, the cockpit's composing) in this repository's host, through hooks the layer offers. Nothing goes to sp00nznet's pcrecomp without asking him. That run answers the doc's open questions (the cockpit in this mode, the batches of a mission frame); it belongs with item 8.
5. **Deterministic replay.** Done: `--replay` (`src/linux/replay.c`, [usage](usage.md#replays)): a virtual clock moved by the frames, the empty message queues and the clock reads; the sound thread in turn; the script at virtual seconds on the game's thread; no address randomisation. Two runs into mission 1's flight give the same 512 frames, the same messages and the same game data; a traced build gives the same frames. Virtual seconds stand in for frame numbers: the clock is the same each run, so they are as exact.
6. **Traces.** Done: the replay frame log hashes the picture and the game's data each frame and watches chosen dwords (`--trace-dword`); `--state-dump` writes the data at a frame; `tools/trace_compare.py` names the first frame two traces part at, and what two dumps differ in; [traces.md](traces.md). The plain and the traced builds give the same trace. The player's position is not found yet (traces.md says what was tried); the watched defaults are three guesses that move with the controls.
7. **The replacement mechanism.** Done: `src/replace/XXXXXXXX_name.c` defines `sub_XXXXXXXX`; `tools/replacements.py` (run by CMake and after each lift) renames the lifted body `sub_XXXXXXXX_lifted`; `OHB_LIFTED` runs the lifted body instead, to compare in one build; [replacements.md](replacements.md) has the rules and the ledger. The first, display list command 1 (`0x4564B0`), gives the same trace as the lifted body, on the plain and the traced builds.
8. **The renderer seam: the game's Direct3D on the runtime.** In three steps, each its own pull request:
   - **8a, pcrecomp (a new branch of the CodaLilitari/pcrecomp fork, from `hellbender-linux-needs`; nothing to sp00nznet):** DirectX 2 and 3's Direct3D in `runtime/win32hle`, beside `d3d.c`'s DirectX 6: `IDirect3D` (from `IDirectDraw::QueryInterface`, `EnumDevices` offering one hardware device with what [direct3d.md](direct3d.md) lists), `IDirect3DDevice` (from the back buffer's `QueryInterface`), `IDirect3DViewport`, `IDirect3DExecuteBuffer` (`Lock`, `Unlock`, `SetExecuteData`), `IDirect3DTexture` (`GetHandle`, `Load`), and `Execute` turning `D3DOP_PROCESSVERTICES` (copy), `D3DOP_STATERENDER`, `D3DOP_TRIANGLE` and `D3DOP_EXIT` into `d3d.c`'s triangles (its software, Vulkan and Metal back ends). `DDCAPS_3D` is reported only when a host asks (a flag), so other games see no change. Selftests in the style of `ddraw_selftest.c`. Done: the selftests pass, and Hellbender with `useDirect3D=1` draws its 3D this way.
   - **8b, here:** build against that branch; a host option for the Direct3D path (setting `useDirect3D` and the runtime's flag); `--replay` traces of it; the open questions in direct3d.md answered (the cockpit, the batches of a frame) and the doc updated.
   - **8c, here:** record `Execute` calls (the seam) for chosen frames, and a tool that draws them off screen with OpenGL 3.3 or SDL3's GPU API and compares the picture with the runtime's.

After 8, the next milestones come from the roadmap's Phase 3: the SDL3 platform layer, and the renderer on the graphics card at higher resolutions.

## How the work is done

- **Where:** the Linux build, in a cloud session, from the player's own game files (not in the repository). Windows runs need Andrei's PC; leave them for when he is there.
- **Checks:** every change is checked with scripted, headless runs before and after it ([usage.md](usage.md)), and later against traces.
- **Git:** one branch per worklist item, a pull request into `main` with what was done and how it was checked, merged once the checks pass. No force-pushes to `main`, no tags or releases.
- **Stop and ask Andrei** before anything outside this repository (sp00nznet's repositories, the forks' existing branches, anything on his PC), before releases, and when a choice would be hard to undo or could reasonably go either way.
- **Report** at the end of each worklist item: what was done, how it was checked, the pull request.

## Done so far

- Item 7, the replacement mechanism: `src/replace`, `tools/replacements.py`, `OHB_LIFTED`; display list command 1 replaced and checked. On the way, replays got a heap of their own at a fixed address: the host's environment and its build had moved the game's pointers, and its stale memory had reached the game's state.
- Item 6, traces: data hashes and watched dwords in the frame log, state dumps, `tools/trace_compare.py`, `docs/traces.md`; the same trace on two builds.
- Item 5, deterministic replay: `--replay`, `--frame-log`; two runs into mission 1's flight match frame for frame, and in the game's data. Found on the way: the second thread is the sound thread (`0x46F750`), and `0x41F510` waits for the clock to tick.
- Item 4, the Direct3D renderer, from reading: `docs/direct3d.md`, 24 names in the symbol map. Where the DirectX 2 and 3 layer lives is settled (above).
- Item 3, the renderer survey: `docs/renderer.md`, 41 names in the symbol map, `tools/callgraph.py`. It found the game's Direct3D renderer, so the worklist gained item 4 (the old items 4 to 7 are now 5 to 8).
- Item 2, a function profile: `--profile` and `tools/profile.py`; `docs/profile-mission1.md` (flight is about 300 functions; the leads for the frame, a second thread's 58-a-second group, the sound and the blit are listed there).
- Item 1, tracing on Linux: `-DHELLBENDER_TRACE=ON` builds the Linux host with the tracer; a traced run reaches mission 1's flight and writes its call trace (16.9 million entries in 26 seconds).

- 15 December 2026: the repository, from sp00nznet's recomp, Vespera's Windows and Linux parity, and mouse flying; licence, `AGENTS.md`, roadmap, ledger, symbol map (the joystick code), usage.
