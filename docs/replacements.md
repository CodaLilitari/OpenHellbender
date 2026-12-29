# Replaced functions

Phase 2 of the [roadmap](roadmap.md) replaces the game's functions one at a time with readable C, inside the running game. This file is the ledger the roadmap asks for: every replacement, with its address and how it was checked.

## How a replacement goes in

The recomp builds every function of `HELLBEND.EXE` from lifted C, so a replacement simply takes the lifted function's place in the build:

1. **Write it** in `src/replace/XXXXXXXX_name.c`, the address in hex, defining `void sub_XXXXXXXX(void)`. Call `OR_LIFTED(va, sub_XXXXXXXX_lifted)` **before** `ENTER(va)` so a comparison run or an entry into the middle of the function goes straight to the lifted body. That body traces its own entry. Calling `ENTER` first counts the same call twice in a traced build. The other helpers in `src/replace/replace.h` include `ARG(n)` to read an argument and `RETURN(v)` to return as `ret` would.
2. **The lifted function steps aside.** `tools/replacements.py` renames it `sub_XXXXXXXX_lifted` in `src/recomp/gen` and declares it. CMake runs the tool at configure time and `run_lift.py` after each lift, and taking a file out of `src/replace` gives the lifted function its name back. Every call to the address, direct or through the dispatch table, now reaches the replacement.
3. **Check it** with a trace ([traces.md](traces.md)): the script below, recorded with the replacement and without it, must give the same trace, frame for frame, in the picture and in the game's data. Two ways to get the "without":
   - the same build with `OHB_LIFTED=XXXXXXXX` (hex, comma-separated for more, or `OHB_LIFTED=1` for all replacements), which runs the lifted body in the replacement's place. A list naming anything that is not replaced, a typo included, ends the run: skipping it would compare the new code with itself;
   - a build with the file taken out of `src/replace`.

```sh
K=""; for t in 6 8 10 12 14 16 18; do K="$K --key 0x1B@$t"; done
S="--run --headless --mute --start new --key 0x0D@3 $K --watchdog 25 --replay"
OHB_LIFTED=004564B0 build-linux/hellbender $S --frame-log lifted.frames
build-linux/hellbender $S --frame-log replaced.frames
python3 tools/trace_compare.py lifted.frames replaced.frames
```

The rules a replacement keeps: it is called with `g_esp` at the dummy return address and its arguments above; it keeps `ebx`, `esi`, `edi` and `ebp`; it pops the return address (`RETURN`); and, until its own callers are replaced, it leaves the scratch registers as the original did, when that costs nothing.

## On Windows

The 64-bit program replays on Windows as on Linux, and gives the same log ([traces.md](traces.md)). The 32-bit Windows host has no replay and runs in real time, so two flights cannot be compared frame by frame. Fly the same keys twice, hidden and muted, the second time with the lifted bodies, and look at the pictures side by side. `--game` names a copy of the game folder (here `C:\flight\game`, copied there first), so the player's settings and saves stay as they are. In a batch file, from the repository's folder:

```bat
set "OUT=C:\flight"
rem Quick Configuration, New Game, then Enter past the movies and the briefing.
set "K=--key 0x55@3 --key 0x71@6 --key 0x0D@9 --key 0x0D@11 --key 0x0D@12.5 --key 0x0D@14 --key 0x0D@15.5 --key 0x0D@17 --key 0x0D@18.5 --key 0x0D@20 --key 0x0D@21.5"
rem Throttle, right, fire, climb, roll, left, dive, fire, chase view, right.
set "F=--key 0x58@25:9000 --key 0x27@27:3000 --key 0x20@29:3000 --key 0x28@31:1500 --key 0x24@33:1500 --key 0x25@35:3000 --key 0x26@38.5:900 --key 0x20@39:4000 --key 0x4F@42 --key 0x27@43:3000"
set "OHB_LIFTED="
call :fly new
set "OHB_LIFTED=1"
call :fly lifted
exit /b

:fly
set "S="
for %%t in (24 27 29 31 33 37 41 43 45) do call set "S=%%S%% --shot %%t %OUT%\%1-%%t.bmp"
build\hellbender.exe --run --headless --mute --game "%OUT%\game" --watchdog 54 %K% %F% %S% > "%OUT%\%1.log" 2>&1
echo %1: exit %ERRORLEVEL%
exit /b
```

At 24 seconds the ship stands on its pad, and the throttle opens at 25. Exit code 4 is the watchdog's, the normal end.

**21 December 2026**, on Andrei's PC: a fresh clone of `3099ddc` built by `Setup.cmd` (Visual Studio 18, MSVC for x86; pcrecomp `f4a8386`), mission 1 in the software renderer at 320 × 400. One run each, with a few more keys and pictures than above:

