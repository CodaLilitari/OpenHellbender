# Polygon gathering, clipping and submission

[Portable polygon code](../src/engine/renderer/polygon.c) works in camera
space using fixed-width integers. The [guest adapter](../src/replace/polygon_guest.h)
owns the memory map, nested calls and register results. The [ledger](replacements.md)
lists the addresses and individual entry points. Each can switch back to
its generated body with `OHB_LIFTED`.

## What reaches the scan routine

Display command 37 (`0x4597D0`) contains a count at +4, four plane words at
+8 and a list of vertex indices at +24. The plane test uses the signed
64-bit dot product of the normal and the model-relative camera at
`0x5B37D8`, wrapping the sum. The face passes if the dot product exceeds
the signed fourth word. An all-zero plane always passes.

`0x40F7B0` reads 36-byte vertices from `0x59D360`. The screen X word at +24
doubles as an outcode. A set sign bit marks a clipped vertex. When all
vertices are clipped, any common bit in the **low byte** rejects the face.
If none are clipped, it copies the vertices straight to the final buffer.
Otherwise the passes below run in order, stopping if fewer than three
vertices survive. Later scratch vertices retain their earlier values.

| Stage | Entry | Vertices | Count | Inside | Crossing |
| --- | --- | --- | --- | --- | --- |
| Gather | `0x40F7B0` | `0x76F150` | `0x76F144` | | |
| Right | `0x40F370` | `0x76FA50` | `0x7707E0` | x < z | `0x40EE30` |
| Left | `0x40F460` | `0x76FEE0` | `0x770C70` | x > −z | `0x40EF80` |
| Top | `0x40F560` | `0x7707F0` | `0x76FED4` | y < z | `0x40F0D0` |
| Bottom | `0x40F650` | `0x770360` | `0x76F148` | y > −z | `0x40F220` |

These inequalities are strict. The earlier [camera classifier](projection.md)
includes the boundary. As a result, two endpoints on the same plane can
survive the fast copy yet both be outside in a clipping pass.

Every edge starts with the current vertex and ends with its successor,
including the closing edge. Copy an inside current vertex before emitting
any crossing. Interpolate from the inside endpoint with a saturated signed
1.31 fraction. The distance and attribute differences wrap to 32 bits.
Set the intersected coordinate to ±z, set screen X to all ones and keep
the previous screen Y. The final correction at `0x40F750` replaces zero
depth with (0,0,1) or fixes just the first violated bound, X before Y.
The adapter checks the available slots before writing. Counts exceeding
the inferred 64 input or 32 output slots can still use the original lift.

The texture step `0x48A310` requires at least three vertices. The tables at
`0x48A448` and `0x48A45C` select divisors 16, 8, 4 and 2 for dimensions
16, 32, 64 and 128 respectively. Divide signed U and V towards zero before
adding the offsets at `0x5B37E8` and `0x5B3A0C`. Other sizes leave them alone.
In the Direct3D path, `0x4041D5..0x40426E` reads these fields at +12/+16
and writes the texture coordinates of the transformed vertex. Screen X/Y
come from +24/+28. Finally `0x40F8E0` passes the final buffer and count to
`0x437F90` for three or more vertices.

## Scan conversion

The [scan adapter](../src/replace/00437F90_polygon_scan.c) projects only
vertices with bit 31 set in X. In the main Hor+ view, remove the bias
from already projected X values. When `[0x502268]` is nonzero, pass the
vertices, count and `[0x667100]` to `0x4261F0`. It returns zero if there
is no device at `0x500224`. Otherwise `0x403EF0` builds the Direct3D batch.

Software first prepares attributes. The table at `0x438398` selects the
five cases below by `[0x6670FC]`. Other values leave the attributes alone.
Right shifts here round down and signed division truncates toward zero.

