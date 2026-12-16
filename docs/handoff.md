# Handoff

Where the work stands and what to pick up next. The [roadmap](roadmap.md) says why; this file says what, in order. Update it in the same commit as the work it describes.

## Handoff note: 16 December 2026, before widescreen

Item 8 is done, and the first of Andrei's two Phase 3 goals (higher
resolutions) is in. Muse Code did item 8c and the higher resolutions on
his PC (WSL); Claude checked both on the cloud machine, made the higher
resolutions about twice as fast, made replays repeat exactly, and fixed
the settings file. The next item is **widescreen** (below).

**Where things are**

- This repository: `main` at the merge of PR #14. No pull request is open.
- The toolkit: [CodaLilitari/pcrecomp](https://github.com/CodaLilitari/pcrecomp), branch `win32hle-d3d-dx3`, at `007d9dd`. It is `hellbender-linux-needs` (`576c899`) plus:
  - the DirectX 2 and 3 layer (`a8b0c75`);
  - `hle_d3d_execute_hook` (`89289d1`);
  - a recorder's helpers (`0910aa3`);
  - enhanced rendering, `hle_d3d_render_size` (`e75a478`), made faster in `1fc5d0d`;
  - the in-place `.ini` writer (`007d9dd`).

  Nothing of it went to sp00nznet.
- The fork's other branches were not touched, the four open upstream ones included: `linux-win32hle`, `win32hle-mfc-mdi`, `win32hle-waveout`, `selftests-pkgconf-depth`.
- Both repositories are public, as Andrei wants them.

**How to run it.** Set up as the README's Linux steps say (or `./setup.sh`, which clones the toolkit at `win32hle-d3d-dx3` into `../pcrecomp` and checks it is new enough), then:

```sh
./build-linux.sh
K=""; for t in 6 8 10 12 14 16 18; do K="$K --key 0x1B@$t"; done
build-linux/hellbender --run --headless --mute --direct3d --hires 1280x960 --start new \
    --key 0x0D@3 $K --key 0x58@30:6000 --key 0x27@38:1500 --watchdog 45 --replay \
    --frame-log d3d.frames --d3d-log d3d.log --shot 44 d3d44.ppm --hires-shot 44 hires44.ppm
```

Without `--headless` the window shows the 1280 × 960 picture. The game keeps its settings in `system\HELLBEND.INI`, the only HELLBEND.INI it opens; start comparable runs from the same copy of it (a run leaves it as it found it).

**The references**, on the cloud machine, the build at PR #14:

- The software replay (the script in [usage](usage.md#replays)) ends at 512 frames with data `a877c11b02f024d1`.
- With `--direct3d` and the throttle held from second 20 (`--key 0x58@20:3000`): 740 frames and `763acfa0a81253f3`. Two runs give the same frame log and the same `--d3d-log`, and `--hires` leaves both unchanged.
- Data hashes compare within one build of the host. The one pointer into the host in the game's data (`p_joyGetPosEx`) moves when the host's shims change ([traces.md](traces.md)); across such builds, compare pictures or dumps.
- Records of frames 1249 and 1706 (the 45-second run above) match the off-screen drawing batch by batch: 47 and 3 pixels a step out in the world batch, the rest exact ([direct3d.md](direct3d.md#recorded-and-drawn-again-item-8c)). That is the same on the PC's WSL and the cloud machine.
- The runtime's selftests (`runtime/win32hle/build_selftests.sh` in pcrecomp): 27, all passing on 32-bit. The 64-bit build fails on the cloud machine with or without these changes.

**What to know before going on** ([direct3d.md](direct3d.md#what-a-run-shows) has the evidence):

- The game uses Direct3D only in its own full screen at 640 × 480. `--direct3d` answers `useDirect3D` 1, `autoFullScreen` 1 and `preferredDisplay` 2 for that, and never writes them into the settings file.
- In that mode a Flip is a frame. `HLE_D3DFPS` counts scenes, one per `Execute`; a frame in flight mostly has three or four.
- In flight that is about 15 to 25 frames a second on the cloud machine (two cores, software, no graphics card). At `--hires 1280x960` a 25-second replay takes about three times as long as without it: the rest is four times the pixels in software, which the graphics card is for.
- Direct3D draws the world, and in small batches the radar's disc, the weapon's picture and the radar's arrow. The cockpit, the instrument bars, the panels' text and the radar's lines are written by the CPU into the locked back buffer between batches. The routine that writes the cockpit's pixels is not named yet.
- `sz` is 0 and there is no z-buffer. The quads that fill the screen with one colour carry a NaN `rhw`, which every back end takes as 1.
- `--direct3d` and `--hires` are the Linux host's only. The Windows host runs on the real DirectX (`native32`), untested in this mode, and the PC is not to be used unattended.
- Under WSL on the PC, the game files come off the ISO read-only: make them writable first. The heap pointers Muse saw shuffled between WSL runs are what the replay heap's two arenas (PR #13) fixed on the cloud machine; WSL has not been rechecked since.

**Next: widescreen** (Andrei's second Phase 3 goal). A wider view, not a stretched one. The 640-wide cockpit stays centred, and its sides get plain panel extensions: Andrei's choice, 16 December. What is known, and where to start:

- The game projects and clips its polygons itself, for its view rectangle. That rectangle looks to be `[0x5B37EC]`, `[0x5B37F0]`, `[0x5B37F8]`, `[0x5B37FC]`, which `0x4A00DA` fills and `0x404440` draws as a quad (read, not yet tested). `0x40F7B0` gathers and clips polygons; `0x42A690` transforms vertices; `0x43A7D0` sets the picture's size from `preferredDisplay`. These and the other functions named in this work are in the [symbol map](../symbols/hellbender_retail.csv). So widening the view is a change to the game's projection, view rectangle and clipping, made as replacements (`src/replace`, [replacements.md](replacements.md)) and checked by traces.
- The vertices arrive in `Execute` already projected for 640 × 480. A wider view gives vertices left of 0 and right of 640. The runtime's enhanced target can be made wider than 4:3 and offset to take them. The game's own 640 × 480 surface keeps the middle, so its traces stay comparable.
- The CPU's 2D (the cockpit) is laid over the enhanced picture at 640 wide. The side panels are drawn beside it.
- Check each step with replays: the game's frame log unchanged where the view is unchanged, and pictures of the wider view.

## The goal

**First milestone set: a measured harness, the renderer mapped, and the first replacements.** By the end of it, any change to the game's code can be checked against the unmodified recomp, tick by tick, and the software renderer is understood well enough to put it on the graphics card (Phase 3), which is what higher resolutions and HD texture packs need.

## Ordered worklist

Each item lists what "done" means. Work them in order; an item may start before the one above it is finished when it does not depend on it.

1. **Tracing on Linux.** The Windows host can be built with pcrecomp's function tracing (`HELLBENDER_TRACE`, `-DRECOMP_TRACE`: `--calltrace`, `--argtrace`, `--watch`, `--poison` ...); the Linux host cannot yet. Done: `build-linux.sh` takes the same option, `src/linux/main.c` passes the options to `recomp_trace_arg`, and a traced headless run into mission 1 writes a call trace.
2. **A function profile of the game.** Done: a tool in `tools/` that turns a call trace into counts per function, per phase of a scripted run (menus, movies, flight), and a profile of a mission-1 flight committed as a doc (counts and addresses only).
3. **Renderer survey.** Done: `docs/renderer.md` describes the frame from the mission loop to the picture on screen (3D world, cockpit and HUD, the blit), the rasterizer's functions, the frame buffer and palette, and the texture formats, each claim pointing at an address or a log; the functions named in the [symbol map](../symbols/hellbender_retail.csv).
4. **The Direct3D renderer.** Done from reading: [direct3d.md](direct3d.md) maps the interfaces and methods it calls, the device features and texture formats it requires, and its execute buffers: it hands Direct3D pre-transformed, pre-lit triangles, so `IDirect3DDevice::Execute` is the seam. Seeing it run needed the runtime to answer DirectX 2 and 3, which it does since item 8. Andrei left where it lives to us (15 December): the generic part (the interfaces, execute buffers, drawing through the GPU back ends) goes on a new branch of the CodaLilitari/pcrecomp fork, and Hellbender's part (HD packs keyed by texture file name, the resolution and look settings, the cockpit's composing) in this repository's host, through hooks the layer offers. Nothing goes to sp00nznet's pcrecomp without asking him. That run answered the doc's open questions (the cockpit in this mode, the batches of a mission frame) in item 8b.
5. **Deterministic replay.** Done: `--replay` (`src/linux/replay.c`, [usage](usage.md#replays)): a virtual clock moved by the frames, the empty message queues and the clock reads; the sound thread in turn; the script at virtual seconds on the game's thread; no address randomisation. Two runs into mission 1's flight give the same 512 frames, the same messages and the same game data; a traced build gives the same frames. Virtual seconds stand in for frame numbers: the clock is the same each run, so they are as exact.
6. **Traces.** Done: the replay frame log hashes the picture and the game's data each frame and watches chosen dwords (`--trace-dword`); `--state-dump` writes the data at a frame; `tools/trace_compare.py` names the first frame two traces part at, and what two dumps differ in; [traces.md](traces.md). The plain and the traced builds give the same trace. The player's position is not found yet (traces.md says what was tried); the watched defaults are three guesses that move with the controls.
7. **The replacement mechanism.** Done: `src/replace/XXXXXXXX_name.c` defines `sub_XXXXXXXX`; `tools/replacements.py` (run by CMake and after each lift) renames the lifted body `sub_XXXXXXXX_lifted`; `OHB_LIFTED` runs the lifted body instead, to compare in one build; [replacements.md](replacements.md) has the rules and the ledger. The first, display list command 1 (`0x4564B0`), gives the same trace as the lifted body, on the plain and the traced builds.
8. **The renderer seam: the game's Direct3D on the runtime.** In three steps, each its own pull request:
   - **8a, pcrecomp (a new branch of the CodaLilitari/pcrecomp fork, from `hellbender-linux-needs`; nothing to sp00nznet):** DirectX 2 and 3's Direct3D in `runtime/win32hle`, beside `d3d.c`'s DirectX 6: `IDirect3D` (from `IDirectDraw::QueryInterface`, `EnumDevices` offering one hardware device with what [direct3d.md](direct3d.md) lists), `IDirect3DDevice` (from the back buffer's `QueryInterface`), `IDirect3DViewport`, `IDirect3DExecuteBuffer` (`Lock`, `Unlock`, `SetExecuteData`), `IDirect3DTexture` (`GetHandle`, `Load`), and `Execute` turning `D3DOP_PROCESSVERTICES` (copy), `D3DOP_STATERENDER`, `D3DOP_TRIANGLE` and `D3DOP_EXIT` into `d3d.c`'s triangles (its software, Vulkan and Metal back ends). `DDCAPS_3D` is reported only when a host asks (a flag), so other games see no change. Selftests in the style of `ddraw_selftest.c`. Done: the selftests pass, and Hellbender with `useDirect3D=1` draws its 3D this way. **Done (15 December):** branch `win32hle-d3d-dx3` of the fork, `a8b0c75` (the layer, `d3d_dx3_selftest.c`) and `89289d1` (`hle_d3d_execute_hook`, each batch for a host); all 27 selftests pass; the game's renderer draws mission 1 with it.
   - **8b, here:** build against that branch; a host option for the Direct3D path (setting `useDirect3D` and the runtime's flag); `--replay` traces of it; the open questions in direct3d.md answered (the cockpit, the batches of a frame) and the doc updated. **Done:** `--direct3d` (the flag, and `useDirect3D` 1, `autoFullScreen` 1, `preferredDisplay` 2: the game draws with Direct3D only in its own full screen at 640 × 480); shots and replays take the full screen's picture, a Flip being a frame (two Direct3D replays match, and the software replay's trace is unchanged); `--d3d-log`; the build, `setup.sh`, `tools/setup.ps1` and the launcher on `win32hle-d3d-dx3`; [direct3d.md](direct3d.md) says what a run shows.
   - **8c, here:** record `Execute` calls (the seam) for chosen frames, and a tool that draws them off screen with OpenGL 3.3 or SDL3's GPU API and compares the picture with the runtime's. **Done (16 December):** `--d3d-record F FILE` (`src/linux/d3d_record.c`, chained on 8b's hook; records never committed), the fork's `0910aa3` helpers, `tools/d3d_draw` (OpenGL 3.3, llvmpipe) and `tools/d3d_record_compare.py`; frames 1249 and 1706 match batch by batch (world 99.97%+ exact, the rest exact).

After 8, the next milestones come from the roadmap's Phase 3: the SDL3 platform layer, and the renderer on the graphics card at higher resolutions. Andrei asked for both of these by name (15 December):

- **Higher resolutions:** the Direct3D batches drawn at the window's resolution (their 640 × 480 coordinates scaled), with the 2D the CPU writes into the back buffer between batches (the cockpit, instruments, text: [direct3d.md](direct3d.md#what-a-run-shows)) laid over them, upscaled. **Done (16 December):** the fork's enhanced rendering (`hle_d3d_render_size`, a flip-time composite, `win32hle-d3d-dx3` `e75a478`; software scale first and window size, as Andrei settled) and `--hires WxH` / `--hires-shot` here; [direct3d.md](direct3d.md#drawn-bigger-higher-resolutions) has the measurements. The GPU back ends behind the same seam are the later step.
- **Widescreen:** a wider view, not a stretched one. The game projects its vertices for 640 × 480 itself, so its projection and view rectangle are widened, with its clipping and culling. The 640-wide cockpit stays centred; its sides get plain panel extensions (Andrei's choice, 16 December).

## How the work is done

- **Where:** the Linux build, from the player's own game files (not in the repository): a cloud session, or WSL on Andrei's PC as for 8c (run git from Windows there — WSL's git argues with the clones' line endings). Windows runs need Andrei's PC; leave them for when he is there.
- **Checks:** every change is checked with scripted, headless runs before and after it ([usage.md](usage.md)), and later against traces.
- **Git:** one branch per worklist item, a pull request into `main` with what was done and how it was checked, merged once the checks pass. No force-pushes to `main`, no tags or releases.
- **Stop and ask Andrei** before anything outside this repository (sp00nznet's repositories, the forks' existing branches, anything on his PC), before releases, and when a choice would be hard to undo or could reasonably go either way.
- **Report** at the end of each worklist item: what was done, how it was checked, the pull request.

## Done so far

- Higher resolutions, about twice as fast (16 December): the CPU's drawing is found where DirectDraw lets the CPU at the screen, not around every polygon (the fork's `1fc5d0d`); the same pictures, byte for byte, in 160 s instead of 292 for a 25-second replay at 1280 × 960.
- Replays repeat exactly (PR #13): the game's thread has an arena of the replay heap to itself. A thread entering the game's code for the first time had taken its thread block from the game's lists at a varying moment, and shuffled the game's next blocks (about one run in three here, more under WSL).
- Settings (PR #14): `system\HELLBEND.INI` written in place (the fork's `007d9dd`; it had grown to 12,000 lines and options never came back), the host's own answers kept out of it, and the docs naming the file the game opens.
- Higher resolutions (Phase 3, first of Andrei's two): `--hires WxH` draws the Direct3D batches at that size through the fork's enhanced rendering (`e75a478`: scaled target, the CPU's 2D found as what differs from the target as the layer left it, a composite at each Flip, the presenter's new picture hook), `--hires-shot` beside it. Checked in WSL: with it off, frame log, `--d3d-log` and shot unchanged; with it on at 1280 × 960, the game's traces and picture identical to off, two runs' enhanced pictures identical, and the frame downsamples to the game's own at 99.73% within a step (cockpit band 99.998% exact). The fork's 27 selftests pass with new enhanced-rendering checks.
- Item 8c, Direct3D records drawn again: `--d3d-record`, `tools/d3d_draw`, `tools/d3d_record_compare.py`, the fork's recorder's helpers (`0910aa3`). Frames 1249 and 1706 match the runtime batch by batch. Found on the way: a blended batch reads the CPU's 2D drawn since the last batch, so a record carries the target as each batch found it; the PC's WSL gives the same pictures as the cloud machine, its data hashes apart (above).
- Item 8b, Direct3D on the Linux host: `--direct3d`, `--d3d-log`, full-screen shots and replays, the build on pcrecomp's `win32hle-d3d-dx3`; direct3d.md's questions answered. Found on the way: Direct3D draws only in the game's own full screen at 640 × 480, which the host had kept the game out of; the cockpit and instruments are the CPU's, drawn into the back buffer between batches; about 15 to 25 frames a second in software on the cloud machine.
- Item 8a, DirectX 2 and 3 in pcrecomp (the fork's `win32hle-d3d-dx3`): Hellbender's own Direct3D renderer runs on Linux.
- Item 7, the replacement mechanism: `src/replace`, `tools/replacements.py`, `OHB_LIFTED`; display list command 1 replaced and checked. On the way, replays got a heap of their own at a fixed address: the host's environment and its build had moved the game's pointers, and its stale memory had reached the game's state.
- Item 6, traces: data hashes and watched dwords in the frame log, state dumps, `tools/trace_compare.py`, `docs/traces.md`; the same trace on two builds.
- Item 5, deterministic replay: `--replay`, `--frame-log`; two runs into mission 1's flight match frame for frame, and in the game's data. Found on the way: the second thread is the sound thread (`0x46F750`), and `0x41F510` waits for the clock to tick.
- Item 4, the Direct3D renderer, from reading: `docs/direct3d.md`, 24 names in the symbol map. Where the DirectX 2 and 3 layer lives is settled (above).
- Item 3, the renderer survey: `docs/renderer.md`, 41 names in the symbol map, `tools/callgraph.py`. It found the game's Direct3D renderer, so the worklist gained item 4 (the old items 4 to 7 are now 5 to 8).
- Item 2, a function profile: `--profile` and `tools/profile.py`; `docs/profile-mission1.md` (flight is about 300 functions; the leads for the frame, a second thread's 58-a-second group, the sound and the blit are listed there).
- Item 1, tracing on Linux: `-DHELLBENDER_TRACE=ON` builds the Linux host with the tracer; a traced run reaches mission 1's flight and writes its call trace (16.9 million entries in 26 seconds).

- 15 December 2026: the repository, from sp00nznet's recomp, Vespera's Windows and Linux parity, and mouse flying; licence, `AGENTS.md`, roadmap, ledger, symbol map (the joystick code), usage.
