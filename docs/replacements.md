# Replaced functions

Phase 2 of the [roadmap](roadmap.md) replaces the game's functions one at a time with readable C, inside the running game. This file is the ledger the roadmap asks for: every replacement, with its address and how it was checked.

## How a replacement goes in

The recomp builds every function of `HELLBEND.EXE` from lifted C, so a replacement simply takes the lifted function's place in the build:

1. **Write it** in `src/replace/XXXXXXXX_name.c`, the address in hex, defining `void sub_XXXXXXXX(void)`. `src/replace/replace.h` has what it needs: `ARG(n)` reads an argument, `RETURN(v)` returns as `ret` would, `ENTER(va)` marks the entry as the lifted code does, and `OR_LIFTED(va, sub_XXXXXXXX_lifted)` hands entries into the middle of the function, and comparison runs, to the lifted body.
2. **The lifted function steps aside.** `tools/replacements.py` renames it `sub_XXXXXXXX_lifted` in `src/recomp/gen` and declares it. CMake runs the tool at configure time and `run_lift.py` after each lift, and taking a file out of `src/replace` gives the lifted function its name back. Every call to the address, direct or through the dispatch table, now reaches the replacement.
3. **Check it** with a trace ([traces.md](traces.md)): the script below, recorded with the replacement and without it, must give the same trace, frame for frame, in the picture and in the game's data. Two ways to get the "without":
   - the same build with `OHB_LIFTED=XXXXXXXX` (hex, comma-separated for more), which runs the lifted body in the replacement's place;
   - a build with the file taken out of `src/replace`.

```sh
K=""; for t in 6 8 10 12 14 16 18; do K="$K --key 0x1B@$t"; done
S="--run --headless --mute --start new --key 0x0D@3 $K --watchdog 25 --replay"
OHB_LIFTED=004564B0 build-linux/hellbender $S --frame-log lifted.frames
build-linux/hellbender $S --frame-log replaced.frames
python3 tools/trace_compare.py lifted.frames replaced.frames
```

The rules a replacement keeps: it is called with `g_esp` at the dummy return address and its arguments above; it keeps `ebx`, `esi`, `edi` and `ebp`; it pops the return address (`RETURN`); and, until its own callers are replaced, it leaves the scratch registers as the original did, when that costs nothing.

## Replacements

| Address | Name | Replacement | Checked by |
| --- | --- | --- | --- |
| `0x4564B0` | `dl_origin`: display list command 1, a model's origin and the camera seen from it | [`004564B0_dl_origin.c`](../src/replace/004564B0_dl_origin.c) | the mission-1 script, 512 frames into flight, where it runs about 120,000 times a second: the same trace, data included, as the lifted body run in its place (`OHB_LIFTED`), on the plain build and on the traced one |
