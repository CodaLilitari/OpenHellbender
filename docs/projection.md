# Camera and vertex projection

[projection.c](../src/engine/math/projection.c) builds a camera matrix,
transforms points, classifies vertices against the view volume and projects
them to the screen. Its [public types](../src/engine/math/projection.h) use
fixed-width integers. A standalone test needs only a C compiler.

The [adapters](../src/replace/projection_guest.h) supply coordinates,
viewport, angle samples and zoom from the 32-bit game. They also preserve
the guest calling convention, vertex layout and Hor+ screen-X bias. The full
game still depends on the generated code, the mapped executable and the
game's lookup tables. Entry into the middle of the original matrix builder
still uses its lifted body.

## Running the tests

From the repository root, with no game installed, run the following for
the pure module. Add `-m32` on a multilib host for the 32-bit version.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined \
  -fno-sanitize-recover=all tools/test_projection.c src/engine/math/projection.c \
  -o /tmp/ohb-projection
/tmp/ohb-projection
```

On Linux after setup, the [adapter comparison](../tools/test_projection_guest.c)
links the five generated references from the local lift. It uses synthetic
memory and does not launch the game. Set `PCRECOMP` if the toolkit is
outside `../pcrecomp`.

```sh
sh tools/test_projection_guest.sh
BITS=-m32 sh tools/test_projection_guest.sh
```

Each run exercises 20,000 deterministic cases per entry. The comparison
checks all eight integer registers, flags, vertex and point storage, the
matrix including its gap, the display mode value and the stack word below.
The main Hor+ view adds the expected screen-X bias to visible model and
terrain vertices. Weapon and shadow views, and the separate line path,
must retain unbiased coordinates.

## Arithmetic and layout

- `0x429F00` interpolates a pair of adjacent sine and cosine samples for
  each 16-bit angle. The high byte selects an index and the low byte gives
  the fraction. At indices 0, 64, 128, 192 and 256 the two tables at
  `0x66F320` and `0x66F730` give the cardinal values in 16.16.
- The matrix occupies `0x5B3678..0x5B369C` with a gap at `0x5B367C`.
  The X row takes an aspect correction before X and Y are divided by
  `[0x512550]`. At width 320 the aspect code at `0x42A317` divides using
  fractional extents and applies a 4/3 correction, halved for 400 lines.
  Other widths drop the low 16 bits first and 640 × 240 doubles the
  vertical factor. `[0x66F1F8]` is a separate display-mode value.
- `0x42A510` and `0x42A690` subtract the model-relative camera at
  `0x5B37D8`. Every signed product drops 16 low bits before the row
  is summed. The final left shift uses the low five bits at `0x5125E8`.
  Division in the projection step truncates towards zero. For a zero
  divisor the implementation follows pcrecomp's result.
- `0x42A8C0` and `0x42A690` preserve screen Y for a rejected vertex.
  A depth of zero or less gives `0x80000010`. The four side tests accept
  equality. `0x42A9A0` projects already clipped line endpoints directly.
  The widescreen path of `0x437F90` also uses the shared projection for
  newly clipped vertices. See [polygon clipping and scanning](polygons.md)
  for the subsequent software and Direct3D work.

### Why the vertex adapter writes one stack word

The first implementation matched every picture and Direct3D batch but
diverged in game data at frame 287. At frame 300, 262 dwords differed,
starting at `0x650518` with a stride of 32 bytes. This was the third word
of every record in the polygon queue.

The caller at `0x456520` passes two arguments to `0x42A690` and later one
to `0x458280`. The Y offset stored at `0x42A6E5` is 12 bytes below the
transform's entry ESP. The later call can reuse that location as
`[ebp-12]` before seeing a command 10. It reads it at `0x458352` and
copies it into the queue at `0x458367`. Restoring just this write brought
both Direct3D traces back into agreement. Removing it in a temporary test
copy failed the first synthetic transform case. Keep this compatibility
detail in the adapter for game-data parity. The [queue experiment](polygons.md#the-queues-third-word)
separates that dependency from the ordinary draw path.

## Mission 1 verification, 19 December 2026

Baseline `68daeea`, pcrecomp `f4a8386`, Linux i386 traced build, retail CD
executable from the [README](../README.md), all 32 Story movies, and the
same starting `system/HELLBEND.INI`. The [25-second software script](traces.md#recording-one)
used `--profile` and `--state-dump 300`. For the other two runs add
`--direct3d --key 0x58@20:3000 --d3d-log FILE`. For Hor+ also add
`--wide --hires 1280x720 --hires-shot 24 FILE`. Use separate files on
each run and expect watchdog exit 4.

| Entry | Software calls | Direct3D 4:3 calls | Hor+ calls |
|---|---:|---:|---:|
| `0x42A9A0` line projection | 29,808 | 24,866 | 26,414 |
| `0x42A8C0` terrain projection | 79,904 | 72,092 | 72,092 |
| `0x42A690` vertex transform | 562,028 | 702,381 | 703,229 |
| `0x42A510` point transform | 3,633 | 3,338 | 3,338 |
| `0x429F00` camera matrix | 1,614 | 1,614 | 1,614 |
| Frames | 512 | 740 | 740 |
| Final game-data hash (32-bit host of that day) | `a877c11b02f024d1` | `763acfa0a81253f3` | `1714e1877f5b8cdd` |

All three frame logs matched the saved references byte for byte. Software
and 4:3 also matched the same executable running with `OHB_LIFTED=1` in
frame logs, profiles and frame-300 dumps. Hor+ was checked against the
previous complete wide implementation because the coordinated hooks
must stay active. The frame-300 dump matched there too. Both Direct3D
batch logs matched their references. The enhanced 24-second picture's
SHA-256 was `43abbec7c536e33d187e93777f6503e7a48a7f127d3f2344c778b7633b3df210`.

These are comparisons to the recompilation for one script. The pure math
also passed under 64-bit MSVC. The Windows x86 host built and bound all
imports in a headless dry run. Gameplay comparisons were on Linux. The
[Windows flight](replacements.md#on-windows) came on 21 December.
