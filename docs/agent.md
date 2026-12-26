# Agent control and MCP

The MCP controls the [64-bit recompiled edition](recompiled.md), `hellbender`, on Windows and Linux.
The [standalone player](install.md), `openhellbender`, has its own
[command-line tests](standalone.md#build-and-run) and ships without this MCP.

A Python script, Claude, Codex or another MCP client can control the game. It starts a private
game, hidden and muted, gives it the controls a step at a time, reads the ship,
the mission and what is around, and looks at the picture. Between two steps the
game stands still, for as long as the agent thinks, and the same steps give the
same flight to the bit.

The hook is in every 64-bit recompiled build and asleep in all of them until a program
starts the game with `--agent`. There is nothing to install but Python 3.10 or
newer. Your own game, its settings and its saves are never touched: each session
flies a private copy that is thrown away afterwards.

## Add it to Claude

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

## Other clients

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

## The tools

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

## What the state says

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

## From Python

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

## How it works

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

## Checks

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
