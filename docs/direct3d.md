# The Direct3D renderer

Hellbender's second renderer, for the 3D cards of 1996: Direct3D as DirectX
2 and 3 had it, with execute buffers. This is a map of it from reading the
lifted code (worklist item 4 in the [handoff](handoff.md)); it has not been
seen running, because the runtime reports no 3D device
([renderer.md](renderer.md#the-direct3d-renderer)). Addresses are in the
retail `HELLBEND.EXE`. DirectX names (methods by vtable slot, structure
fields by offset, flags by value) are as the DirectX 3 headers define them.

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
- The drawing code reaches the module through switches at `0x4261B0` ..
  `0x426260`: each calls into it when `useDirect3D` is set and returns 0
  otherwise.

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

## Open questions

These want a run, which needs the runtime to answer DirectX 2 and 3:

- What the frame's execute buffers hold in a mission: how many triangles,
  which states change between batches, the vertex layout as written.
- How the cockpit and instruments get on screen in this mode (`Blt` to the
  back buffer through `0x404380`, reached from the switch at `0x426220`, is
  one candidate), and the sky.
- Which of the software renderer's polygon commands have a Direct3D twin:
  the switches at `0x4261B0` .. `0x426260` are called from the display list
  commands (`0x48A150`, command 13, calls `0x4261B0`).
- The display mode: `SetDisplayMode` in `0x4022B0`, its size and depth.

## What it means for Phase 3

The seam is `IDirect3DDevice::Execute`. Everything a batch draws is in its
execute buffer: screen-space vertices with colour, fog and texture
coordinates, the states, the triangles. A DirectX 2 and 3 layer in the
runtime that turns each `Execute` into GPU draws (SDL3's GPU API) would
give:

- **Higher resolutions**: the vertices are in the display mode's pixels; the
  layer can draw them into a bigger target, scaled, so the 3D is drawn at the
  window's resolution and not stretched.
- **HD textures**: each texture passes through `Lock`, `Unlock` and `Load` as
  16-bit pixels the game converted from a named 64 × 64 file; the layer can
  recognise it (by its contents) and use an HD picture in its place.
- **Recording and comparing** (worklist items 6 and 8): an `Execute` call is
  a complete, documented record of a batch.

pcrecomp's Linux layer already draws Direct3D as DirectX 6 has it
(`runtime/win32hle/d3d.c`), with Vulkan, Metal and software back ends that
take screen-space triangles; DirectX 2 and 3's interfaces and execute
buffers are what it lacks.
