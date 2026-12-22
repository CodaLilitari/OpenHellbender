# The Direct3D renderer

Hellbender's second renderer, for the 3D cards of 1996: Direct3D as DirectX
2 and 3 had it, with execute buffers. This is a map of it from reading the
lifted code (worklist item 4 in the [handoff](handoff.md)), and from running
it (item 8): pcrecomp's Linux layer answers DirectX 2 and 3 on the
CodaLilitari fork's `win32hle-d3d-dx3` branch, and `--direct3d` turns this
renderer on ([usage](usage.md#direct3d)). Addresses are in the retail
`HELLBEND.EXE`. DirectX names (methods by vtable slot, structure fields by
offset, flags by value) are as the DirectX 3 headers define them.

## In one paragraph

The game does its own transforming and lighting, and hands Direct3D screen
space triangles: each execute buffer copies pre-lit, pre-transformed
vertices (`D3DOP_PROCESSVERTICES` with `D3DPROCESSVERTICES_COPY`), sets a few
render states (the texture, fog, shading) and draws triangle lists. Textures
are 16-bit surfaces, with one bit of alpha when the card offers it, loaded
into the card through `IDirect3DTexture::Load`, up to `maxD3DTextures` (240)
of them. That is a small, regular slice of the API, close to what a modern
GPU wants: the seam for Phase 3.

## When it is used

- `[Graphics] useDirect3D` (read into `[0x500224]` by `0x42CC10`) asks for it.
- `0x402160` (video setup) then looks for a DirectDraw device with 3D
  hardware: `DirectDrawEnumerateA` with callback `0x4029A0`, which tries
  every device that has a GUID (the secondary ones, as the 3D-only cards of
  the time were) with `0x402680`; `0x402680` creates the device and checks
  `DDCAPS_3D` (bit 0 of `dwCaps`) in the driver's `IDirectDraw::GetCaps`.
  When no secondary device has it, the primary display is checked the same
  way. Without one, `useDirect3D` is turned off and the software renderer
  draws.
- With a 3D device, `DirectDrawCreate` on it, then `0x402C90`:
  `QueryInterface(IID_IDirect3D)` and `EnumDevices`. When the device lacks a
  needed feature, the game says so (below) and draws in software.
- `0x402720` then lets every object go: that check is all `0x402160` does
  with them. They are made again when the game takes its own full screen.
- **Only in the game's own full screen, at 640 × 480.** `0x43A900` sets the
  view mode (0 and 1 a window, 2 the game's full screen), and only mode 2
  calls `0x4022B0`: `SetCooperativeLevel`, `SetDisplayMode(640, 480, 16)`, the
  primary's flipping chain (640 × 480, 16 bits), its back buffer; then
  `0x402F80` makes the device on the back buffer. Mode 2 needs DirectDraw
  (`[0x50D764]`, `0x402160`'s answer) and the 640 × 480 picture (`[0x50D76C]`,
  set by `0x43A7D0` when `[Graphics] preferredDisplay` is 2; 0 is 320 × 200
  and 1, the default, 320 × 400). The game takes it by itself when a mission
  starts if `[Graphics] autoFullScreen` is 1 (`0x46FE51`), or from View → Full
  Screen. In a window the game draws in software whatever `useDirect3D` says.
- The drawing code reaches the module through switches at `0x4261B0` ..
  `0x426260`: each calls into it when `useDirect3D` is set and returns 0
  otherwise (what each one is: [below](#the-switches)).

## The objects

| Kept at | Interface | Made by | Methods the game calls |
|---|---|---|---|
| `[0x500230]` | `IDirectDraw` | `DirectDrawCreate`, in `0x402160` | `QueryInterface` (for `IDirect3D`), `CreateSurface`, `CreatePalette`, `SetCooperativeLevel`, `SetDisplayMode`, `RestoreDisplayMode`, `GetCaps` (in `0x402680`), `Release` |
| `[0x500234]` | `IDirectDrawSurface`: the primary, a flipping chain | `0x4022B0` | `GetAttachedSurface`, `Flip`, `Blt`, `SetPalette`, `Release` |
| `[0x500238]` | `IDirectDrawSurface`: the back buffer | `GetAttachedSurface`, in `0x4022B0` | `QueryInterface` (for the device), `Blt` |
| `[0x500278]` | `IDirect3D` | `QueryInterface(IID_IDirect3D)`, in `0x402C90` | `EnumDevices`, `CreateViewport`, `Release` |
| `[0x50027C]` | `IDirect3DDevice` | the back buffer's `QueryInterface` with the chosen device's GUID (kept at `0x51E530`), in `0x402F80` | `EnumTextureFormats`, `AddViewport`, `CreateExecuteBuffer`, `BeginScene`, `Execute`, `EndScene`, `Release` |
| `[0x500280]` | `IDirect3DViewport` | `IDirect3D::CreateViewport`, in `0x402F80` | `SetViewport`, `Release` |
| `[0x500288]` | `IDirect3DExecuteBuffer`: the one the frame is drawn with | `0x402AC0` | `Lock`, `Unlock`, `SetExecuteData`, `Release` |
| a local | `IDirect3DExecuteBuffer`: render states, once | `0x403470` | `Lock`, `Unlock`, `SetExecuteData`, then `Execute` between `BeginScene` and `EndScene` |
| `0x51EE50` + 4 n | `IDirectDrawSurface`: a texture's surface | `0x403200` | `QueryInterface(IID_IDirect3DTexture)`, `SetColorKey` (in `0x4039F0`, `0x403EF0`), `Release` |
| `0x51D530` + 4 n | `IDirect3DTexture` | that `QueryInterface` | `GetHandle` (handles at `0x517458` + 4 n), `Load` (in `0x4039F0`) |
| `[0x50028C]`, `[0x500284]` | a surface and its `IDirect3DTexture` | `0x403200` | `QueryInterface`, `Release` |

The vtable slots were matched to each object by following the pointer each
call is made through back to the global or array it was loaded from; the
interface IDs are in `.rdata` (`IID_IDirect3D` at `0x4EB0D8`,
`IID_IDirect3DTexture` at `0x4EB0E8`).

## The device it wants

`0x402E40`, the `EnumDevices` callback, takes the first hardware device (a
colour model in its hardware description) that has every feature it needs,
and keeps its GUID and description. The features missing on the devices it
passes over gather in `[0x500250]`; when none is taken, `0x402C90` lists them
under "Your 3D adapter does not support these required Direct3D features",
says "3D Adapter Error", and the game draws in software:

| Bit | Message | The check (hardware `D3DDEVICEDESC`, triangle caps) |
|---:|---|---|
| 1 | Disable triangle culling | `dwMiscCaps` lacks `D3DPMISCCAPS_CULLNONE` (`0x10`) |
| 4 | Flat shading model | `dwShadeCaps` lacks `D3DPSHADECAPS_COLORFLATRGB` (`0x2`) |
| 8 | Gouraud shading model | `dwShadeCaps` lacks `D3DPSHADECAPS_COLORGOURAUDRGB` (`0x8`) |
| `0x40` | Perspective correction | `dwTextureCaps` lacks `D3DPTEXTURECAPS_PERSPECTIVE` (`0x1`) |

Bits 2, `0x10` and `0x20` have messages (vertex fog, flat and Gouraud shaded
fog), but this callback does not set them. A card without vertex fog
(`dwRasterCaps` lacking `0x80`) or without flat or Gouraud fog shading
(`dwShadeCaps` lacking `0x40000` or `0x80000`) sets `[0x5002B8]` instead, and
the game warns that fog won't be seen but runs. Dithering (`[0x500228]`,
from `ditherFlag`) is kept only if the device can dither. When `[0x500290]`
is set, the callback takes a software device with the RGB colour model
instead.

**Texture formats**: `0x403190`, the `EnumTextureFormats` callback, takes
only 16-bit formats: the first with an alpha mask of `0x8000` (1-5-5-5) ends
the search and sets `[0x5002A8]`; otherwise the first 16-bit format offered
is kept.

## Execute buffers

- **Set-up** (`0x402B50`): the frame's buffer is locked and cleared, and
  starts with `D3DOP_PROCESSVERTICES` (`9`): one 16-byte entry, flags `2`
  (`D3DPROCESSVERTICES_COPY`). The vertices are copied as they are: the game
  has already transformed and lit them (`D3DTLVERTEX`). The entry's count is
  kept at `[0x516B14]`, to fill in when the frame's vertices are known.
- **Render states, once** (`0x403470`): one `D3DOP_STATERENDER` (`8`) with 29
  states, written in the order of their numbers from 1 (the texture handle)
  up: the texture address, perspective and wrapping, Z, the fill and shade
  modes, the texture filters (from `[0x50226C]`, `filterFlag`), the blends, the cull mode,
  dithering (from `[0x500228]`, `ditherFlag`), fog (its colour from `[0x500254]` ..
  `[0x50025C]`), specular, stippling. It is executed once, between
  `BeginScene` and `EndScene`; each state's value wants a closer read, or a
  run.
- **The frame** (`0x403EF0`): `D3DOP_STATERENDER` entries for the texture
  (`D3DRENDERSTATE_TEXTUREHANDLE`, `1`, from the handles at `0x517458`), fog
  (`28`) and shading, then `D3DOP_TRIANGLE` (`3`, 8-byte triangles) lists,
  and `D3DOP_EXIT` (`11`).
- **Drawing it** (`0x403780`): `Unlock`, `SetExecuteData`, then `BeginScene`,
  `Execute` with the viewport, `EndScene`; the primary is flipped (`Flip`)
  or the back buffer blitted.
- **Textures** (`0x4039F0`): a texture's surface gets its colour key
  (`SetColorKey`, for transparency) and is loaded into the card with
  `IDirect3DTexture::Load`.

## What a run shows

From a `--replay` of mission 1 with `--direct3d` (45 virtual seconds: the
briefing skipped, the throttle held from second 30, a turn at 38), its
`--d3d-log` ([usage](usage.md#direct3d)), a `--profile` of the traced build,
and runs that skipped one batch at a time.

**The display.** 640 × 480 at 16 bits in the game's own full screen: a
flipping chain with one back buffer, and no z-buffer. 240 textures
(`maxD3DTextures`) are made at once: 64 × 64, 16-bit,
`DDSCAPS_ALLOCONLOAD` in system memory, each filled from one staging
texture through `Load`.

**A frame.** `0x4811E0` draws it as in software, but the polygon scan
(`0x437F90`) hands every polygon to `0x403EF0` through the switch `0x4261F0`
instead of turning it into spans, so no span routine runs (`0x4A9581`: none).
`0x403EF0` adds the polygon to the execute buffer: its texture, fog and
shading as `STATERENDER`, then its triangles. `0x403780` runs the buffer when
it is full and when a layer is done, each time in its own `BeginScene` ..
`EndScene`. Over 1,440 frames of flight:

- 3 or 4 batches a frame in 1,361 of them (2 to 5 in all); 337 triangles
  (159 to 1,275) and 839 vertices a frame on average. A batch holds at most 2,048 vertices: the frame's buffer
  is 147,456 bytes.
- The first batch is the world: `0x4A00DA` fills the view with the
  background colour (in this mode `0x404440`, a quad; the sky's `0x458CC0`
  does not run), then the terrain and the objects.
- The others, in the frame skipped batch by batch (at 44 seconds), are a
  quad or two each: the radar's dark disc, the weapon's picture in the top
  left panel (blended), the radar's heading arrow.

**The vertices** (`D3DTLVERTEX`, copied as written):

- `sz` is always 0, and Z is off (`ZENABLE` 0): the game draws back to
  front itself.
- `rhw` runs from 1 (the farthest) to a few hundred.
- Fog is the specular colour's alpha (0 to 255; `FOGTABLEMODE` 0, fog by
  vertex).
- Texture coordinates stay within 0 .. 1, clamped.
- For the quads that fill the screen with one colour on the screens before
  the flight, the game writes `rhw` as `0xFFC00000`, the x87's "indefinite"
  NaN (a dump of their vertices); in the flight, 8 batches have nothing but
  that NaN for `rhw`. pcrecomp's rasteriser and its GPU back ends take an `rhw` that is
  not a positive number as 1.

**The render states.** Set once (`0x403470`): `TEXTUREADDRESS` 3 (clamp),
`TEXTUREPERSPECTIVE` 1, `ZENABLE` 0, `FILLMODE` 3, `SHADEMODE` 2 (Gouraud),
`ZWRITEENABLE` 0, `TEXTUREMAG` and `TEXTUREMIN` 2 (linear: `filterFlag`),
`SRCBLEND` 2 (one), `DESTBLEND` 6 (inverse source alpha), `TEXTUREMAPBLEND`
4 (modulate alpha), `CULLMODE` 1 (none), `DITHERENABLE` 1 (`ditherFlag`),
`BLENDENABLE` 0, `FOGENABLE` 0, `SPECULARENABLE` 0, `SUBPIXEL` 1,
`FOGCOLOR` 0x0F0F0F in the mission (0xFFFFFF in the set-up before it), the
rest 0. Set per polygon:

- `TEXTUREHANDLE`, with `MONOENABLE` (0 or 1) beside it each time;
- `FOGENABLE`;
- `SHADEMODE` (flat or Gouraud);
- `BLENDENABLE`, for a few polygons.

**The cockpit and instruments are not Direct3D's.** With the first batch
skipped, or every batch but the first, the cockpit, the instrument bars, the
panels' text and the radar's lines are still drawn. The CPU writes them into
the back buffer between batches:

- `0x4025F0` and `0x402640` lock and unlock the back buffer, through
  `0x4027D0` and `0x402870`. They are called from the cockpit's `0x41FE70`,
  among others.
- `0x4027D0` points the software renderer's row table (`0x5F1D70`) at the
  back buffer's rows, and `0x402870` puts the table back.
- The 16-bit colours come from the palette, through the table `0x404660`
  builds at `0x602E70`.

Which routine writes the cockpit's pixels is still to name: it is not one of
the span routines measured. So the 2D is drawn at 640 × 480, as the 3D is,
and both meet in one buffer.

## The switches

| Switch | Calls | From | What it is |
|---|---|---|---|
| `0x4261B0` | `0x4038B0` | `0x48A150` (display list command 13) | a texture for the polygons that follow (`0x4039F0` loads it) |
| `0x4261D0` | `0x403D20` | `0x48A5D0` | a texture that is loaded again each time, also when it has a slot: the ship's shadow, which the game has just drawn (`0x4304DB`, the only caller) |
| `0x4261F0` | `0x403EF0` | `0x437F90`, the polygon scan | the polygon itself, into the execute buffer |
| `0x426220` | `0x404380` | `0x49FFB0`, clearing the screen | a colour-fill `Blt` of the back buffer |
| `0x426240` | `0x404440` | `0x4A00DA`, filling the view | a quad over the view in one colour |
| `0x426260` | `0x403E60` | `0x486BB0` | whether Direct3D draws: 640 × 480, the full screen and `useDirect3D` set `[0x502268]` |

The sky is drawn in this mode by `0x44FB10`, a ceiling of 9 × 9 quads with the
level's sky texture (`SKY.RAW`, in slot 60 of mission 1's textures). Towards the
horizon the fog takes it into the fill's colour.

## Recorded and drawn again (item 8c)

`--d3d-record F FILE` records frame F (frame-log numbering) as its
batches run, through the runtime's execute hooks: the execute buffers
as written, a snapshot of the processed vertices and of every render
and stage state as the frame starts (the processed vertices persist
across batches, so a record can join mid-run), each texture a batch
names (snapshot per surface generation, handles mapped to ordinals:
a handle is a host address, so it never identifies a texture in the
file), and the target's picture as each batch found it and just after
it ran. The "as it found it" picture matters: the CPU draws its 2D
between batches, and a blended batch reads that as its destination.

`tools/d3d_draw` draws a record off screen with OpenGL 3.3, one
bounding-box quad a triangle, the fragment stage walking the
software rasteriser's own edge functions and shade arithmetic in
double precision (the 32-bit runtime's floats ride the x87's wide
intermediates; single precision left half the terrain a step out).
Each batch is drawn onto its base picture and read back;
`tools/d3d_record_compare.py` judges each batch against the
runtime's picture after it, the CPU's pixels set aside: at least
99.9% of drawn pixels bit-exact, the rest within a step a channel on
an edge or in textured area, flat batches exact.

Measured in mission 1's flight (the handoff's Direct3D run, from a
clean `system\HELLBEND.INI`), frames 1249 (35 s in) and 1706 (the frame `--shot 44`
takes, 44.0 s in), four batches each: both match. Frame 1706's world
batch is 99.9984% exact (3 pixels a step out of 182,468), frame
1249's 99.9742% (47); the radar, weapon and arrow batches are 100%
in both. The records carry the game's own textures and pictures and
are never committed.

## Drawn bigger: higher resolutions

`--direct3d --hires WxH` draws each batch a second time, at W × H,
through the runtime's enhanced rendering (`hle_d3d_render_size` on the
fork's `win32hle-d3d-dx3`, `e75a478`, made faster in `1fc5d0d`): a scaled target and z-buffer of
the layer's own, the screen-space vertices scaled by the same factor,
the same software rasteriser. The CPU's 2D is laid over it the way the
recorder's base pictures taught us: the layer keeps the target as it
last left it, so what differs from that is the CPU's drawing, and each
such pixel is painted into the scaled target over the rectangle it
scales to — before the next batch (a blended batch reads it as its
destination, as at 640 × 480) or at the Flip, where the composite is
made and the presenter shows it in the frame's place
(`hle_screen_picture_hook`). The CPU reaches the target only through
DirectDraw (`Lock`, `Blt`, `BltFast`, `GetDC`), so the layer takes its
baseline there and compares only when one of those has touched the
target: a few times a frame, not once a polygon.

A Flip gives the game its other surface, with the picture of two frames ago,
while the scaled target has the last one. So right after it, the target gets
that surface's pixels wherever the two differ, and the CPU's drawing again
where an edge of the 3D came near it: such an edge can lie in a finer pixel
only, and then the game's own picture has nothing there for the CPU to paint
over. Without this the compass's needle left a trail of specks, and pieces of old
messages stayed on their screen.

The game's own surfaces are drawn exactly
as without it; a run's frame log, `--d3d-log` and `--shot` pictures are
unchanged with `--hires` on, and two runs give the same enhanced
picture. Ask for the window's own size and the 3D is drawn at the
window's resolution. `--hires-shot S FILE` writes the enhanced picture
where a `--shot` writes the game's.

Measured in mission 1's flight (the same run), at 1280 × 960, the
frame `--shot 44` takes: the enhanced picture downsampled 2 × 2
against the game's own is 84.39% bit-exact and 99.73% within one
565 step a channel — the rest is where drawing the world at twice
the size legitimately samples textures and edges the 640 × 480
picture points past. The cockpit band (the CPU's own drawing, laid
over) is 99.998% exact. The fork's selftest draws the same checks on
a synthetic batch: the triangle at the asked size, a CPU pixel over
it scaled, the game's surface untouched.

Its cost, on the cloud machine (two cores, software): the 25-second
Direct3D replay of [usage](usage.md#replays)' script with the throttle
held at second 20 takes 52 s real without `--hires`, and 160 s at 1280 ×
960 (292 s before `1fc5d0d`, which compared and copied the whole screen
around every polygon; its pictures are byte-identical to the faster
one's). The rest is drawing four times the pixels in software.

## On the graphics card

With a graphics card, that second drawing is done there: SDL3's GPU
interface, on Vulkan, in the runtime's `d3d_sdlgpu.c`
(`hle_d3d_enhanced_gpu`, [usage](usage.md#on-the-graphics-card)). The game's
own 640 × 480 picture is drawn by the processor as before, because the game
and its replays need it in memory: the CPU draws the cockpit into it between
batches, and what it drew is found by comparing. So a run's frame log,
`--d3d-log` and `--shot` pictures are the same with a card and without, and
nothing is read back from the card for the game.

- **A frame is kept as a list**, in order: triangles, gathered into draws of
  one state, clears, and the CPU's pictures. At the Flip it is sent in one
  go. The target keeps its pixels from frame to frame, as the software's does.
- **The shading is `d3d_raster.c`'s**, line by line in SPIR-V
  (`sdlgpu/draw.frag`): the colour key and the filter work on single texels, so
  a keyed edge looks as it does in software, unless the [textures](textures.md)
  are smooth, as they are in a window. Blending and depth are the card's.
- **8 bits a channel**, where the game's target has 5 and 6, and up to 8
  samples a pixel along the edges of the triangles.
- **The CPU's drawing** goes up as pictures of 640 × 480 with holes. What comes
  before a batch goes into the target, each of its pixels over whole ones, as in
  software, because a blended batch reads it. As the frame ends, the cockpit,
  the instruments and the text are laid over the finished picture once, each
  pixel by the area it covers, so all are of one size: at 1080 lines, 2.25 to
  one, the strokes of a letter had been two or three pixels wide by chance. Only
  where two meet inside a pixel are they mixed. At 960 and 1440 lines, 2 and 3 to
  one, it is the same picture either way. With the `Nearest` scaling of `F12`
  they are whole pixels, as before.
- **At most three frames are on the card at a time.** A window holds the game
  back by itself, but nothing does without one: with a card slower than the game,
  an agent's or a replay's frames piled up until the memory for them ran out.
- **The window's renderer is on the same card**, so the finished picture is
  shown from where it is.
- **The picture follows the window** (`--hires window`): each Flip looks at the
  window's size, makes the target again when it has changed, and widens or
  narrows the game's view for the next scene.
- **The side panels** cannot be painted into a picture that is not in memory.
  They are a layer over it, sent when it changes (below).

Checked on the cloud machine, which has no graphics card, with Mesa's software
Vulkan: the runtime's selftests draw the same triangles, states, clears and
pictures both ways and compare them, on Linux and, under Wine, on Windows, and
Vulkan's validation layer has nothing to say. The 25-second replay with
`--wide` has the reference log with `--gpu`. Its pictures at 5 and 13 seconds
(two movies) are the software's to the byte; in flight at least
99.99% of the pixels are within one step of 16-bit colour of them, which is what
8 bits make of 5 and 6, and the rest lie on edges. In a window: resizing in
flight, wider and narrower than 4:3, full screen, minimising, the `F10` menu's
switches, `F1` and `F4`, the dialogs, the movies.

`tools/test_big_picture.py HOST` flies in the cockpit and holds the card's
picture against the game's own, above and below the 3D view: every pixel of the
cockpit at its place and of its size, at 960 lines, at 1080, and at 1080 with
`Nearest`. 0.01% to 0.08% of the pixels are more than a step of 16-bit colour from
what they should be: the edges of the compass's needle and horizon, which are
3D. Before, with the trails, it was 0.04% to 0.1%, and at 1080 lines, with
uneven pixels, 5%.

And on Andrei's PC, on an NVIDIA GeForce RTX 5070 Ti (driver 621.47), hidden
and headless so far: the same script has the reference log, and the card's
pictures are Mesa's within 8 of 255 levels in at least 99.999% of the pixels,
at 1280 × 720 and, with 4 samples, at 3840 × 2160. The time for the whole
script, movies and all, 740 frames:

| Drawn | Seconds | More than the first, a frame |
| --- | ---: | ---: |
| the game's own 640 × 480 only | 34.3 | |
| 1280 × 720, by the processor | 39.3 | 6.7 ms |
| 3840 × 2160 with 4 samples, by the card | 35.3 | 1.4 ms |

The last includes reading one picture back and writing it to a file. What a
window adds, and how it feels, is not measured yet.

## Wider view: Hor+ widescreen

`--direct3d --wide` (optionally with `--hires WxH`, defaulting to 1280 × 720
when `--hires` is omitted and no wider `--res` is configured) gives a true
Hor+ widescreen view: wider horizontal field of view, identical vertical FOV,
and 1:1 square pixels with no stretching.

**Game-side projection, clipping, and culling (`src/replace/`, [replacements.md](replacements.md)).**
`0x485910` (`view_rect_set`) writes `[0x5B3650]` (`proj_half_w`), `[0x5B3654]`
(`-half_h`), `[0x5B3658..0x5B365C]` (screen centre), and `[0x5B37EC..0x5B37FC]`
(the 2D view rectangle). `0x429F00` (`camera_matrix_build`) computes the
horizontal aspect scale directly from `(+half_h << 16) / ([0x5B3650] >> 16)`.
Widening only `[0x5B3650]` to `(ceil(wide_w / 2) + 1) << 16` (where
`wide_w = 480 * W / H`, e.g. `853.33` -> half-width `428` for 16:9) in the
main 3D viewport (stack depth `[0x5029D4] == 0`, not off-screen shadow render
`[0x512664]`) automatically preserves exact 4:3 vertical and horizontal pixel
scale, widens frustum clipping (`|x| <= z`) and object sphere culling
(`0x42F710`), keeps 360° terrain (`0x413D80`/`0x419FA0`) and sky (`0x44FB10`)
visible to the outer edges, keeps targeting brackets (`0x47C4B0`/`0x47C910`)
aligned, and leaves the radar and weapon sub-viewports (`0x42C9D0`) untouched.

The width belongs to whoever draws. In the game's own window its software
renderer has 640 pixels a row and no more, and the game goes there and back in
flight: `F1` for its help, `F4`. It sets its view before it switches, not after:
`0x46FE80` calls `0x43A7D0`, which calls `0x485910`, and only then leaves the
full screen (`0x43A900`, `0x402570`), and `F4`'s way back does not set the view
at all. So `0x429F00`, which every scene starts with, gives the main view the
wide half width while `[0x502268]` says that Direct3D draws, and the game's own
319 when it does not (`ohb_wide_scene`). Until 22 December the wide one stayed,
and after `F1` the software renderer wrote polygons past the ends of its rows.
A replay that goes there and back twice draws the 4:3 run's pictures in the
window, byte for byte, and the check of every span finds none out of its row.

- **Signed `sx` bias**: `0x40F7B0` (`polygon_gather`) and terrain/sky routines
  test bit 31 (`0x80000000`) of `[v+0x18]` (`sx`) as an off-screen outcode
  flag. `0x42A690` (`vertex_transform`) and `0x42A8C0` (`vertex_project_clip`)
  add `+OHB_WIDE_SX_BIAS` (`1024 << 16`) to in-frustum main-3D vertices so
  `x < 0` stays positive during clipping; `0x437F90` (`polygon_scan`) strips
  the bias and projects clipped vertices to signed 16.16 before `0x403EF0`.
- **View fill, borders, and CPU-2D guards**: `0x404440` (`d3d_fill_view`) and
  `0x404380` (`d3d_clear`) widen backdrop/clear quads across
  `[320 - wide_half_w, 320 + wide_half_w]` (and expand `0x404440` Y to `0..480`
  in full-screen views so row `479` does not retain stale cockpit pixels after
  toggling views); `0x451210` (`view_border_draw`) suppresses the 1-pixel grey
  CPU-2D frame at `x = 1` and `x = 639`; `0x485760` (`star_pixel_draw`) and
  `0x484F00` (`line_draw_unclipped`) guard CPU-2D writes against out-of-range
  coordinates.

**Runtime target and plain cockpit side panels.** On the fork's
`win32hle-d3d-dx3` (`f4a8386`), `hle_d3d_render_wide(1)` scales the enhanced
target uniformly by height (`scale = enh_h / 480`), centres the 640-wide game
region at `x_off = (enh_w - mid_w) / 2` (`mid_w = round(640 * scale)`), maps
vertices with `ex = sx * scale + x_off, ey = sy * scale`, composites CPU 2D
strictly into `[x_off, x_off + mid_w)`, and centres pure-2D Flip frames
(title, briefings, movies) with black side pillars. `screen.c` uses the
enhanced picture's `pw × ph` aspect ratio when presenting so non-headless
windows display widescreen frames without horizontal squishing.

In full cockpit mode (`[0x5125D4] == 2 && [0x512568] == 0`), the 3D view rect
occupies `y = 73..359` framed by a riveted gunmetal top visor (`y = 0..103`
left, `0..101` right) and bottom instrument console (`y = 357..479`).
`0x420A60` (`cockpit_draw`) latches a per-frame cockpit-drawn flag (cleared
after each Flip), and `src/portable/wide_panel.c` extends both top and bottom
bulkheads into `[0, x_off)` and `[x_off + mid_w, w)`
as plain dark-steel panels matched to the cockpit edge extent and console
shelf, healing the retail bitmap's 1-pixel black column at `x = 639`, while
leaving the middle 3D windshield completely unobstructed. On HUD-only (`I`),
HUD-off (`I`), chase/external (`O`), title, briefing, and movie frames, no
side panels are drawn.

The panels are a layer over the picture, painted when something they are made
from changes: laid over it by the card (`hle_d3d_layer_hook`), or copied into it
in software (`hle_d3d_composite_hook`). They are made from the cockpit's pixels
alone. Two things had made them flicker, and the first would have sent the
whole layer to the card on nearly every frame:

- Column 639 is open to the scene behind the cockpit where the visor tapers. It
  is closed with the metal beside it now, whatever is behind it; before, only
  where that was dark.
- The rows the panels end at come from the mask of what the CPU drew, and a
  frame's mask can miss a row, or have one too many, where the cockpit has the
  scene's colour or a raindrop runs down the edge: by 1 to 29 rows in at
  least 59 of 1,956 frames. An end now stays until another has been there for 8 frames.

In those 1,956 frames, two missions with turns and rain, the whole layer is
painted 3 times, and the strip along column 639 about 45 times.

**Measured checks** (mission 1 replays, from immutable `system\HELLBEND.INI`):

- **4:3 vs 16:9 Hor+ geometry (`flight44`, 44 s active turning flight)**:
  comparing 4:3 `--hires 960x720` against 16:9 `--hires 1280x720 --wide`
  (identical 720-pixel height), the centred 960 × 720 3D window (`x = 4..956`,
  `y = 108..540`) is 98.89% bit-exact and 100.00% within one RGB565 step per
  channel; the top and bottom cockpit bands are 100% bit-exact (apart from the
  2-pixel right-edge black-hair heal at `x = 639`); and the left and right 3D
  wings contain 78.5% and 95.8% non-dark world pixels.
- **Aspect ratios & fallbacks**: verified at `1280 × 720` (16:9, default),
  `1280 × 800` (16:10), `1680 × 720` (21:9), and `1920 × 1080` (16:9).
  Passing `--wide` with 4:3 `--hires 960x720` logs and keeps the 4:3 view
  (byte-identical to `--wide` off); passing `--wide` without `--direct3d`
  logs and runs software mode identically (`512` frames).
- **Determinism & `--wide` off parity**: two consecutive 25-second
  `--direct3d --wide` replays (`--key 0x58@20:3000`, 740 frames) produce
  byte-identical `--frame-log`, `--d3d-log`, and `--hires-shot` PPMs. With
  `--wide` off, Direct3D (740 frames) matches PR #14's baseline,
  `OHB_LIFTED=1`, and `--hires 1280x960` byte-for-byte, and
  `system\HELLBEND.INI` is unchanged. Since the host's move to SDL3 and 64
  bits the data ends at `7f4286a5a25658de` with `--wide` and
  `3d20ba2f5acc2e7e` without, on Linux and Windows (log version 3, 22
  December; since that evening's [repair](replacements.md#repairs)
  `2ad63ed7b2d4f6e1` and `4c757ef11a0b7ead`); the 32-bit host of 16 December gave `1714e1877f5b8cdd` and
  `763acfa0a81253f3`
  ([why](handoff.md#sdl3-and-64-bits-on-linux-21-december-2026)).

## What it means for Phase 3

The seam is `IDirect3DDevice::Execute`. Everything a batch draws is in its
execute buffer: screen-space vertices with colour, fog and texture
coordinates, the states, the triangles. A DirectX 2 and 3 layer in the
runtime that turns each `Execute` into GPU draws (SDL3's GPU API) builds on:

- **Higher resolutions**: done, above — the layer draws the vertices into a
  bigger target, scaled, with the CPU's 2D over it, on the graphics card or in
  software.
- **Hor+ widescreen**: done, above — widened game projection/clipping paired
  with the layer's uniform height-scaled Hor+ target and plain cockpit side
  panels.
- **HD textures**: done ([textures.md](textures.md)) — each texture passes
  through `Load` as 16-bit pixels the game converted from a 64 × 64 file whose
  name it keeps, so a picture of any size can stand in for it, by that name. With
  mipmaps and the card's own filter the distance no longer shimmers as it did in
  1996.
- **Recording and comparing** (worklist items 6 and 8): an `Execute` call is
  a complete, documented record of a batch.

What the run adds: the cockpit and instruments are drawn by the CPU into the
same back buffer, between the batches. Higher resolutions and widescreen draw
the batches into the enhanced target and lay the CPU's 640-wide pixels over
them (centred in widescreen, with plain side panels beside the cockpit).

pcrecomp's Linux layer already draws Direct3D as DirectX 6 has it
(`runtime/win32hle/d3d.c`), with Vulkan, Metal and software back ends that
take screen-space triangles; DirectX 2 and 3's interfaces and execute
buffers are what it lacks.
