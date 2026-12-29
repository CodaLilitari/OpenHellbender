# Handoff

Where the work stands and what to pick up next. The [roadmap](roadmap.md) says why; this file says what, in order. Update it in the same commit as the work it describes.

## Paused here, 29 December 2026

Andrei asked for a pause. Everything is merged, and nothing runs. To go on, in this order:

1. **[The solo campaign again](#ships-that-stuck-to-slopes-29-december-2026)**, on the repaired ships. Missions 1 and 2 are won
   again, at ticks 25792 and 205115, the second one with what was left from the first. Mission 3 is next. The search
   now lets a pilot fill up on energy before a fight. Without that, none got through mission 2's first cave.
2. **His PC** has our own program of that morning (`6a8fb03`), so without the slopes and the original's saves, and the 64-bit
   recompiled one of 23 December. `Build our own OpenHellbender.cmd` and `Build OpenHellbender 64-bit.cmd` in his game folder bring
   them up to date. Each run needs his yes.
3. [The list](#next).

## The recompiled edition and the newer toolkit, 29 December 2026

pcrecomp's `win32hle-d3d-dx3` took over its upstream's main on 27 December (`f96fb48`, and three fixes up to `25c2fa8`).
From then on nobody could set up the [recompiled edition](recompiled.md). Our own program was never affected: it has
nothing of the toolkit.

- **What was wrong.** Both setup scripts looked for lines that had gone, and called the toolkit too old. Past that, the 64-bit program did
  not link: the toolkit has `recomp_eh_push` and `recomp_eh_pop` now, and [our host](../src/portable/main.c) had stand-ins for them.
- **So that it stays right.** The scripts take the commit that was tested, instead of whatever the branch has. It is in
  [`launcher.json`](../launcher/launcher.json), and there alone. After a change to the toolkit: lift again, run
  [`check_catalog.py`](../tools/check_catalog.py) and the reference flights, then raise it.
- **9,070 functions** instead of 9,362. [The others](bringup.md#1-the-lift) were no functions, or nobody calls them.
- **The same game.** On Linux the [reference flights](#the-64-bit-program-on-windows-21-and-22-december-2026) in software, in
  Direct3D, in widescreen and without movies, and the sweep of all 23 missions, have the pictures, the data and the messages that they had with
  the older toolkit. So do the first two in the 64-bit Windows program, under Wine. `setup-recompiled.sh` was run from a fresh clone with
  no toolkit beside it.
- **Still open:** the 32-bit Windows program, which needs Visual Studio, and `setup.ps1` as a whole. Here its new
  lines were run by themselves. The agents' tests have not been run with this toolkit either.

## The original's saved games, 29 December 2026

Flights that the game of 1996 has saved go on in our own program, and those of the recompiled one. [What is in such a
file](saves.md#what-is-in-it), how a player finds them and what was checked is in [saves.md](saves.md#from-the-original-game).

- **Where it is.** [`hel.c`](../src/engine/data/hel.c) knows where each piece of the original's memory is in the file.
  [`original.c`](../src/engine/flight/original.c) brings them into a flight that has just begun. [`saves.c`](../src/standalone/saves.c)
  lists the files, and `app_load` in [`flying.c`](../src/standalone/flying.c) goes on from either kind.
- **Both ways.** The same code writes a flight of ours into such a file (`ohb_original_put`). That is for the tests alone:
  the recompiled game takes it up, and has to go on as we do.
- **The same frames.** A ship that slides along a hill comes to another place with shorter steps. So
  [`test_original.py`](../tools/test_original.py) gives our flight the lengths of the original's own frames. That is how
  [the slopes](#ships-that-stuck-to-slopes-29-december-2026) and [the sizes](#sizes-of-what-has-parts-29-december-2026) came to light.
- **Still open:** nobody has tried a file that was saved in 1996. All of ours come from the recompiled game, whose code
  for this is the original's. If you have one, `openhellbender --load FILE` tells.

## Sizes of what has parts, 29 December 2026

Pterodactyls, walkers, towers, radar dishes: models that are put together from parts (`MODELS\*.TXT`) were up to 1/680 of a unit
larger or smaller in our own program than in the original. That is nothing to see. But in mission 14 a pterodactyl
flew that much higher over a box, and a missile after it went another way within a second.

- **What it was.** The original measures them in whole numbers of the model's file, 903 to 13,107 of which make a unit, and cuts what is left
  over (`0x46D760`, `0x467870`, `0x4681D0`). Ours went by floats. [`box_of_parts`](../src/engine/data/model.c) does it as the original does.
  Its boxes, middles and radii are the original's to the last bit, in all 23 missions.
- **How it came to light.** By the same comparison as [the slopes](#ships-that-stuck-to-slopes-29-december-2026): both go on from the same saved flight.
- **The test for it had been broken.** [`test_world_data.py`](../tools/test_world_data.py) compares what we read with the original's memory. It did not build any more
  since 23 December, and allowed for 100/65536. It builds, and allows for nothing in sizes now.

The [campaign with three wingmen](../tools/test_own_campaign.py) ends with `23 wins in 867531 steps, last sum d4636138` now,
the same 170 lines from the Linux and the Windows build. With a leader and three wingmen, each mission from scratch and
twelve times over (`0 4 60 3 0 1 12`), 275 of 276 flights are won (276 before), and the pilots get nowhere for 0.25% of the time, as before.
A ship more or less is chance. The sizes are too small a change to show there.

What was said about [recordings and other programs](#ships-that-stuck-to-slopes-29-december-2026) counts for this step as well: `OHB_FLIGHTS_VERSION` is 6.

## Ships that stuck to slopes, 29 December 2026

In our own program a ship that flew into a hill could stay there for good, with its engine running. The recompiled game and
our program went on from the same moment of the same flight in mission 1, and in the fourth frame ours stood still where the
original slid up the hill.

- **What it was.** A ship looks from its middle to where its eight corners want to be
  ([`ohb_collide`](../src/engine/world/collide.c)). On a slope that rises by a cell's side, 8 units, in x and z together, one of
  those ways goes along with the ground. It meets the ground's plane so far off that the number does not fit into 32 bits. The original
  goes on with the low ones (`0x4ABDDC`), and finds nothing in the way. `cross` gave up with −1, and turned that into 1: something in the way at once.
- **How many slopes.** One in thirty: 3.6% of the ground in the 23 worlds that is not level, and 3.1% of the caves' floors and ceilings.
- **The recompiled game never had it.** Where our code said that it was not sure, the original's answered.
  Its [reference flights](#the-64-bit-program-on-windows-21-and-22-december-2026) and the sweep of all missions have the pictures and
  the data that they had, but for [the padding](replacements.md#the-world) in two frames.
- **Now** `collide.c` takes the low bits too, and is left with 4% of random ways where a stack's leftovers decide, of 7% before. All others are
  the original's to the byte ([`test_traces.py`](../tools/test_traces.py)). CTest's `world` slides ships along 17 such slopes, from all sides.

| 23 missions, each from scratch, at most an hour | Before, `7750eb6` | Now |
| --- | --- | --- |
| Leader and three wingmen: `0 4 60 3 0 1 12` | 274 won, 2 lost, got nowhere 0.27% of the time | 276 won, 0.25% |
| Four on their own: `0 4 60 3 0 0 12` | 276 won, 0.27% | 276 won, 0.24% |
| Two of skill 2: `0 2 60 2 0 1 6` | 111 won, 27 lost, 0.26% | 114 won, 24 lost, 0.25% |

A flight of the first row is over 24 seconds sooner, and 3 ships are given up in all of them where it was 15.
The [campaign with three wingmen](../tools/test_own_campaign.py) ended with `23 wins in 822856 steps, last sum 96a15e90`,
the same 178 lines from the Linux and the Windows build, in 17 minutes less than before.

**Agents** get better advice at a ledge. The [Morbos pilot](../tools/fly_morbos.py) came by another way and
hovered in front of a switch that he could see over a ledge. His bolts fly half a unit lower and hit the ledge, forever. The
bots [know this already](#wingmen-who-got-stuck-29-december-2026). Now
`ohb_route` aims at the switch's upper half there, and says whether the guns get to it (`guns_clear`, [agents](agent.md#ask-for-a-route)).

**What does not go on.** Every flight that touches a slope is another one now.

- Recordings from before stop at the first step that differs, those of [the solo campaign](#the-whole-campaign-solo-29-december-2026) and all
  23 separate wins among them. They still play on `7750eb6`. **Still open:** to fly the solo campaign again, on this.
- Programs from before and after this do not fly together (`OHB_FLIGHTS_VERSION`). They say so in the lobby.
- Saved games go on as they are.

## The whole campaign solo, 29 December 2026

All 23 missions are won in a row with one ship, through the standalone MCP, on difficulty 1 and without
wingmen. What was left of the equipment went along from each win into the next. This finishes the checkpoint of 28 December.

- **The run** has 136,493 input steps over 3,615,399 ticks, 16 hours and 44 minutes of flight. Coda flew missions 1 to
  14 and Red 15 to 23, from the win at tick 210234 of mission 14. The last one, mission 23, ended at tick 154072 with
  100% hull and hash `d2fdadbb99fdaa47`. The file has 13,400,552 bytes and SHA-256
  `52bd67a639450c77f77b0bd8792fba4599ce8e755fcff368f57dec88b77102de`.
- **Replayed from its first tick** with [`verify_missions.py --campaign`](../tools/verify_missions.py) on `8c427af` and again on
  `2029ffc`, by the Linux build (GCC 13.3) and the Windows one (Clang, zig 0.17.1). All report the same 23 wins, line for line.
  The Windows program ran under Wine 9.0. Real Windows has seen Coda's flights, but not yet this file.
- **The 23 separate launches** of 28 December gave the same ticks and hashes again on both builds: 112,636 steps, 2,873,453 ticks.
- **How 15 to 23 were flown.** With ordinary controls and the MCP's own instruments. Coda's pilots won 15 to 18. From 19 on
  several of them tried from each checkpoint for the next thing to be done. The one with the most hull, shields, energy
  and time left went on, and the next checkpoint was his. Going back like that leaves no trace in the file. What it
  taught about spending the hour is in the [agent guide](agent.md#spend-the-hour-well).
- **If a change moves the flight**, even by one bit, these files stop at the first step that differs, and the campaign has to be
  flown again to have such a proof. That has [happened](#ships-that-stuck-to-slopes-29-december-2026): they play on `7750eb6` and before. The search took between one and twenty minutes for a mission, on one core. The run, its 23
  legs, the pilots and the search are with Andrei, outside Git.

## Buildings on the way, 29 December 2026

A route knew the ground, the boxes and the doors, and led straight through whatever stood in between. In mission 18
a building stands in the middle of a hall at (230, −60, −316), with room on either side of it, and four pilots
lost a minute and a half there in every flight, all together. [`test_bots`](../tools/test_bots.c) counts such
time now, and says where it was lost.

- **Routes know what stands about**, buildings and ruins alike ([`ohb_ways_about`](../src/engine/world/ways.c)). A passage with
  one in it counts for 8, 24 or 48 units more, the less height it leaves, and the points of the way lead over it or
  under it, with the climb before it. None is closed: where a building fills the only corridor it can still fall.
- **No ship gets through** some passages. Where a roof comes down right behind a ledge there is room on
  either side of the edge and none in between. They count for 160 units more. Most are in mission 10.
- **Off the middle of a cell**, with the first point of the way out of reach, a pilot goes by the middle first. In a corner that
  is no room, a way begins at a room that a ship gets to. A line of sight was enough before, over a ridge too.
- **The hull is a cube** that never turns ([`ohb_collide`](../src/engine/world/collide.c)), so aslant it takes up to 1.4
  times as much room. The pilots, and `leg_clear` and `ohb_clearance` for agents, asked for a square that turns with the way.
  A leg could be called clear and end in a corner for good.
- **Out in the open** he goes over what is in his way (`over_it` in [`bot.c`](../src/engine/flight/bot.c)).
- **Left behind in the caves.** Once one of them has found the way out, that is done for all. The others looked for the
  next checkpoint under the ground then, saw no way, and gave up their ships at the same moment. With nobody flying
  the mission had failed. Now they follow (`is_outside`), and only one at a time gives up a ship, while all others fly.
- **The look at the level** that comes once a second took up to 6 ms here, and takes 0.1 when nothing has moved.

| 23 missions, each from scratch, at most an hour | Before, `6a8fb03` | `7750eb6` |
| --- | --- | --- |
| Leader and three wingmen: `0 4 60 3 0 1 12` | 137 won, 1 lost, got nowhere 0.64% of the time | 274 won, 2 lost, 0.27% |
| Four on their own: `0 4 60 3 0 0 12` | 138 won, 0.67% | 276 won, 0.27% |
| Two of skill 2: `0 2 60 2 0 1 6` | 113 won, 24 lost, 1 stuck, 1.42% | 111 won, 27 lost, none stuck, 0.26% |

The arguments go to `test_bots` after the two archives. The middle column takes the new `test_bots.c` with the older engine, and six flights of
each mission in every row. In mission 18 the leader's four go from 147 seconds a flight to 11, and win three and a half minutes sooner.

Got nowhere: seconds in which a pilot wants to go on, with no door to wait for and no target before him, and has come
less than two units in the last two. It says more about a change than wins do, and sooner.

The [campaign with three wingmen](../tools/test_own_campaign.py) ended with `23 wins in 883152 steps, last sum ca6e66ae` on
that code, the same 183 lines from the Linux and the Windows build, and no mission had to be flown again. The
[solo campaign](#the-whole-campaign-solo-29-december-2026) and the 23 separate launches replayed as before,
tick for tick: nothing of the flight itself had changed.

**Still open:** what is left is spread thin. The worst place, (−420, −41, −159) in mission 19, takes 89 seconds from
four pilots in twelve flights. Two pilots alone still lose one mission in six, nearly half of them in 19 to 22, with hardly any time
lost on the way. What they need there is to fight better.

## Wingmen who got stuck, 29 December 2026

The [campaign with three wingmen](../tools/test_own_campaign.py) was still to be repeated on the
latest navigation (`10c9a23`). It stopped for good in mission 19. The pilot stood over a hill at
(427, 25, −364) and shot at a switch in the cave below it until the time was up. Then
[`test_bots`](../tools/test_bots.c) flew every mission twelve times over, each time with other luck,
and showed three more places like it, and one way to lose the whole team at once.

- **A switch under a hill.** What ends a line of sight was compared by its map cell alone, and the hill over a
  cave is in the same cell as the box in it. [`ohb_ways_sees`](../src/engine/world/ways.c) now
  compares the height too, as [`ohb_quakes_shot`](../src/engine/world/quakes.c) does for a bolt. `ohb_route`
  takes its advice for agents from there.
- **Shots that hit nothing.** With little energy the guns fire half a unit below the line of sight and hit a ledge that it clears.
  Or a friend stands there and the pilot holds his fire. After ten seconds without effect, or a little over three
  without a shot, he goes to another place near by, one from which the guns bear if there is any
  (`elsewhere` in [`bot.c`](../src/engine/flight/bot.c)).
- **Pressed on a building.** A ship that touches a wall can end up where it moves neither on nor along
  it. On hills that was [our own mistake](#ships-that-stuck-to-slopes-29-december-2026). Stuck at the same corner for the third
  time, the pilot turns straight off it (`away`). After nine times he asks for another ship.
- **Rooms that close.** Some switches bring floor and roof together on everybody in the room. Two are in mission 23, at
  (228, −51, 460) and (244, −50, 388). The pilots knew only about floors, only for the one who shot, and only when choosing a
  target. Now they look along the nose before each shot, for all who are in the room (`trap`).

| 23 missions, each from scratch, at most an hour | `8c427af` | Now |
| --- | --- | --- |
| Leader and three wingmen, 12 times: `0 4 60 3 0 1 12` | 263 won, 3 lost, 10 stuck | 273 won, 3 lost, none stuck |
| Four on their own, 6 times: `0 4 60 3 0 0 6` | 135 won, 3 stuck | 138 won |
| Two of skill 2, 6 times: `0 2 60 2 0 1 6` | 103 won, 22 lost, 13 stuck | 113 won, 24 lost, 1 stuck |

The arguments go to `test_bots` after the two archives. The middle column takes the new `test_bots.c` with the
engine of `8c427af`. A mission is lost when nobody flies any more, which happens to two pilots more easily
than to four, or when three friends are destroyed.

The campaign ends with `23 wins in 878958 steps, ship flown again, last sum 2bfb6c73`, with the same 195
lines from the Linux build (GCC 13.3) and the Windows build (zig 0.17.1) under Wine 9.0. Nyx shot
down all four at once in mission 22, and they won it at the second try. The test allows that twice now.
It is one flight, and what a pilot does at one corner changes all that comes after it. To judge a change to the
pilots, fly each mission many times.

The stuck flight in the table is somebody who never got past a building in mission 18. That has [its own
section](#buildings-on-the-way-29-december-2026) now.

## Campaign continuation, 28 December 2026

[Continue a win](agent.md#continue-the-campaign) with `ohb_next_mission`.
Use [clearance probes](agent.md#check-a-tight-passage) to check which side
of a wall a pickup is on or how far the ship can climb inside a door.
Use `ohb_review(mission=…, frame=…)` for an earlier leg in a saved run.
`ohb_replay` with the same arguments branches there and drops later legs.
The [pipe](../src/standalone/agent.c) accepts no mission index or equipment.
The [test](../tools/test_standalone_agent.py) with `--all-missions` flies a
real solo Morbos win through MCP, checks the second mission's inventory and
discards a corrupted replay without replacing the active flight. The
[verifier](../tools/verify_missions.py) distinguishes 23 independent launches
from a campaign that carries equipment from one win into the next. No
recordings or game assets are required in this repository.

## Solo campaign navigation, 28 December 2026

The [agent guide](agent.md#aim-and-resupply) covers live contacts, projectile
velocity, repair drops and long recording export. Keep the returned `gate`
for the next route query when detouring to a switch. Forget it on a new
goal. On Morbos 2 a query without that reference led the pilot back to the
door while it was still closed. Never land a shot just to check visibility.
The multipart hit test can change the target.

In mission 22 the pilot under the hangar roof could shoot steeply up at
a switch, but the [route planner](../src/engine/world/ways.c) saw a better
angle outside and discarded the indoor shot. `ohb_ways_open` now checks
reachability before ruling out steep angles. The `overhead` case in
[test_ways](../tools/test_ways.c) covers both an obstructed approach and
a clear shot from below. One solo flight reached this spot on objective 8
at tick 199158, state hash `f1af9dc755fb579b`. The default `ohb_route`
changed from `no_route` to `shoot_switch` toward (508, 26.2, −156).
Aiming alone left the ceiling at 22 for 420 ticks. After one trigger
pull it had risen to 22.33 by tick 199233.

On Hoth 2, objective 9, a single query could report no route even though
there was a way round. The pilot barred the approach with an unreachable
switch and the query threw the map away. The guide now retries with the
blocked edge excluded, bounded to eight searches in one request. The same
solo flight at tick 172,518 went from no route for all three targets to
a waypoint at (272, −60.5, 260). The [ways test](../tools/test_ways.c)
builds a short cut and a side hall, then closes the hall too. This changes
the advice an agent sees. The multiplayer pilots still keep their maps
between decisions.

## Standalone agent, 28 December 2026

Start with the [standalone guide](agent.md#standalone). A private mission
begins paused at tick zero. The [engine](../src/standalone/agent.c) uses
the normal flight loop and reads the player's two archives. The [Python
controller](../tools/standalone_agent.py) and [MCP server](../tools/ohb_mcp.py)
can run without graphics or use the offscreen renderer. Register input files
with `--recording NAME FILE` to review or branch from them without transferring
the inputs through a chat. Keep recordings and captures outside Git.

Run these from the source tree with the standalone executable and game folder.
Use `py -3` on Windows.

```sh
python3 -B tools/test_standalone_agent.py --host PROGRAM --game DIR --all-missions
python3 -B tools/fly_morbos.py --host PROGRAM --game DIR --check-restores
python3 -B tools/test_own_campaign.py PROGRAM DIR
```

- The [agent tests](../tools/test_standalone_agent.py) briefly fly all 23
  missions. They compare the initial compass and distance with tick one and
  check whether a combat flash survives a restore. Compare pixels on the
  same renderer. Drivers can disagree on pixels even when the inputs and
  flight hashes match.
- The [Morbos pilot](../tools/fly_morbos.py) flew alone at difficulty 1 on
  Windows and Linux. With the engine of [29 December](#sizes-of-what-has-parts-29-december-2026) both
  give 2,925 decisions, victory at tick 25,792,
  32.9% hull and flight hash `c9ffb91de0d38df9`. Eight restores at moving
  terrain reproduced every subsequent hash. The separate [campaign
  test](../tools/test_own_campaign.py) uses the engine pilot and three wingmen.
- Watch the switch after a reload in the tunnels. A missing door link
  initially left the right picture but changed the switch later. Saving
  at tick 15,627 in the Morbos run exposed the difference at 16,003.
  [Single-player saves](saves.md) now retain that link.
  [CTest battle](../tools/test_battle.c) covers it without player files.

For another mission, use `ohb_events` to find the first sign of trouble,
inspect that tick with `ohb_review` and use `ohb_replay` to try different
controls. The standalone interface covers direct solo flights. Use the
[recompiled edition](agent.md#recompiled-edition) for legacy menu clicks,
memory reads and span comparisons. These checks leave physical input and
network play to the [release checks](release-checks.md).

## Optional cinematics, 27 December 2026

Try `--film MORBIN --cinematics enhanced` in the standalone engine. Press F10
and open **Picture > [Cinematics](films.md#cinematics)** to compare a paused
frame. Original remains the default. Enhanced needs only the SMKs. Remastered
can read a separate picture pack made with [the builder](../tools/upscale_films.py).
Keep the player's Story folder, generated packs and local model out of Git and
out of installers. The [player](../src/standalone/films.c) takes timing
and sound from each original movie. Skip and pause still work in all three modes.

- Start with MORBIN at 7 seconds and MORBBRF at 21. The second lets you check
  a moving image against fixed controls and letters. Use the [pack test](../tools/test_standalone_films.c)
  with `GAME PACK MORBIN.SMK MORBBRF.SMK CREDITS.SMK` to decode every frame,
  compare the panels and credit ink, and switch modes without restarting a film.
- Watch the white clock on IOWAH1, the orange labels on MORBOS1 and the red
  dossier in ASTROUT for small stroke changes. The [live overlay](../src/engine/data/film_scale.c)
  uses palette colours. Check the green diagram in SNOWOUT (frames 245 to
  246, counting from 1) and the red dossier in SHIV1OUT (31 to 32). Their
  borders and existing letters should stay still as new characters appear.
  The synthetic lettering test covers both. Keep a visual check of small text
  during fades and of faces in motion.
- Run [test_standalone_data.py](../tools/test_standalone_data.py) for lookup,
  damaged pictures and fallback, and [test_upscale_films.py](../tools/test_upscale_films.py)
  in the optional builder environment for the pack writer and motion checks.
  Source builds with `-DOHB_WEBP=off` still support Original and Enhanced.
- Watch storage stalls on slower drives or shared Windows folders. The
  [decoder](../src/engine/data/film.c) can reuse one compressed source in
  either optional mode. The [pack reader](../src/standalone/movie_pack.c)
  works ahead. If the next group is late, the window shows that same SMK
  frame through Enhanced and returns to the pack as soon as it catches up.
  The synthetic `late_read` test jumps beyond the four buffered groups.
  Scripted captures wait for the exact picture. Keep both paths covered.

## Optional picture and sound, 26 December 2026

Both [settings](../src/standalone/host.c) start off. Try them together with
`--picture clear --audio hd`. They apply to the standalone player.
Use the [playback check](../tools/test_own_playback.py) to test them independently.

- [Clear](standalone.md#final-picture) takes four texture samples over a pixel.
  Lifted adds a shadow lift after resolving the world. A separate sharpening pass
  made motion less stable, especially on snow, so leave that out.
  Compare the rain-dark slopes in MORBOS as the ship moves.
  For the Windows check, record 30 BGRA frames
  with `--level MORBOS --size 512x288 --view behind --antialias 4 --hold faster@0:1000 --run 1 --frames FILE`.
  Compare Original and Clear against the mean of each 2×2 block of a 1024×576
  Original run. In the rectangle x = 16…163, y = 96…184, compare luma
  (2R + 5G + B) / 8 after removing each frame's mean in that rectangle. The
  mean RMS change of the error between successive frames fell from 4.825 to
  1.575 on this test. A different view, driver or texture pack can give different
  results. Original matched captures from `7af043a` in all 23 opening views.
- [HD audio](sound.md#hd-audio) switches the live mixer, including films and
  tracker instruments. A [private pack](../tools/upscale_sound.py) can add
  matched 48 kHz WAVs. Keep it out of builds and source control. The
  [engine test](../tools/test_sound.c) read all 332 entries on the CD, matched
  all of them to 331 names, rejected a changed sample in each, and checked
  tracker positions for all 15 tunes. The two loops keep their own overtones.
  Use the [builder tests](../tools/test_upscale_sound.py) for the offline pass.
- Keep the [release checklist](release-checks.md) open. Compare the modes
  on the intended monitor and speakers, especially warning loops, the quietest
  lines, snow in motion and the cost of Clear on slower GPUs.

## Standalone release candidate checks, 26 December 2026

Start from the [release checklist](release-checks.md). The
[Windows workflow on the standalone merge](https://github.com/CodaLilitari/OpenHellbender/actions/runs/51976307678)
built the package and then stopped before upload. The [package test](../tools/test_package_windows.py)
compared a short Windows temporary path to an expanded one. It now checks that the
reported launcher and the expected one refer to the same file. The hosted run has passed since, on
`454fd50` and [on `8c427af`](https://github.com/CodaLilitari/OpenHellbender/actions/runs/52254401162), and kept the installer and the portable ZIP.

- [Saves](saves.md) stay in the existing format. The [host](../src/standalone/saves.c)
  checks the header and contents before loading. [Continue](../src/standalone/main.c)
  honors checkpoint difficulty and waits for the chosen flight before handling another key.
  The [menu](../src/engine/ui/menu.c) asks before replacing a named save.
- [Input](../src/standalone/input.c) clears damped movement across a pause and takes
  buttons from the same gamepad as the sticks. See the [host tests](../tools/test_standalone_host.c)
  for virtual controllers and save selection, and the [menu tests](../tools/test_menu.c)
  for overwrite confirmation.
- [Setup](../launcher/windows/Install.cs) checks the size of each optional movie,
  including a loop frame where present. The [movie player](../src/standalone/films.c)
  and [archive reader](../src/standalone/options.c) share the
  [UTF-8 file opener](../src/standalone/local_file.h).
  The [playback test](../tools/test_own_playback.py) checks failed captures, sound,
  frame counts and a private arena.
- A late join used to count the host's earlier steps as the player's run.
  [Timed flights](../src/standalone/fight.c) now advance the capture after each
  local step. The [late join test](../tools/test_own_join.py) connects twice to
  a running cooperative game in a private Linux network namespace.

Both packaged Windows and local Linux launchers finished the
[campaign run](../tools/test_own_campaign.py) with the same 185 report lines as
the standalone merge, ending in `23 wins in 868949 steps, last sum 380c78b2`.
This was a private autopilot game with three wingmen. In a separate windowed
test using the [objective driver](../tools/test_campaign.c) to reach the first
jump, both **Next mission** and restarting with **Continue** reached Morbos 2
at difficulty 2 with the same 78 saved equipment values. The [save](saves.md)
also traveled from Windows to Linux and back in a separate flight, with the
headlight on and step counts 276, 522 and 651.

Before release, repeat the [playback and multiplayer checks](release-checks.md)
on the final package, including a late guest in a running session. Check later
mission transitions and the end of the game through the menus. Try a physical
controller, speakers, a disc and two machines on a LAN. The automated runs use
virtual controllers, sampled audio, local folders and isolated loopback.

## Standalone setup, 26 December 2026

The [standalone engine](standalone.md) is the normal way to play.
[Installation and packaging](install.md) covers the Windows installer, portable copy,
Linux launcher and builds. Neither package carries game assets. The
[recompiled host](recompiled.md) remains the reference for comparisons and the
[agent MCP](agent.md). Use its own setup commands to reproduce an old test.

- [Setup.cmd](../Setup.cmd) runs [setup_windows.py](../tools/setup_windows.py).
  [package_windows.py](../tools/package_windows.py) builds one Windows launcher and
  embeds the portable ZIP into a second copy for installation. See the
  [source for setup](../launcher/windows/Install.cs) and [media discovery](../launcher/windows/Media.cs).
- [setup.sh](../setup.sh) keeps a Linux build and launcher outside the checkout.
  New CMake builds and [build_windows.py](../tools/build_windows.py) default to standalone.
  The lower-level `build.cmd` and `build-linux.sh` remain dedicated to recompiled hosts.
- The engine's `--check-game` checks both POD directories and the 23 level entries before
  installation. [Data tests](../tools/test_standalone_data.py) use made-up indexes.
  [Package tests](../tools/test_package_windows.py) cover a portable first run, an install
  split between two folders, a locked file during an update, and preservation of saves,
  settings and unrelated files. They use neither retail files nor a graphics device.
- With player files, the Windows setup form found the two archives and 32 movies across
  separate installation and CD folders. A windowed smoke test on an isolated Windows
  desktop saved a Morbos flight with F5. Updating both executables preserved the save and
  settings byte for byte. After starting Hoth, F9 restored Morbos with the headlight on.
  Across two updates, the [save's](../src/engine/flight/keep.c) third-person step count
  advanced from 135 to 221 and then 307.
  Reproduce with a writable test install, films off, the rear view and an enabled headlight.
  This used dummy audio. It does not establish subjective performance, controller behavior
  or play across two physical machines.
- In a [four-pilot campaign](../tools/test_own_campaign.py), the Windows launcher and the
  Linux launcher produced the same 185 lines after normalizing line endings. Each ended
  with `23 wins in 868949 steps, last sum 380c78b2`. This is a repeatable check against
  the previous standalone build, separate from comparing individual functions with retail.

## OpenHellbender's own program, 23 December 2026

`openhellbender` flies through all 23 worlds from the player's `GAME.POD` and
`STARTUP.POD`: no `HELLBEND.EXE`, no lift, no pcrecomp. [standalone.md](standalone.md) has what
it does, how to build it, how it is made, and what was checked.

- **How a piece gets into it.** It is written once, in `src/engine`, in plain C with its
  state passed in. Then `src/replace` puts it into the recompiled game, where the reference
  replays must end with the same data; or, if it only reads files, the running
  original's memory is compared with what it read. Then `src/standalone` uses it.
- **Reading the original.** The lifted C in `src/recomp/gen` is the truth. A decompiler
  gives the shape of a function faster, and the truth decides where it is vague.
- **The quickest check of a new piece** is [both, one after the
  other](replacements.md#both-one-after-the-other): `tools/test_both.py`, which takes any replacement as it is.
- **Tests without game files** include CTest's `world`, `battle`, `things`, `goals`, `match`, `ways`, `net`, `display`, `models`, `sound` and `film`.
  **With game files** use `tools/test_flight.c` (random flight in every world), `test_campaign.c` (all missions won), `test_bots.c` ([mission pilots](#mission-bots)),
  `test_keep.c` (a flight that is saved, and one that goes on from there),
  `test_original.py` ([the original's saves](#the-originals-saved-games-29-december-2026), both ways with the recompiled game),
  `test_world_data.py` (the readers against the original's memory), `test_traces.py` and
  `test_quakes.py` (collisions, and ground that moves, against the original's code, on a build with
  `-DHELLBENDER_TEST_TRACES=ON` or `-DHELLBENDER_TEST_QUAKES=ON`).
- **After a change to a shader:** `sh src/standalone/shaders/spv.sh`, with glslang 15.1.0;
  what it makes is committed.

**On Andrei's PC**, 29 December, at `6a8fb03`, without a window: built there from nothing in three and a half minutes, and missions 1, 6 and 19 drawn on his RTX 5070 Ti with the
HD pack, each in less than a second and the ship where it is here. The recompiled game's three scripts gave the logs of [the references](#the-64-bit-program-on-windows-21-and-22-december-2026) there on the 23rd, and two flights on the card ended as they should.
`Build our own OpenHellbender.cmd` in his game folder brings the checkout up to date, builds beside it in `build-standalone-windows`, and points the shortcut `Our own OpenHellbender` there. It starts in
the checkout, where the pack is (`textures\hd`). The build of the 23rd, inside the checkout, is deleted. The [installer](install.md#windows-package) is the other way.

As of 23 December, a real window, a controller, two physical machines and listening tests were still open. See the newer Windows smoke test above.

### Next

In this order, which is [Andrei's](roadmap.md):

1. **[Multiplayer](multiplayer.md)**, in our own program. One can host, join, fight and talk now; [who does what](standalone.md#how-it-is-made) in the code. What is left:
   - **A way in for those whose router does not open one.** It is [asked](multiplayer.md#the-way-in) (NAT-PMP, UPnP), and where it says no it takes a server somewhere that knows both sides and brings them together: where it would run is Andrei's decision.
   - **[Mission bots](#mission-bots)** now fly in the campaign and the caves of `NETLVL2`. Try them alongside a human pilot, especially in the bases under the snow.
2. **Play both on Andrei's PC**, with him there. Both are built, as above, but before the way out of mission 10 was [mended](replacements.md#repairs). `Build OpenHellbender 64-bit.cmd` in his
   game folder updates both checkouts, builds the recompiled game, and flies the three
   scripts, and the third twice more on the card, all hidden. Look at: the start and
   `hellbender.log` (its `[gpu]` line names the card); the new menus, with a controller if
   there is one; the movies and the sound; the three views; how fast and how smooth
   widescreen is, in a window and in full screen, with 1, 4 and 8 samples; the mouse and the
   arrows; `F1`, `F4`, `F11`, Alt+Tab, the pause; saving, loading, a setting that comes back,
   and leaving. Then our own program, the same way, and the 32-bit program with its new
   stick. The 64-bit reference host keeps its own `Setup-64bit.cmd` entry point.
3. **The HD pack in flight** there, where it lies ready (**Settings > Picture >
   Textures**, `hd`): several worlds, with Smoothed beside it. What it shows may want
   changes: whether the ground's tiles still meet, faces and signs that the model
   has spoilt (a pack may leave names out), what a loading level costs. `Make HD
   textures.cmd` in his game folder brings the pack up to date after a new export.
4. **The recompiled edition on real Windows** with [the newer toolkit](#the-recompiled-edition-and-the-newer-toolkit-29-december-2026):
   both setups from a fresh copy, the 32-bit one with Visual Studio, and the agents' tests.

## Mission bots

Red's `ways` work (`520cecd`) added cave navigation and objective pilots. The host can now put them in mission seats
from [the lobby](../src/standalone/lobby.c). Each bot flies through the same controls as a player. A new flight starts with
fresh routes and pilots, including on a repeat of the same level. See [the session](../src/engine/net/session.c)
and [the local autopilot](../src/standalone/fight.c).

- [`ways.c`](../src/engine/world/ways.c) follows the quake links in [`quakes.c`](../src/engine/world/quakes.c).
  A place refers to a quake in the same table. A number can cross between tables. An already struck switch may set a door moving later.
  A route to a switch excludes the gate it opens. A nearer shutter needing its own shot can interrupt that route.
- [`bot.c`](../src/engine/flight/bot.c) keeps up to four such detours. What it does [about buildings](#buildings-on-the-way-29-december-2026)
  and [when it gets nowhere](#wingmen-who-got-stuck-29-december-2026) has its own sections. A pilot can keep moving over a rising gate,
  change height after a repeated sidestep around a wreck, and brake under a low roof. Pilots check the firing line for
  friendly ships, including during a weapon change. The lower barrels of the Valkyrie can hit a ledge where the sight is clear.
  See [`guns`](../src/engine/battle/weapons.c) and `over_ledge`. A pilot who has lost the route can ask for a new ship at most twice
  per mission, one pilot at a time and while all the others fly.
- For a timed checkpoint in a tunnel the pilot looks for a reachable point inside the 40-unit horizontal circle.
  [`points` and `step`](../src/engine/battle/goals.c) test this distance for `OHB_CHECKPOINT`. An `OHB_WAY_UP`
  also checks height. A win in mission 23 can register at the last checkpoint inside the tunnel.

### Repeating the checks

Use a build directory outside the checkout. [`test_ways`](../tools/test_ways.c) uses a made-up hall and mission.
[`test_net`](../tools/test_net.c) checks the roster on both sides of a delayed link and carries the team into another mission.
[`test_bots`](../tools/test_bots.c) is a separate, optional target that reads the player's files.

```sh
cmake -S . -B ../ohb-check -G Ninja -DHELLBENDER_GEOMETRY_ONLY=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS_RELEASE="-O2 -DNDEBUG"
cmake --build ../ohb-check -j 1 --target test_ways test_net test_bots
ctest --test-dir ../ohb-check -R '^(ways|net)$' --output-on-failure
data=/path/to/system
fly() { ../ohb-check/test_bots "$data/GAME.POD" "$data/STARTUP.POD" "$@"; }
fly 0 4 20 3 0 0
fly 0 4 20 3 0 1
fly NETLVL2 4 3 3
fly 0 ways
../ohb-check/test_net "$data/GAME.POD" "$data/STARTUP.POD" NETLVL3
```

Each mission starts from scratch on difficulty 1, with four skill-3 pilots, seeds 77 through 80 and at most 20 simulated
minutes. The last argument counts leaders. Zero sends each pilot after the objectives. One sends the other three with
a single leader. Look for `won` in the output. `goes on` means time ran out in the test. The last lines say for how long
they [got nowhere](#buildings-on-the-way-29-december-2026), and where that cost the most. A zero exit status means
the runs completed. Some victories, including a jump, leave objectives unmarked. The game decides victory in
[`mission`](../src/engine/flight/match.c).

### Recorded on 26 December 2026

The comparison uses the pilots and test from `520cecd` with `0578262` merged in (`2e27bcf`). Start each of those levels
in a separate process, since the original test retains its route cache. These are the Windows results with
Clang 20, `-O2 -fwrapv -ffp-contract=off`, on both revisions.

| Pilots | Wins before | Wins now | Ships lost before | Ships lost now | Replacement requests now |
| --- | ---: | ---: | ---: | ---: | ---: |
| Four independent | 14/23 | 23/23 | 520 | 130 | 6 |
| Leader and three wingmen | 16/23 | 23/23 | 149 | 103 | 6 |

Losses count deaths recorded by the game. The last column counts requests to give up a ship.
On Ubuntu with GCC 15.2 the original pilots won 15 and 16 levels with 510 and 148 losses.
The extra win came in mission 22. On Windows the four independent pilots ran out of time, while on Linux
they took 1,026 seconds. With the changes they took 629 seconds on both systems. The two updated sweeps and
the `NETLVL2` run gave identical summaries under Windows Clang and Ubuntu GCC.

In mission 11 four independent pilots went from 221 ships lost and a timeout to eight lost and a win in 545 seconds.
The team with one leader had the least time to spare in mission 19, won in 1,166 of the allotted 1,200 seconds.
In mission 22 the two groups lost 29 and 25 ships. Those flights deserve another look.

In `NETLVL2` the four pilots entered 261 distinct underground cells. One reached 489 units
from its spawn point in a single life. `0 ways` still finds four pairs with no path at the start (objectives 12 and 14 in mission 3, 5 and
6 in mission 11). Moving ground, doors and actors can change which paths are accessible during play.

The Windows and Linux `test_net` runs also printed the same results. The `NETLVL3` command above exercises
a late join over a line with delay and loss. The last client had only two common one-second samples after the initial
four seconds. [`same`](../tools/test_net.c) now compares four seconds later, when that client had six samples.
It still requires three or more and compares every common sample.
Four simulated players and two bots then won `IOWAH` in 144 seconds without a loss and went on to `IOWAH2`.
The test checks that their Dead-On ammunition came with them. All connections are simulated in one process.

In a GCC build with the address and undefined behaviour sanitizers, the made-up cases in `test_ways`,
`NETLVL2` and missions 2, 3, 19 and 23 finished without a diagnostic. Use `-fsanitize=address,undefined`
with `-fno-sanitize-recover=all`. The flight arguments after the two POD files were `NETLVL2 4 3 3`,
`2 4 10 3 0 1`, `3 4 10 3 0 0`, `19 4 20 3 0 1` and `23 4 20 3 0 0`.

### An offline flight with equipment carried forward

Run the standalone program against the directory containing the game files. With `--host`, `--run` and
no `--port`, [the private clock](../src/standalone/stills.c) keeps the game offline.

```sh
openhellbender --game /path/to/game --host Practice --together --level MORBOS --difficulty 1 --autopilot --bots 3 --skill 3 --run 15000
```

[`test_own_campaign.py`](../tools/test_own_campaign.py) runs this command and fails if the game stops early,
loses more than two missions on the way, finishes with fewer than four pilots or fails to report the last sample. From the checkout run
`python3 tools/test_own_campaign.py ../own/openhellbender /path/to/game`. This needs a graphics device even
without a window. The script prints the results for comparison. It allows different winning times.

[The lobby](../src/standalone/lobby.c) carries the local autopilot and three host bots to the next mission.
On 26 December the team won all 23 on Windows and Linux without a retry and the program exited with status 0.
All 184 lines from the game agreed after normalising line endings. The last mission result was
`ship2 won at step 56620 (total 868949)`. The last periodic checksum was `380c78b2` at step 56,580 of that mission.
The total includes 22 transitions of 600 steps each. The longest flights were `roid4` (Tricerius Asteroid Belt)
and `hoth` (Snow City), at 1,447 and 1,292 seconds. The 20-minute limit above applies only to `test_bots`.

The test uses one fixed set of inputs. It does not establish success at every skill or with a human leader.
Two physical machines remain to be tried. A useful next flight is on `ship` with the human leading the wingmen
through the sentries and down to the reactors.

### Checks on the recompiled game

The recompiled game also builds the new
[`ohb_goal_place`](../src/engine/battle/goals.c) helper. In [the replay test](../tools/test_polygon_replay.py) against `0578262`
the three short Linux frame logs agreed
through 2,015, 2,019 and 2,038 frames (software, D3D and wide). The software sweep skipped through all 23 levels. Its logs agreed on 33,617 frames and final data
`6ae4e7e427e6a3f0`. The profile counted 130,286,741 textured spans.
The [agent flights](../tools/test_agent_mcp.py) on Windows passed in all three modes. Software on Windows and
Linux both returned frame 311, `0bbd656e97882fdd` and `6e659d47fd8089f7`. These checks exercise the recompiled host.
The mission pilots run in the standalone program.

## New menus, 23 December 2026

The recompiled game has OpenHellbender's own menus now ([what they
do](usage.md#menus)). They need pcrecomp `461e7a8` or later.

- **Two pieces.** `src/engine/ui` (what the menus do, and how they are drawn) and
  `src/engine/data` (the missions and briefings out of `GAME.POD`, the 51 controls)
  know neither the recomp nor SDL nor Windows. The standalone program takes them as
  they are. `src/portable/menus.c` opens them in the game, `settings.c` is one table
  of every setting, `ui_sdl.c` is the canvas.
- **The game does the work.** Five [hooks](replacements.md#menu-hooks) are all that
  touches it. A choice becomes what the game's own menu would have noted: a command
  for the title's loop, a flag for the next frame, the function that a settings
  window calls on OK. The [symbol map](../symbols/hellbender_retail.csv) has 75 new
  names from finding these.
- **A pause is a hook that does not return**, on the game's own thread at the end of
  a frame. Its clock leaves that time out, and its sound is held.
- **The old windows** are there with `--menus original`, for multiplayer, and in
  every replay and agent's game. `F10` over them is a list out of the same table.
- **To look at a change** without the game: `tools/test_menu.c` (CTest's `menu`)
  drives the menus with a made-up program behind them, `tools/menu_pictures.c`
  draws each screen into a file.

**Checked:** the references below have not moved. The short scripts give the same
logs in seven builds (Linux and Windows, 32 and 64 bits, traced, checked, for
agents), and so do the sweep of the 23 missions and the agents' tests. In windows,
with real X input, on Linux and in part under Wine: every screen by keyboard, mouse and a
scripted controller; new games, films and briefings; saving, loading and going on;
a lost ship; the demo, by choice and after a minute; every setting that acts at
once; sizes, full screen, minimising, another window in front; closing the window in
each of these. The transitions were filmed and gone through frame by frame, which is
how the old title was caught flashing by for one.

**Found on the way**, all fixed:

- **A disc's music was played once.** The game gives MCI its window's handle cut to
  16 bits, for the notice at the end of a track; the runtime knew no window by that
  (pcrecomp `ee11d40`).
- **On X11 the pointer could not be moved** while the window held it, by SDL's own
  doing: the middle button did nothing there, and full screen in flight left the
  ship turning (`461e7a8`).
- **The number pad's keys had no scan codes** (`a6a1ded`): nothing looked ahead or
  back, and the rest of what they do was only on the arrows and the keys above them.
- **The mouse's right button and wheel** went by the game's list for the buttons of
  a joystick: they were the afterburner and the weapons, not the next weapon and
  the throttle. Buttons hold down keys now, so any can be any control.

**Not seen yet:** a real Windows, a real controller, a real card.

## Pictures in the README, 22 December 2026

- **Screenshots may be in the repository now**, in `docs/screenshots/` only and
  outside the project's license: Andrei's decision. [AGENTS.md](../AGENTS.md#never-commit-game-files)
  has the rule, and [their own page](screenshots/README.md) says how each was taken.
- **Take them again when the look changes:** `tools/readme_screenshots.py` for
  flight, and the three of the menus by hand.

## A first start, 22 December 2026

- **Widescreen on the graphics card is what a new player sees**, at the window's
  resolution, with the pack `hd` if it is there: `view=auto` and `textures=auto` in
  `hellbender-recomp.ini`, which stay until something is chosen in `F10 > 3D view`.
  The program opens the card before anything else to know. Without one it is the
  game's own software view. Headless runs and options on the command line are as
  they were. Tried on Linux and with the Windows program under Wine.
- **Found on the way:** on X11 a window over the left or the upper edge of the
  screen ended the game in flight, and one higher than the screen did so at once. The
  server refuses the barriers that SDL holds the mouse with there, and Xlib's own
  handler ends the program. pcrecomp `e168409` goes on instead, and opens the
  first window as large as the desktop has room for.

## The cockpit in the big picture, 22 December 2026

What the game itself draws over its 3D, on the graphics card
([how](direct3d.md#on-the-graphics-card)). It is all in pcrecomp, `696e968`.

- **Even at every size.** The cockpit, the instruments and the text are laid over
  the finished picture once, each of the game's pixels over just the area it
  scales to. At 1080 lines some had been two pixels wide and some three.
- **Nothing left behind.** The compass's needle had drawn a trail of specks, and
  bits of old messages stayed on their screen, at any size, in software too: the
  game goes on in a surface with the picture of two frames ago, and the big
  picture did not follow it there.
- **No pile of frames.** Without a window, a card slower than the game got its
  frames faster than it could draw them, until the program crashed. It was found
  here with a busy processor playing the card; a slow real one could have done it
  to an agent's game. No more than three are under way now.
- `tools/test_big_picture.py HOST` holds the card's cockpit against the game's.

The first two cost the processor 0.8 ms a frame on the cloud machine. The
software's bigger picture has the second, but its pixels are still whole ones.

**On a real card:** the RTX 5070 Ti in Andrei's PC (driver 621.47) drew the
cockpit of a hidden flight, at 1280 × 720, within one of 255 levels of the
software's Vulkan here, and the five replays there have the reference logs, one of
them at 3840 × 2160.

**Not seen yet:** in a window on a real card.

## Texture packs, 22 December 2026

The game's textures can have bigger pictures in their place, and are smooth
without them ([docs/textures.md](textures.md): how to choose and make a pack, how
it works, what was checked). It needs pcrecomp `70b5d0b` or later.

- **A pack goes by file names**, not by the pictures' contents as this file had
  planned: the game keeps the name of every texture it loads.
- **What is see-through is the game's decision**, found out as it draws. The
  same rule can be read off the model files, so the export gives an alpha channel
  to those textures (348) and to no other.
- **The export has better colours than the game**: 192 textures were drawn with
  256 colours of their own, which the game fits into the level's.
- **Found on the way:** the levels' heights are `DATA\*.RAW`, 128 × 128, half a
  unit a step (they had been taken for skies); the ship's shadow is a texture the
  game draws itself, for every frame.

- **An HD pack in one step:** `Make-HD-textures.cmd`, or `tools/upscale.py`, has
  Real-ESRGAN redraw the game's textures at 512 × 512 on the graphics card, and
  then holds them to the original: left alone, the model paints over the grain
  of the ground, shifts colours, and puts cyan rims beside red stripes. Mission
  1 was flown with its 171 textures made so, at 256 and 512. Up close 512 is
  clearly the sharper.

- **On Andrei's PC** the pack is complete: 3,888 pictures, 1.2 GB, a quarter of a
  second each on his RTX 5070 Ti, and none spoilt of the 60 looked at. The first run
  ended at 3,564, when the driver lost the card (`vkCreateFence failed -3`,
  `vkQueueSubmit failed -4`). Nothing says why; 20,000 runs of ncnn on Mesa's
  Vulkan leak nothing. The tool starts itself again now when that happens.
- **Two hidden photographs** turned up in the look through all the pictures: the
  game's makers, on the floor of a chamber in the caves of mission 6, garbled by a
  second conversion of their colours, as ten other textures are. That is the
  first [repair](replacements.md#repairs), and
  [docs/textures.md](textures.md#two-hidden-photographs) has the way there.

The smooth textures were drawn by a real card in the same flights: 0.4% to 0.5% of
the 3D's pixels are more than 8 of 255 levels from the software's Vulkan here.

**Not seen yet:** a pack on a real card.

## Agents on Windows and Linux, 22 December 2026

Claude, Codex or a Python script can play the 64-bit program on both systems
([how, the tools, the checks](agent.md)). The hook is in every build now, asleep
until a program starts the game with `--agent`; it was Linux only, an option of
the build, with nine keys and a few raw words of state.

- **The controls** are a player's: the stick, any of the game's keys by name,
  typed text, clicks in the menus and dialogs, which its pictures show.
- **The state** is in plain units, from 34 newly named addresses
  ([symbol map](../symbols/hellbender_retail.csv)): the ship and its gauges, the
  weapons, the 319 things of mission 1 with their health, the whole list of
  objectives with their targets.
- **The server** needs Python alone, and `Setup-64bit.cmd` packs it for the
  Claude app.

It is also the quickest way to look at a change: start in any of the 23
missions, go to a place, ask for a picture or a crop of it, on the graphics card
of the machine it runs on. The same steps give the same picture before and
after. All 23 worlds take a little over a minute here, in software.

**Not there:** multiplayer (an agent's replay clock is its own), sound, movies
(its private copy has none), and a window for a person to watch in.

## The graphics card, 22 December 2026

What `--direct3d` draws bigger or wider is drawn by the graphics card where
there is one with Vulkan, in the 64-bit program on Linux and Windows
([how, and how it was checked](direct3d.md#on-the-graphics-card),
[the options](usage.md#on-the-graphics-card)). It needs pcrecomp `12b54f2` or
later and, on Linux, SDL 3.4. The references below have not moved: the game's
own picture is the processor's as before, with a card and without.

- **The picture follows the window**: as many lines as it has, and in the wide
  view as wide as it is. `[display] lines` is `window` now unless set to a
  number.
- **`F10 > 3D view`** switches the lines, the card and the antialiasing while
  the game runs. The view itself still waits for the next run: the game asks
  for Direct3D once, as it starts.
- **Found on the way:** in the wide view, `F1` in flight garbled the picture,
  because the game's software renderer, which draws in its window, was given
  the wide view ([why](direct3d.md#wider-view-hor-widescreen)). The side panels
  flickered now and then, and column 639 beside them was open to a bright
  scene. After a menu in flight, the mouse's cross stayed an arrow.

**On a real card:** the RTX 5070 Ti in Andrei's PC drew two hidden flights the
same night (`3d81f63`), with the reference logs and the pictures seen here, and
3840 × 2160 with 4 samples cost it 1.4 ms a frame
([the numbers](direct3d.md#on-the-graphics-card)). It has not been played in a
window there yet, so how smooth it is, and how it looks in motion, is still open.

## The 64-bit program on Windows, 21 and 22 December 2026

The host in `src/portable` (it was `src/linux`) builds for 64-bit Windows too:
`Setup-64bit.cmd` from nothing, or `python3 tools/build_windows.py --recompiled`, on Windows
or on Linux. The compiler is zig's clang with mingw-w64's headers and libraries,
one Python package, so the program tried here under Wine is the one a PC builds.

**On Andrei's PC**, on 22 December (`31b9a5c`, pcrecomp `44bbf08`, and again with
the graphics card's `3d81f63` and `12b54f2`): built there in two and a half
minutes, an update in half a minute, and the first three scripts below, headless,
gave the same logs as here, byte for byte. It had not been played yet when this was
written: its window, sound, movies, mouse and controllers are still to be tried
on a real Windows.

**The references** (the [scripts](usage.md#replays), with movies; `K` for the
Escapes that skip them). Linux and Windows give the same log, byte for byte, in
all four, and `BITS=32` on Linux in the first two:

| Script | Frames | End data | with `OHB_LIFTED=489C10` |
| --- | ---: | --- | --- |
| Software, 25 s | 512 | `98a8434485632b54` | `a2b9f51afe1c4a27` |
| `--direct3d`, `X` held from second 20 | 740 | `4c757ef11a0b7ead` | `3d20ba2f5acc2e7e` |
| the same with `--wide` (1280 × 720) | 740 | `2ad63ed7b2d4f6e1` | `7f4286a5a25658de` |
| Software sweep of the 23 missions, no movies | 33,617 | `6ae4e7e427e6a3f0` | `73d3affea3c8bd8f` |

The last column is what they are without the [repair](replacements.md#repairs) of 58
textures: their average colours are in the game's data. Every picture of the four is
the same with it and without.

The sweep ended with `62c2117bd9b851df` until 23 December, when what the [things](replacements.md#the-things) do became ours. It
still does, log and all, with the original's code for it and without the repair of the caves' map:
`OHB_LIFTED=004068F0,00406DC0,004074E0,00407D80,0040BB00,00421240,00475D70,004922A0,00492750,00492940,004944C0,00495DE0,004967B0,004976D0,00497BE0,004763D0`.
What is different comes from numbers that nobody has put there. With those cleared, the first 20 missions are the
original's to the byte, except for the padding at `0x62D5E4`. In HOTH3 36 calls are left to chance, and what happens by
chance goes another way from there on. Of the sweep's other 103,500 calls, compared one by one, not a byte differed.

They are version 3 of the log: the data hash leaves out the one address in the
game's data that is the runtime's ([traces.md](traces.md)), so a new function
in pcrecomp no longer moves it.

**What Windows needed**, each now the same on both systems:

- **One copy of each shared variable.** GCC and clang for Windows give every
  object file its own copy of a weak variable, without a word. 16 variables of
  the lift had 103 copies each, and the widescreen wings were black
  (pcrecomp `f8f9920`).
- **Settings that save.** The runtime renamed the new `HELLBEND.INI` over the
  old one, which Windows refuses, so nothing changed in the game was kept.
  pcrecomp's selftests had been failing on it, above the five lines their
  script showed. They all pass on Windows now (`eae19c5`), 28 of 28.
- **The same sines.** The game cuts its angles to whole steps, so a sine one
  last bit apart moved something in 6,399 of the sweep's 33,617 pictures. The
  lifted code's `FSIN`, `FCOS` and `FPATAN` call `src/engine/math/trig.c`,
  which works in sums of two doubles with the FPU's own 66-bit pi, rounded as
  the FPU does. `tools/test_trig.c` has the known sums, the same with GCC,
  clang and zig, in 32 and 64 bits.
- **The replay's clock and heap** were put in with GNU ld's `--wrap`, which
  zig's linker does not have. CMake renames the calls instead.
- **DirectPlay's sockets**, on Winsock (`eae19c5`).
- **A jump that comes back.** clang makes a true jump of the lift's
  `RECOMP_ITAIL`, and a function that leaves by one never took its exception
  frame out of the runtime's list. MFC's window procedure does, and the program
  crashed after a game was saved under Direct3D (`bcf64e3`,
  `itail_selftest.c`). GCC's builds never did.

**The game's own windows** were walked through by hand, with real X input, on
Linux and under Wine: the four menus, the Settings and what they open, saving
and resuming in flight and from the start, the pause, Exit, the multiplayer
lobby, and the same under Direct3D. Much of it had never worked in this host.
pcrecomp's changelog for `44bbf08` has the list and `dialogs_selftest.c` the
tests; in short:

- Message boxes are drawn. They had gone to the log and been answered No or
  Cancel, which a run with `--headless` still does.
- `OK` left the Settings open, and `Cancel` left the game waiting for a window
  that was gone. File windows ended the program. Dialogs opened from a dialog
  lay under it, and under Direct3D some could not be seen at all.
- The game stands still while a menu is open, as on Windows. In flight it had
  painted over the list.
- A shortcut counts by the keys as they were when it was pressed, so a quick
  `Ctrl+S` works in flight.
- **Leaving crashed**, on both systems: `[CD-ROM] helpFileName` of the `.ini`
  that came with these game files is a path on somebody else's PC. The game
  copies it over MFC's own name for the help file (`0x455AF0`), which was 49
  bytes too short for it. The hosts answer it empty now.

A saved game puts the ship back where it was (its record at `0x5B3830`), and
the ship's keys work after each window. A Linux and a Windows program have
hosted and joined each other's games, talked in the lobby and flown together,
on one machine. Not there: the help (`F1`, Pilot Assistance), which is Windows
Help, and the web page. 88 of the 507 Windows functions the game names are not
in the runtime; the log lists them, and nothing tried so far calls one.

**The stick.** `[Control] joystickActive` is the list of controls in the game's
settings: 0 Keyboard, 1 Gamepad, 2 Joystick, 3 Joystick with Throttle, 4
SideWinder 3D Pro. Both hosts answered 1, and with 1 the game turns the stick
into its four arrow keys. They answer 2 now. Degrees a second, half a second
after the push, at mission 1's start:

| Stick | 0.1 | 0.3 | 0.49 | 0.51 | 0.75 | 1.0 | arrow key |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Gamepad | 0 | 0 | 0 | 95 | 95 | 95 | 96 |
| Joystick | 10 | 30 | 49 | 51 | 74 | 97 | 96 |

The arrow keys need no help from the host with 2: a flight by them is the same,
picture for picture, with a stick there and without. The pointer's still point
is the game's crosshair now (`proj_center_x` and `_y`), not the middle of the
picture. The same change is in `src/runtime`, the 32-bit program. There it has
been compiled, not flown.

**Also checked:** in a window under Wine, with real X input, the menus by mouse,
`F10` with its new `3D view` and `Mouse` menus, `F11`, New Game, and flying by
mouse in the three views (17, 50 and 115 degrees a second with the pointer 40,
80 and 160 of 480 lines from the crosshair, the same as on Linux). Changed
settings come back the next run. `tools/setup.ps1 -X64` from a clean copy, in
PowerShell 7 on Linux with stand-ins for `py` and the shortcut: 6 minutes on two
cores, 3 seconds the second time.

**Could go upstream**, when Andrei says so: the jump under clang (sp00nznet's
main has the fault too, since `8127b0d`), the shared variables, the `.ini` and
overlay fixes, sockets on Windows, what the windows needed, and drawing on the
graphics card.

**Next:** [the list at the top](#next).

## SDL3 and 64 bits on Linux, 21 December 2026

The Linux host is a 64-bit program on SDL3 and SDL3_ttf now, with pcrecomp
`167d134` or later. `./build-linux.sh` builds it, with the system's SDL3 or,
where there are no packages, from source (`cmake/sdl3.cmake`).
`BITS=32 ./build-linux.sh` builds the same host in 32 bits. The references are
above; until the sines changed that evening, the first three ended at
`a877c11b02f024d1`, `d1ffde0a25c27b5e` and `7fc38bd447e8c578`, with the same
pictures.

How it was checked:

- **SDL2 against SDL3**, both in 32 bits: the same 512 and 740 pictures, the
  text in the dialogs included, and the same data but for one stale host
  address in frame 1. In a window, under Xvfb with real X input: the menus by
  mouse, `F10`'s menu, `F11`, `F12`, New Game and turning in flight, the last
  four again in 64 bits.
- **32 against 64 bits**, both on SDL3: the same log, byte for byte, in the
  first two scripts. In the sweep of the 23 missions, and over three missions
  with weapons and views (5,142 software frames), every picture is the same.
  Two data hashes differed in each, by the last bit of a sine in padding.
- **The handwritten functions** against `OHB_LIFTED=1` in 64 bits: the three
  missions at 320 × 400 and 640 × 480 and in Direct3D (5,148 frames), and
  15,910,727 spans in the live check, all matching. The agent, MCP and
  synthetic comparison tests pass, and the 64-bit checker of the
  [polygon path](polygons.md#standalone-geometry) agrees with all 96,886 draws
  of mission 1.
- **SDL3 from source**, without HarfBuzz: the same log as with the packages.

**Found on the way: ships steered by a stack address.** `0x4944C0`, a ship's
steering, adds `[esp+0xE8]` times its speed to its position before it asks
`0x41C300` for the ground's height ahead, and nothing sets that local on this
path. A stack address is left there. On Windows it is something like
`0x0063FE3C`, a float so small that it adds nothing. In the 32-bit Linux host
the game's stack was just under 4 GB, `0xF6B3AB64` reads as -1.8e33, the sum
does not fit an integer, `_ftol` gives 0, and the ship took the ground's
height from the wrong place. The 64-bit host keeps the game's memory under
2 GB as Windows does, and pcrecomp's flat layout now does too (`2d855a9`). So
every Linux flight long enough to meet a ship ends with other data than before
that day: the numbers in the older sections, and in the docs of the 19 December
work, are the old host's.

**The Direct3D pictures** differ from the old host's by a step of 565 in a few
pixels (99.99% identical at 24 seconds): the software rasteriser's floats rode
the x87's 64-bit registers there. Both builds use doubles now, as the game did.

**Speed:** the Direct3D script takes 14.8 seconds of processor time in 64
bits and 38 to 41 in 32. The software one takes 6 to 8 in either.

## Review, 21 December 2026

Claude rechecked Coda's work of 19 December (`68daeea` to `cc9698e`) on the
cloud machine, from a fresh clone. It holds up, and every published number
tried came out the same there:

- **Setup** from nothing: the lift is byte-identical to the earlier one, and
  a rerun skips the catalog, the lift and the build.
- **Tests:** the synthetic comparisons at both widths; the standalone library
  with GCC and Clang, and in 32 bits under ASan and UBSan; the setup, trace,
  settings, agent and MCP tests.
- **References** unchanged: software 512 frames `a877c11b02f024d1`, Direct3D
  740 `763acfa0a81253f3`, Hor+ 740 `1714e1877f5b8cdd`, the wide pictures at 22
  and 24 seconds the same bytes as at the review of PR #16.
- **A script of its own:** three missions in 100 virtual seconds without
  movies, with rolls, weapon changes, the HUD off, the chase view and
  `STEROID`. 5,142 software frames at each of the three drawing sizes and
  5,148 Direct3D frames with their batch log match `OHB_LIFTED=1`. The live
  checks compared 36,282,082 spans and, in the 64-bit library, 1,721,165
  vertices, with no fallback.
- **The software sweep** of the 23 missions: 33,617 frames, `2a1c19acf5e05fae`,
  130,068,359 spans and 1,642,994,790 indexed writes, all matching. The first
  165 seconds of the flight script added 3,993 spans with negative light.
- **Speed:** software replays take 12 to 17% less CPU than the lifted bodies
  in the same build. Direct3D takes the same.

Take `68daeea` or later as a traced baseline. Before it, `--profile` ran a
thread of its own, which moves the host's memory by one thread stack
(`0x801000`), and a stale host address reaches the game's data at `0x62D5E4`:
against `646f67e` every picture of the sweep matched, but the data hashes
differed from frame 1.

Found and fixed here: `OHB_LIFTED` skipped typos, and everything past the 32nd
address, in silence. It now refuses a list that names anything but replaced
functions ([replacements.md](replacements.md#how-a-replacement-goes-in)).

**Windows:** the 29 functions added since `68daeea` had only had a dry run
there. The same evening they flew on Andrei's PC next to the lifted bodies,
with the same keys: the same flight, and at the start of the mission the same
picture as Linux draws ([the flight](replacements.md#on-windows)). The PC has a
Windows clone for this now, apart from the one linked for WSL, with batch files
beside it that update it and fly it.

## Software pixels, 19 December 2026

The [command 37 drawer](spans.md) at `0x4A7C18` is the 30th full
replacement. Use `OHB_LIFTED=004A7C18` for the generated body.
The portable library now takes an edge pair through indexed pixels.
It needs a texture page, color buffers and a destination row. Preserve
the signed light ramp, including occasional reads before row zero.
The [MCP comparison](spans.md#mcp-pixel-comparison) exposes this case
with 200 frames per input. The [nine live checks](spans.md#changing-the-software-drawing-size)
matched all 919,778,728 calls with zero fallbacks. Use the INI's
`preferredDisplay` to select the drawing size. Compare the same
observation point when checking hashes. The game can advance between
the presentation and the pause that follows it.
The [stdio MCP runs](spans.md#fixed-mcp-replays) matched all 243,276
window comparisons across the three software sizes. Each fixed replay
checked all 23 mission starts using the game's skip code.

For the next software drawer, profile `0x4A6360`. It had 36,586,559
entries in the 666-second software campaign, ahead of `0x4A76AC` at 10,235,498.
Reuse the row and state checks, after identifying that drawer's own
scratch and exit paths. The dispatcher at `0x4A9581`, material binding
at `0x48A150` and Direct3D batch construction at `0x403EF0` still use
generated code.

## Standalone geometry, 19 December 2026

Build `ohb_geometry` with [these commands](../README.md#build-just-the-geometry-library).
The [live comparison](polygons.md#standalone-geometry) passes command 37
inputs and scan results through a local pipe from the 32-bit game to a
64-bit process. It checks each vertex, then the signed screen coordinates
or both edges of each software span. The library needs no guest memory
or runtime.

## Polygon path, 19 December 2026

The 23 [polygon entries](replacements.md) brought the total to 29 full
replacements. Commands 24 and 37 now use handwritten gathering, clipping,
texture adjustment and scan conversion. The queue keeps the third word
for game data parity even though neither draw loop reads it. See the
[polygon checks](polygons.md) for the generated sort and the material
and shadow boundaries. Preserve the lighting operands, queue order pointer
and short Hor+ submission frame while camera matrices copy uninitialized
padding. The [replay test](polygons.md#replaying-mission-changes) checks
that state across a mission change in all three rendering modes.
The [mission sweeps](polygons.md#sweeping-the-23-mission-starts) matched
100,905 frames. A separate [run with movies](polygons.md#with-story-movies)
matched all 42,312 frame rows and the final console hash.

## Portable camera and projection, 19 December 2026

Five more entries use [portable math](projection.md). Together with
`dl_origin` these were the first six replacements. Two retain their Hor+
responsibilities. Keep the stack write
in `0042A690_vertex_transform.c` while `0x458280` depends on it.
The [test record](projection.md#mission-1-verification-19-december-2026)
includes the 512/740/740-frame comparisons and the synthetic test commands.

## Local review, 19 December 2026

Tested against `646f67e` and pcrecomp `f4a8386` with the retail executable
above the [recompiled setup instructions](recompiled.md#build-the-recompiled-edition). Under WSL,
include all 32 Story movies to reproduce the 512-frame software reference.
The same script without the movies produced 621 frames. With movies,
the [software script](usage.md#replays) ended at `a877c11b02f024d1` both
with the replacements and with `OHB_LIFTED=1`. State dumps at frame 100
matched across those runs. The traced build counted 447,873 calls to
`0x4564B0` for each implementation. The fallback now traces its own entry once.
A separate profiler thread changed the first dump at `0x50DFE0`. Driving
the profiler with the replay clock eliminated the difference. To check,
add `--profile run.profile --state-dump 1 first.bin` to the same replay
in a trace-enabled build and compare against an unprofiled run.

The 25-second Direct3D script with `--key 0x58@20:3000` gave 740 frames.
The 4:3 run ended at `763acfa0a81253f3` and the 1280 × 720 Hor+ run at
`1714e1877f5b8cdd`. The 24-second enhanced picture matched the pre-review
image (SHA-256 `43abbec7c536e33d187e93777f6503e7a48a7f127d3f2344c778b7633b3df210`).
The host rejects mixed widescreen hooks and lifted overrides that break
the projection. See [usage](usage.md#direct3d) and [trace checks](traces.md).

The Windows host built and entered the game on a private desktop with
a ten-second watchdog and scripted keys. The review covered startup on
Windows and mission 1 replay on Linux. The GPU roadmap remains open.

## Handoff note: 16 December 2026, Hor+ widescreen done

Both of Andrei's Phase 3 goals (higher resolutions and Hor+ widescreen) are now
implemented. `--direct3d --wide` widens the 3D view horizontally with identical
vertical FOV and square pixels (no stretching), keeps the 640-wide cockpit
centred with plain dark-steel side panel extensions (Andrei's choice, 16
December), and leaves all `--wide` off paths (software, Direct3D, and 4:3
`--hires`) unchanged.

**Where things are**

- This repository: `main` at the merge of PR #16 (later work is in the notes above).
- The toolkit: [CodaLilitari/pcrecomp](https://github.com/CodaLilitari/pcrecomp), branch `win32hle-d3d-dx3`, at `f4a8386`. It is `hellbender-linux-needs` (`576c899`) plus:
  - the DirectX 2 and 3 layer (`a8b0c75`);
  - `hle_d3d_execute_hook` (`89289d1`);
  - a recorder's helpers (`0910aa3`);
  - enhanced rendering, `hle_d3d_render_size` (`e75a478`), made faster in `1fc5d0d`;
  - the in-place `.ini` writer (`007d9dd`);
  - Hor+ widescreen enhanced target (`hle_d3d_render_wide`, `hle_d3d_composite_hook`, and `screen.c` picture-hook aspect scaling: `f4a8386`).

  Nothing of it went to sp00nznet.
- The fork's other branches were not touched, the four open upstream ones included: `linux-win32hle`, `win32hle-mfc-mdi`, `win32hle-waveout`, `selftests-pkgconf-depth`.
- Both repositories are public, as Andrei wants them.

**How to run it.** Follow the [recompiled Linux instructions](recompiled.md) (or `./setup.sh --recompiled`, which clones the toolkit at `win32hle-d3d-dx3` into `../pcrecomp` and checks it is new enough), then:

```sh
./build-linux.sh
K=""; for t in 6 8 10 12 14 16 18; do K="$K --key 0x1B@$t"; done
build-linux/hellbender --run --headless --mute --direct3d --wide --start new \
    --key 0x0D@3 $K --key 0x58@30:6000 --key 0x27@38:1500 --watchdog 45 --replay \
    --frame-log d3d.frames --d3d-log d3d.log --shot 44 d3d44.ppm --hires-shot 44 wide44.ppm
```

`--direct3d --wide` defaults to 1280 × 720 (16:9) when `--hires` is omitted (or uses a wider `--res` / `hellbender-recomp.ini` size); pass `--hires 1920x1080`, `--hires 1280x800` (16:10), or `--hires 1680x720` (21:9) for other aspects. Without `--headless`, the window opens sized to match `W × H` with crisp aspect scaling. The game keeps its settings in `system\HELLBEND.INI`, the only HELLBEND.INI it opens; start comparable runs from the same copy of it (a run leaves it as it found it).

**The references then**, on `widescreen-hor-plus` with pcrecomp `f4a8386` (today's are [at the top](#sdl3-and-64-bits-on-linux-21-december-2026)):

- The software replay (the script in [usage](usage.md#replays)) ends at 512 frames (frame 259 picture `2a12e942562a4c58`, end data `a877c11b02f024d1`; identical with `OHB_LIFTED` and with `--wide` passed without `--direct3d`, which logs and ignores `--wide`).
- With `--direct3d` and the throttle held from second 20 (`--key 0x58@20:3000`): 740 frames and `763acfa0a81253f3`. `--wide` off matches PR #14's baseline, `OHB_LIFTED=1`, and `--hires 1280x960` byte-for-byte in both `--frame-log` and `--d3d-log`.
- With `--direct3d --wide` (1280 × 720) and the throttle held from second 20: 740 frames and `1714e1877f5b8cdd`; two consecutive runs produce identical `--frame-log`, `--d3d-log`, and `--hires-shot` pictures (SHA-256 `43abbec7…`, 44 s wall time).
- Active turning flight at 44 s (the 45-second script above): the centred 960 × 720 strip of 16:9 `1280 × 720` matches 4:3 `960 × 720` at 98.89% bit-exact and 100.00% within one RGB565 step in the 3D window (`x = 4..956, y = 108..540`), while left and right 3D wings show 78.5% / 95.8% non-dark world geometry ([direct3d.md](direct3d.md#wider-view-hor-widescreen)).
- Passing `--wide` with a 4:3 `--hires 960x720` keeps the 4:3 view without distortion (byte-identical to `--wide` off).
- Rechecked on the cloud machine at review (16 December): software 512 frames `a877c11b02f024d1`; Direct3D 740 frames `763acfa0a81253f3`; with `--hires 1280x960`, the same frames, `--d3d-log` and 24-second picture, byte for byte, as `main` before this work; `--wide` 740 frames `1714e1877f5b8cdd` twice, with the same pictures. A 25-second `--wide` replay takes about 160 s there.
- Data hashes compared within one build of that host only. Since 21 December they compare across builds too ([traces.md](traces.md)).
- Records of frames 1249 and 1706 (the 45-second run above) match the off-screen drawing batch by batch: 47 and 3 pixels a step out in the world batch, the rest exact ([direct3d.md](direct3d.md#recorded-and-drawn-again-item-8c)).
- The runtime's selftests (`runtime/win32hle/build_selftests.sh` in pcrecomp): 27, all passing on SDL2 in 32 bits and, since 21 December, on SDL3 in 32 and 64 (`HLE_SDL3=1`), and `d3d_dx3_selftest.c` passes under `-m32 -fsanitize=address,undefined` with `HLE_D3DTHREADS=1` and `4`.

**What to know before going on** ([direct3d.md](direct3d.md#what-a-run-shows) has the evidence):

- The game uses Direct3D only in its own full screen at 640 × 480. `--direct3d` answers `useDirect3D` 1, `autoFullScreen` 1 and `preferredDisplay` 2 for that, and never writes them into the settings file.
- In that mode a Flip is a frame. `HLE_D3DFPS` counts scenes, one per `Execute`; a frame in flight mostly has three or four.
- In flight that is about 15 to 25 frames a second on the cloud machine (two cores, software, no graphics card). At `--hires 1280x960` a 25-second replay takes about three times as long as without it: the rest is four times the pixels in software, which the graphics card is for.
- Direct3D draws the world, and in small batches the radar's disc, the weapon's picture and the radar's arrow. The cockpit, the instrument bars, the panels' text and the radar's lines are written by the CPU into the locked back buffer between batches (`0x420A60` -> `0x45C540`/`0x45C570`).
- `sz` is 0 and there is no z-buffer. The quads that fill the screen with one colour carry a NaN `rhw`, which every back end takes as 1.
- With `--wide`, what the CPU draws over the 3D into the game's 640 × 480 surface (rain streaks, stars) shows only in the middle 4:3; the wings show the 3D alone. Target brackets on things in the wings are likely the same, not yet checked.
- `--direct3d`, `--hires`, and `--wide` are the Linux host's only, until that host is built for Windows. The Windows host of today runs on the real DirectX (`native32`), untested in this mode, and the PC is not to be used unattended.
- Under WSL on the PC, the game files come off the ISO read-only: make them writable first. The heap pointers Muse saw shuffled between WSL runs are what the replay heap's two arenas (PR #13) fixed on the cloud machine; the 19 December WSL checks above now reproduce the reference traces.

**Next:** GPU back ends (Vulkan / SDL3 GPU) behind the enhanced/widescreen Direct3D seam, HD texture packs keyed by texture contents/name, and the SDL3 platform layer.

## The goal

**First milestone set: a measured harness, the renderer mapped, and the first replacements.** By the end of it, any change to the game's code can be checked against the unmodified recomp, tick by tick, and the software renderer is understood well enough to put it on the graphics card (Phase 3), which is what higher resolutions and HD texture packs need.

## Ordered worklist

Each item lists what "done" means. Work them in order; an item may start before the one above it is finished when it does not depend on it.

1. **Tracing on Linux.** The Windows host can be built with pcrecomp's function tracing (`HELLBENDER_TRACE`, `-DRECOMP_TRACE`: `--calltrace`, `--argtrace`, `--watch`, `--poison` ...); the Linux host cannot yet. Done: `build-linux.sh` takes the same option, `src/portable/main.c` passes the options to `recomp_trace_arg`, and a traced headless run into mission 1 writes a call trace.
2. **A function profile of the game.** Done: a tool in `tools/` that turns a call trace into counts per function, per phase of a scripted run (menus, movies, flight), and a profile of a mission-1 flight committed as a doc (counts and addresses only).
3. **Renderer survey.** Done: `docs/renderer.md` describes the frame from the mission loop to the picture on screen (3D world, cockpit and HUD, the blit), the rasterizer's functions, the frame buffer and palette, and the texture formats, each claim pointing at an address or a log; the functions named in the [symbol map](../symbols/hellbender_retail.csv).
4. **The Direct3D renderer.** Done from reading: [direct3d.md](direct3d.md) maps the interfaces and methods it calls, the device features and texture formats it requires, and its execute buffers: it hands Direct3D pre-transformed, pre-lit triangles, so `IDirect3DDevice::Execute` is the seam. Seeing it run needed the runtime to answer DirectX 2 and 3, which it does since item 8. Andrei left where it lives to us (15 December): the generic part (the interfaces, execute buffers, drawing through the GPU back ends) goes on a new branch of the CodaLilitari/pcrecomp fork, and Hellbender's part (HD packs keyed by texture file name, the resolution and look settings, the cockpit's composing) in this repository's host, through hooks the layer offers. Nothing goes to sp00nznet's pcrecomp without asking him. That run answered the doc's open questions (the cockpit in this mode, the batches of a mission frame) in item 8b.
5. **Deterministic replay.** Done: `--replay` (`src/portable/replay.c`, [usage](usage.md#replays)): a virtual clock moved by the frames, the empty message queues and the clock reads; the sound thread in turn; the script at virtual seconds on the game's thread; no address randomisation. Two runs into mission 1's flight give the same 512 frames, the same messages and the same game data; a traced build gives the same frames. Virtual seconds stand in for frame numbers: the clock is the same each run, so they are as exact.
6. **Traces.** Done: the replay frame log hashes the picture and the game's data each frame and watches chosen dwords (`--trace-dword`); `--state-dump` writes the data at a frame; `tools/trace_compare.py` names the first frame two traces part at, and what two dumps differ in; [traces.md](traces.md). The plain and the traced builds give the same trace. The player's position is not found yet (traces.md says what was tried); the watched defaults are three guesses that move with the controls.
7. **The replacement mechanism.** Done: `src/replace/XXXXXXXX_name.c` defines `sub_XXXXXXXX`; `tools/replacements.py` (run by CMake and after each lift) renames the lifted body `sub_XXXXXXXX_lifted`; `OHB_LIFTED` runs the lifted body instead, to compare in one build; [replacements.md](replacements.md) has the rules and the ledger. The first, display list command 1 (`0x4564B0`), gives the same trace as the lifted body, on the plain and the traced builds.
8. **The renderer seam: the game's Direct3D on the runtime.** In three steps, each its own pull request:
   - **8a, pcrecomp (a new branch of the CodaLilitari/pcrecomp fork, from `hellbender-linux-needs`; nothing to sp00nznet):** DirectX 2 and 3's Direct3D in `runtime/win32hle`, beside `d3d.c`'s DirectX 6: `IDirect3D` (from `IDirectDraw::QueryInterface`, `EnumDevices` offering one hardware device with what [direct3d.md](direct3d.md) lists), `IDirect3DDevice` (from the back buffer's `QueryInterface`), `IDirect3DViewport`, `IDirect3DExecuteBuffer` (`Lock`, `Unlock`, `SetExecuteData`), `IDirect3DTexture` (`GetHandle`, `Load`), and `Execute` turning `D3DOP_PROCESSVERTICES` (copy), `D3DOP_STATERENDER`, `D3DOP_TRIANGLE` and `D3DOP_EXIT` into `d3d.c`'s triangles (its software, Vulkan and Metal back ends). `DDCAPS_3D` is reported only when a host asks (a flag), so other games see no change. Selftests in the style of `ddraw_selftest.c`. Done: the selftests pass, and Hellbender with `useDirect3D=1` draws its 3D this way. **Done (15 December):** branch `win32hle-d3d-dx3` of the fork, `a8b0c75` (the layer, `d3d_dx3_selftest.c`) and `89289d1` (`hle_d3d_execute_hook`, each batch for a host); all 27 selftests pass; the game's renderer draws mission 1 with it.
   - **8b, here:** build against that branch; a host option for the Direct3D path (setting `useDirect3D` and the runtime's flag); `--replay` traces of it; the open questions in direct3d.md answered (the cockpit, the batches of a frame) and the doc updated. **Done:** `--direct3d` (the flag, and `useDirect3D` 1, `autoFullScreen` 1, `preferredDisplay` 2: the game draws with Direct3D only in its own full screen at 640 × 480); shots and replays take the full screen's picture, a Flip being a frame (two Direct3D replays match, and the software replay's trace is unchanged); `--d3d-log`; the build, `setup.sh`, `tools/setup.ps1` and the launcher on `win32hle-d3d-dx3`; [direct3d.md](direct3d.md) says what a run shows.
   - **8c, here:** record `Execute` calls (the seam) for chosen frames, and a tool that draws them off screen with OpenGL 3.3 or SDL3's GPU API and compares the picture with the runtime's. **Done (16 December):** `--d3d-record F FILE` (`src/portable/d3d_record.c`, chained on 8b's hook; records never committed), the fork's `0910aa3` helpers, `tools/d3d_draw` (OpenGL 3.3, llvmpipe) and `tools/d3d_record_compare.py`; frames 1249 and 1706 match batch by batch (world 99.97%+ exact, the rest exact).

After 8, the next milestones come from the roadmap's Phase 3: the SDL3 platform layer, and the renderer on the graphics card at higher resolutions. Andrei asked for both of these by name (15 December):

- **Higher resolutions:** the Direct3D batches drawn at the window's resolution (their 640 × 480 coordinates scaled), with the 2D the CPU writes into the back buffer between batches (the cockpit, instruments, text: [direct3d.md](direct3d.md#what-a-run-shows)) laid over them, upscaled. **Done (16 December):** the fork's enhanced rendering (`hle_d3d_render_size`, a flip-time composite, `win32hle-d3d-dx3` `e75a478`; software scale first and window size, as Andrei settled) and `--hires WxH` / `--hires-shot` here; [direct3d.md](direct3d.md#drawn-bigger-higher-resolutions) has the measurements. The GPU back ends behind the same seam are the later step.
- **Widescreen:** a wider view, not a stretched one. The game projects its vertices for 640 × 480 itself, so its projection and view rectangle are widened, with its clipping and culling. The 640-wide cockpit stays centred; its sides get plain panel extensions (Andrei's choice, 16 December). **Done (16 December):** 10 hooks around lifted functions (`src/replace/`, [replacements.md](replacements.md#widescreen-hooks)) + 44 confirmed symbols in `symbols/hellbender_retail.csv`; `pcrecomp` `win32hle-d3d-dx3` `f4a8386` (`hle_d3d_render_wide`, `hle_d3d_composite_hook`, `screen.c` picture-hook aspect scaling); and `--wide` + plain metallic cockpit side panels (`src/portable/wide_panel.c`) here ([direct3d.md](direct3d.md#wider-view-hor-widescreen)).

## How the work is done

- **Where:** the Linux build, from the player's own game files (not in the repository): a cloud session, or WSL on Andrei's PC as for 8c (run git from Windows there — WSL's git argues with the clones' line endings). Windows runs need Andrei's PC; leave them for when he is there.
- **Checks:** every change is checked with scripted, headless runs before and after it ([usage.md](usage.md)), and later against traces.
- **Git:** one branch per worklist item, a pull request into `main` with what was done and how it was checked, merged once the checks pass. No force-pushes to `main`, no tags or releases.
- **Stop and ask Andrei** before anything outside this repository (sp00nznet's repositories, the forks' existing branches, anything on his PC), before releases, and when a choice would be hard to undo or could reasonably go either way.
- **Report** at the end of each worklist item: what was done, how it was checked, the pull request.

## Done so far

- Hor+ widescreen (Phase 3, second of Andrei's two goals, 16 December): `--direct3d --wide` (defaulting to 1280 × 720, or any wider `--hires WxH`: checked at 1280 × 720, 1280 × 800, 1680 × 720, 1920 × 1080, plus 4:3 graceful fallback). 10 hooks in `src/replace/` widen `[0x5B3650]` (`proj_half_w`) so `0x429F00` derives exact Hor+ horizontal aspect while keeping vertical FOV and 4:3 pixel scale identical, add `+1024<<16` `sx` bias across `0x42A690`/`0x42A8C0`/`0x437F90` so negative `x < 0` clears bit-31 outcode checks, widen `0x404440`/`0x404380` fill quads, suppress `0x451210`'s 1px 4:3 border lines, bounds-guard CPU-2D stars/rain (`0x485760`/`0x484F00`), and latch per-frame cockpit visibility in `0x420A60`; 44 new confirmed symbols added to `symbols/hellbender_retail.csv`. The fork's `f4a8386` adds `hle_d3d_render_wide`, `hle_d3d_composite_hook`, centred pure-2D black pillars, and `screen.c` picture-hook aspect scaling (27/27 selftests + ASan/UBSan pass). `src/portable/wide_panel.c` extends the top visor and bottom console with plain dark-steel side panels strictly when the full cockpit draws, leaving the 3D canopy unobstructed and zero leakage on title/briefing/movies/HUD-only/HUD-off/chase. Checked: `--wide` off matches `OHB_LIFTED=1` and `--hires 1280x960` byte-for-byte; two `--wide` replays repeat identically; `flight44` 16:9 centre strip matches 4:3 `960 × 720` at 98.89% exact / 100.00% within one 565 step.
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