| Mode | Operation |
| --- | --- |
| 1 | Add the depth bias at `0x504280` to `0x7fffff / (z >> 8)`. Use `0x7fffff` for a zero divisor. |
| 2 | `0x437E10` finds the smallest signed Z and multiplies U, V and `0x1000000` by that minimum before dividing by the original Z. Leave a zero-Z vertex alone. |
| 3 | For Z above 256 use `INT32_MAX / (z >> 8)`, else `INT32_MAX`. Multiply U and V shifted down eight bits by that 16.16 scale and replace Z with the scale. |
| 4 | Clamp the third attribute to 0..65535, invert its low 16 bits, multiply by 16 and add 65536. |
| 5 | Apply mode 2 followed by mode 4. |

`0x437B20` skips edges whose Y values floor to the same row. For the rest,
start at the smaller signed Y. The 56-byte records at `0x53B5C8` hold
first and exclusive last row, then pairs of values and steps for X, the
third attribute, U, V, Z and the word at vertex +32. The reciprocal is
`UINT32_MAX / dy` for a height of at least one pixel, zero otherwise.
The initial fractional advance uses `0xffff - (y & 0xffff)`. Keep both
rounding steps. The following globals at `0x53B948..0x53B950` bound this
table to 16 edges. The guest adapter defers larger software polygons to
the generated path before touching the polygon.

The [standalone software API](../src/engine/renderer/scan.h) takes the
vertices returned by `ohb_prepare_textured`. Initialize the first row to
the viewport height and call `ohb_prepare_scan`. Set both indices to the
returned count. For each successful `ohb_scan_pair`, send the two edges
in polygon order to the drawer, call `ohb_step_edge` on each and advance
one row. The first active edge to run out of successors ends the walk.
In the 32-bit host `0x4A9581` still saves four registers at `0x513740` and
selects the actual pixel routine via `[0x59D10C]`.

Command 37 sets that pointer to `0x4A7C18` at `0x45984A`. At `0x4A95A6`
the dispatcher calls it with the row in EBX and the two edges in ESI
and EDI. It orders the edge X words as unsigned values, shifts each
right by 16, looks up the row base at `0x5F1D70 + 4 * row` and skips
equal pixel columns. The entry count therefore includes empty spans.
The software mission sweep counted 130,068,359 calls at `0x4A7C18`,
the same count as the command 37 probe. That is 71.12% of the
182,886,469 span dispatches. The [drawer comparison](spans.md) measures
indexed writes, including overdraw. Entry counts do not measure CPU time.

## The queue's third word

