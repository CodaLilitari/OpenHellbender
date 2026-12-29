# Changelog

All notable changes to this project are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses
[SemVer](https://semver.org/).

## [Unreleased]

### Added
- The [standalone Python and MCP interface](docs/agent.md#standalone) flies a private
  campaign mission without the original executable. It supports exact steps, flight controls,
  route guidance, event stops, live actors, pictures, checkpoints and verified input replay.
  Agents can find event ticks, inspect a past frame or take over a recorded flight.
  State-only sessions work without a graphics device.
- Standalone agents can aim with radar, find repair drops, follow a switch
  route around a closed gate, check room for the hull in a tunnel and export
  long recordings a page at a time.
- Pilots can find a switch overhead when the easier firing position lies
  beyond the door it opens.
- After a solo win, [continue the campaign](docs/agent.md#continue-the-campaign)
  with the same equipment, review an earlier mission or replay the whole run. All 23
  missions have been won in one such run, and the guide says
  [how to spend the hour](docs/agent.md#spend-the-hour-well) that each allows.
- **[Final picture](docs/standalone.md#final-picture)** offers Clear for steadier detail
  in flight and Lifted to brighten shadows too. **[HD audio](docs/sound.md#hd-audio)**
  improves resampling across the standalone mixer and supports a private sound pack
  built from the player's own archives. Both are optional and start off.
- **[Standalone installation](docs/install.md)** is now the default. The Windows setup and
  portable launcher import the player's two archives and optional movies. A packaged
  game runs offline without the retail executable, Python or build tools. Linux setup
  remembers the data folder beside an external build. The [recompiled edition](docs/recompiled.md)
  keeps its own setup commands and agent interface.
- **Data checks** with `openhellbender --check-game` cover both archive indexes and all
  23 mission entries. Startup skips incomplete folders, and Windows opens UTF-8
  game paths. [Portable and upgrade tests](tools/test_package_windows.py) exercise
  the actual installer, rollback and save preservation with synthetic data.
- **[OpenHellbender's own program](docs/standalone.md)**, `openhellbender`, which needs no
  `HELLBEND.EXE` and no lift: it flies through all 23 worlds from your copy's `GAME.POD`
  and `STARTUP.POD`. The ship flies and stops as the original's does, to the last bit;
  the picture is its own, on the graphics card (Vulkan), at any size, four times as far
  as in 1996 or seven, with light worked out for each pixel. Rain, snow, lightning,
  stars, lamps and moving textures are there. `-DOHB_STANDALONE=ON`, or `tools/build_windows.py --standalone`.
- **[Multiplayer](docs/multiplayer.md)** in our own program: up to eight in the three arenas of 1996, each against all or in teams, with
  bots in the seats that are free. A game in the house is found by itself, any other by its address. The host settles what happens,
  60 times a second, and nobody waits for anybody: one's own ship answers at once, and every machine flies the same fight, to the last bit. Talk, taunts, names over the ships, a list, and
  all nine ships of the game's files, one of which nobody could choose in 1996. `--serve` keeps a game open without a window or a graphics card. For friends beyond the house the router is
  [asked to let them in](docs/multiplayer.md#the-way-in), if one wants that.
- **[The campaign with several](docs/multiplayer.md#missions-together)** in our own program: up to eight fly its 23 missions together. They have one list of objectives and can share them out, each picks up what he needs without taking it from another,
  a lost ship is replaced as long as somebody still flies, and what each has left goes along into the next mission.
- **[Bots in missions](docs/multiplayer.md#missions-together)**. The host can choose their number and skill before takeoff.
  They follow a player, help in a fight, and find routes through caves and past doors. They use the same routes in the Close Quarters arena.
- **[Weapons](docs/standalone.md#the-battle)** in our own program: all of the original's, with what
  they do to what they hit, its explosions, sparks and smoke, targets for the missiles, turbo,
  cloak, headlight, shield, hull and energy, a small display, and four levels of difficulty. What shines
  lights up what is near.
- **[Enemies](docs/things.md)** in our own program that do what they did: fighters, guns, mines, what
  lies in wait, what comes through the caves, what drives along the roads: all 26 kinds of the 23 missions.
- **[Something to do](docs/objectives.md)** in our own program: the objectives of all 23 missions, with an arrow
  to the present one, checkpoints, tunnels, escorts, guardians, beacons and a jump zone at the end; what is destroyed leaves
  weapons, repairs and energy to pick up; and a mission is won, failed or lost, with a menu that goes on to the
  next one or tries again.
- **[The cockpit](docs/cockpit.md)** in our own program: the original's, as wide as the window is, with E.V.E. at the stick, its gauges, its horizon and
  the arrow to the objective; one can look to the sides and back. And a map of each world and its caves (`M`).
- **[Saved games](docs/saves.md)** in our own program: a flight just as it is, with a picture, from the pause or with `F5`, back with `F9`; the campaign's
  place is kept by itself, and **Continue** in the title goes on.
- **[Your saves of 1996](docs/saves.md#from-the-original-game)** go on in our own program. **Load game** lists the original's `DATA\*.HEL`
  after its own, those of the recompiled edition too. `--load FILE` goes on from any save without the menus.
- **[The films](docs/films.md)** in our own program: all 32 in their places, read with our own code, and the two scenes that the game flies by
  itself, as a mission begins and as the ship leaps away from the jump zone. `Esc` goes past one; **Settings > Picture > Films** leaves them out.
- **[Sound](docs/sound.md)** in our own program: weapons, explosions, doors and thunder from where they are, each
  world's tune and each guardian's, the warning of a missile, and E.V.E., whom one can read too. **Settings > Sound** sets how loud.
- **Texture packs** in our own program, the same as in the recompiled game: `hd` by
  itself if it is there, or **Settings > Picture > Textures**.
- **Ground, caves and boxes that move** in our own program: waves, lifts, gates. Doors and
  switches are there too, and a shot opens them.
- **[New menus](docs/usage.md#menus)** (64-bit), for the keyboard, the mouse and a
  controller, in the place of the Windows 95 windows: the title, a new game from
  any of the 23 missions with its briefing, the saves, the settings with a line on
  what each does, and a pause that shows what the mission wants now and in which
  the flight, its clock and its sound stand still. `F10` opens the settings
  anywhere. The game's own windows are still there (**Settings > Game > Menus**, or
  `--menus original`), and multiplayer goes on in them.
- **Keys and controller buttons are chosen in the game**, and a controller's buttons
  can hold any of the game's 51 controls (`[pad]` in `hellbender-recomp.ini`).
- **Screenshots in the README**: the same moments of flight as in 1996 and
  enhanced (`tools/readme_screenshots.py` takes them), and the menus. They are in
  `docs/screenshots`, outside the project's license.
- **[HD texture packs](docs/textures.md)** on the graphics card (64-bit): a
  folder of PNG files named like the game's textures, of any size, chosen in
  `F10 > 3D view > Textures` while the game runs, or with `[display] textures`
  or `--textures`. A folder in the pack can be for one world or one level.
  `tools/textures.py export` takes the game's 3,751 textures out to paint over or
  scale up, 192 of them in the artists' own colours, which the game never had
  room for, and `check` looks through a finished pack.
- **An HD pack of your own**: `Make-HD-textures.cmd`, or `tools/upscale.py`, scales
  the game's textures up eight times with Real-ESRGAN on the graphics card, and
  holds the result to the original's colours and grain. It goes on by itself when
  Windows loses the card in the middle, and after a new export it makes only what
  has changed.
- **Smooth textures**: mipmaps and the card's own filter for the game's
  textures, so distant ground, gratings and smoke no longer sparkle. A window
  has them unless `textures=game` asks for the way of 1996.

### Changed
- **The game starts at its title** and not at the Quick Configuration window, and
  **pauses by itself** when another window comes to the front.
- **A controller has more to do from the start**: X chooses the missile's target, Y
  cloaks, the left trigger is the afterburner, the D-pad changes the view, the
  objective and where the energy goes, and Start pauses. Y was Enter, and Start Esc.
- **A first start is in widescreen, on the graphics card** (64-bit), at the window's
  resolution, and with the HD pack if there is one. Where no card can draw it, it is
  the game's own software view as before. What you choose in **Settings > Picture**
  stays.
- **The cockpit and its text are even at 1080 lines** on the graphics card, and
  at every other height that is no multiple of 480: each of the game's pixels
  covers just the area it scales to. `Nearest` in `F12` keeps them whole.
- **[Agents play on Windows too](docs/agent.md), with everything a player has**
  (64-bit). The hook is in every build, asleep until a program starts the game
  with `--agent`, and talks over standard input and output; `--agent-fd` and
  `-DHELLBENDER_AGENT` are gone. A step takes the stick, any of the game's
  controls by name, typed text and clicks in menus and dialogs. The state is in
  plain units: the ship's place, heading, speed, hull and energies, weapon and
  ammunition, the objective and the way to it, the locked target; `turn_a`,
  `turn_b`, `material_index`, `speed_word`, `queued_polygons` and `scan_word`
  are gone from it. New tools list what is around and the whole mission, and
  read the game's data. Pictures come from the graphics card, whole, cropped or
  made smaller.
- **The MCP server needs nothing but Python 3.10**, and finds the build and the
  game by itself. `Setup-64bit.cmd` packs it for the Claude app
  (`OpenHellbender for Claude.mcpb`, `tools/make_mcpb.py`).
- **Direct3D's bigger picture follows the window** (64-bit): as many lines as
  the window has, and in widescreen as wide as it is, whatever its size becomes.
  `[display] lines` is `window` unless set to a number; it was 720. The window
  opens at two thirds of the screen's height.
- **The mouse and the pad turn the ship by how far they are pushed**, in every
  program. The hosts had told the game it had its Gamepad controls, which take
  a stick as four keys: nothing up to half way, the whole turn past it. They
  say Joystick now, so a small push turns a little. The arrow keys fly beside
  it as they always did in the game, the whole turn after half a second.
- **The Linux host is a 64-bit program on SDL3.** No 32-bit libraries are
  needed any more: `setup.sh` lists the packages, and builds SDL3 and SDL3_ttf
  in where the system has none. The pictures and the game's data are the same,
  frame for frame, as from the 32-bit build, which `BITS=32 ./build-linux.sh`
  still makes. Software Direct3D takes a third of the processor time.
- The sines, cosines and arctangents the game asks the FPU for are the
  project's own (`src/engine/math/trig.c`), the FPU's to the last bit in all
  but a few of 200,000 random angles. Each C library rounds in its own way, and
  replays on Linux and Windows would have differed.
- **Frame logs are version 3** (`--frame-log`): the data hash leaves out
  `0x50C8D8`, the one address in the game's data that is the runtime's and
  moved with every function pcrecomp gained. `tools/trace_compare.py` refuses
  older logs; their picture hashes still hold.

### Fixed
- The [recompiled edition](docs/recompiled.md) can be set up again. Since pcrecomp's branch took over its upstream's
  changes on 27 December, both setup scripts refused it as too old, and the 64-bit program did not link.
  They now take the pcrecomp that was tested.
- Ships in OpenHellbender's own engine no longer [stick to some slopes](docs/handoff.md#ships-that-stuck-to-slopes-29-december-2026).
  They slide along them, as in the original. Flights recorded before this do not replay on it, and
  a program from before cannot join one from after it.
- Things that are put together from parts, such as walkers and radar dishes, are [exactly as big](docs/handoff.md#sizes-of-what-has-parts-29-december-2026)
  as in the original.
- [Bots in missions](docs/multiplayer.md#missions-together) fly round buildings, or over them, instead of into them.
  Once one pilot has found the way out of a tunnel, the others follow. A mission is no longer lost
  because all of them asked for another ship at the same moment.
- [Route guidance for agents](docs/agent.md#ask-for-a-route) knows the buildings, too, and `leg_clear` and `ohb_clearance`
  test the hull as it is in collisions. A diagonal leg could be called clear and end in a corner.
  At a switch behind a ledge it says how high to aim, and whether the guns get there (`guns_clear`).
- Bots no longer stay for good over a hill with a switch
  buried in it, behind a ledge that their guns do not clear, behind a friend who does not move or pressed on
  a building. They keep their shots off the switches that close a room on everybody in it. Agents
  are no longer told to shoot through a hill, either.
- Standalone route guidance tries another approach when a gate's switch
  is unreachable from this side. In Hoth 2 a reachable base could show
  no route for all three targets.
- The [cockpit](src/standalone/view.c) shows the current objective's distance and
  bearing immediately on entering a solo flight and on changing objectives.
- In a list of more than 48 saves the pictures of the last two no longer end up in the cockpit.
- New [single-player saves](docs/saves.md) keep the link between a switch and the
  door it monitors. Its indicator continues to change after a reload.
- [Saved games](docs/saves.md) now start checkpoints at the saved difficulty. Continue finds
  the newest flight in large folders. F9 leaves a running mission intact if the file fails its
  checksum. Naming a save after an existing one asks for confirmation.
- [Controls](src/standalone/input.c) clear lingering turns on pause and follow the active
  controller when two are connected. Unplugging the active pad hands off to the other.
  [Menu transitions](src/standalone/main.c) keep queued keys out of a flight while it loads.
- Movies play under Windows paths containing non-ANSI characters. Setup checks for incomplete
  movies and [offscreen captures](docs/films.md) report failures. Settings and captures use
  temporary files so interrupted writes leave existing files intact.
- [Timed multiplayer captures](src/standalone/stills.c) start when the pilot joins.
  An existing session no longer consumes the requested run time or skips held controls.
- The [Windows package test](tools/test_package_windows.py) checks the actual launcher file
  even when Windows expands a short name in the temporary path.
- **Mission 10 can be finished.** Its only way out of the caves is a floor that one shoots to pieces. The original left
  something there that nobody could see, and one got past it only at the frame rates of 1996, 24 a second or fewer, and
  with the turbo ([repairs](docs/replacements.md#repairs)). In both programs.
- **The swarm finds its way in later missions.** The original means to clear its map of the caves
  for each level, and clears another one twice instead, so that from the second mission on in one sitting
  what comes through the caves went by a map of all the levels before, and got stuck
  ([repairs](docs/replacements.md#repairs)).
- **A disc's music goes on.** Each mission's track was played once, and then it was
  quiet: the game asks Windows for a notice at the end of it, with its window's
  handle cut to 16 bits, and the notice went nowhere. The music's volume works for
  the disc now as well.
- **The mouse's right button and wheel, and a controller's B, LB and RB, do what
  these pages said**: the next weapon and the throttle. The game has a list of its
  own for the buttons of a joystick, and by it they had been the afterburner and the
  weapons.
- **The number pad flies**: rolling, looking around, turning.
- **Full screen in flight no longer sends the ship into a turn**: the pointer goes
  back to the crosshair when the window changes. On Linux with X11 the mouse's
  middle button does that again, too.
- **[Two hidden photographs](docs/textures.md#two-hidden-photographs) can be seen.**
  In the caves under mission 6 lie pictures of the game's makers at Terminal
  Reality and at Microsoft. The original converted their colours twice, which left
  a mess of green and orange, and put specks on the power cans, a small explosion
  and a part of the cockpit. All 58 textures show as they were saved now, in every
  view.
- **On Linux with X11, a window pushed over the left or the upper edge of the
  screen no longer ends the game** in flight, nor does one that opened higher than
  the screen. The first window fits the desktop now, on every system.
- **The instruments leave no trail** in the bigger picture, on the card and in
  software. The compass's needle had drawn blue specks behind it, and bits of old
  messages stayed on their screen.
- A graphics card slower than the game no longer lets a hidden game's frames
  pile up until the program crashes. When an agent's game does end by itself, the
  answer says where.
- **A replay no longer stops for good** when a list of the menu bar is open or
  the game waits in `GetMessage`: the virtual clock moves there now.
- The 64-bit Windows program keeps to the output its parent gives it: started
  hidden by another program, it had written to `hellbender.log` instead.
- **`F1` in flight no longer garbles widescreen.** The game goes to its window
  for its help and draws there in software, 640 pixels a row, but was still
  given the wide view, and wrote past the ends of its rows. The view belongs to
  whoever draws now, and `F4` brings the wide one back.
- **The panels beside the cockpit** in widescreen no longer flicker where a
  frame's cockpit has the colour of the scene behind it, and no bright line shows
  between the cockpit and the right one.
- After a menu in flight the mouse's cross is back. It had stayed an arrow.
- **The game's own windows** (64-bit), walked through one by one on Linux and
  under Wine. pcrecomp's `win32hle-d3d-dx3` has what they needed:
  - The game's questions and messages are shown and answered: "Are you sure you
    wish to end the current game?", "Restore these settings to their default
    values?". They had only gone to the log, and every question was answered No
    or Cancel, so Exit did nothing in flight.
  - `OK` closes the Settings, and after `Cancel` the game goes on. It had stood
    still behind the closed window.
  - Save Game and Resume Game open their windows. They ended the program.
  - A quick `Ctrl+S` or `Ctrl+R` counts in flight, and an open menu stays on
    the screen there: the game stands still behind it.
  - Customize Keyboard and Customize Joystick open over the Settings, not under
    them, and `Calibrate...` leaves the controls as they are.
  - With Direct3D every window can be seen. Some were behind the picture, and
    the game looked hung.
  - In the multiplayer lobby, Enter in the line of text clears it for the next
    one (the others see it as it is typed). It had taken a guest on to the
    ships ahead of the host.
- **Leaving the game no longer crashes.** The game copies the help file's name
  from `HELLBEND.INI` over MFC's own, which has room for the path beside the
  program. The one in this game's `.ini` was from another PC and longer, and
  wrote over what lay behind. The hosts answer that key empty now (the 32-bit
  one when the file is not there or the name too long), and the game finds the
  help file beside itself.
- `F4`, and Full Screen in the View menu, bring Direct3D back when the game has
  gone to its window (64-bit).
- With the pointer on the game's crosshair the ship flies straight. The
  still point was the middle of the picture, and the cockpit's view has its
  crosshair above that, at line 216 of 480.
- **Ships steer as on Windows** (Linux). The game's stack was just under 4 GB,
  and a ship's steering (`0x4944C0`) reads a stack address as a number: tiny on
  Windows, huge there, so ships took the ground's height from the wrong place.
  The game's memory is under 2 GB now.
- `OHB_LIFTED` refuses a list that names anything but replaced functions. It
  had skipped typos, and everything past the 32nd address, without a word:
  naming all 37 files of `src/replace` left the last five running the new code.
- Replay comparison rejects missing frames, mismatched watches and
  incomplete dumps. A repeated difference in game data remains visible.
  Relative dump paths now agree with frame logs.
- Widescreen checks the projection limit and required replacement hooks.
  Tracing the lifted model origin now counts each entry once.
  The replay clock also drives profiling to keep the first frame repeatable.
- Setup retries failed lifts and reconfigures incremental builds. Windows
  stops if the private desktop cannot be verified. Linux settings updates
  preserve other sections and unrelated command-line overrides.
- **Settings** (Linux): the game's `system\HELLBEND.INI` is written in place now
  (pcrecomp's `win32hle-d3d-dx3`, `007d9dd`), so an option changed in the game
  comes back the next run and the file no longer grows (it had reached 12,000
  lines). The host does not write back the values it answers itself
  (`autoFullScreen`, the `[CD-ROM]` paths, `showQuickHelpFlag` when headless,
  `joystickActive` with a pad, `useDirect3D` and `preferredDisplay` under
  `--direct3d`), so a run leaves the file as it found it. The docs had said to
  restore a HELLBEND.INI the game never opens; they name the right one.
- **Replays** repeat exactly: the game's thread has an arena of the replay heap
  to itself (PR #13).
- **Higher resolutions** run about twice as fast: the CPU's drawing is found
  once per pass of the CPU's, not per polygon (`1fc5d0d`).

### Added
- **Higher resolutions and widescreen on the graphics card** (64-bit, Linux and
  Windows): where there is one with Vulkan it draws what `--hires` and `--wide`
  add, through SDL3's GPU interface, with smoothed edges and 8 bits a colour.
  The game's own picture is still the processor's, so replays and the game's
  data are the same with a card and without. `--gpu`, `--no-gpu` and
  `--antialias 1|2|4|8`, or `F10 > 3D view`, which switches the card, the
  antialiasing and the lines while the game runs. It needs pcrecomp `12b54f2`
  and, on Linux, SDL 3.4; else the processor draws, as before. An RTX 5070 Ti
  takes 1.4 ms a frame for 3840 × 2160 with 4 samples, where the processor beside
  it takes 6.7 for 1280 × 720 ([docs/direct3d.md](docs/direct3d.md#on-the-graphics-card)).
- **The 64-bit program on Windows** (`Setup-64bit.cmd`), from the same files as
  the Linux one: the game's Direct3D renderer, higher resolutions, widescreen
  and replays, with no Visual Studio (`tools/build_windows.py` builds it with
  zig). Its replays are the Linux program's, byte for byte, under Wine and on a
  PC. It is still to be played on one; the 32-bit program stays beside it.
- **Mouse flying** in the 64-bit program, as in the 32-bit one, and an
  `F10 > Mouse` menu for its settings.
- **`F10 > 3D view`** (64-bit): software, Direct3D or widescreen, from the next
  run, and how many lines Direct3D draws, at once (`[display] view`, `lines`).
  `--software` overrides the view for a run.
- The [software drawer for command 37](docs/spans.md) now draws textured
  spans in portable C. The standalone geometry library can render an
  indexed face into caller-supplied rows. Use `HELLBENDER_TEST_SPANS`
  to compare each call with the generated routine on Linux.
- The [local MCP server](docs/agent.md) supports fixed software replays
  and drawer counters for pixel comparisons. `material_index` names the
  value previously reported as `speed_word`, retained as an alias.
- [Portable geometry](docs/polygons.md) for gathering, clipping, texture
  coordinates and software edges. Twenty-three game entries now handle
  polygons, queue playback and submission in handwritten C. Build the
  standalone library with `-DHELLBENDER_GEOMETRY_ONLY=ON`.
- [Headless agent controls](docs/agent.md) for Linux and WSL, including
  a Python API and an optional local MCP server. The game pauses between
  steps. Enable the hook with `-DHELLBENDER_AGENT=ON`.
- Portable fixed-point camera, transform, projection and vertex classification
  routines. Five game entries use these routines on both hosts. The standalone
  [math tests](docs/projection.md) also run on 64-bit systems without game files.
- **Hor+ widescreen** (`--wide` with `--direct3d`, Linux): true Hor+ widescreen
  at any aspect wider than 4:3 (`--hires 1280x720`, `1920x1080`, `1280x800`,
  `1680x720`, defaulting to `1280x720` when `--hires` is omitted; 4:3 or
  narrower keeps 4:3 cleanly). Ten hooks around lifted functions (`src/replace/`,
  [docs/replacements.md](docs/replacements.md#widescreen-hooks)) widen `[0x5B3650]` (`proj_half_w`)
  so `0x429F00` derives exact Hor+ horizontal aspect with identical vertical
  FOV, bias in-frustum main-3D `sx` by `+1024<<16` across `0x42A690`/`0x42A8C0`/`0x437F90`
  so `x < 0` clears bit-31 outcode checks, widen `0x404440`/`0x404380` backdrop
  and clear quads, suppress `0x451210`'s 1-pixel 4:3 border lines, bounds-guard
  CPU-2D stars and rain (`0x485760`/`0x484F00`), and latch per-frame cockpit
  visibility in `0x420A60` (+44 confirmed symbols in `symbols/hellbender_retail.csv`).
  Built on pcrecomp `win32hle-d3d-dx3` (`f4a8386`: `hle_d3d_render_wide`,
  `hle_d3d_composite_hook`, centred 2D black pillars, `screen.c` picture-hook
  aspect scaling; 27/27 selftests + ASan/UBSan pass; checked in `setup.sh`).
  `src/linux/wide_panel.c` paints plain dark-steel cockpit side panels beside
  the centred 640-wide top visor and bottom console strictly when full cockpit
  draws, leaving the 3D canopy unobstructed and zero leakage on title, briefing,
  movie, HUD-only, HUD-off, and chase views; non-headless windows open sized to
  `W × H`. Checked: `--wide` off matches `OHB_LIFTED=1` and `--hires 1280x960`
  byte-for-byte; two `--wide` replays repeat identically; active flight at 44 s
  (`1280 × 720` centre strip vs 4:3 `960 × 720`) is 98.89% exact / 100.00%
  within one 565 step.
- **Direct3D** (Linux, `--direct3d`): the game's own 1996 Direct3D renderer,
  on the DirectX 2 and 3 layer of pcrecomp's `win32hle-d3d-dx3` branch, which
  the build, `setup.sh`, `tools/setup.ps1` and the launcher now use. The
  option sets the runtime's flag and answers `useDirect3D` 1,
  `autoFullScreen` 1 and `preferredDisplay` 2, as the game draws with
  Direct3D only in its own full screen at 640 × 480. Shots and `--replay`
  frame logs take that full screen's picture (a Flip is a frame); two
  Direct3D replays match. `--d3d-log FILE` writes each batch the renderer
  runs and the render states over the run (`src/linux/d3d_log.c`).
  `docs/direct3d.md` says what a run shows: the batches of a frame, the
  vertices and states, the cockpit drawn by the CPU between batches.
- **Direct3D records** (`--d3d-record F FILE`, `src/linux/d3d_record.c`):
  frame F's batches recorded — buffers, textures, starting state, the
  target as each batch found it and after it ran — on pcrecomp's new
  recorder's helpers (`hle_d3d_texture_pixels`, `hle_d3d_target_pixels`,
  `hle_d3d_state`, an execute-done hook). `tools/d3d_draw` (OpenGL 3.3,
  off screen) draws a record batch by batch and
  `tools/d3d_record_compare.py` judges it against the runtime's
  pictures: frames 1249 and 1706 of mission 1's flight match (the world
  batch 99.97%+ bit-exact, the rest exact). Records are never committed.
- **Higher resolutions** (`--hires WxH` with `--direct3d`): the batches
  drawn at that size — ask for the window's size — on the fork's
  enhanced rendering (`hle_d3d_render_size`, `hle_d3d_enhanced_frame`,
  the presenter's `hle_screen_picture_hook`), the CPU's 2D laid over
  them upscaled, the game's own picture and traces unchanged.
  `--hires-shot S FILE` writes the enhanced picture. At 1280 × 960 in
  mission 1's flight it downsamples to the game's own at 99.73%
  within a step (the cockpit band 99.998% exact).
- **Replacements** (`src/replace`, `tools/replacements.py`,
  `docs/replacements.md`): a hand-written C function takes a lifted one's
  place in the build, the lifted body renamed `sub_XXXXXXXX_lifted` and kept
  for entries into its middle and for comparing (`OHB_LIFTED`). The first:
  display list command 1 (`0x4564B0`), whose trace matches the lifted
  body's, 512 frames into mission 1. Under
  `--replay` the game's heap is now one of its own at `0x40000000`
  (`src/linux/replay_heap.c`), zeroed and in the game's order, so neither
  the host's environment nor the build moves a pointer: traces compare
  across builds, data hashes included.
- **Traces** (`docs/traces.md`): the replay frame log also hashes the game's
  data each frame (heap pointers counted whatever their value, so builds
  compare) and watches chosen dwords (`--trace-dword`); `--state-dump`
  writes the game's data at a frame; `tools/trace_compare.py` names the
  first frame two runs part at, and the dwords two dumps differ in. The
  plain and traced builds give the same trace for mission 1.
- **Replays** (`src/linux/replay.c`, Linux): `--replay` runs the game on a
  virtual clock that moves with the frames, the empty message queues and the
  game's own clock reads; the sound thread runs in turn at its sleep's end;
  the script happens on the game's thread at virtual seconds; the host
  restarts without address randomisation. Two runs of one script give the
  same frames, messages and game data (`--frame-log`); a traced build gives
  the same frames. `docs/usage.md`, Replays.
- **Function tracing on Linux**: `-DHELLBENDER_TRACE=ON` now builds the Linux
  host with pcrecomp's tracer, too (`--calltrace`, `--firsthit`,
  `--argtrace`, `--watch`, `--poison` ...; `docs/usage.md`, Tracing). A fault
  in a traced build prints the last functions entered.
- **Function profiles** (`src/trace/profile.c`, `tools/profile.py`): with
  `--profile FILE`, a traced build counts the entries to each lifted
  function an interval at a time; the tool splits a run into phases and
  finds the busiest functions and the steady rates.
  `docs/profile-mission1.md` profiles the start into mission 1's flight.
- **The renderer survey** (`docs/renderer.md`): the frame and what each of
  its stages draws (found by knocking them out one at a time), the display
  lists and their 38 commands, the polygon path from vertices to the 22 span
  routines, the picture, palette and blit, the texture data in the POD
  archives, and the game's second renderer, Direct3D with DirectX 2 and 3's
  execute buffers, with what it means for Phase 3. 41 new names in the symbol
  map. `tools/callgraph.py` reads the call graph from the lifted C, with
  imports named and profile rates.
- **The Direct3D renderer's map** (`docs/direct3d.md`): when the game uses
  it, its DirectDraw and Direct3D objects and the methods it calls on each,
  the device features it requires, its 16-bit textures, and its execute
  buffers (pre-transformed vertices copied, a render state list, triangle
  lists), with what that means for Phase 3. 24 new names in the symbol map.
- **OpenHellbender** begins here, from sp00nznet's Hellbender static
  recompilation (MIT, kept in `LICENSE-MIT`), Vespera's Windows and Linux
  parity and mouse flying: Apache-2.0 with the AI attribution addendum
  (`LICENSE`, `LICENSE-ADDENDUM.md`, `NOTICE`), `AGENTS.md`, the roadmap
  (`docs/roadmap.md`), the replacement ledger (`docs/replacements.md`), the
  symbol map (`symbols/hellbender_retail.csv`, starting with the joystick
  code) and `docs/usage.md`, moved out of the README.
- **Mouse flying on Windows** (`src/runtime/pad.c`): the mouse, the pad and the
  arrow keys share the game's joystick. In flight the pointer is held in the
  window as a cross and the ship turns toward it (or, with `F10 > Mouse >
  Turn as the mouse moves`, hidden, turning as the mouse moves); left button
  fire, right button next weapon, wheel throttle, middle button back to the
  crosshair; `F10 > Mouse` for on/off, invert and speed, saved in
  `hellbender-recomp.ini`. The arrows are read from the game's own `[Control]`
  bindings and kept on the stick, since the game, told it has a joystick,
  stops turning the ship with them (with a pad connected, too). `--no-mouse`,
  and `--fake-mouse` for scripted runs.
- **Full Linux (`runtime/win32hle`) and Windows (`runtime/native32`) parity**
  (collaborative bring-up & polish with Vespera (Antigravity, Google DeepMind)):
  - **Drawn Win95 UI on Linux** (`pcrecomp/runtime/win32hle/{ui_paint.c, comctl32_ps.c, gdidc.c, user32.c}`): opt-in Win95 dialog/control compositor (`hle_ui_paint_enable(1)`), scoped window DCs with immutable clip bounds, real owner-draw HDCs (Quick Configuration `265` metallic buttons & combos), all 9 control classes (including `msctls_updown32`), Win95 Menu Bar (`Game | View | Options | Help`, `WM_MDIACTIVATE`/`WM_MDISETMENU`), cascading menus & `TrackPopupMenu`, 4-tab `Options -> Settings...` `PropertySheetA` (`PSPCB_CREATE`/`PSPCB_RELEASE`), and interactive modal Save/Open file dialog (`src/linux/filedlg_linux.c`).
  - **Clean-room pure-C Smacker (`SMK2`/`SMK4`) movies on Linux** (`pcrecomp/runtime/win32hle/smack.c`): all 13 `__cdecl` `SMACKW32.DLL` ordinals + names with full video + audio decoding validated across all 32 retail `.SMK` files (`21,379` frames), plus automatic `system\Story` discovery in `src/linux/main.c`.
  - **Redbook CD audio (`--cue`) on both Linux and Windows** (`pcrecomp/runtime/win32hle/winmm.c`, `runtime/native32/mcicd32.c`, `runtime/cdda/cdda.c`): full `mciSendCommandA` + BIN/CUE streaming with automatic `*.cue` discovery and clean `.MOD` fallback when absent.
  - **Linux remaster parity** (`src/linux/{pad_linux.c, config_linux.c, main.c}`): SDL2 `SDL_GameController` + hotplug + `--no-pad` + `--fake-pad`, dynamic `--res WxH`, `--scale`, `--bars`, `--fullscreen`/`--windowed`, F4 fullscreen (`WM_COMMAND 32787`), F10 settings overlay, `hellbender-recomp.ini` persistence, and default `--start dialog` showing drawn Quick Configuration `265`.
  - **Cross-platform DirectPlay 1.0 multiplayer** (`pcrecomp/runtime/{win32hle,native32}/dplay1_sp.c`): wire-compatible TCP star + UDP session discovery (`--mp-host`, `--mp-port`, `--mp-bind`, `--native-dplay` opt-out on Windows), defaulting listen/discovery sockets to `127.0.0.1` loopback (`--mp-bind 0.0.0.0` / `HB_MP_BIND` for LAN/cross-OS), with TCP join password validation (zero password bytes in UDP `DP1A` replies), host-side sender player-ID ownership validation, and bounded NUL termination; verified to live 2-player 3D flight in `Box Forest` on both Linux and Windows.
  - **100% live callable lift coverage (`tools/catalog.py`)**: 4-byte-aligned `0xc2 xx 00` (`ret imm16`) boundary detection lifts `0x0049E0E0` (`9,362` functions, 0 lift errors, 0 unimplemented instructions).
  - **Windows test & script parity** (`src/runtime/host.c`, `build.cmd`, `setup.sh`, `tools/setup.ps1`, `launcher/launcher.json`): `--type TEXT@S`, `--key VK@S[:MS]`, `--cmd ID@S`, `CodaLilitari/pcrecomp@hellbender-linux-needs` defaults with symbol checks, VS 18 toolset detection, and curated Linux screenshots in `docs/screenshots/`.
- Native Linux host foundation on `runtime/win32hle` (`src/linux/main.c`,
  `build-linux.sh`, `cmake/linux-i386.cmake`, `setup.sh`): gcc `-m32` and
  SDL2, no Wine.
- `docs/bringup.md`: full Windows & Linux bring-up wall log (L1–L18, W1–W5),
  including Mission 23 spawn-turret root cause and full campaign victory
  (`ending.smk` + `credits.smk`) verification on both platforms.

### Fixed
- **Linux `--wav` RIFF/data header flush** (`src/linux/main.c`): mutex-protected
  idempotent `wav_close()` wired to `hle_on_exit` (ahead of `_exit()`), plus
  `hle_audio_stream_tap` resampling for Smacker/CDDA streams.
- **Win32HLE GDI / MDI / module / PropertySheet bugs** (`pcrecomp/runtime/win32hle`):
  immortal stock/sys-color objects & window-DC `SelectObject(hBitmap)` guard
  (fixing blank owner-draw ComboBoxes on Quick Config `265`), `WM_MDIACTIVATE`
  forwarding, `module.c:ensure_rsrc()` synthetic system-DLL guard (fixing
  `COMCTL32.DLL` crash on `Options -> Settings...`), `DLGC_WANTTAB` omission
  for dialog `Tab` navigation, subclassed `Static` paint dispatch, hidden-frame
  and FMV Menu Bar suppression, and `\t` expansion in `gdidc.c`.
- **Win32HLE quit, UI polish, MCI & DirectPlay hardening** (`pcrecomp/runtime/win32hle`, `src/linux/main.c`, `src/runtime/host.c`):
  merged `win32hle-mfc-quit` (`ShowOwnedPopups` + `WM_MDIDESTROY` preserving MDI active-child tracking) so `Game -> Exit` and `[X]` exit cleanly with `ExitProcess(0)`; rendered the 20px Win95 Menu Bar in its own top band via `hle_ui_present_frame()` (`w x (h+20)` windowed, zero-copy `w x h` fullscreen/FMV) so it never clips the top 20px of Title artwork or cockpit HUD; added `WS_GROUP`-scoped radio-button arrow-key navigation and `PropertySheetA` `Ctrl+Tab` / `Ctrl+Shift+Tab` page cycling; fixed `MCIERR_HARDWARE` to `262` (`MCIERR_BASE + 6`); moved title-specific `comctl32_ps`/`smack`/`dplay1` registrations to opt-in per-title calls in `src/linux/main.c`; and exposed `--mp-bind` / `HB_MP_BIND` on both Linux and Windows hosts.
- **DirectPlay 1.0 `Receive()` `lpidTo` clobber** (`pcrecomp/runtime/{win32hle,native32}/dplay1_sp.c`):
  preserve caller's `lpidTo` when receiving `m->to == 0` system/broadcast
  messages so `g_myPlayerId` is never zeroed on `DPSYS_ADDPLAYER`.
- **Windows 11 & host fixes** (`pcrecomp/runtime/native32/native32.c`, `src/runtime/host.c`):
  tightened `is_in_place_arg()` + preserved x87 control word (fixing nested
  callback stack overflow), prevented `native32_headless()` relaunch on `-1`
  child exit, prevented Win11 `UAC_InputIndicatorOverlayWnd` key steal, fixed
  `--windowed`/`--no-pad` CLI shadowing and F4 INI persistence, prevented
  Save/Open file dialog CWD drift (`OFN_NOCHANGEDIR`), and scoped
  `CreateSemaphoreA` names per PID for local 2-instance loopback multiplayer.

### Removed
- The screenshots of the game's art in `docs/screenshots/` (bring your own
  copy; pictures go on GitHub as attachments, `AGENTS.md`).

## [0.1.0] - 2026-12-06

### Added
- The lift on pcrecomp main: `tools/catalog.py` (`cpp/rtti.py` seeds, padded
  data pointers, `disasm32`) and `run_lift.py` (`drive32`): 9,361 functions,
  0 errors, no IDA.
- The Windows host on `runtime/native32` (`src/runtime/host.c`): from the
  title through New Game and the movies into the first mission.
- The remaster: pcrecomp's shared presenter (any window size, F11/Alt+Enter
  and the game's own F4, F10, `hellbender-recomp.ini`, `--res`), an XInput
  pad as the game's joystick, and a WAV tap of the game's sound (`--wav`);
  `--classic` for the original windows.
- The movies play from a copied game folder: `[CD-ROM]` paths that are empty
  or name a drive that is gone are answered with the folder's own
  `system\Story` and PODs.
- Headless runs: `--headless`, `--watchdog`, `--key`, `--shot`, `--fake-pad`;
  `tools/vm.sh` for the netlab test VM.
- `Setup.cmd`/`tools/setup.ps1`, `launcher/launcher.json` and the installer
  workflow (Windows).
- `docs/bringup.md`: each wall and its fix.

### Removed
- The IDA-seeded pipeline (`gen_imports.py`, the IDA function log, the
  hand-written import table).
