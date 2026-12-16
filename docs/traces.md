# Traces

A trace is a record of a run, frame by frame, made with `--replay`
([usage](usage.md#replays)). Two runs of one script give the same trace; a
change to the game's code that keeps its behaviour gives the same trace too,
on a traced build or one with replaced functions. That is the check every
replaced function (the [ledger](replacements.md)) has to pass.

One pointer in the game's data points into the host itself: `0x50C8D8`
(`p_joyGetPosEx`), the address `GetProcAddress` gave for `joyGetPosEx`,
which moves when the host's table of shims changes (16 December, one
more shim moved it by 0x10). So data hashes compare runs of one build of
the host; across builds that change its shims, compare the pictures, or
dumps (`--dumps` names that one dword).

## Recording one

```sh
K=""; for t in 6 8 10 12 14 16 18; do K="$K --key 0x1B@$t"; done
build-linux/hellbender --run --headless --mute --start new --key 0x0D@3 $K \
    --watchdog 25 --replay --frame-log ref.frames
```

`--frame-log FILE` writes a header, a line a frame, and the end:

```
# OpenHellbender frame log 2: frame, virtual ms, picture hash, data hash (FNV-1a 64), watched: 0050CC58 0050CC5C 005112E8
259 20012.980 2a12e942562a4c58 7706d778cf07e854 0 0 484
...
# the end at 25010.373 ms: the game's data e1767b280c7678e4
```

- **virtual ms**: the replay clock when the picture reached the window.
- **picture hash**: the window's picture, as the player sees it; in the
  game's own full screen (under `--direct3d`), that full screen's picture,
  where a Flip is a frame.
- **data hash**: the game's data, its `.data` and `.bss` (`0x500000` to
  `0x878360`), pointers included: under `--replay` the game's heap is one of
  its own at a fixed address ([usage](usage.md#replays)), so a pointer has
  the same value in every run, on every build.
- **watched**: dwords given with `--trace-dword ADDR` (hex, up to 16). The
  default three move in flight with the controls (below); give the option to
  watch others instead.

`--state-dump F FILE` (up to 8) writes the game's data as it is at frame `F`.

## Comparing two

```sh
python3 tools/trace_compare.py ref.frames new.frames      # exit status 0: the same
python3 tools/trace_compare.py --dumps ref_262.bin new_262.bin
```

For frame logs, the tool names the first frame at which the runs part and,
for each column, the first frame it differs at. For state dumps, it lists the
dwords that differ, gathered into ranges and named from the symbol map; if
most of them differ by one amount (pointers into a heap that moved, which a
replay no longer lets happen), it says so and sets them aside.

What has been checked:

- Two runs of the script above, 512 frames into mission 1's flight: the same
  trace, end included. So does a run with one more environment variable.
- The same script on the traced build (`-DHELLBENDER_TRACE=ON`), and with a
  replaced function's lifted body run in its place
  ([replacements.md](replacements.md)): the same trace as the plain build,
  data hashes included.
- Holding the right arrow from second 20: the trace parts at frame 259, the
  first frame after the key, in the picture, the data and the watched dwords.

## Finding the game's state with dumps

The default watched dwords came from dumps: the same script, with and
without one key held from second 20, dumped at frames 262, 300, 340 and 400,
and the dwords that stay still without the key and move with it:

| Address | Without input | Right arrow held | Throttle key (`X`) held | Reading |
|---|---|---|---|---|
| `0x50CC58` | 0 | 0, -1312, -7582, -9864, -17412 | 0 | moves only while turning |
| `0x50CC5C` | 0 | 2256, then 18723 | 0 | rises while turning, then holds |
| `0x5112E8` | 68 | 68 | 68, 115, 127, 327 | rises with the throttle; other values before flight: likely the speed |

They are in the symbol map as guesses. The player's position has not been
found this way yet: the ship sits still at the start of mission 1, and the
dwords that move with the throttle are mostly the renderer's (`0x5132xx`,
the span routines' work; `0x526xxx`, per-row tables), which any change of
view moves. A longer run with the throttle held, and dumps further apart,
is the next try.

## Limits

- Linux host only; the Windows host has no replay yet.
- Nothing plays during a replay, so a change that only alters the sound's
  output passes unseen: the mixer's state is in the data hash, its output is
  not.
- The data hash covers the exe's own data, not the heap's contents: an
  object on the heap that changes shows up only through what it changes in
  the data or on screen.
