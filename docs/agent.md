# Agent control and MCP

A Python script or MCP client can fly the [standalone engine](standalone.md)
on 64-bit Windows and Linux. The [recompiled edition](#recompiled-edition)
still has its own tools for comparison. Both speak MCP over standard input and
output, open no listening port and leave the player's settings and saves alone.
The hooks sleep until the program starts with `--agent`.

## Standalone

Use a current build of `openhellbender`, Python 3.10 or newer and the player's
`GAME.POD` and `STARTUP.POD`. No Python packages, lift, original executable
or installed MCP client are needed for the tests. The server starts a separate
muted flight at tick zero, without a window. It reads the two archives in place.
It never takes over a player's running game.

### Connect a client

From the [source checkout](install.md), the default build locations are
`../build-standalone-windows/openhellbender.exe` and
`../build-standalone-linux/openhellbender`. Point `--host` at your build or
installed **engine**, not the installer or launcher. Point `--game` at the folder
containing the archives or its parent if they are in `system/`. Without
`--game` the server honors the Linux setup's `game-folder.txt` beside the
program, then the engine can look beside itself and in its `game/` folder.

For Codex, use absolute paths in the client configuration. For example, on Windows

```toml
[mcp_servers.openhellbender_standalone]
command = "py"
args = ["-3", "-B", 'D:\src\OpenHellbender\tools\ohb_mcp.py', "--engine", "standalone", "--host", 'D:\Games\OpenHellbender\openhellbender.exe', "--game", 'D:\Games\OpenHellbender\game']
tool_timeout_sec = 300
```

For a JSON client on Linux

```json
{
  "mcpServers": {
    "openhellbender_standalone": {
      "command": "python3",
      "args": ["-B", "/src/OpenHellbender/tools/ohb_mcp.py", "--engine", "standalone",
               "--host", "/build/openhellbender", "--game", "/games/Hellbender"]
    }
  }
}
```

The engine's offscreen renderer requires Vulkan. For a headless Linux system
with Vulkan, set `SDL_VIDEO_DRIVER=offscreen`. Add `--no-gpu` to the **server**
arguments to run on a machine without a graphics driver. This uses the engine's
`--state-only` switch and omits `ohb_view`, step pictures and rendering options.
Simulation, inspection, checkpoints and input replay work in either mode.

For a Claude extension, build a separate local bundle with
`python3 -B tools/make_mcpb.py --engine standalone --host PROGRAM --game DIR --out /path/outside/checkout/Standalone.mcpb`.
Use `py -3` on Windows. Omitting `--out` puts the standalone bundle beside the
checkout. The bundle starts this checkout's server. It contains
the configured paths, so keep it local. The program and game data stay outside
the bundle. Add `--no-gpu` for a state-only bundle. Both the bundle builder and
server accept [named recordings](#named-recordings).

Use `--engine standalone` or `--engine recompiled` to make the choice explicit.
A host named `openhellbender` or `openhellbender.exe` selects standalone.
Old invocations with a custom host name continue to select recompiled.
Without a host or engine choice the server preserves the recompiled setup if
present and recognizes a standalone-only build. No tool call can change these
paths or pick another executable.

### Fly a mission

| Tool | What it does |
| --- | --- |
| `ohb_start` | Choose `mission` 1–23, `difficulty` 0–3, and `camera` (`cockpit` or `behind`). Defaults to mission 1, difficulty 1 and cockpit. Returns the starting state and button names. |
| `ohb_step` | Give controls and advance by `frames` or `milliseconds`. Returns the new state, elapsed microseconds and actual ticks flown. Use `until` to pause on an event or add `view: true` for a picture. |
| `ohb_state` | Inspect the paused ship, weapon, ammo, objective, lock, view, controls, mission outcome and flight hash. |
| `ohb_mission` | List the objectives, current coordinates, remaining targets, optional and completion flags. |
| `ohb_things` | List nearby live actors. Set `nearest`, `within` in map units or `flying` to narrow it down. |
| `ohb_radar` | Read active contacts with aim points, velocity and weapon effectiveness, plus hostile bolts and missiles. |
| `ohb_pickups` | Find uncollected supplies, weapon parts and mission items. |
| `ohb_clearance` | Estimate room to fly in up to 32 directions at this tick. |
| `ohb_route` | Ask for a waypoint or door switch on the way to an objective, live actor or pickup. |
| `ohb_view` | Read the paused renderer as PNG. Optional `crop` is [x, y, width, height] in the original picture. Optional `width` reduces the crop. Large replies are reduced to fit the client. |
| `ohb_save`, `ohb_restore` | Keep or return to a pause in slot 1–4, default 1. A restore also returns to that point in the input history. Other slots remain usable. |
| `ohb_events` | Find event ticks on the active branch, for example the first damage or a missile lock. |
| `ohb_next_mission` | Start the next mission after a win with the same pilot. See [Continue the campaign](#continue-the-campaign). |
| `ohb_recording` | Return the active branch as JSON, with mission, settings, controls, tick counts and a reference hash for each pause. |
| `ohb_review` | Inspect an earlier `frame` without changing the live game, its input history or checkpoints. Add `nearest` for nearby actors and `view: true` for a picture. |
| `ohb_replay` | Check a supplied `recording` in a fresh flight, or omit it to replay the current one. Optionally branch at `frame`. A mismatch reports the first differing step and preserves the old flight. Success replaces it and clears the slots. |
| `ohb_log`, `ohb_stop` | Read the end of the host log or close the session. Closing the client pipe also ends it. |

Each tick is one 60 Hz flight update. Milliseconds round up to a tick. Giving
both durations picks the earlier stop. With neither, MCP advances 500 ms and
Python advances 100 ms. Ask for up to 3,600 ticks at a time, up to one hour of
flight per mission. `frame` counts simulation ticks. Only input advances it. `end` is
`flying`, `won`, `ejected`, `failed` or `lost`. A long step stops at the first
terminal tick. You can inspect the result, restore or start another flight.

- Hold `buttons: ["accelerate"]` for a second to open the throttle. Supply a
  held button on the next step to keep it down. `tap` holds a key for the
  first six ticks or until the step ends. Give a key at least one tick up
  between presses to trigger a toggle twice.
- `turn`, `pitch` and `roll` take values from −1 to 1. Positive means right,
  nose up and roll right. `mouse: [dx, dy]` moves the flight pointer once
  in pixels, right and down. It stays put across calls. `center: true`
  recenters it before applying any movement. Use `fire` and `next_weapon`
  for the mouse buttons. `shift: true` with `next_objective` goes back.
- State uses the same units as the [recompiled interface](#what-the-state-says).
  `mission` starts at 1 and `level_index` at 0. A positive bearing is right of
  the nose. The objective follows its live target. Tap `viper_missile` for a
  fighter, turn toward it, check `target` and hold `fire`.
- The initial size is 960 × 540. Set `width` and `height` for other sizes.
  Set `picture` to `original`, `clear` or `lifted`, `textures` to `smooth` or
  `auto`, `antialias` to 1, 2, 4 or 8 and `display` to false for a clean view.
  These settings last for this flight only.

### Stop on an event

For example, send `ohb_step` the following input while flying

```json
{"frames": 180, "buttons": ["accelerate"], "tap": ["viper_missile"], "until": ["lock", "incoming", "damage"]}
```

The engine checks each tick. `events` maps each observed event to its first
absolute frame in that step, including events the agent did not ask to stop on.
`stopped_on` lists the requested events at the stopping tick. It is empty if
none occurred. Continuing a step means sending the desired controls again.
The recording keeps the actual duration and controls, so a replay can verify
the pause without running a second search for the event.

| Event | What changes |
| --- | --- |
| `lock`, `lost_lock` | The ship acquires or loses a missile target. A change to another target raises both. |
| `incoming` | An enemy missile starts tracking the ship. State also reports the current warning and any cockpit `message`. |
| `damage`, `wrecked` | Hull integrity falls or reaches zero. Loss of the mission can come later. |
| `contact` | The ship meets an obstacle during a flight tick. This can recur on consecutive ticks while sliding. |
| `moving_terrain`, `crushed` | The ship enters moving terrain or gets crushed. Check the matching flags on `ship`. A door or lift may start moving while the pilot is stationary. |
| `destroyed` | A ground, air or water destruction counter increases. Check `destroyed`, `wards_lost` and the mission for the result. These counters include other actors' actions. |
| `objective`, `failed` | The selected objective changes, including manual selection, or the mission enters its failure countdown. |

Use `ohb_events` to find the same events after a flight. For example, the
following request finds the next five ticks with a hit or a terrain warning.

```json
{"after": 120, "types": ["damage", "moving_terrain"], "limit": 5}
```

Each row gives the absolute frame, the one-based input step and all its
coincident event types. As with `ohb_step`, only the first occurrence of a
given type **within each step** is indexed. For every occurrence of one
type, ask to stop on it as you fly. The default page holds up to 24 ticks.
If `next_after` is a number, pass it as `after` for the next page. The index
follows restores and replay branches. Python exposes it as `flight.events()`.

Roid 4 has a `destroy_final` objective followed by a jump in the list.
If Nyx is already down when the objective becomes current, a live pilot
wins on that step. An ejection remains a separate result. See the
[mission rule](../src/engine/battle/goals.c) and its
[synthetic test](../tools/test_goals.c).

### Aim and resupply

`ohb_radar` reports the current tick and two lists ordered by 3D distance.
`nearest` limits each list to 1–64 entries, by default eight. As with
`ohb_things`, the individual `distance` field is horizontal. Use
`hypot(distance, height)` for slant range. Use world units per second for
`velocity` and seconds for the remaining projectile lifetime.

- `contacts` includes active, uncloaked actors. Check `friendly` before
  firing. Use `armed: true` to limit the list to positive reload times.
  `reload_seconds` is the weapon interval. A weapon can be ready now.
  Bolt damage is a percentage of full hull before shields. A zero
  `multipliers.cannon`, `.laser` or `.missile` means immunity to that weapon.
- `aim` points to the first applicable weak spot or the model's bounding
  centre. A multipart model can have gaps. `terrain_visible` checks terrain
  up to the target's cell. Other actors and the target's own box can
  still interfere. Aiming and firing are separate controls.
- `projectiles` includes moving hostile missiles and bolts. Some can miss
  or hit a wall. The ship's `incoming` alert refers to a missile lock.

Pass `category` to `ohb_pickups` to narrow the search to `repair`, `energy`,
`weapon`, `part` or `other` (including message pods). The default is `all`.
Each result has an index and collection radius. Recheck after flying or
destroying a target. Some items appear only when an enemy drops them.
The `action` on certain objectives clarifies the older kind names, for
example `drop_beacon` on a `restore` objective.

### Ask for a route

Use `ohb_route` with no arguments for the current goal. Pass `objective` from
`ohb_mission` to plan ahead, `actor` from `ohb_things` or `ohb_radar`, or
`pickup` from `ohb_pickups`. Each takes one index, including zero. Each actor reports the level's
`friendly` flag. State includes `last_hit` for the last actor struck and `target`
for missile lock. The built-in pilot may choose the
nearest surviving target of a group, while the cockpit points to the first.
The reply identifies the chosen actor and distinguishes its `destination` from
the immediate `next` point. Each point includes a relative bearing and a
`pitch_delta` in degrees. Positive values mean right and up.

- `fly` suggests the next waypoint. `wait_at_point` means to approach it and
  wait for a door. `shoot_switch` gives a switch or door to aim at. Look
  up or down if `pitch_delta` is large. Fire and recheck before moving.
  `no_route` leaves `next` empty. A later objective may still be gated.
- With `shoot_switch` comes `guns_clear`: whether your bolts get to `next` from here. They
  can fly half a unit below your sight and hit a ledge that it clears. `next` is
  already the switch's upper half where that helps. If `guns_clear` is false, climb or try another angle.
- Routes lead round buildings and ruins, or over or under them where there is
  room. Out in the open the next point can be straight above the ship, to get
  over something. Climb first.
- `terrain_line_of_sight` tests the line to the destination against the
  terrain, including boxes and cave walls. `leg_clear` tests the whole hull
  on the way to the next point, including nearby solid objects. The hull is a
  cube of two units along the map's axes, however the ship is turned, so that
  it needs up to 1.4 times the room on a diagonal leg. `floor_y` and
  `ceiling_y` are heights at the ship. An open sky gives a null ceiling.
- A switch can be a long way from its door. Pass the returned `gate` array
  unchanged on the next request, then use the new reply's `gate`, if any.
  Drop it when changing destinations or restoring a different branch.
  The reference keeps the search on a switch detour even when the ship
  has flown away from the door. A blocked leg may include a `detour`
  point to try around a local obstacle. Recheck moving terrain as you fly.
- This is one look with the [mission pilot](../src/engine/flight/bot.c).
  Check again as the ship, enemies and doors move. A clear line for a shot
  can still leave too little room to fly through. The query never steers,
  fires, advances time or carries a search across a restore.

### Check a tight passage

`ohb_clearance` looks straight ahead along each **world-space** offset you
supply, starting at the ship. For example, `{"offsets": [[12, 0, 0], [0, 32, 0]]}`
tests 12 units along positive X and 32 straight up. Send one to 32 nonzero
triples, each component from −128 to 128. Without arguments it checks 16
horizontal directions starting at positive Z and turning toward positive X,
then up and down, all out to 32 units.

The reply contains `frame` and `probes` in request order. Each has the original
`offset`, `clear` for the whole segment and `free` in world units. The estimate
uses the first obstruction on the centre ray and the rays from the hull's eight corners, including
terrain and solid objects. It ignores momentum and the time it takes to turn.
Recheck before crossing a moving door. Like `flight.clearance()` in Python, it
leaves the flight paused.

### Spend the hour well

A mission may take an hour of flight. In that time hull and ship energy each come back by
0.11 points a second, 6.6 a minute, or about four times the whole hull in all
([`ohb_player_step`](../src/engine/battle/player.c)). Nothing is gained above 100.

- **Rest when hurt**, out of sight, and stop resting for the hull once it is full. `ohb_step` with
  3,600 frames and `until: ["damage", "incoming", "moving_terrain"]` waits a minute and
  wakes you when somebody comes.
- **Shields first.** Full ones halve what a hit does, half full ones take a quarter off, and
  each hit costs them 3 points. `power_to_shields` moves up to 12.5 points of ship energy,
  and what does not fit goes back. The earlier in a mission, the more hits it softens.
- **Guns** fire four bolts at a time with more than 50% weapon energy, two with less and one
  with none. A bolt costs the same either way. The turbo refuels from this energy, too.
- **Cloak, then move.** While you hold it missiles lose you, and everything else aims at the
  spot where you vanished ([`ohb_quarry`](../src/engine/battle/actors.c)). It takes 3 points of
  ship energy a second.
- **Leave with everything full.** The hull is mended for the next mission. Shields,
  energy and ammunition are not. When only the jump is left, wait near it for what the
  hour still gives, move it into shields and guns, and jump then.

### Python and replay

```python
from tools.standalone_agent import StandaloneGame

with StandaloneGame(program, game, mission=1, state_only=True) as flight:
    flight.step(1000, ["accelerate"], tap=["viper_missile"])
    flight.save()
    print(flight.route()["next"])
    print(flight.step(frames=30, turn=.4, until=["damage"])["events"])
    flight.restore()
    flight.step(frames=30, turn=-.4)
    inputs = flight.recording()  # contains only the flight through the left turn

with StandaloneGame.replay(program, game, inputs) as replay:
    width, height, source, rgb = replay.image(width=480)
```

Store `inputs` with Python's `json` module to reuse it later. Use Python for
recordings too large for a single MCP reply. The same recording can run with
or without a renderer. Use the same game data and engine revision for comparisons.
The `data_hash` checks the engine's saved flight plus the control and view
state. It is a diagnostic value, independent of pixels and different from the
recompiled program's memory hash. Compare RGB bytes on the same renderer and
settings. Different drivers can produce different pictures.

To investigate a failure, ask `ohb_review` for a frame before the impact.
For example, `{"frame": 126, "nearest": 3, "view": true}` shows the three
nearest actors and a picture at tick 126. Use `ohb_replay` with `{"frame": 126}`
to take over there. Export the original history first if you need both branches.
Python accepts the same `frame` argument on `StandaloneGame.replay`. Frame zero
is the start. If the tick falls inside a step, the engine verifies that
whole step, restores its start, then flies the requested part. `verified_steps`
and `verified_through` include that check. The new, shorter step has a fresh hash.

The four checkpoints are in memory for the life of one session. They use
the normal flight serializer plus the held keys, turn ramps, mouse, display
switches and transient lighting needed at the pause. The engine reads
length-prefixed requests from its parent on stdin. The Python wrapper
translates its typed observations and RGB replies for MCP. There is no raw
address reader on this backend. This interface covers direct campaign flights.
Title screens, dialog clicks, recomp span tests and raw memory reads still
belong to the recompiled backend.

### Long flights

If the input history is too long for one reply, call `ohb_recording` with
`{"offset": 0}`. While paused, request each `next_offset` until it is null.
The optional `limit` is 1–400 steps per page. Check that `frame`, `data_hash`
and `total_steps` stay the same. Save the fields of `header` with one
`steps` array containing all the pages' steps in order. Name the resulting
file at server launch to replay it without sending a large request.
Omit the recording to verify the active branch in place.

### Continue the campaign

After `end` reaches `won`, call `ohb_next_mission` with no arguments. The
[host](../src/standalone/agent.c) starts the next level through the same
[launch path](../src/standalone/flying.c) as the player menu. The
[pilot](../src/engine/battle/player.c) keeps equipment, ammunition and
energy. Hull returns to full. Input, the frame counter, events and save
slots start fresh. The new state reports `start` as `continue` and
`campaign_start` as the original mission number. You cannot choose a
destination, advance after a loss or continue beyond mission 23.

A recording of a continued flight has format `openhellbender-campaign-1`.
The current mission has the same fields as a single flight, with an extra
`previous` array of completed `openhellbender-flight-1` recordings in order.
For a paged export, use the `first_mission` and `last_mission` on the first
page. Pass each `mission` with its own `offset`, starting at 0. Assemble
each flight as above, then put the earlier flights in `previous` on the
last one and change the outer format. Keep the last flight's start hash.

`ohb_replay` and `ohb_review` check every prior leg through its win before
applying `frame` to the selected mission. By default that is the latest
mission. For example, use `ohb_review` with `{"mission": 4, "frame": 120}`
to inspect the flight two seconds into mission 4. Selecting a past mission with
`ohb_replay` **discards all later progress** on success. Export your history
first. An initial state cannot replace the earlier inputs. In `ohb_replay`,
`verified_steps` and `verified_through` refer to the selected mission. The `previous_wins` list
reports the results observed during replay. Python offers
`flight.next_mission()`, `flight.previous_wins()` and `flight.recording()`.

Use [verify_missions.py](../tools/verify_missions.py) to check solo wins at
difficulty 1. Keep the recordings outside the checkout. The first command
expects independent starts named `mission01.json` through `mission23.json`.
The second checks one unbroken sequence from mission 1 through mission 23.

```sh
python3 -B tools/verify_missions.py --host PROGRAM --game DIR --recordings RUNS
python3 -B tools/verify_missions.py --host PROGRAM --game DIR --campaign RUN.json
```

Both commands start a fresh state-only engine via MCP and return a nonzero
status on a mismatch. Each result includes the recording's SHA-256 and the
engine's final state hash. Replay verifies a sequence of controls. It cannot
tell you how many attempts were made while finding that sequence.

### Named recordings

To let a client use a long flight without putting thousands of inputs in a
message, supply its name and file on the **server command line**. For example,
append the following three arguments to the configured argument list after
creating the file with the [Morbos pilot](#test-the-standalone-hooks).

```json
["--recording", "morbos", "/path/outside/checkout/morbos.json"]
```

Repeat the option for other flights. Use unique names of 1–48 ASCII letters,
digits, underscores or hyphens. The server reads these files once at startup
and lists the names, mission numbers and frame ranges in the tool descriptions.
Only those names can be passed through `example`. With no registrations the
field is absent. The server writes no recording to disk.

1. Call `ohb_review` with `{"example": "morbos", "frame": 15627, "view": true}`
   to inspect a moment without replacing the live flight. This also works
   before `ohb_start`. Omit `view` on a state-only server.
2. Call `ohb_replay` with `{"example": "morbos"}` to verify the entire run and
   make it current. Use either `example` or `recording` in one request.
3. Find passages through moving terrain with `ohb_events` and `{"types": ["moving_terrain"]}`.
   Give `ohb_replay` a `frame` to take over at one of the results. Subsequent
   inputs change the new branch only. The registered flight stays available.

### Test the standalone hooks

```sh
python3 -B tools/test_standalone_agent.py --host PROGRAM --game DIR --all-missions
```

This runs the real host and a stdio client. It checks controls, targeting,
routes, event stops, save branches, input replay, a terminal tick, invalid requests, a combat
picture and a comparison with ordinary offscreen capture. `--no-gpu`
skips renderer checks. The campaign option starts, flies briefly, restores
and replays each mission. The separate `tools/test_own_campaign.py PROGRAM DIR`
checks a full campaign with bots.

For a longer test through MCP alone, run the [Morbos pilot](../tools/fly_morbos.py)

```sh
python3 -B tools/fly_morbos.py --host PROGRAM --game DIR
```

One ship flies the first mission on difficulty 1 using the instruments, route
guidance and nearby actors. The script uses no graphics device and requires a win
and a verified replay. Add `--check-restores` for a further pass with a save
and restore at each moving-terrain warning. It checks every subsequent decision
against the original run, including changes to switch indicators. To keep
the inputs, add `--record /path/outside/checkout/morbos.json`
with a new file name. You can load that JSON in a renderer session to investigate
a particular tick. See the [handoff](handoff.md) for the tested outcome.

## Recompiled edition

A Python script, Claude, Codex or another MCP client can control the game. It starts a private
game, hidden and muted, gives it the controls a step at a time, reads the ship,
the mission and what is around, and looks at the picture. Between two steps the
game stands still, for as long as the agent thinks, and the same steps give the
same flight to the bit.

The hook is in every 64-bit recompiled build and asleep in all of them until a program
starts the game with `--agent`. There is nothing to install but Python 3.10 or
newer. Your own game, its settings and its saves are never touched: each session
flies a private copy that is thrown away afterwards.

### Add it to Claude

Set up the [64-bit recompiled program](recompiled.md) first. `Setup-64bit.cmd` then leaves
`OpenHellbender for Claude.mcpb` in the folder. Double-click it and press
Install in the Claude app. Where Windows has no program for such a file (it
shows it as an "MCPB File" with a blank icon), the way in is the app's own
`Settings > Desktop app > Manage` beside Extensions, `Advanced settings`,
`Install Extension...`. To make the bundle by hand, on either system:

```sh
python3 -B tools/make_mcpb.py        # py -3 -B tools\make_mcpb.py on Windows
```

The bundle holds neither the program nor the game. It starts
[`tools/ohb_mcp.py`](../tools/ohb_mcp.py) in this folder, so updating the folder
updates the server (start the app again for new tools to show). Then ask Claude
to fly.

### Other clients

The server speaks [MCP over stdio](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports)
and opens no port. It finds this checkout's build (`build-windows` or
`build-linux`) and its `game` folder by itself. Codex:

```toml
[mcp_servers.openhellbender]
command = "py"                       # python3 on Linux
args = ["-3", "-B", 'C:\Games\OpenHellbender\tools\ohb_mcp.py']
tool_timeout_sec = 300
```

Clients that take JSON (Antigravity, Claude's own settings file):

```json
{"mcpServers": {"openhellbender": {
  "command": "py", "args": ["-3", "-B", "C:\\Games\\OpenHellbender\\tools\\ohb_mcp.py"]}}}
```

| Option | |
| --- | --- |
| `--host FILE` | the 64-bit program, if it is somewhere else |
| `--game DIR` | the installed game, with `HELLBEND.EXE` in it |
| `--ini FILE` | a `HELLBEND.INI` for every session; without it, a copy of the game's own |
| `--no-gpu` | draw the bigger pictures with the processor |
| `--span-drawer`, `--span-replay` | the [span comparison](spans.md#mcp-pixel-comparison) |

Only the operator chooses files, on that command line. No tool can name one, run
a program or reach the network, and what an agent types and clicks goes to its
own game, never to the desktop.

### The tools

| Tool | |
| --- | --- |
| `ohb_start` | A new private game, paused after 6 seconds of its time, in flight. `mode` is `wide` (16:9, the default), `d3d` (4:3) or `software` (the original 640 × 480); `width`, `antialias` and `textures` (`smooth`, `game` or a [texture pack](textures.md)) are for the first two, which the graphics card draws if there is one. `start` is `new`, `demo`, `menu` or `dialog`, and `mission` (1 to 23) where a new game begins. |
| `ohb_step` | Go on for `milliseconds` (or fewer `frames`) with these controls, then pause and return the state. `turn` and `pitch` are the stick, `buttons` are held, `tap` presses for a tenth of a second, `text` is typed, `click` is a place in a menu or dialog. `view` adds the picture. |
| `ohb_state` | The state at this pause. |
| `ohb_view` | The picture, or a `crop` of it, or made smaller with `width`. `enhanced=false` is the game's own 640 × 480. |
| `ohb_things` | What is alive in the level, the nearest first: what it is, its health, whether it flies, where it is from the ship. `flying` and `within` narrow it. |
| `ohb_mission` | Every objective of the mission in its order, with its place, its targets and whether it is done. |
| `ohb_read` | Dwords of the game's own data, to find out what they mean ([the map](../symbols/hellbender_retail.csv)). |
| `ohb_log` | The end of the program's log. A game that crashes takes its log with it, so the call that was waiting for it answers with the fault and where it was. |
| `ohb_stop` | End the game and discard its files. |

The controls of a step are let go at the next one unless it has them too; a key
held on is not pressed again. `buttons` and `tap` go by names, on whatever keys
`HELLBEND.INI` has them: `accelerate`, `decelerate`, `left`, `right`, `up`,
`down`, `roll_left`, `roll_right`, `fire`, `afterburner`, `missile_lock`,
`cloak` (while it is held), the weapons (`valkyrie`, `servo_kinetic`,
`dispersion`, `rapid_fire`, `dead_on_missile`, `viper_missile`,
`cruise_missile`, `cluster_missile`, `mirv_missile`, `guided_mirv`, `mine`),
`power_to_weapons`, `power_to_shields`, `next_objective`, `map`, `change_view`
and more, which `ohb_start` lists, besides `enter`, `escape`, `tab`, `f1` and
the like, and `key_a` to `key_9`.

The game's own words can be typed in flight (`STEROID`, `MAXMEUP`, `IMSTUCK`). Put
a `Q` first: letters that are keys as well, like the `I` and `M` of the cockpit and
the map, count as the start of a word and spoil the next.

### What the state says

Lengths are the cockpit's: its `Dist` counts them. Flat out the ship does 16 of
them a second, on the afterburner 48. `x` grows to the east and `z` to the
north, `y` is up, and the world is 1024 across and wraps around. Angles are
degrees. A bearing is to the right of the nose, below zero to the left.

| Word | |
| --- | --- |
| `ship` | `x`, `y`, `z`; `heading` (0 north, 90 east), `pitch` (nose up), `roll` (to the right); `speed` and `velocity` (x, y, z) a second; `throttle`, `hull`, `fuel`, `weapon_energy`, `ship_energy`, `shield_energy` in percent, as the cockpit's gauges; `afterburner`, `cloaked` |
| `weapon`, `ammo` | the weapon in use; what each one carried has left |
| `objective` | the one the cockpit points to: `kind`, `text`, `distance`, `bearing`, `height`, `done`, its `targets` (indexes in `ohb_things`) and `targets_left` |
| `target` | the thing a missile is locked on |
| `view` | `camera` (`cockpit`, `chase`, `outside`), `cockpit` (`full`, `gauges`, `none`), `map`, `crosshair`: what `change_view`, `instruments`, `map` and `crosshair` switch |
| `in_flight` | the game reads its stick, so it is not in a menu, a pause or a movie |
| `dialog`, `menu_bar` | a dialog or an open menu; whether the picture starts with the menu bar |
| `frame`, `virtual_us` | pictures and microseconds of the game's own clock since the start |
| `picture_hash`, `data_hash` | of the base picture and of all the game's data ([traces.md](traces.md)), to compare two runs |

Outside a mission most of it is what the last one left. The addresses and the
evidence are in the [symbol map](../symbols/hellbender_retail.csv), and
[`tools/ohb_state.py`](../tools/ohb_state.py) reads them.

### From Python

[`tools/ohb_agent.py`](../tools/ohb_agent.py) is the same without MCP:

```python
import sys
sys.path.insert(0, "tools")
from ohb_agent import Game

with Game("build-linux/hellbender", "game", mode="wide", size="1280x720", gpu=True) as game:
    game.step(6000)                                        # past the start: in flight
    state = game.step(1500, ["accelerate"], turn=0.4)
    print(state["ship"]["speed"], state["objective"]["bearing"])
    print(game.things(3))
    width, height, source, rgb = game.image(crop=(400, 200, 320, 200))
```

`game.read((address, size), ...)` gives the game's own bytes. `Game(...,
textures="my pack")` flies with a [texture pack](textures.md): the same steps
with and without one give two pictures to lay side by side. `lifted="489C10"`
does the same for one of [our functions](replacements.md): the game runs with the
original's in its place.

### How it works

`--agent` takes the program's own standard input and output for the talk
([agent.c](../src/portable/agent.c) has the messages, all little-endian). Only
the process that started it holds the other ends; when they close, the game
ends. A person's terminal is refused, and so is `--agent` without `--run
--headless --replay --watchdog S` (S up to 3600 seconds of the game's time).
What the program prints goes to its standard error.

The hook sits at the end of `advance` in [replay.c](../src/portable/replay.c),
after the clock has moved and the game's other threads have had their turn. A
step ends at the first such point past its time or its frame, so it can run over
by one move of the clock, and menus that draw nothing still answer. The game's
stick is there for an agent as it is for the mouse, so the ship turns as far as
`turn` says; `--no-pad` takes it away.

Reading and looking change nothing in flight. The menus and dialogs of an agent's
game are its own of 1996; [the new ones](usage.md#menus) are for people. One is painted
when its picture is asked for, as a window would. Reads are limited to the program's
data (`0x4EB000` to `0x878360`) and the game's heap. A request that makes no
sense is refused with a reason, and the game goes on; half a message ends it.

An open list of the menu bar, and `GetMessage`, used to stop the replay clock
for good, since the runtime waits there for input that only time can bring. The
clock moves in both now.

### Checks

```sh
python3 -B tools/test_agent_replay.py --host PROGRAM --game game   # --mode software, d3d, wide
python3 -B tools/test_agent_flight.py --host PROGRAM --game game
python3 -B tools/test_agent_mcp.py --mode wide                     # --sdk: the official client too
```

`--ini` gives them a clean `HELLBEND.INI`. On 22 December 2026 all passed on
Linux and, with the Windows program, under Wine, with the same hashes on both:

- **Nothing changes by watching** (`test_agent_replay.py`). A flight paused for
  reads and pictures gives the frame log of one without an agent, and the same
  Direct3D batches: 412 frames `981961561bd6f167` in software, 416
  `e8fd3640955ca09d` in Direct3D, 416 `cd137c4741bc91e7` in widescreen. A hundred
  frames of flight end alike in one step and in a hundred. Nonsense is refused.
- **Every control does what its name says** (`test_agent_flight.py`): the stick
  both ways, roll, throttle, afterburner, cloak, weapons, energy, objectives, the
  distance against the cockpit's own number. Then it hunts the nearest fighter by
  the state alone, locks missiles on it and shoots it down, and walks through the
  menu bar, the New Game dialog and the first dialog with the mouse.
- **The server** (`test_agent_mcp.py`): tools and errors, pictures decoded and
  compared, a ping answered during a step, a restart that repeats to the bit, a
  client that goes away. The official Python SDK's client 1.30 gets along with it
  too, and `mcpb validate` with the bundle.
