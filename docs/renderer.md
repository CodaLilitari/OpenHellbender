# The renderer

A survey of how Hellbender draws a frame, as the ground for Phase 3 (higher
resolutions, HD textures, the graphics card). Addresses are in the retail
`HELLBEND.EXE`; the [symbol map](../symbols/hellbender_retail.csv) names
them. Each claim says where it comes from:

- **read**: read in the lifted code (`tools/callgraph.py`, the instructions
  in `src/recomp/gen`'s comments);
- **profile**: a `--profile` run ([profile-mission1.md](profile-mission1.md));
- **trace**: a `--calltrace` or `--poison` run ([usage](usage.md#tracing));
- **knockout**: a run in which one function was made to return at once, and
  what went missing from the picture (below, How this was found);
- **log**: the Linux host's own log lines.

Rates are from a traced build on a two-core cloud machine, in mission 1.

## In one picture

The game has two renderers. The software one is on by default. A Direct3D
one (DirectX 2 and 3, execute buffers) is there too, switched on by
`[Graphics] useDirect3D` when a 3D device is found
([below](#the-direct3d-renderer)); since worklist item 8 it runs on Linux
with `--direct3d` ([direct3d.md](direct3d.md)).

In software, each frame draws the 3D world and then the cockpit and
instruments into one 8-bit picture, `gamePIXX` by `gamePIXY` (320 by 400 by
default), and stretches that picture onto the window.

```
frame 0x4811E0
 ├─ the 3D world 0x41AB70
 │   ├─ the sky 0x458CC0
 │   ├─ the terrain 0x413D80, the terrain and objects 0x419FA0
 │   │   └─ display lists 0x459A10 → polygon opcodes → 0x40F7B0 → 0x437F90 → 0x4A9581 → span routines
 │   └─ ...
 ├─ the shadow (likely) 0x48B3C0
 ├─ the cockpit 0x420A60, the radar 0x474B30, ...
 └─ (then, outside the frame function) the blit 0x438620 → StretchBlt to the window
```

## The frame

`0x4811E0` is the frame. In flight it runs in lockstep with the blit
(`0x438620`), the 3D world (`0x41AB70`) and the radar (`0x474B30`): 90 to
125 times in each second of mission 1's flight here (profile). `0x43BA10`, which runs
about 11 times a second, is not the frame (profile). No call to `0x4811E0`
from the lifted code ran in flight, so it is reached through a pointer
(profile, read).

It calls these, in this order (read); what each draws comes from knockouts
in mission 1's flight:

| Address | Draws | From |
|---|---|---|
| `0x472CD0`, `0x465790`, `0x4657D0` | nothing visible in this scene | knockout |
| `0x48B3C0` | a dark shape on the ground under the ship, likely its shadow (`[Graphics] airShadowFlag`) | knockout |
| `0x41AB70` | the whole 3D world: knocked out, the view keeps the last picture's leftovers | knockout |
| `0x49C9B0`, `0x49CE80`, `0x47B700`, `0x451210`, `0x4737F0` (a jump to `0x472E00`) | nothing visible in this scene | knockout |
| `0x420A60` | the cockpit: knocked out, the panels are black | knockout |
| `0x474B30` | the radar's contents | knockout |
| `0x44EE00`, `0x480D00` | nothing visible in this scene | knockout |

Twelve more small calls in it were not tried.

Inside the 3D world (read: `0x41AB70` calls `0x419610`, `0x451180`,
`0x413D80` and `0x419FA0`):

| Address | Draws | From |
|---|---|---|
| `0x458CC0` | the sky; it picks span routine `0x4A3F44` | knockout, read |
| `0x413D80` | the terrain: it transforms vertices (`0x4564B0`, `0x42A690`), and without it the rock walls go | knockout, read |
| `0x419FA0` | the terrain and the objects: without it only the sky and the rain are left | knockout |

A flight frame is about 25,000 entries into lifted functions, 4,700 of them
spans (trace, one frame of mission 1).

After `0x4811E0` returns, the same frame (trace order) reaches the blit,
`0x438620`, then the clock (`0x46F160`, which reads `timeGetTime`) and the
game's update.

## Display lists

The world's models are lists of commands. `0x459A10` runs one (read):

```c
while (*p >= 1 && *p <= 38)            /* the command's number */
    p = commands[*p](p);               /* the table at 0x50C448; each returns the next command */
```

`0x456BA0`, `0x457870` and `0x4578B0` dispatch through the same table
(read). Of the 39 slots (0 to 38; 0 and 19 share a handler), mission 1's
flight runs these (profile):

| No. | Handler | A second | What it does |
|---:|---|---:|---|
| 1 | `0x4564B0` | 122,000 | sets the model's origin from three dwords and the camera relative to it (`[0x5B37D8]`..), in 26-bit wrapping coordinates; the command is 16 bytes (read) |
| 13 | `0x48A150` | 16,400 | calls `0x4261B0` (the Direct3D switch, below) and `0x489D80` (read) |
| 37 | `0x4597D0` | 27,200 | a textured polygon (below) |
| 5 | `0x456810` | 1,100 | a polygon with span routine `0x4A76AC` (read) |
| 2, 20 | `0x456520`, `0x457E10` | 227 | |
| 33 | `0x459200` | 10 | a polygon with span routine `0x4A5E14` (read) |

**Polygon commands** (read; 17 of them pick one of the span routines):

- 37 (`0x4597D0`): `+4` the number of vertices, n; `+8` to `+0x14` the
  polygon's plane; from `+0x18`, n vertex numbers; the next command follows
  them. The polygon is skipped when the camera is behind its plane (64-bit
  products with `[0x5B37D8]`..).
  It sets the span routine (`[0x59D10C]` = `0x4A7C18`) and two of its
  parameters (`[0x667100]` = 13, `[0x6670FC]` = 5), then calls `0x40F7B0`,
  `0x48A310` and `0x40F8E0`.
- The others set different span routines and parameters around the same
  three calls; numbers 24, 25 and 34 choose among several.

**What the models' files have** (read; `src/engine/data/model.c` reads the same, and `tools/test_models.c`
tries it):

- 20: what all numbers are to be divided by. 2: vertices, the number of the first and how many.
- 13: a texture, by its file's name. 29 (`0x458FD0`): several, how many at `+8`, for `+0x10` seconds each, 32
  bytes for each from `+0x1C`: its file, and a sound for when it comes on.
- 4 (`0x4567C0`): where some vertices are in the texture; 31 (`0x4591C0`): their colours in the palette.
- 24: a face in the light, with each corner's place in the texture. 15 (`0x457BB0`): one that light does nothing to, by the
  vertices' places; where its texture has colour 0 nothing is drawn. The shots are those, and what one
  picks up. 6: one with the vertices' colours, a laser. 25: one with a ramp of colours for the light, 10 says which.
- 12 (`0x4578B0`): a plane, and where the list goes on for what is in front of it (`+0x14`) and behind it (`+0x18`); it draws the
  farther one first. 18 (`0x457E00`): on from so many bytes further. 32: a model that changes into others.

## Vertices and polygons

- **The vertex pool**: 36-byte vertices from `0x59D360`; `+0x18` holds clip
  flags, bit 31 set when the vertex is off screen (read).
- **`0x42A690` transforms a vertex** using the model-relative camera at
  `[0x5B37D8]` and the matrix at `[0x5B3678]`. The model origin handler
  derives that camera from `[0x5B37CC]`. Each product shifts by 16 before
  addition. The [portable implementation](projection.md) also reproduces
  the final variable shift, projection, clip flags and a stack value that
  later appears in the polygon queue.
- **`0x40F7B0(count, numbers)` gathers a polygon**: it drops it when every
  vertex is off the same edge, copies the vertices to `0x770360` (count at
  `[0x76F148]`) when none is off screen, else clips them through `0x76F150`
  (count at `[0x76F144]`) (read).
- **`0x48A310`** divides the texture coordinates at `+0xC` and `+0x10`
  by 16, 8, 4 or 2 for sizes 16, 32, 64 or 128, then adds `[0x5B37E8]`
  and `[0x5B3A0C]`. The [polygon notes](polygons.md) trace these fields
  to `0x40426B` and `0x40426E` and describe the four clipping passes.

## Scan conversion and spans

- **`0x40F8E0`** calls **`0x437F90`** with the gathered polygon when it has
  at least three vertices (read).
- **`0x437F90`** projects new vertices. Direct3D passes them to `0x4261F0`.
  In software the [scan converter](polygons.md#scan-conversion) calls
  `0x4A9581(row, edge A, edge B)` in polygon order. A flight profile saw
  23,000 polygons and 530,000 spans a second. The span routines look up
  the row in the picture's table at `0x5F1D70` (read).
- **`0x4A9581`** saves `eax` to `edx` in globals, loads its three arguments
  into `ebx`, `esi` and `edi`, and calls the routine at `[0x59D10C]` (read).
- **Span routines**: 22 of them, `0x4A01E9` to `0x4A94AF`, assembly-style
  code with register arguments. In one run into mission 1's flight, 86% of
  the spans went through `0x4A7C18` (polygon command 37), then `0x4A76AC`
  (command 5), `0x4A6360`, `0x4A3F44` (the sky) and `0x4A5E14` (command 33)
  (trace, the routine entered after each `0x4A9581`).
- **[`0x4A7C18`](spans.md)** orders the edges by unsigned 16.16 X.
  It interpolates light, U, V, depth and a second color attribute.
  The reciprocal at `0x603070 + 4 * (width + 1)` gives the block steps.
  It divides U and V by depth at each 16-pixel boundary. A tail uses
  the actual right edge and the reciprocal of the remaining pixel count.
  The portable C implementation also handles the solid fill at `0x4A8604`.

## The picture, the palette and the blit

- **The picture** is an 8-bit DIB section (`CreateDIBSection` in `0x43F2D0`
  and `0x46FAF0`). Settings reader `0x42CC10` initializes `[0x512604]`
  and `[0x512608]` from `[Graphics] gamePIXX` and `gamePIXY`. It also
  stores `preferredDisplay` at `0x50D774` (`0x42CF53..0x42CF67`). The
  call at `0x46FE4C` passes that setting to `0x43A7D0`, which overwrites
  the dimensions for presets 0, 1 and 2. The [software flight tests](spans.md#changing-the-software-drawing-size)
  traced the active width and height at `0x512640` and `0x512644` to
  confirm 320 × 200, 320 × 400 and 640 × 480 respectively.
- **The palette**: `SetDIBColorTable` in `0x43ED90` and `0x46F400`,
  `CreatePalette` in `0x43E680` (read).
- **The blit**: `0x438620` puts the picture on the window with `StretchBlt`
  (or `BitBlt`) and `RealizePalette` (read): from 320 by 400 to the 640 by
  480 window in flight (log: `[blit] StretchBlt ... 640x480 from 320x400`).
- **Other sizes**: with `gamePIXX=640`, `gamePIXY=480` in the settings, the
  game still drew 320 by 400 (log): the preset of `preferredDisplay` overwrites
  them. (`0x42DE90` names the same keys because it writes the settings.) With
  1280 by 960 it faulted while starting, in `0x4AE9F0` after `0x430920`
  (trace), which needs a closer look before the software renderer can draw bigger
  pictures.

## Textures and data

- The data is in two of Terminal Reality's POD archives (a file count, an
  80-byte comment, then a name, size and offset for each file):
  `GAME.POD`, 4,341 files, and `STARTUP.POD`, 1,206.
- **Textures** are raw 8-bit images of 4,096 bytes (64 by 64): 3,317 files in
  `GAME.POD` and 445 in `STARTUP.POD`. **Palettes** are 768-byte `.ACT` files,
  256 RGB colours. Each level lists its ground's textures in a `.TEX` text file
  (a count, then names: `FLOAT.TEX` lists 274). [textures.md](textures.md#the-files)
  has the rest: which palette, which are see-through, and the levels' heights
  (`DATA\*.RAW`, 128 by 128).
- `STARTUP.POD` holds whole pictures: 64,000 bytes (320 by 200), 128,000
  (320 by 400) and 307,200 (640 by 480).
- Each level has its own set of files besides (`.CL0`..`.CL2`, `.CLR`,
  `.RA0`..`.RA5`, `.DEF`, `.NAV`, `.FOG`, `.LVL` ...), and `GAME.POD` holds
  238 `.BIN` files, likely the models.

So a [texture pack](textures.md) goes by file names: every texture has one.

## The Direct3D renderer

- **Switching it on**: `[Graphics] useDirect3D` is read into `[0x500224]`
  (read). The video setup, `0x402160`, then looks for a DirectDraw device with
  3D hardware: `DirectDrawEnumerateA` with callback `0x4029A0`, which tries
  each secondary device, and `0x402680`, which creates the device and checks
  `DDCAPS_3D` in `IDirectDraw::GetCaps`; failing those it checks the primary
  display. Without one, it turns `useDirect3D` off and draws in software
  (read). That is what happened here before item 8: with `useDirect3D=1` the
  Linux build blitted with `StretchBlt` and made no Direct3D call (log). With
  `--direct3d` the runtime reports a 3D device, and the game draws with it in
  its own full screen at 640 × 480 ([direct3d.md](direct3d.md#when-it-is-used)).
- **Its setup**, `0x402C90`: `QueryInterface` for `IDirect3D`
  (`{3BBA0080-2421-11CF-A31A-00AA00B93356}`, DirectX 2 and 3) on the
  DirectDraw object at `[0x500230]` into `[0x500278]`, then `EnumDevices`
  with callback `0x402E40`. It needs some features (disabling triangle
  culling, vertex fog, flat shading, and more) and names the missing ones in
  a message box (read).
- **Execute buffers**: its messages include "Cannot lock execute buffer"
  (`0x500330`, used by `0x402B50`) and "Bad execute".
- **Its code** is mostly at `0x402160`..`0x404xxx`. The drawing code reaches
  it through small switches at `0x4261B0`..`0x426260`, each calling into it
  when `useDirect3D` is set (`0x4038B0`, `0x403D20`, `0x404380`, `0x404440`
  ...) and doing nothing otherwise (read).
- **Its settings**: `maxD3DTextures=240`, `filterFlag`, `blendFlag`,
  `antialiasFlag`, `ditherFlag`, `useMMXFlag`.
- **The runtime**: pcrecomp's Linux layer has Direct3D as DirectX 6 has it
  (`IDirect3D3`, drawn by Vulkan, Metal or software back ends). DirectX 2
  and 3's execute buffers came in item 8, on the CodaLilitari fork's
  `win32hle-d3d-dx3` branch, for a host that asks (`hle_d3d_dx3`).

## What this means for Phase 3

There are two roads onto the graphics card:

1. **Our own GPU drawing of the software renderer's polygons**, at the
   polygon commands or at `0x40F8E0`/`0x437F90`. Full control of the look,
   classic or enhanced, but every polygon command and its span routine (22)
   has to be matched, and the cockpit and instruments, drawn in 2D into the
   picture, composed over it.
2. **The game's own Direct3D renderer**, answered in the runtime: DirectX 2
   and 3's `IDirect3D`, devices, execute buffers, textures, drawn with SDL3's
   GPU API. The game already drives a 3D card itself (textures, filtering,
   blending, fog); the resolution is the drawing surface's, so it can be any;
   textures can be swapped for HD ones as the game uploads them; and the seam
   is a documented API, easy to record and compare.

The second road looked shorter, if the Direct3D renderer draws what the
software one does. It does: item 8 runs it on the runtime, and mission 1
shows the software renderer's scene, at 640 × 480. It is the road taken.
What it does with the cockpit, the instruments and the text matters for it:
the CPU draws them into the back buffer between the batches
([direct3d.md](direct3d.md#what-a-run-shows)), so a higher resolution has to
lay them over the batches it draws.

## How this was found

- `tools/callgraph.py` reads the lifted C: calls, jumps into other
  functions, imports (named from the exe's import table), calls through
  pointers, with `--profile` rates.
- The profile and call trace are described in [usage](usage.md#tracing).
- **Knockouts**: a temporary change to the generated C, not committed, made
  chosen functions return at once on entry (`eax = 0`, a plain `ret`, all of
  them `cdecl`), picked at run time from an environment variable. Each was
  knocked out alone in a scripted run into mission 1, and the flight
  screenshot compared with one from a run with none. The rain and the
  crosshair differ from run to run; the rest is the knockout's.
- Data files: the POD directories listed with a small script; nothing from
  them is in this repository.
