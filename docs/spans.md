# Drawing command 37 in software

[ohb_draw_span](../src/engine/renderer/span.c) draws one indexed row from
two [scan edges](../src/engine/renderer/scan.h). The [adapter](../src/replace/004A7C18_textured_span.c)
replaces `0x4A7C18`. The reference for all comparisons here is the generated
C from the [retail CD executable](roadmap.md#phase-0-survey-started).
The tests exercise the Linux recompilation. They establish agreement with
that reference on the cases below. Running the original Windows game
independently would be a different comparison.

## Inputs and rounding

Command 37 selects the drawer at `0x45984A`. The dispatcher at `0x4A9581`
saves EAX through EDX, loads EBX with the row and ESI and EDI with the
edges, then calls through `[0x59D10C]` at `0x4A95A6`. The drawer has no
further calls. Order the X words as unsigned **before** taking their high
halves. The right column is exclusive. Equal columns touch no pixels.

| Edge offset | Interpretation in this drawer |
| --- | --- |
| +8 | X in 16.16 |
| +16 | Light, arithmetic shift right by 8 |
| +24, +32, +40 | U, V and depth before perspective division |
| +48 | Second color attribute, arithmetic shift right by 4 after testing the two raw words |

- `0x484811..0x484837` initializes 1,024 dwords at `0x603070`. Entry
  zero is all ones. Other entries are `UINT32_MAX / i`. Multiply a wrapped
  difference by the entry as two **signed** 32-bit words and take the
  high half. The block and color steps use the entry for **width + 1**.
- For the U, V and depth steps, shift that high half left by 4. Divide
  each signed coordinate times 2²⁴ by signed depth at the start and
  again after advancing the three attributes by one block. The generated
  divide at `0x4A7CBD` returns zero on zero depth. The portable function
  uses that convention and retains the low 32 quotient bits.
- `0x4A7D40` and `0x4A8650` start the full blocks. Shift each projected
  start right by 8. Shift the difference between endpoints right by 12
  for the pixel increment. Advance through all 16 samples, save the new
  light and optional second attribute, then reset U and V to the next
  projected boundary.
- The final 1–15 samples at `0x4A817C` or `0x4A8946` use the actual right
  edge. Multiply the projected difference by the reciprocal for the
  remainder and shift its high half right by 8. Even one pixel computes
  this step, with a signed multiplier of −1. The last sample exits before
  the next increment. Keep the saved block start in scratch.

## Color and fill

The texture address uses the high half of `[0x5B334C]` and bits 8–15 of
V and U as the two low bytes (`0x4A8213..0x4A821D`). The standalone
API takes a 256 × 256 indexed page directly. Light and the second
attribute select rows. Each lookup replaces the low byte with its column.

| Condition | Action |
| --- | --- |
| Both raw +48 words zero | Look up the texel at `0x606A20` using light |
| Both shifted +48 words equal `0xFFF` | Fill from `[0x606370]` at `0x4A8604` |
| Otherwise | Look up the texel at `0x604070` using light, then the result at `0x605270` using the second attribute plus 256 |

The fill writes the low byte for widths below three. For longer spans
the prefix length is the destination address **and 3**. Whole dwords
follow in little-endian order, then the low byte for any remainder.
Pass the target row's phase to the portable API so relocating a buffer
on a different host cannot change the result.

The color tables have 18 rows of 256 bytes (`0x4866B1..0x4866C0` copies
`0x480` dwords). In the MCP flight test with 200 frames per input,
frame 578, row 298 has columns 40 and 319, light words `0x1001E` and
`0xFFFA`, and no second lookup. Shifted light starts at 256. The
signed high product for a difference of −1 gives a step of −1.
The last sample uses −22. The last 22 samples therefore index the
**preceding** 256 bytes, which include palette ranges at `0x606970`
(initialization at `0x484310`). Clamping to zero changes the lookup.

The [portable API](../src/engine/renderer/span.h) accepts an explicit
prefix of up to four whole rows. Buffers start at the prefix, so a
negative lookup never indexes before the supplied storage. Use zero for
ordinary buffers. With the guest's reciprocal table a decreasing ramp
can lose almost one additional unit per pixel. Four rows cover that
rounding loss up to the supported 1,022 pixels. Validate the first and
last samples before any write. For unsupported bounds, rows, widths or
ramps the adapter takes the generated path. `OHB_LIFTED=004A7C18` also
selects it deliberately.

## State and comparison

The adapter writes the U/V/depth triples at `0x5132B4..0x5132E0`,
the projected endpoints and steps, and the color ramps at `0x513308`,
`0x513310`, `0x513738` and `0x51373C` only where the reference writes
them. Empty, fill, exact block and partial block exits leave different
registers and flags. The double lookup tail alone consumes the counter
at `0x5132B0`. A full block overwrites the saved destination below ESP
with the remaining count.

The [live check](../tools/test_span_live.c) calls the lifted drawer,
copies out the reference, restores the inputs and calls the replacement.
It compares the whole indexed row before overdraw, the eight registers,
current function, lazy flags including carry, scratch at `0x5132B0`
(104 bytes) and `0x513738` (12 bytes), and 24 bytes starting at entry
ESP minus 20. Only the candidate contributes to the profile. The checker
exits on the first difference and fails the run on any fallback.

The [synthetic check](../tools/test_span_guest.c) exercises both edge
orders, all four destination phases, widths 0–1,022, signed extremes,
zero depth, nonuniform fill, modified reciprocal entries, and four
intentional fallbacks. [Standalone tests](../tools/test_span.c) include
a hand-computed version of the negative-light case and a textured quad.
The quad starts at four camera-space points, projects to columns 3–20
and rows 2–5 in a 24 × 8 buffer, and uses one full block and a two-pixel
tail on each row. The test checks all 72 indices and the 120 untouched
bytes without a guest, game data or generated C.

## Reproduce

Use [the Linux setup](../README.md) with your own files, a clean INI and
an external build directory. Keep the earlier traced host from
`9a76f8e` as `BASE`. Set `GAME` and `INI` to absolute paths.
Use an agent-enabled earlier host for the optional third MCP arm.

```sh
OUT="$(cd .. && pwd)/ohb-spans"
mkdir -p "$OUT"
cmake -S . -B "$OUT/portable" -DHELLBENDER_GEOMETRY_ONLY=ON
cmake --build "$OUT/portable" -j 2
ctest --test-dir "$OUT/portable" --output-on-failure
BUILD_DIR="$OUT/native" CMAKE_ARGS="-DHELLBENDER_TRACE=ON -DHELLBENDER_AGENT=ON" sh build-linux.sh
BUILD_DIR="$OUT/check" CMAKE_ARGS="-DHELLBENDER_TRACE=ON -DHELLBENDER_TEST_SPANS=ON" sh build-linux.sh
BITS=-m32 sh tools/test_span_guest.sh
BITS=-m64 sh tools/test_span_guest.sh
python3 -B tools/test_polygon_replay.py "$BASE" "$OUT/native/hellbender" --game "$GAME" --ini "$INI"
python3 -B tools/test_polygon_replay.py "$BASE" "$OUT/check/hellbender" --game "$GAME" --ini "$INI" --mode software --campaign
python3 -B tools/test_polygon_replay.py "$BASE" "$OUT/check/hellbender" --game "$GAME" --ini "$INI" --flight
```

The software campaign checks for the drawer in a whole profile interval
within each level index 0–22. The [flight variant](../tools/private_game.py)
adds turns, throttle, pitch, braking and firing, then types `IMSTUCK`
at 42 seconds and every 55 seconds. These are mission starts and skips.
They do not establish mission completion by ordinary play.

To change the software drawing size, set `[Graphics] preferredDisplay`
in a **private copy** of the INI and pass that file with `--ini`.
The size selector at `0x43A7D0` uses 0 for 320 × 200, 1 for 320 × 400
and 2 for 640 × 480. Editing `gamePIXX` and `gamePIXY` alone left
both test flights at 320 × 400. Confirm the actual drawing size with
`--trace-dword 512640 --trace-dword 512644` in a host frame log.
The presented window has the same dimensions in all three tests.

### Standalone live sampling

The optional [pipe](../tools/test_span_stream.c) sends the first 16 of
each path, every 4,096th call and any span ending with negative light
to a standalone process. It computes its own reciprocals from the
divisors and compares the full indexed row with the lifted result.
The pipe carries private game data. Use it only between these processes,
without recording the stream. Run this Bash example in a private scratch
directory containing a staged `game/` without Story movies.

```bash
OHB_TEST_SPAN_PIPE=1 "$OUT/check/hellbender" --run --headless --mute \
  --replay --start new --key 0x0D@3 --type IMSTUCK@20 --watchdog 39 3>&1 1>&2 |
  "$OUT/portable/test_span_stream"
status=("${PIPESTATUS[@]}")
test "${status[0]}" = 4 && test "${status[1]}" = 0
```

Two other software cases use the same headless invocation with the
following start, input and watchdog arguments. Only the second case
includes the user's Story movies in the private install.

```sh
--start demo --watchdog 180

--start new --watchdog 70 --key 0x0D@3 \
  --key 0x1B@6 --key 0x1B@8 --key 0x1B@10 --key 0x1B@12 \
  --key 0x1B@14 --key 0x1B@16 --key 0x1B@18 \
  --key 0x58@20:7000 --key 0x27@21:2100 --key 0x20@22:4900 \
  --key 0x26@24:2000 --key 0x25@27:2600 --key 0x28@29:1500 \
  --key 0x20@34:8000 --key 0x58@39:1800 --key 0x26@46:2000 \
  --key 0x5A@50:3000 --key 0x28@54:900 --key 0x27@57:3000 --key 0x20@58:8000
```

## MCP pixel comparison

Install the [agent dependencies](agent.md). The [test](../tools/test_span_mcp.py)
launches real stdio MCP servers. One uses the native drawer and one
forces only this address through its generated body. The optional
baseline predates the replacement. The client checks the actual route
counters, sends identical button sets, compares step and state results,
checks the image labels and compares **all decoded RGB bytes** from
`ohb_view`. It also requires a repeatable restart and a visible difference
between coasting and holding right plus accelerate in interactive mode.

```sh
python3 -B tools/test_span_mcp.py --host "$OUT/native/hellbender" \
  --baseline "$BASE" --game "$GAME" --ini "$INI" --frames-per-input 200 --demo
python3 -B tools/test_span_mcp.py --host "$OUT/native/hellbender" \
  --baseline "$BASE" --game "$GAME" --ini "$INI" --replay campaign
python3 -B tools/test_span_mcp.py --host "$OUT/native/hellbender" \
  --baseline "$BASE" --game "$GAME" --ini "$INI" --replay flight
```

The last two commands run the fixed scripts through the agent, one
presented frame at a time, from the first pause to level index 23.
The test requires a positive increase in the drawer count entirely
inside each of the 23 missions. Add `--verbose` to log each frame,
time, picture hash, data hash, call count and level. Allow time for
three PNG encodes and decodes per comparison.

The MCP picture is the 640 × 480 window after presentation. The live
check covers intermediate indexed rows that can later be occluded or
map to the same RGB color. Both checks matter.

## Verification on 19 December 2026

The executable was the 1,685,504-byte CD version with SHA-256
`0044f711594744450040cefe7fee14a1e0f2c1136434fe54a680e99ea9424a5b`.
Rebuilding the catalog and lift from that input reproduced all 27
generated C and header files after LF normalization. The new host
then matched the mission-change test and a 55-observation MCP smoke run.

### Indexed rows and guest state

Each of the five cases at `preferredDisplay=1` passed the live check.
The frame logs, profiles and selected binary state dumps matched the
earlier host byte for byte. Writes include overdraw. Counts use one
run per input script, irrespective of how often it was repeated.

| Software input | Frames | Drawer calls | Indexed writes | Sampled calls | End data hash |
| --- | ---: | ---: | ---: | ---: | --- |
| 39 s mission change | 2,015 | 9,551,789 | 123,886,696 | 2,395 | `876218cc51c898f5` |
| 70 s with Story movies | 2,798 | 4,305,808 | 112,855,675 | 1,511 | `284472bccf2aa798` |
| 180 s demo | 4,942 | 18,080,697 | 265,838,001 | 4,478 | `371c027f768c5111` |
| 666 s campaign | 33,617 | 130,068,359 | 1,642,994,790 | 31,826 | `2a1c19acf5e05fae` |
| 1,272 s flight | 64,933 | 267,768,966 | 4,923,443,848 | 85,026 | `649f0670df7ff915` |

Of 429,775,619 calls, 18,110,100 were empty, 211,254,651 used one
lookup, 128,063,029 used two and 72,347,839 filled the row segment.
There were **zero fallbacks**. The GCC and MSVC 64-bit standalone
readers each checked the same 125,236 samples, including all 19,996
cases with negative final light. With tracing and agent support off,
the mission change and flight also matched in three builds or modes
using the default path, `OHB_LIFTED=004A7C18` and `OHB_LIFTED=1`.

For a combined check, build with both `HELLBENDER_TEST_POLYGONS` and
`HELLBENDER_TEST_SPANS` enabled. Use the [polygon pipe](polygons.md)
alone on file descriptor 3. The drawer checks every call in process.
The 39-second input matched with native polygon handling and again
with the polygon reference list from that test in `OHB_LIFTED`, leaving
the drawer native. Each run checked 437,544 commands, 342,565 draws,
1,150,721 vertices and exactly 9,551,789 software spans, matching
the earlier host's command and drawer totals.

Both the 32-bit and 64-bit synthetic comparisons passed 54,557 calls
each, including exactly four deliberate fallbacks. The asset-free
tests passed on GCC and Clang at both widths, with ASan and UBSan on
GCC, and on MSVC x64. The Windows x86 executable mapped 9,362 dispatch
entries with zero unresolved imports in a dry run. All in-game tests
used the Linux i386 host. The [Windows flight](replacements.md#on-windows)
came on 21 December. Direct3D and Hor+ regression runs matched
2,019 and 2,038 frames respectively.

### Changing the software drawing size

Repeating the mission change and the flight with only `preferredDisplay`
changed gave these results. The dimensions at `0x512640` and
`0x512644` matched the selected size throughout flight. For display 2
the first presentation still used 320 × 200.

| Flight buffer | Script | Calls | Writes | Negative final light | End data hash |
| --- | --- | ---: | ---: | ---: | --- |
| 320 × 200 | Mission change | 4,762,823 | 61,659,515 | 0 | `d04eba6b97ba370f` |
| 320 × 200 | Flight | 133,607,269 | 2,449,938,602 | 9,767 | `1eab9ee50829facf` |
| 640 × 480 | Mission change | 12,368,179 | 298,361,652 | 0 | `81e82da21e5c33da` |
| 640 × 480 | Flight | 339,264,838 | 11,702,105,533 | 157,704 | `9bdec08090134913` |

Across all nine cases the checker compared **919,778,728 calls**
including 32,754,669 empty spans, 21,581,084,312 indexed writes and
187,467 negative final light values. Every row and checked state
matched with zero fallbacks. The frame logs, profiles and selected
state dumps also matched for each input at its own drawing size.
Across these 242,201 presentations the 64-bit GCC and MSVC readers
each reproduced 412,543 sampled spans with 93,984,221 indexed writes.

### Interactive MCP

Each row used three hosts, identical MCP steps, restart and input
controls, plus the demo. The step count excludes startup, the coast
and turn controls and the demo. An active step invoked this drawer at
least once. The call count includes the entire run on one counted host.

| Flight buffer | Frames per input | RGB comparisons | Active steps | Calls | RGB SHA-256 prefix |
| --- | ---: | ---: | ---: | ---: | --- |
| 320 × 200 | 200 | 2,025 | 1,962 | 6,366,327 | `71eec75444d45176` |
| 320 × 400 | 200 | 2,025 | 1,962 | 12,781,742 | `41dad40a8b79ad82` |
| 320 × 400 | 1,000 | 10,025 | 3,795 | 16,269,190 | `49aa6a1e6ffd3b74` |
| 640 × 480 | 200 | 2,025 | 1,975 | 16,311,758 | `d15d367b88786dc9` |

### Fixed MCP replays

Three independent processes ran each script. The client compared the
native, forced generated and earlier builds on every frame from the
first pause (311) through the transition to level index 23. The campaign
used traced agent builds. The flight runs used untraced agent builds.
The RGB digest covers the concatenated decoded window bytes in order.

| Script | Flight buffer | RGB comparisons | Active steps | Calls | RGB SHA-256 prefix |
| --- | --- | ---: | ---: | ---: | --- |
| Campaign | 320 × 400 | 33,307 | 22,962 | 130,068,359 | `3fd6300fd43aabe3` |
| Flight | 320 × 200 | 64,623 | 50,745 | 133,607,269 | `7efc244acbda64fe` |
| Flight | 320 × 400 | 64,623 | 50,792 | 267,768,966 | `13ec7cd055b4d1b5` |
| Flight | 640 × 480 | 64,623 | 51,065 | 339,264,838 | `93a62692e568fc7d` |

All four fixed runs drew spans inside all 23 missions. Together with
the four interactive tests, **243,276** comparisons matched every RGB
byte and all shared state fields. At each sample the native call count
matched the forced generated count and neither build used the other
route. These observations include restarts and frames where the drawer
was idle. The live checks also covered the startup frames before MCP
paused.

For the fixed scripts a separate [agent socket](agent.md) run used
the same inputs, pause schedule and `--frame-log`. All 227,176 pause
records matched the MCP frame, clock, picture hash, data hash, level
and count. The presentation logs matched the unpaused controls byte
for byte. Compare state **at the same point in time**. For example,
at 320 × 400 in the flight test, frame 312 was presented at 6,017.013 ms
(data `86f0fb31358b5d71`) and the next pause was at 6,033.680 ms
(`a1ed63b182b8ba2d`). The picture was unchanged. This timing difference
affected the data hash on 21,421 of the 64,623 flight observations per
size and on 10,987 of the 33,307 campaign observations.

### Controls

Three deliberately incorrect local builds checked the detectors.
Flipping bit zero of the last lookup changed EAX at call 104 and the
state check stopped. Flipping the first output byte's low bit on each
nonempty span failed the MCP comparison at frame 311, pixel (5, 107),
red 61 versus 51. Clamping negative light changed 22 indexed pixels
at frame 578, row 298, columns 297–318. Those differences disappeared
by the blit. The first visible MCP difference from clamping was at
frame 591, pixel (529, 355), red 0 versus 143. These tests used the
320 × 400 setup.