- **The same flight.** The 14 pairs of pictures from 24 to 51 seconds show the same canyon, pads, guns, sky, stars and chase view, drifting apart a little by the end, as real time does.
- **The same picture as Linux.** At 24 seconds nothing but the weather moves. With the window's stretch undone, 98.50% of the 320 × 400 pixels are those of frame 222 of a `tools/ohb_agent.py` software game with the same settings file. The rest is rain, moving clouds, the crosshair's blink and the message text; the ground, the buildings and the cockpit are the same pixels. The lifted run's picture is 98.67% frame 225.
- **Which code ran.** The watchdog's stack names `sub_0040F220` and `ohb_intersect` in the first run, `sub_00437F90_lifted`, `sub_0048A310_lifted`, `sub_0040F8E0_lifted` and `sub_00458500_lifted` in the second.
- **Speed.** After 50 seconds the first had used 42.6 seconds of processor time, the second 48.5. They presented 2,548 and 2,659 frames in 54 seconds, menus and movies included.
- **A wrong list.** `OHB_LIFTED=4A7C18,4A7C19` stops the game with the message, exit code 1.

## Replacements

| Address | Name | Replacement | Checked by |
| --- | --- | --- | --- |
| `0x4564B0` | `dl_origin`: display list command 1, a model's origin and the camera seen from it | [`004564B0_dl_origin.c`](../src/replace/004564B0_dl_origin.c) | the mission-1 script, 512 frames into flight, where it runs about 120,000 times a second: the same trace, data included, as the lifted body run in its place (`OHB_LIFTED`), on the plain build and on the traced one |
| `0x42A9A0` | Project an already clipped 3D line endpoint | [vertex_project_only](../src/replace/0042A9A0_vertex_project_only.c) | [Projection tests and replays](projection.md) |
| `0x42A8C0` | Classify and project a camera-space terrain vertex | [vertex_project_clip](../src/replace/0042A8C0_vertex_project_clip.c) | [Projection tests and replays](projection.md) |
| `0x42A690` | Transform a model vertex, classify it and project if visible | [vertex_transform](../src/replace/0042A690_vertex_transform.c) | [Projection tests and replays](projection.md) |
| `0x42A510` | Transform a point without projecting it | [point_transform](../src/replace/0042A510_point_transform.c) | [Projection tests and replays](projection.md) |
| `0x429F00` | Construct the camera matrix with aspect and zoom | [camera_matrix_build](../src/replace/00429F00_camera_matrix_build.c) | [Projection tests and replays](projection.md) |
| `0x40EE30` | Intersect the right plane | [intersect_right](../src/replace/0040EE30_intersect_right.c) | [Polygon checks](polygons.md) |
| `0x40EF80` | Intersect the left plane | [intersect_left](../src/replace/0040EF80_intersect_left.c) | [Polygon checks](polygons.md) |
| `0x40F0D0` | Intersect the top plane | [intersect_top](../src/replace/0040F0D0_intersect_top.c) | [Polygon checks](polygons.md) |
| `0x40F220` | Intersect the bottom plane | [intersect_bottom](../src/replace/0040F220_intersect_bottom.c) | [Polygon checks](polygons.md) |
| `0x40F370` | Clip the polygon against the right plane | [clip_poly_right](../src/replace/0040F370_clip_poly_right.c) | [Polygon checks](polygons.md) |
| `0x40F460` | Clip the polygon against the left plane | [clip_poly_left](../src/replace/0040F460_clip_poly_left.c) | [Polygon checks](polygons.md) |
| `0x40F560` | Clip the polygon against the top plane | [clip_poly_top](../src/replace/0040F560_clip_poly_top.c) | [Polygon checks](polygons.md) |
| `0x40F650` | Clip the polygon against the bottom plane | [clip_poly_bottom](../src/replace/0040F650_clip_poly_bottom.c) | [Polygon checks](polygons.md) |
| `0x40F750` | Correct zero depth or an outlying coordinate | [clip_poly_clamp](../src/replace/0040F750_clip_poly_clamp.c) | [Polygon checks](polygons.md) |
| `0x40F7B0` | Gather and classify indexed vertices | [polygon_gather](../src/replace/0040F7B0_polygon_gather.c) | [Polygon checks](polygons.md) |
| `0x40F8E0` | Submit polygons with at least three vertices | [polygon_draw](../src/replace/0040F8E0_polygon_draw.c) | [Polygon checks](polygons.md) |
| `0x4580F0` | Compare signed polygon depths | [polygon_depth_compare](../src/replace/004580F0_polygon_depth_compare.c) | [Polygon checks](polygons.md) |
| `0x4597D0` | Handle textured display command 37 | [dl_polygon_textured](../src/replace/004597D0_dl_polygon_textured.c) | [Polygon checks](polygons.md) |
| `0x48A310` | Scale and offset texture coordinates | [polygon_vertex_fixup](../src/replace/0048A310_polygon_vertex_fixup.c) | [Polygon checks](polygons.md) |
| `0x457AE0` | Apply queued corner attributes and shading | [polygon_draw_queued](../src/replace/00457AE0_polygon_draw_queued.c) | [Queue checks](polygons.md#command-24-and-queue-playback) |
| `0x458140` | Queue one visible command 24 | [polygon_queue_one](../src/replace/00458140_polygon_queue_one.c) | [Queue checks](polygons.md#command-24-and-queue-playback) |
| `0x458280` | Collect, sort and submit queued faces | [queue_display_polygons](../src/replace/00458280_queue_display_polygons.c) | [Queue checks](polygons.md#command-24-and-queue-playback) |
| `0x458500` | Handle command 24 and shadow polygons | [dl_polygon_corners](../src/replace/00458500_dl_polygon_corners.c) | [Queue checks](polygons.md#command-24-and-queue-playback) |
| `0x48A6A0` | Compute fixed-point face lighting | [polygon_light](../src/replace/0048A6A0_polygon_light.c) | [Queue checks](polygons.md#command-24-and-queue-playback) |
| `0x4261F0` | Submit to the Direct3D device when present | [d3d_polygon_submit](../src/replace/004261F0_d3d_polygon_submit.c) | [Scan checks](polygons.md#scan-conversion) |
| `0x437B20` | Interpolate six fields of a software edge | [polygon_edge](../src/replace/00437B20_polygon_edge.c) | [Scan checks](polygons.md#scan-conversion) |
| `0x437E10` | Normalize UV and depth for perspective spans | [polygon_perspective](../src/replace/00437E10_polygon_perspective.c) | [Scan checks](polygons.md#scan-conversion) |
| `0x437F90` | Project new vertices and submit Direct3D polygons or software spans | [polygon_scan](../src/replace/00437F90_polygon_scan.c) | [Scan checks](polygons.md#scan-conversion) |
| `0x4A7C18` | Draw a textured software span for command 37 | [textured_span](../src/replace/004A7C18_textured_span.c) | [Row, state and MCP comparisons](spans.md) |
| `0x41ADF0` | How high the ground is at a place | [ground_surface](../src/replace/0041ADF0_ground_surface.c) | [World checks](#the-world) |
| `0x41BDA0` | The caves' floor there | [cave_floor](../src/replace/0041BDA0_cave_floor.c) | [World checks](#the-world) |
| `0x41C050` | The caves' ceiling there | [cave_ceiling](../src/replace/0041C050_cave_ceiling.c) | [World checks](#the-world) |
| `0x41C300` | What is below a place, boxes too | [ground_height](../src/replace/0041C300_ground_height.c) | [World checks](#the-world) |
| `0x41C4D0` | What is above it | [ground_above](../src/replace/0041C4D0_ground_above.c) | [World checks](#the-world) |
| `0x4279B0` | The first thing between two places: ground, boxes, caves, buildings | [trace](../src/replace/004279B0_trace.c) | [World checks](#the-world) |
| `0x4277C0` | Slide along what was hit | [slide](../src/replace/004277C0_slide.c) | [World checks](#the-world) |
| `0x427280` | Move the ship's cube where nothing is in its way | [ship_collide](../src/replace/00427280_ship_collide.c) | [World checks](#the-world) |
| `0x4122A0` | Ground, caves and boxes that move: [quakes](#quakes) | [quakes_step](../src/replace/004122A0_quakes_step.c) | [Quake checks](#quakes) |
| `0x410B80` | What a shot at the ground or a box sets off: doors, switches | [quakes_shot](../src/replace/00410B80_quakes_shot.c) | [Quake checks](#quakes) |
| `0x410C60` | What an objective sets off | [quakes_objective](../src/replace/00410C60_quakes_objective.c) | [Quake checks](#quakes) |
| `0x463AA0` | Fly the player's ship for a step | [ship_step](../src/replace/00463AA0_ship_step.c) | [World checks](#the-world) |
| `0x401240` | Sparks about a way | [burst](../src/replace/00401240_burst.c) | [Battle checks](#the-battle) |
| `0x401590` | Sparks of two colours all round it; the way and the speed it does not use | [burst_missile](../src/replace/00401590_burst_missile.c) | [Battle checks](#the-battle) |
| `0x4017D0` | Sparks all round it | [burst_round](../src/replace/004017D0_burst_round.c) | [Battle checks](#the-battle) |
| `0x401ED0` | Sparks, once a frame | [bursts_step](../src/replace/00401ED0_bursts_step.c) | [Battle checks](#the-battle) |
| `0x40CB00` | It has nothing left | [thing_dies](../src/replace/0040CB00_thing_dies.c) | [Battle checks](#the-battle) |
| `0x40D2B0` | So much of a weapon hits it there | [thing_hurt](../src/replace/0040D2B0_thing_hurt.c) | [Battle checks](#the-battle) |
| `0x40D650` | He flies into one of the things | [player_meets](../src/replace/0040D650_player_meets.c) | [Battle checks](#the-battle) |
| `0x40D850` | What flew from the one to the other has hit it | [thing_pushed](../src/replace/0040D850_thing_pushed.c) | [Battle checks](#the-battle) |
| `0x424EC0` | Whom the others are after | [quarry_step](../src/replace/00424EC0_quarry_step.c) | [Battle checks](#the-battle) |
| `0x426E90` | What the player begins with, and after his ship was lost | [player_begin](../src/replace/00426E90_player_begin.c) | [Battle checks](#the-battle) |
| `0x4649F0` | The player's ship, once a frame: his keys, its flight, what it meets, what he gets back | [player_step](../src/replace/004649F0_player_step.c) | [Battle checks](#the-battle) |
| `0x4653A0` | So much harm for the player | [player_hurt](../src/replace/004653A0_player_hurt.c) | [Battle checks](#the-battle) |
| `0x465650` | Whether that was close enough to hurt him | [player_at](../src/replace/00465650_player_at.c) | [Battle checks](#the-battle) |
| `0x465910` | More or less energy for the weapons, and what of it was too much | [weapon_energy_add](../src/replace/00465910_weapon_energy_add.c) | [Battle checks](#the-battle) |
| `0x4659F0` | More or less energy, and what of it was too much | [ship_energy_add](../src/replace/004659F0_ship_energy_add.c) | [Battle checks](#the-battle) |
| `0x465A70` | An eighth of the ship's energy goes to its shield | [energy_to_shield](../src/replace/00465A70_energy_to_shield.c) | [Battle checks](#the-battle) |
| `0x465BA0` | An eighth of the ship's energy goes to its weapons | [energy_to_weapons](../src/replace/00465BA0_energy_to_weapons.c) | [Battle checks](#the-battle) |
| `0x476780` | A new bolt | [bolt](../src/replace/00476780_bolt.c) | [Battle checks](#the-battle) |
| `0x476AC0` | Bolts, once a frame, and what they hit | [bolts_step](../src/replace/00476AC0_bolts_step.c) | [Battle checks](#the-battle) |
| `0x476F90` | An explosion | [blast](../src/replace/00476F90_blast.c) | [Battle checks](#the-battle) |
| `0x4777C0` | Explosions, once a frame | [blasts_step](../src/replace/004777C0_blasts_step.c) | [Battle checks](#the-battle) |
| `0x477890` | A new missile | [missile](../src/replace/00477890_missile.c) | [Battle checks](#the-battle) |
| `0x4779B0` | Missiles, once a frame, and what they hit | [missiles_step](../src/replace/004779B0_missiles_step.c) | [Battle checks](#the-battle) |
| `0x479480` | Missiles' smoke, once a frame | [puffs_step](../src/replace/00479480_puffs_step.c) | [Battle checks](#the-battle) |
| `0x479670` | Mines, once a frame | [mines_step](../src/replace/00479670_mines_step.c) | [Battle checks](#the-battle) |
| `0x47B700` | The missiles' target, once a frame | [target_step](../src/replace/0047B700_target_step.c) | [Battle checks](#the-battle) |
| `0x47BBD0` | Whether a weapon can go after what is chosen as its target | [target_fits](../src/replace/0047BBD0_target_fits.c) | [Battle checks](#the-battle) |
| `0x47D3B0` | All things within so much of a place are hit | [things_about](../src/replace/0047D3B0_things_about.c) | [Battle checks](#the-battle) |
| `0x47D520` | One shot of the player's weapon | [fire](../src/replace/0047D520_fire.c) | [Battle checks](#the-battle) |
| `0x47DAE0` | The weapons' keys, once a frame | [weapons_step](../src/replace/0047DAE0_weapons_step.c) | [Battle checks](#the-battle) |
| `0x47E860` | Something thrown by an explosion | [piece](../src/replace/0047E860_piece.c) | [Battle checks](#the-battle) |
| `0x47ED50` | The pieces that explosions threw, once a frame | [pieces_step](../src/replace/0047ED50_pieces_step.c) | [Battle checks](#the-battle) |
| `0x47EED0` | A flash | [flash](../src/replace/0047EED0_flash.c) | [Battle checks](#the-battle) |
| `0x47F3F0` | An explosion, and ten more about it | [blast_cloud](../src/replace/0047F3F0_blast_cloud.c) | [Battle checks](#the-battle) |
| `0x4068F0` | So much of the way to its goal, and round to it | [thing_goes](../src/replace/004068F0_thing_goes.c) | [Things checks](#the-things) |
| `0x406DC0` | A bolt from one of its muzzles, if he is not behind it | [thing_shoots](../src/replace/00406DC0_thing_shoots.c) | [Things checks](#the-things) |
| `0x4074E0` | A missile from one of them | [thing_launches](../src/replace/004074E0_thing_launches.c) | [Things checks](#the-things) |
| `0x407D80` | It falls out of the sky | [thing_falls](../src/replace/00407D80_thing_falls.c) | [Things checks](#the-things) |
| `0x40BB00` | What one of the things near him does in a frame, by its kind | [thing_step](../src/replace/0040BB00_thing_step.c) | [Things checks](#the-things) |
| `0x421240` | Along a path on the ground | [thing_walks](../src/replace/00421240_thing_walks.c) | [Things checks](#the-things) |
| `0x475D70` | The caves that one gets to from the ship's cell | [sight_about](../src/replace/00475D70_sight_about.c) | [Things checks](#the-things) |
| `0x4922A0` | Where to shoot to hit him | [thing_leads](../src/replace/004922A0_thing_leads.c) | [Things checks](#the-things) |
| `0x492750` | Whether he has it ahead of him | [thing_seen](../src/replace/00492750_thing_seen.c) | [Things checks](#the-things) |
| `0x492940` | Whether it has him ahead of it | [thing_sees](../src/replace/00492940_thing_sees.c) | [Things checks](#the-things) |
| `0x4944C0` | It flies toward a place, or away from it, as a ship does | [thing_steers](../src/replace/004944C0_thing_steers.c) | [Things checks](#the-things) |
| `0x495DE0` | The mines that some of them lay in his way, once a frame | [laid_step](../src/replace/00495DE0_laid_step.c) | [Things checks](#the-things) |
| `0x426CF0` | What one can pick up, once a frame, and what it gives | [gifts_step](../src/replace/00426CF0_gifts_step.c) | [Objectives' checks](#objectives-and-pickups) |
| `0x426F80` | Something to pick up is left there | [gift_left](../src/replace/00426F80_gift_left.c) | [Objectives' checks](#objectives-and-pickups) |
| `0x471770` | The next objective that is not done | [goal_next](../src/replace/00471770_goal_next.c) | [Objectives' checks](#objectives-and-pickups) |
| `0x471BA0` | The one before | [goal_previous](../src/replace/00471BA0_goal_previous.c) | [Objectives' checks](#objectives-and-pickups) |
| `0x471DF0` | Whether what there is to do is done, once a frame | [goals_step](../src/replace/00471DF0_goals_step.c) | [Objectives' checks](#objectives-and-pickups), [menus](#menu-hooks) |
| `0x4967B0` | A fighter | [thing_fighter](../src/replace/004967B0_thing_fighter.c) | [Things checks](#the-things) |
| `0x4976D0` | What waits at its place for him | [thing_lurks](../src/replace/004976D0_thing_lurks.c) | [Things checks](#the-things) |
| `0x497BE0` | The same in the caves | [thing_lurks_low](../src/replace/00497BE0_thing_lurks_low.c) | [Things checks](#the-things) |

### The world

These nine are the engine's `src/engine/world` and `src/engine/flight`, which [OpenHellbender's own
program](standalone.md) flies with too. Two of them hand a case back to the original's code:

- `trace` where the original goes by what its stack held: a way along a plane, and a cave's cell
  that is shut in two opposite corners (`ohb_trace` says so).
- `ship_step` for the pointer, a twist grip, a throttle lever, the autopilot, and `Ctrl`.

Checked: the scripts in software, Direct3D, widescreen and without films have the logs they had
([traces.md](traces.md)). So does the sweep of the 23 missions, but for four bytes in 11 of its 33,617
frames, each the first of a mission: the padding at `0x62D5E4`, which the original copies from
its stack, unwritten, and which therefore shows what ran before. Since `trace` [answers more
itself](handoff.md#ships-that-stuck-to-slopes-29-december-2026), on 29 December, two more frames differ there. 60 random steps in each of two
missions gave the same data in every frame with these nine as with the originals. And for `trace`,
3.6 million random ways in all 23 missions had the same answer, all 14 numbers of it
(`tools/test_traces.py`, on a build with `-DHELLBENDER_TEST_TRACES=ON`).

### Quakes

The original's word for ground, caves and boxes that rise and fall: doors, lifts, switches, waves.
The engine's `src/engine/world/quakes.c` is all of it, and [our own program](standalone.md#what-moves)
uses it too. The three replacements hand it the original's records, and put back what has
changed; the sounds, a switch's textures and the explosion of a box that breaks are the
original's calls still.

Checked by `tools/test_quakes.py`, on a build with `-DHELLBENDER_TEST_QUAKES=ON`: as each of the 23
missions begins, the original's functions and these move its 1,849 quakes, from the same memory,
three times for 1,500 steps of random length, with 18,244 random shots, objectives and places of
the ship among them. After each of the 103,500 steps the map, the quakes and the sounds that they
had begun were the same.

What a box in the caves leaves when it is shot to pieces is [mended](#repairs) in ours, and the test does the same to
the original's map before it compares.

### The battle

These are the engine's `src/engine/battle`: the player's weapons, bolts, missiles and mines,
explosions with their pieces, sparks and smoke, what they do to the things that they hit, and what the player
loses and gets back. [Our own program](standalone.md#the-battle) shoots with it too. The
lists' records are laid out as the original's are, to the byte, so a replacement steps the game's own memory in
place; the single numbers (`battle_guest.h` lists them) are copied in, and put back before and after
whatever the original's code does in between. In a game with others, whose shots go to the others as
well, all of them hand over to the original's code.

What the original draws at once, in the middle of a step, is drawn there still: the engine only says what
is to be seen. The functions of the 23 missions that are not among these are what nothing in them
calls: mortars' shells (`0x47E480`) and one kind of glow.

#### Both, one after the other

`tools/test_both.py` compares a replacement with the original's function in the running game, on a build
with `-DHELLBENDER_TEST_BOTH=ON`. For each call the original's runs first, with all that it
calls; then the game's data, its heap and the stack above are put back, and ours runs from the
same memory. Every byte has to be the same afterwards. The game goes on, so a flight is thousands of such
comparisons, up to a thousand in a second: meanwhile the game's memory may only be read, and the first write to a page
has it kept, so that a call costs what it touches. (So this needs Linux.) `OHB_BOTH_FROM` leaves the missions before one alone, and what the
original leaves to chance is counted, not compared (`left_to_chance` in `test_both.c`).

```sh
cmake -S . -B build-both -G Ninja -DHELLBENDER_TEST_BOTH=ON ...      # else as for the recompiled game
python3 tools/test_both.py build-both/hellbender /path/to/hellbender 476AC0,4779B0,4653A0/1 1 23 40
```

It flies about at random in each mission and shoots, and so that there is something to compare, it gives
the ship another weapon, other energies, another target, or puts it in front of one of the things
every now and then, and some of those into a state that takes long to come by itself. With `OHB_WILD_KIND=52` it stays near things of
that [kind](things.md). The build counts too which lines of the engine have run (`gcov`), so what no
comparison has seen yet can be looked up.

**Checked:**

- The 15 of these that the original's code still calls in a game alone, in all 23 missions, 40 seconds in each:
  413,263 calls, 272,486 of which did something, and not one byte otherwise. They are the ones of each
  frame (`0x401ED0`, `0x424EC0`, `0x4649F0`, `0x476AC0`, `0x4777C0`, `0x4779B0`, `0x479480`, `0x479670`, `0x47B700`,
  `0x47DAE0`, `0x47ED50`), a hit from one of the things (`0x4653A0`), a new ship (`0x426E90`) and the two energy
  keys. The rest are called by these.
- 800 of the 811 lines of `actors.c`, `blasts.c`, `player.c`, `shots.c` and `weapons.c` have run in such a comparison. The
  others are for a thing that can only be hit at certain corners of its model, which no mission has, and for the flashes of
  a fighter that burns as it falls.
- The scripts of [the hand-off](handoff.md#the-64-bit-program-on-windows-21-and-22-december-2026) end with the data that they had, on
  Linux and Windows, and every picture of the sweep of the 23 missions is the same. Its log differs in 9,873 of
  33,617 frames, where the padding at `0x62D5E4` has something else in it ([above](#the-world)): in the memory of
  three such frames, one in each of the first three missions, nothing else did.

### The things

`0x40BB00` is what one of a mission's things does in a frame. What the 26 [kinds](things.md) of the 23 missions
do is `src/engine/battle` (`doings.h`); a kind that is not there goes to the
original's code. The functions above it in the table are smaller ones that it calls: they are replacements so that
they can be compared on their own, with `OHB_LIFTED=0040BB00,004967B0,004976D0,00497BE0`.

Ours is not what the original does in two places, where it takes numbers from its stack that nobody has put there:

- **Steering** (`0x4944C0`) wants to look at the ground a frame ahead, but works out how fast the thing goes in the world only
  further down. What it finds there is how another thing went, or an address, or no number at all; then it takes the ground's height
  from the map's edge ([found on 21 December](handoff.md#sdl3-and-64-bits-on-linux-21-december-2026)). Ours looks where
  the thing is, and so does the original's in the comparison, which clears those words. It only matters to one that wants to go
  lower than the ground lets it.
- **Kinds 56, 58 and 59**, when they are too close to turn, fly away from a place that is not set, or look at one. Ours is
  him.

**Checked:**

- Every call of `0x40BB00`, of `0x475D70` and of `0x495DE0` in all 23 missions, a minute in each, above the ground and in the
  caves: 1,088,000 calls, 716,774 of which did something, and not one byte otherwise. 625 more were
  left to chance, as above.
- 18 more minutes, each of them near things of one of the rarer kinds, the guardians of SHIP and SHIP2 among them
  (`OHB_WILD_KIND`): 349,000 calls of `0x40BB00`, and again not a byte.
- 752 of the 755 lines of `doings.c`, `gunners.c`, `pilots.c`, `fighters.c`, `lurkers.c`, `swarm.c` and `walkers.c` have run in such a
  comparison. Two of the others are for one that travels along a path on the ground, which no mission has.

### Objectives and pickups

[objectives.md](objectives.md) has what they are. `src/engine/battle/goals.c` and `gifts.c` do it. Four parts of `0x471DF0` stay
the original's: a guardian with helpers, a gate that throws one somewhere else, multiplayer's, and
the typed word that takes one to what there is to do. No mission has the first two.

When something is done, the original goes on for the rest of that frame with a place that it has not written: it is what
the stack has left there. It comes to the direction and the distance on the display, which are right again in the next
frame. Ours takes the place of what was done, and the comparison puts that place there for the original.

**Checked:**

- Every call of `0x426CF0` (all that lies about, once a frame), `0x426F80`, `0x471DF0`, `0x471770` and `0x471BA0` in all 23 missions, 40 seconds
  in each and as long again in 19 of them, with all kinds of things to pick up on the way, a guardian as the objective or another
  one, done or not, times that run out and beacons: 168,888 calls, and not one byte otherwise. (A beacon keeps the time at which
  it was dropped, and the two runs of a call read the clock one after the other. Once that made a difference, so the test now
  puts the clock back between them.)
- All 60 lines of `gifts.c` have run in such a comparison, and 130 of the 168 of `goals.c`. 34 of the others make the list when a mission
  begins, which is compared with the original's memory instead ([objectives.md](objectives.md#what-was-checked)); four are for a beacon that
  lies beside what one is to do, and for the last guardian of all.

## Repairs

A repair is written like a replacement, but it changes what the original does, where that is plainly a mistake and the game's play stays what it was meant to be. It has to say what it changes; `OHB_LIFTED` brings the original's way back.

| Address | Name | Repair | Checked by |
| --- | --- | --- | --- |
| `0x489C10` | `texture_size_load`: one size of a texture into the renderer's memory | [`00489C10_texture_size_load.c`](../src/replace/00489C10_texture_size_load.c) gives 58 textures the level's palette for one that is not theirs: [two hidden photographs](textures.md#two-hidden-photographs), the power cans, two more | `tools/test_own_colours.py`. In the game's data only those textures' average colours differ, in their records (`+0x48` from `0x5D29F0`) and in the level's own list of them (from `0x75ACE0`): 1 byte in mission 1, 97 in mission 6. The reference flights' pictures are the same, and their data hashes changed ([handoff](handoff.md)); with `OHB_LIFTED=489C10` they are the old ones |
| `0x4763D0` | `caves_mapped`: which cells of the caves one can fly through | [`004763D0_caves_mapped.c`](../src/replace/004763D0_caves_mapped.c) clears the map at `0x6210D0` for each level. The original clears the one at `0x61D0C0` twice instead, and mixes a level's cells with those of the levels before it, so that [the swarm](things.md#the-swarm-0x4999a0) loses its way. A mission that is the first since the program was started is as it was: the same map, and the same game | Ours without the clearing against the original's memory in all 23 levels, one after the other: the same 16,384 cells in each |
| `0x410AD0` | `box_quake_begin`: a box that is shot to pieces is gone | The engine's `ohb_quakes_shot`, in [`00410B80_quakes_shot.c`](../src/replace/00410B80_quakes_shot.c), leaves the cell as one that never had a box. The original gives both of its heights 0. On the ground that is nothing. In the caves -127.5 is nothing, and 0 is a lid for `0x41C4D0`, just where the caves end: each frame puts the ship back a unit below it. Mission 10 (`KREASH2`) has such a box over its only way out. One got past the lid by rising more than two units in a single frame, with the turbo at 24 frames a second or fewer, without it at 8. That was easy in 1996. At 60 frames a second nobody gets out | A ship flown straight up through the hole, by the engine: at 60 steps a second it stays at -1 with the original's heights, turbo or not, and gets out with ours. At 20 with the turbo and at 7 without it gets out either way |

## Widescreen hooks

The eleven hooks below work together. For example, `0x42A690` adds a bias to projected X coordinates and `0x437F90` removes it. Before enabling Hor+, the 64-bit host checks `ohb_wide_compatible()` in [widescreen.c](../src/replace/widescreen.c). Keep that list in sync with the table. Run comparisons with `--wide` off when using `OHB_LIFTED=1` or selecting any of these hooks. Other replacements, including `OHB_LIFTED=004564B0`, can be compared in widescreen.

Four hooks, `0x429F00`, `0x42A690`, `0x42A8C0` and `0x437F90`, are also full replacements in ordinary views. The other seven still use the lifted code in 4:3. In the wide view `0x437F90` uses the same portable projection for newly clipped vertices and removes the horizontal bias from already projected ones. Compare Hor+ to the previous complete wide implementation and [check its centre against 4:3](direct3d.md#wider-view-hor-widescreen).

| Address | Name | Hook | Checked by |
| --- | --- | --- | --- |
| `0x485910` | `view_rect_set`: sets `[0x5B3650..0x5B365C]` and `[0x5B37EC..0x5B37FC]`; widens `[0x5B3650]` (`proj_half_w`) in Hor+ `--wide` mode while keeping 640×480 CPU-2D bounds | [`00485910_view_rect_set.c`](../src/replace/00485910_view_rect_set.c) | `--wide` off: software 512 frames (`a877c11b02f024d1`) and Direct3D 740 frames (`d1ffde0a25c27b5e`, `763acfa0a81253f3` before 21 December) match baseline and `OHB_LIFTED=1` byte-for-byte in `--frame-log` and `--d3d-log`; `--wide` on: verified Hor+ projection |
| `0x429F00` | `camera_matrix_build`: starts a scene, so it gives the main view `[0x5B3650]` for whoever draws it, the wide half width while Direct3D does (`[0x502268]`) and the game's own 319 in its window | [`00429F00_camera_matrix_build.c`](../src/replace/00429F00_camera_matrix_build.c) | `--wide` on: the 740-frame reference `7f4286a5a25658de` unchanged; `F1` and `F4` in flight, twice there and back: in the window the 4:3 run's pictures byte for byte, and 794,352 software spans within their rows and matching the lifted drawer |
| `0x42A690` | `vertex_transform`: adds `+OHB_WIDE_SX_BIAS` (`1024<<16`) to in-frustum `[v+0x18]` in widened main 3D view so negative `sx < 0` does not collide with bit-31 outcode flag | [`0042A690_vertex_transform.c`](../src/replace/0042A690_vertex_transform.c) | same `--wide` off / `OHB_LIFTED=1` exact trace check; `--wide` on keeps `0x40F7B0` and terrain/sky outcode checks intact across `x < 0` |
| `0x42A8C0` | `vertex_project_clip`: same `+OHB_WIDE_SX_BIAS` for in-frustum terrain subdivision vertices (`0x415420`) | [`0042A8C0_vertex_project_clip.c`](../src/replace/0042A8C0_vertex_project_clip.c) | same `--wide` off / `OHB_LIFTED=1` exact trace check |
| `0x437F90` | `polygon_scan`: projects clipped vertices (bit 31 set) to signed `sx` and strips `-OHB_WIDE_SX_BIAS` from already-projected vertices before `0x4261F0` -> `0x403EF0` | [`00437F90_polygon_scan.c`](../src/replace/00437F90_polygon_scan.c) | same `--wide` off / `OHB_LIFTED=1` exact trace check; `--wide` on submits signed `dvSX` across `[320-wide_half_w, 320+wide_half_w]` |
| `0x404440` | `d3d_fill_view`: widens the Direct3D sky/background fill quad horizontally across `[320-wide_half_w, 320+wide_half_w]` in `--wide` mode | [`00404440_d3d_fill_view.c`](../src/replace/00404440_d3d_fill_view.c) | same `--wide` off / `OHB_LIFTED=1` exact trace check |
| `0x404380` | `d3d_clear`: widens the Direct3D quad-clear path (`[0x5002A0]!=0`) horizontally in `--wide` mode | [`00404380_d3d_clear.c`](../src/replace/00404380_d3d_clear.c) | same `--wide` off / `OHB_LIFTED=1` exact trace check |
| `0x451210` | `view_border_draw`: suppresses the 1-pixel CPU-2D grey border box at `x=1` and `x=639` in `--wide` Direct3D mode so no vertical seam lines cross the wide 3D view | [`00451210_view_border_draw.c`](../src/replace/00451210_view_border_draw.c) | same `--wide` off / `OHB_LIFTED=1` exact trace check |
| `0x420A60` | `cockpit_draw`: latches per-frame full-cockpit visibility (`[0x5125D4]==2 && [0x512568]==0 && [0x502268]!=0`) for the host's plain widescreen side panels | [`00420A60_cockpit_draw.c`](../src/replace/00420A60_cockpit_draw.c) | same `--wide` off / `OHB_LIFTED=1` exact trace check; verified 0 on title/briefing/fly-in/chase/external/HUD-only/HUD-off |
| `0x485760` | `star_pixel_draw`: bounds-checks unclipped CPU-2D starfield writes to `[0, picture_width) x [0, picture_height)` in `--wide` mode | [`00485760_star_pixel_draw.c`](../src/replace/00485760_star_pixel_draw.c) | same `--wide` off / `OHB_LIFTED=1` exact trace check |
| `0x484F00` | `line_draw_unclipped`: routes out-of-bounds CPU-2D 3D lines (e.g. rain streaks via `0x459A40`) through `0x4871C0` (`line_draw_clipped`) in `--wide` mode | [`00484F00_line_draw.c`](../src/replace/00484F00_line_draw.c) | same `--wide` off / `OHB_LIFTED=1` exact trace check |

Shared widescreen configuration and host/guest state live in [`widescreen.h`](../src/replace/widescreen.h) and [`widescreen.c`](../src/replace/widescreen.c).

## Menu hooks

[The new menus](usage.md#menus) reach the game in five places. Each hook calls what the host has put into `ohb_menu_hooks` ([`menu_hooks.h`](../src/replace/menu_hooks.h)), and then, but for the fourth, the lifted function. Where the host puts nothing there, as in the 32-bit program, in a replay, in every `--headless` run and with `--menus original`, the game goes on as it was.

| Address | Name | Hook | What it is for |
| --- | --- | --- | --- |
| `0x454B40` | `title_command`: a pass of the title's loop | [`00454B40_title_command.c`](../src/replace/00454B40_title_command.c) | the title's menu is open here; a choice becomes the command the game looks for, `[app + 0x128]` |
| `0x471DF0` | `objectives_update`: a frame's last step, once it has been shown | [`00471DF0_goals_step.c`](../src/replace/00471DF0_goals_step.c), a [replacement](#objectives-and-pickups) too | a paused flight stands still here, between two frames. A flight that is left ends as a demo does, by Escape without the question |
| `0x483210` | `campaign_fly`: one mission after another | [`00483210_campaign_fly.c`](../src/replace/00483210_campaign_fly.c) | a new game begins at any mission; and the menus hear when a campaign is over |
| `0x49A2E0` | `retry_ask`: Retry Mission (Y/N) | [`0049A2E0_retry_ask.c`](../src/replace/0049A2E0_retry_ask.c) | asked in the menus instead |
| `0x46F160` | `clock_read`: the game's clock | [`0046F160_clock_read.c`](../src/replace/0046F160_clock_read.c) | the time a flight has stood still does not count, so it goes on from where it was |

Checked by the reference flights, which have the same logs with these hooks in the build ([handoff](handoff.md#new-menus-23-december-2026)), and by hand in windows.
