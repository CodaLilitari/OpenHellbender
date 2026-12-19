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
`0x437F90` for three or more vertices. Scan conversion, software spans and
Direct3D execution remain separate work.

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

## Checks on 19 December 2026

The first command needs just a C11 compiler. The comparison scripts also
need Linux, GCC, GNU ld, pcrecomp and the generated C from setup. Set
`PCRECOMP` if the toolkit is outside `../pcrecomp`.

```sh
cc -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -fsanitize=undefined \
  -fno-sanitize-recover=all tools/test_polygon.c src/engine/renderer/polygon.c \
  -o /tmp/ohb-polygon
/tmp/ohb-polygon
sh tools/test_polygon_guest.sh
BITS=-m32 sh tools/test_polygon_guest.sh
```

The [synthetic comparison](../tools/test_polygon_guest.c) ran 12,000
deterministic cases per entry on each width. It observes registers, flags,
scratch buffers and selected globals. A substitute for `0x437F90` records
the scan arguments and span state. Private stack temporaries and actual
rasterization are outside this test. Gameplay runs exercise the real scan path.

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
| End data hash | `a877c11b02f024d1` | `763acfa0a81253f3` | `1714e1877f5b8cdd` |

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
in a dry run. Only Linux gameplay is covered here.
