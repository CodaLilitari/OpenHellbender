# Agent control and MCP

The Linux host can pause on the replay clock, accept a new set of
controls and return the next observation. A Python script or an MCP
client can keep the **same game process** alive across steps. Between
calls the game stays paused. This is headless single-player control.
It also works under WSL.

## Build and try it

Complete the [Linux setup](../README.md) first using your own game.
Build a separate host with the agent option. The ordinary build leaves
the hook out. The following commands run from the project root, with
the build and dependencies in a sibling directory outside the checkout.

```sh
OUT="$(cd .. && pwd)/ohb-agent"
mkdir -p "$OUT"
BUILD_DIR="$OUT/build" CMAKE_ARGS="-DHELLBENDER_AGENT=ON" sh build-linux.sh
HOST="$OUT/build/hellbender"
python3 -B tools/test_agent_replay.py --host "$HOST" --game game
```

The [Python API](../tools/ohb_agent.py) uses only the standard library.
For example, launch from the same shell and hold the right arrow and X
for one virtual second. The last step releases both keys.

```sh
PYTHONPATH=tools python3 -B - "$HOST" <<'PY'
import sys
from ohb_agent import Game

with Game(sys.argv[1], "game", mode="software") as game:
    print(game.step(6000))
    print(game.step(1000, ["right", "accelerate"]))
    print(game.step(1000, frames=1))
    width, height, source, rgb = game.image()
    print(width, height, source, len(rgb))
PY
```

The API copies the executable, SMACKW32.DLL, GAME.POD, STARTUP.POD,
HELLBEND.INF and the selected INI to a private temporary game directory.
It skips movies and saves. It rejects a temporary directory inside a Git
checkout. Use `TMPDIR` for another scratch location. The source install
stays untouched. The game is muted and controller input is disabled.
Closing the context discards the copy. Choose a host and install you trust.

## MCP server

