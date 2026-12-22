# Traces

A trace is a record of a run, frame by frame, made with `--replay`
([usage](usage.md#replays)). Two runs of one script give the same trace; a
change to the game's code that keeps its behaviour gives the same trace too,
on a traced build or one with replaced functions. That is the check every
replaced function (the [ledger](replacements.md)) has to pass.

Data hashes compare across builds too, since 21 December. In the 64-bit host
everything the game can point at is in its own 4 GB, laid out the same each
time, and `BITS=32 ./build-linux.sh` gives the same hashes. Two things can
still part them, and `--dumps` names either:

- `0x50C8D8` (`p_joyGetPosEx`), the address `GetProcAddress` gave for
  `joyGetPosEx`, moves when the host's table of shims changes (16 December,
  one more shim moved it by 0x10).
- `sin`, `cos` and `atan2` are the C library's, and another library, or glibc's
  32-bit one, can differ in a double's last bit. It has shown up only in
  padding the game never reads (`0x62D5E8`..`0x62D62C`, in two of the sweep's
  33,617 frames), where stack leftovers are copied.

Hashes in these docs from before that day are from the 32-bit host as it was,
with the game's stack just under 4 GB. That changed how ships steered
([the handoff](handoff.md#sdl3-and-64-bits-on-linux-21-december-2026)), so any
flight long enough to meet one ends differently now.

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
  its own at a fixed address ([usage](usage.md#replays)).
- **watched**: dwords given with `--trace-dword ADDR` (up to 16 addresses,
  hex `500000` through `87835C` inclusive). The
  default three move in flight with the controls (below); give the option to
  watch others instead.

Use `--replay` for frame logs, watches and dumps. Each `--state-dump F FILE`
(up to eight) writes the game's data at frame `F`, starting at frame 1.
Relative dump and log paths are resolved from the launch directory.
A dry run leaves the frame log untouched. Check the exit code before using
a capture. The virtual watchdog normally returns 4. A failed write or a
requested frame beyond the virtual deadline returns 1 and an older dump
may still exist at the requested path.

## Comparing two

```sh
python3 tools/trace_compare.py ref.frames new.frames      # exit status 0: the same
python3 tools/trace_compare.py --dumps ref_262.bin new_262.bin
```

The tool exits with 0 for matching captures, 1 for a difference and 2 for
invalid or unreadable input. A frame comparison needs two complete version 2
logs from the Linux replay host. Use a virtual `--watchdog` long enough to
capture at least one frame. The tool checks the watched addresses in order,
the sequence of frames starting at 1, each recorded value and the final
replay record. It names the first disagreement in each column. A crash or
a real watchdog timeout can leave a partial log useful for diagnosis. Such
a log cannot establish a match.

The host writes exactly 3,638,112 bytes per state dump, from `0x500000`
through `0x87835F` inclusive. The tool checks this size and reports all
changed dwords, grouped into ranges named from the symbol map. A repeated
difference can come from changed game values as well as moved pointers, so
the comparison keeps both. Use `--top` to limit the displayed ranges.

Run the comparator tests with `python3 -B tools/test_trace_compare.py`.
They use synthetic captures and need no game files.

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
| `0x5112E8` | 68 | 68 | 68, 115, 127, 327 | material index, set at `0x48A2A7` |

The two turn words remain guesses. The earlier speed interpretation of
`0x5112E8` was wrong. Command 13 loads its +4 word at `0x48A23E`,
decrements it and stores that index at `0x48A2A7`. At `0x48A5E7`
the code reads it back to index records with a stride of 19 dwords.
Moving the view can change which material was bound last.

The player's position has not been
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