`0x458140` and `0x458280` append records at `0x650510 + 32 * i`, up to 500.
The count is at `0x64FD20`. A pointer array at `0x64FD30` gives draw order.
Command 13 supplies the material pointer at +4. The word at +8 can be a
command 10 pointer or [an earlier stack value](projection.md#why-the-vertex-adapter-writes-one-stack-word).
The signed minimum vertex depth at +12 is the key compared by `0x4580F0`.

At `0x458416`, `[0x50C43C]` gates drawing. The ordinary pass sorts those
pointers by decreasing signed depth, switches nonzero materials on change,
restores +16 and +20/+24/+28, then passes +0 to `0x457AE0`. The shadow pass
(`[0x512664]` set, `0x4584CD`) takes +16 and +0 in existing order and calls
`0x458500`. Neither loop consumes +8. Keep writing it for data parity.

Local counters on the 25-second 4:3 Direct3D run recorded 20,501 single
records and 37,651 from lists without a preceding command 10. All 58,152
reached the ordinary draw call. Hor+ gave 20,501 and 37,903 respectively.
Neither exercised the shadow queue loop. In a temporary 4:3 control run,
writing `0x12340000 + i` to +8 on enqueue changed game data from frame 287.
At frame 300 exactly 262 dwords differed, all at `0x650518 + 32 * i`.
All 740 picture hashes and the Direct3D batch log still matched. This
experiment only covers the paths exercised by the script.

## Command 24 and queue playback

In addition to command 37, the [corner handlers](../src/replace/polygon_command.h)
use the same gather, texture adjustment and draw stages. Command 24 has
triples at +24. Each gives a local index, U and V. Add `[0x50C438]` to
the index, write the global index at `0x654390 + 4 * i` and update the
pool before gathering. Repeated indices see the last UV pair.

- `0x458140` enqueues a single face. `0x458280` collects from a list and
  can flush previously queued faces even when the new list is empty.
  A full queue skips new faces before incrementing `[0x50C440]`.
  Both preserve the 500-record bound. Keep the game's sort at `0x4AD4A0`
  so equal keys retain the same order as the reference.
- `0x457AE0` submits an already culled face in the sorted pass with span
  routine `0x4A01E9`. `0x458500` tests facing itself. It selects `0x4A7892`
  for shadows or `0x4A6360` / `0x4A770B` according to `[0x5126E4]`.
  The latter uses the existing colour mix at `0x5B3A18` despite calling
  the lighting function at `0x4585F9..0x45862F`.
- `0x48A6A0` shifts the three signed products by 16 **before** summing,
  negates the sum and clamps to 0..65535. It then blends from ambient
  `[0x51138C]` toward 65535 and clamps again. Dividing by 65536 in this
  step means maximum diffuse at zero ambient gives 65534.

### Stack writes that survive a call

The software mission transition first diverged at frame 1,879 in the
movie-free test below. Only `0x62D5E4` differed in the dump. The generated
`0x48A6F3` leaves the light's Z component at entry ESP minus 20. The next
camera multiply at `0x4632F0` can reuse that slot. Its nine doubles start
at offset 8, leaving offset 4 unwritten. `0x463483` copies all 80 bytes
of the result, then `0x4645C5` copies them to `0x62D5E0`. The compatibility
write stays in the lighting adapter. The direct comparison checks that
word and the mission transition checks its effect on the data hash.

The same padding exposed a different write in Hor+. At frame 1,566 the
only changed dword was again `0x62D5E4`. The wide implementation at
`1492067` pushed three arguments and a dummy return address directly,
leaving zero at entry ESP minus 16 in `0x437F90`. Allocating the regular
56-byte frame there instead left `0x40F851B0` in that slot. Keep
the original Hor+ call depth. Ordinary views retain the generated frame
and its six projection operands. The comparison checks the wide stack
position separately because the original game has no Hor+ branch.

The next level exposed the same issue at a third call site. The generated
queue advances the order pointer at `0x45847E` before calling `0x457AE0`.
That routine saves EBX at `0x457AF4`. In a 4:3 Direct3D run without movies
the camera copy picked up `0x650128` there at frame 1,885. Reproduce the
registers at the call boundary, including the incremented pointer.

The synthetic queue test substitutes command sizes for the four fixture
opcodes, observes material binds at `0x48A150` and captures scan calls
at `0x437F90`. It uses the actual generated sort and compares records,
the order table, pool, scratch, lighting, registers and draw events.
The 12,000 list cases divide evenly across collect-only, sorted and
shadow modes, including empty lists, repeated material, equal depths,
default list addresses, both command 10 paths and a nearly full queue.
Only the synthetic test forced the shadow queue loop. Ordinary shadow
rendering elsewhere can call `0x458500` without going through that loop.

## Replaying mission changes

Use two trace-enabled Linux builds and the same starting INI. The
[comparison driver](../tools/test_polygon_replay.py) makes private copies
of the six runtime files in temporary storage outside a checkout. It adds
the Story movies for the short Hor+ run. It clears lifted overrides,
sets the same controls, compares all logged frames and the end record,
then compares the complete profiles, state dumps and applicable Direct3D
logs and enhanced picture. Files in the temporary directory are removed
at the end. The following paths assume a reference build in a sibling
directory and the current build in `build-linux`.

```sh
python3 -B tools/test_polygon_replay.py ../camera/build-linux/hellbender \
  build-linux/hellbender --game game
python3 -B tools/test_polygon_replay.py ../camera/build-linux/hellbender \
  build-linux/hellbender --game game --mode software --campaign
```

The short tests use `IMSTUCK` at 20 seconds without movies (39 seconds
in software and 4:3 Direct3D) or at 31 seconds after skipping the intro
(50 seconds at 1280 × 720). The extra watched word at `0x62D5E4` helps
identify the [stack dependencies](#stack-writes-that-survive-a-call).
With the earlier lighting adapter the driver reported the first bad
data hash and watched value at frame 1,879 while pictures still matched.

`--campaign` skips every 28 seconds beginning at 20 seconds, without
movies, ending at 666 seconds. The driver requires at least 23 level
loads at `0x44BF80` and checks for command 37, a scan and a software span
or Direct3D submission at each mission index 0..22. Short tests check both
indices 0 and 1. Only complete profile intervals within a single mission
count toward these per-level checks. The index at
`0x611C18` selects a 40-byte entry at `0x6106C0` in the loader at
`0x481C34`. These runs exercise transitions and the start of each level.
They do not test finishing mission objectives.

The short runs matched the camera reference in every frame, including
the watched padding word. The profile showed both missions drawing in
each run. Removing the second mission's command 37 counts in a copy of
each profile caused the coverage check to reject all three copies.

| Mode | Frames | Scans | End data hash |
| --- | ---: | ---: | --- |
| Software | 2,015 | 610,402 | `876218cc51c898f5` |
| Direct3D 4:3 | 2,019 | 648,809 | `4360f3bfaac09e79` |
| Hor+ 1280 × 720 | 2,038 | 629,154 | `1ea2283127eb3344` |

### Sweeping the 23 mission starts

The polygon build at `5b15574` matched **100,905 frames** across the
three 666-second runs below. Each run had 23 loads and both command 37
and scan activity in all 23 missions. Every run matched its own reference
on frame time, picture hash, data hash, watched words, end record,
profile and dumps at frames 500, 5,000, 15,000 and 25,000. Both Direct3D
batch logs matched. Only the software driver included the extra padding
watch. The Direct3D sweeps used the other four watches.

| Mode | Frames | Command 37 | Scans | End data hash |
| --- | ---: | ---: | ---: | --- |
| Software | 33,617 | 6,070,185 | 9,264,134 | `2a1c19acf5e05fae` |
| Direct3D 4:3 | 33,644 | 6,935,100 | 9,859,212 | `6693cc2fefb1d652` |
| Hor+ 960 × 540 | 33,644 | 7,379,144 | 10,454,378 | `82807673c9bbef2e` |

The wide sweep used the camera reference with the local polygon probe,
the same `IMSTUCK` timings as `--campaign`, and `--wide --hires 960x540`.
The driver's default wide size is 1280 × 720. For the sweep,
15 enhanced pictures matched byte for byte at 11, 71, 127, 183, 239,
295, 351, 407, 463, 491, 519, 547, 575, 603 and 631 seconds.

### With Story movies

A separate Hor+ run at 1280 × 720 kept the Story files installed. It
used Enter at 3 seconds, Escape every two seconds from 6 through 18,
then `IMSTUCK` every 45 seconds from 31 through 1,156. Some requests
fell during movies. The 1,200-second run drew at indices 0..15 and
recorded 7,761,128 command 37 calls and 9,696,092 scans.

All 42,312 frame rows and the profile and batch logs matched. The four
common state dumps at frames 500, 5,000, 15,000 and 25,000 and all nine
enhanced pictures (25, 70, 205, 385, 565, 745, 925, 1,015 and 1,105
seconds) matched byte for byte. The reference requested an additional
dump at frame 45,000, which the game never reached. That request caused
an exit of 1 after logging the end to the console, before writing the
frame log footer. Compare the frame rows and the two console end records
separately for this run. Both reported 1,200.001 seconds and the final
data hash `d4e33b3864f5c678`. The candidate exited at the watchdog (4).

## Checks on 19 December 2026

The first command needs just a C11 compiler. The comparison scripts also
need Linux, GCC, GNU ld, pcrecomp and the generated C from setup. Set
`PCRECOMP` if the toolkit is outside `../pcrecomp`.

```sh
cc -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -fsanitize=undefined \
  -fno-sanitize-recover=all tools/test_polygon.c src/engine/renderer/polygon.c \
  src/engine/renderer/scan.c src/engine/math/projection.c -o /tmp/ohb-polygon
/tmp/ohb-polygon
sh tools/test_polygon_guest.sh
BITS=-m32 sh tools/test_polygon_guest.sh
```

The [synthetic comparison](../tools/test_polygon_guest.c) ran 12,000
deterministic cases per entry on each width. It observes registers, flags,
scratch buffers and selected globals. A substitute for `0x437F90` records
scan arguments during command tests. The separate scan tests execute
both branches, stopping at `0x403EF0` or `0x4A9581`. For each software
row they also compare the two edge records, their addresses and the four
registers saved by the dispatcher. Private stack temporaries generally
stay outside this test. Gameplay runs use the actual pixel routines.

The baseline was `1492067` with pcrecomp `f4a8386`, using the same
[mission 1 setup and inputs](projection.md#mission-1-verification-19-december-2026)
on traced Linux i386. These counts sum the two thread columns in `--profile`.

| Measurement | Software | Direct3D 4:3 | Direct3D Hor+ |
| --- | ---: | ---: | ---: |
| Gather or draw, each | 174,082 | 183,526 | 194,642 |
| Command 37 | 117,271 | 127,179 | 138,421 |
| Texture adjustment | 170,118 | 180,986 | 192,078 |
| Depth comparisons | 0 | 527,661 | 529,745 |
| Frames | 512 | 740 | 740 |
| End data hash (32-bit host of that day) | `a877c11b02f024d1` | `763acfa0a81253f3` | `1714e1877f5b8cdd` |

All frame logs, profiles, frame-300 data dumps and both Direct3D batch
logs matched the baseline. The same binary with `OHB_LIFTED=1` also matched
software and 4:3. In Hor+ keep the camera and wide hooks active. For the
14 polygon entries alone, the reference selection is

```sh
export OHB_LIFTED=0040EE30,0040EF80,0040F0D0,0040F220,0040F370,0040F460,0040F560,0040F650,0040F750,0040F7B0,0040F8E0,004580F0,0048A310,004597D0
```

That selection and the default build matched at 1280 × 720, including the
enhanced picture at 24 seconds. In a diagnostic relink with GNU ld
`--wrap=sub_XXXXXXXX_lifted` for these entries, the counters saw 1,513,401
calls into their generated bodies with the selection above, zero with it
unset. The enhanced picture's SHA-256 was
`43abbec7c536e33d187e93777f6503e7a48a7f127d3f2344c778b7633b3df210`.
The standalone C also passed MSVC x64 with /W4 /WX. The Windows x86
host built and bound 455 native and 52 shimmed imports with zero unresolved
in a dry run. Only Linux gameplay is covered here. The
[Windows flight](replacements.md#on-windows) came on 21 December.

### Scan extension

The complete guest suite covers 23 addresses in 24 groups, with separate
software and Direct3D groups for `0x437F90`. Each width runs 288,000
comparisons plus the separate Hor+ call-frame test. This includes
negative scan rows and the registers seen at the span dispatcher.

For the full set of 23, the 25-second mission tests used a diagnostic
relink with counters on the generated bodies. The control used
`OHB_LIFTED=1` for software and 4:3. In Hor+ it used the 22-address
list below the [probe instructions](#compare-to-an-actual-scan-call),
leaving the coordinated `0x437F90` hook active. Each of the 23 counters
fired in at least one control. With no overrides, **all 23 counters
stayed at zero** in all three runs. Oversize polygons can still fall
back outside these inputs.

| Mode | Distinct generated bodies in control | Calls in control | Calls by default |
| --- | ---: | ---: | ---: |
| Software | 18 | 1,788,936 | 0 |
| Direct3D 4:3 | 21 | 1,937,140 | 0 |
| Hor+ 1280 × 720 | 20 | 1,838,541 | 0 |

Both selections matched the 512/740/740-frame camera runs above,
including profiles, state dumps, batch logs and the enhanced Hor+ picture.

The five short mission and demo checks below compare **6,841,487 vertices** across
2,452,627 calls. The five runs include 3,907,092 signed Direct3D screen
positions and 20,606,649 software spans. These are observations at call
boundaries. [Separate span tests](spans.md) check the indexed pixels
for command 37. The game still manages textures and other drawers.

### Queue extension

With the five queue, lighting and corner entries included, the synthetic
test covered 19 × 12,000 cases on each of Linux x86 and x86-64. The short
mission comparisons above stayed identical. Appending
`,00457AE0,00458140,00458280,00458500,0048A6A0` to the reference
selection gave 1,670,834 generated body entries at 16:9 versus zero by
default. The independently selected references kept Hor+ enabled.

The longer test uses the same host and INI with the built-in demo.
Run once in software and again with
`--direct3d --wide --hires 1280x800 --d3d-log demo.d3d`, choosing
distinct output names for each run. The replay watchdog exits with 4.

```sh
build-linux/hellbender --run --headless --mute --start demo --replay \
  --watchdog 180 --frame-log demo.frames --profile demo.profile \
  --state-dump 1337 demo.bin
```

| Check | Software | 1280 × 800 |
| --- | ---: | ---: |
| Frames | 4,942 | 4,950 |
| Command 37 | 934,165 | 1,135,591 |
| End data hash | `b3137208d2dfd305` | `dbd22b425c224dfd` |

The frame logs, profiles, frame-1337 dumps and Direct3D batch log matched
the camera baseline. The Direct3D reference included temporary queue
counters. They saw 7,660 records after command 10 and 806,742 without it.
All 814,402 went to the ordinary loop. The same +8 perturbation as above
changed 4,929 data hashes while all picture hashes, the call profile and
the batch log still matched. At frame 1337, the 89 changed dwords were
again confined to +8. No game files, diagnostic builds or captures belong
in this repository.

## Standalone geometry

`ohb_prepare_textured` in [polygon.h](../src/engine/renderer/polygon.h)
takes an ordinary vertex pool, index array, plane, camera and texture
mapping. It returns the drawable count, zero for a discarded polygon or
a negative error for bad indices or insufficient space. Zero-initialize
the caller's workspace before its first use. The output is the bottom
pass array, even on the direct-copy path. Intersections still need
projection. The library has no dependency on guest addresses, register
macros, SDL, generated C or game data.

The [standalone build](../README.md#build-just-the-geometry-library)
passed CTest in isolated source trees containing just CMakeLists.txt,
`src/engine` and the three test sources. Tested GCC and Clang on Linux
x86-64 and MSVC x64 on Windows. The synthetic command 37 comparison also
feeds all 11,000 nonnegative-count cases per width to this API with the
actual index arrays. The input tests cover invalid indices and overflow.

### Compare to an actual scan call

The optional [Linux probe](../tools/test_polygon_live.c) observes the
inputs to `0x4597D0` and copies the output at entry to `0x437F90` before
it changes. It packs the referenced vertices in index order, along with
each output slot's earlier Y word. No guest pointers cross the pipe. The
other process independently determines visibility, clip order, crossings
and texture adjustments. It compares all 36 bytes of every submitted
vertex and checks that discarded faces produce no scan call. Direct3D
also compares the signed X and Y values at `0x4261F0`. For software, each
call to `0x4A9581` supplies the row and two complete edges for comparison.
The probe rejects a command with more than 1,024 rows.

Build the 64-bit checker as in the README. After game setup, use Bash from
the project root with a separate probe build. Here `PCRECOMP` points
to the same toolkit as the game. The probe stays disabled until the pipe
is requested. Keep it local and leave the ordinary build option off.

```bash
BUILD_DIR=../ohb-probe CMAKE_ARGS="-DHELLBENDER_TEST_POLYGONS=ON -DHELLBENDER_TRACE=ON" \
  sh build-linux.sh
K=()
for t in 6 8 10 12 14 16 18; do K+=(--key "0x1B@$t"); done
refs=0040EE30,0040EF80,0040F0D0,0040F220,0040F370,0040F460,0040F560,0040F650,0040F750,0040F7B0,0040F8E0,004580F0,0048A310,004597D0,00457AE0,00458140,00458280,00458500,0048A6A0
refs=$refs,004261F0,00437B20,00437E10
# For software or 4:3 only. Hor+ requires its coordinated scan hook.
refs=$refs,00437F90
OHB_LIFTED="$refs" OHB_TEST_POLYGON_PIPE=1 ../ohb-probe/hellbender \
  --run --headless --mute --replay --watchdog 25 --start new \
  --key 0x0D@3 "${K[@]}" --profile ../ohb-probe/calls.log 3>&1 1>&2 |
  ../ohb-geometry/test_polygon_live
status=("${PIPESTATUS[@]}")
test "${status[0]}" = 4 && test "${status[1]}" = 0
awk '$1=="004597D0" { n += $2+$3 } END { print n }' ../ohb-probe/calls.log
```

The two exit codes are the requested watchdog and a successful check.
Compare the printed command count with the profile total. The following
runs matched the full profile count and had zero differing vertices.

| Input | Command 37 calls | Draws | Vertices | Pending projection | Software spans |
| --- | ---: | ---: | ---: | ---: | ---: |
| Mission 1 software | 117,271 | 96,886 | 325,277 | 49,698 | 2,525,952 |
| Demo software | 934,165 | 679,678 | 2,609,118 | 392,521 | 18,080,697 |
| Mission 1 Direct3D 4:3 | 127,179 | 102,475 | 346,948 | 60,621 | |
| Mission 1 Hor+ 1280 × 720 | 138,421 | 113,685 | 381,810 | 59,101 | |
| Demo Hor+ 1280 × 800 | 1,135,591 | 823,361 | 3,178,334 | 481,490 | |

The software comparisons forced the generated polygon bodies. Direct3D
used the earlier camera build at `1492067` with the probe linked in,
including its existing Hor+ hook. The checker is not a game host: the
game's supplies the transformed pool, texture state and viewport data, and
draws the frame. That was the 32-bit host. The 64-bit one of 21 December gives
the checker the same counts in the first row, with no difference either. The
three short runs and both demos
also matched the baseline frame logs, profiles and state dumps. Both
widescreen reference pictures matched (24 seconds in the mission,
21 seconds in the demo).

### Live checks across the missions

The 64-bit checker also matched **52,869,750 vertices** from the three
mission sweeps. All command counts matched the corresponding game
profiles. Software compared both edges of every command 37 span.
Direct3D compared the final signed screen positions of all submitted
vertices. A vertex awaiting projection is included in the vertex total.

| Mode | Command 37 calls | Draws | Vertices | Pending projection | Software spans |
| --- | ---: | ---: | ---: | ---: | ---: |
| Software | 6,070,185 | 4,656,599 | 15,400,928 | 2,145,179 | 130,068,359 |
| Direct3D 4:3 | 6,935,100 | 5,353,581 | 18,047,572 | 2,558,644 | |
| Hor+ 960 × 540 | 7,379,144 | 5,780,112 | 19,421,250 | 2,475,635 | |

Software and 4:3 forced the generated polygon entries. Hor+ used the
camera reference with its original coordinated scan hook. The separate
software probe ran to 800 seconds, past the last presented picture
at 649.062 seconds. It produced the same 33,617 frames. Its later end
hash was `379cf660f4b2d81e`. The software and 4:3 short checks were also
repeated with GCC AddressSanitizer and UndefinedBehaviorSanitizer on the
standalone 64-bit checker. Both passed.