Use Python 3.10 or newer and the [official Python SDK](https://github.com/modelcontextprotocol/python-sdk).
The server uses [stdio](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports)
and needs no listening port. Install the optional dependencies into
an isolated environment and try the actual client test.

```sh
python3 -m venv "$OUT/env"
"$OUT/env/bin/python" -m pip install -r tools/requirements-agent.txt
"$OUT/env/bin/python" -B tools/test_agent_mcp.py --host "$HOST" --game game
```

Example [Codex MCP configuration](https://developers.openai.com/codex/mcp/)
for a client running on Linux. Replace the absolute paths. The client
starts the server and supplies the paths once. They are never tool inputs.

```toml
[mcp_servers.openhellbender]
command = "/work/ohb-agent/env/bin/python"
args = [
  "-B", "/work/OpenHellbender/tools/ohb_mcp.py",
  "--host", "/work/ohb-agent/build/hellbender",
  "--game", "/work/game"
]
startup_timeout_sec = 30
tool_timeout_sec = 240
```

From a Windows client use `command = "wsl.exe"`. Begin `args` with
`"-d", "Ubuntu", "--exec", "/work/ohb-agent/env/bin/python"` followed
by the arguments above. Choose the distribution with the Linux build.
Both tests accept `--mode software`, `--mode d3d` and `--mode wide`.
Use `--ini /path/to/HELLBEND.INI` with either test or the server
for a fixed initial configuration.

### Tools

| Call | Effect |
| --- | --- |
| `ohb_start` | Starts a private session. Select `mode` from `software` (default), `d3d`, `wide` (960 × 540) and `start` from `new` (default) or `demo`. A new mission gets Enter at 3 seconds. Both pause after 6 virtual seconds. |
| `ohb_state` | Reads the latest pause point without advancing the clock. |
| `ohb_step` | Applies the entire `buttons` list for up to `milliseconds` (1..10,000, default 100). Set `frames` (1..1,000) to stop sooner. Zero disables the frame limit. |
| `ohb_view` | Returns a PNG and the buffer name, frame, time and dimensions. The enhanced image is preferred when available. Pass `enhanced=false` for the base game picture. |
| `ohb_stop` | Closes the owned game and discards its temporary files. Stop before changing modes or restarting. |

For a turn, call `ohb_step` with
`{"milliseconds":1000,"buttons":["right","accelerate"]}`.
To hold the same controls through the next frame send
`{"frames":1,"milliseconds":1000,"buttons":["right","accelerate"]}`.
Omitting buttons releases them on the next step. Other choices are
`left`, `up`, `down`, `decelerate`, `fire`, `enter` and `escape`.
These are transitions in the game's input queue. They never type into
the desktop. The tools expose no shell, remote attach, arbitrary memory
access, file selection, save management or network play.

## Reading an observation

The [hook](../src/portable/agent.c) runs on the main game thread at the
end of [advance](../src/portable/replay.c), after the clock, scripted
actions and other game threads have had their turn. A frame boundary
or a timer increment can end a step. This keeps the game responsive in
a menu that is presenting no frames. Steps can run past the time target
by one clock increment. Inspect `elapsed_us` and `advanced_frames`.
The ordinary session has a 300-second virtual watchdog. A real-time
watchdog still applies. The Python client puts a separate deadline on
replies.

The operator can also start a [fixed software replay](spans.md#mcp-pixel-comparison)
with `--span-replay campaign` (666 virtual seconds) or `--span-replay flight`
(1,272 virtual seconds). Both require `mode="software"` and `start="new"`.
The [same scripts as the command-line checks](../tools/private_game.py)
supply the inputs. In this mode `ohb_step` accepts only an empty button set.
`held` reports agent buttons, so it stays empty during scripted input.
The MCP tools cannot select a different script, host, drawer or time limit.

- `frame` counts presented pictures. `virtual_us` measures virtual time.
  `held` is the agent's current button set.
- `picture_hash` and `data_hash` use the [replay hash functions](traces.md)
  at the **pause point**. A frame log samples on presentation. The
  samples can differ between presentations. The picture hash covers
  the base game buffer even when the PNG uses the enhanced target.
- `level_index` reads `0x611C18`. During a mission it runs from 0 to 22.
  It can hold another value outside flight. `turn_a` and `turn_b` are
  [experimental flight watches](traces.md#finding-the-games-state-with-dumps)
  with unknown units.
- `material_index` is the signed word at `0x5112E8` set by command 13.
  The deprecated alias `speed_word` returns the same value for compatibility.
  It cannot establish ship speed.
- Start the server with `--span-drawer native` or `--span-drawer lifted`
  for a [drawer comparison](spans.md#mcp-pixel-comparison). Only the
  operator selects the path. Both options add cumulative `native_spans`
  and `lifted_spans` to state. Every fallback counts toward the latter.
  The optional socket request `(0, 0, 2)` returns two little-endian
  64-bit counts at the pause point. The default wire messages are unchanged.
- `queued_polygons` and `scan_word` read `0x64FD20` and `0x6670F4`.
  The latter is incremented at `0x437F90`. Both can be reset by the game.

The socket is inherited from the parent process. The Linux binary only
accepts `--agent-fd N` with a connected local stream socket and
`--run --headless --replay --watchdog S`. A disconnect ends this private
run. For a native client see the fixed-width wire layouts in
[ohb_agent.py](../tools/ohb_agent.py). No guest pointers cross the socket.

## Verification on 19 December 2026

The [replay test](../tools/test_agent_replay.py) exercised a disconnect,
a partial message and an unknown button bit. A passive run and one paused
for repeated image reads matched on the traced Linux i386 agent build.
Both Direct3D batch logs also matched their passive runs.

| Mode | Matching frames | End data hash, 19 December | End data hash, 22 December |
| --- | ---: | --- | --- |
| Software | 412 | `b9b74adbc5239376` | `c9eb0b6a9fb0bd24` |
| Direct3D 4:3 | 416 | `ad4f6b5834b7d38e` | `f03ee6da151e705e` |
| Hor+ | 416 | `e5b406d011e33006` | `452921289962ac24` |

The last column is the 64-bit host's, where the same three checks passed
again. Its logs are version 3 ([what changed](traces.md)).

With the agent option off, a separate traced build matched the camera
reference for all 2,015 frames in the software mission-change test.
The agent build with tracing off also passed the software MCP test.

The [SDK client test](../tools/test_agent_mcp.py) ran once per mode
with `--mode software`, `--mode d3d` and `--mode wide`. It checked tool
discovery, errors before startup, duplicate starts, invalid actions,
image decoding, repeatable restart, coast versus turn and throttle,
one-frame stepping, key release and stop. The test used MCP Python SDK
1.30.0 and Pillow 13.0.0.

| Mode | First pause | Coast picture after 1 s | Turn and accelerate after 1 s | Material index, coast / turn |
| --- | ---: | --- | --- | --- |
| Software | 311 | `0bbd656e97882fdd` | `73b6989c40886731` | 68 / 327 |
| Direct3D 4:3 | 314 | `8482050c97fb488f` | `7d6a6b1123a68cc2` | 68 / 326 |
| Hor+ | 314 | `c9ec6b3325325283` | `843e5191ed741451` | 68 / 326 |

The two Direct3D rows are the 64-bit host's (21 December). The 32-bit one's
pictures were a step of colour away in a few pixels
([why](handoff.md#sdl3-and-64-bits-on-linux-21-december-2026)).

A Windows stdio client also negotiated protocol `2025-11-25` through
WSL, discovered all five tools and received a 640 × 480 software PNG
at frame 311. This exercises the Linux host. The Windows game host
has no agent socket.
