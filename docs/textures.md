# Textures and texture packs

What Direct3D draws on the [graphics card](direct3d.md#on-the-graphics-card)
(64-bit, `--direct3d` or `--wide`, **Settings > Picture**) can have smoother textures
than in 1996, and bigger pictures in their place. The game knows nothing of
it: its own picture, its data and every replay's log are the same with a pack
and without. [OpenHellbender's own program](standalone.md) takes the same packs,
under **Settings > Picture > Textures** or with `--textures NAME`; it always smooths, so
that setting has no `game` there.

## Choosing

**Settings > Picture > Textures** (`F10`), at once and in flight; `[display] textures`
in `hellbender-recomp.ini`; or `--textures NAME` for one run. Until you choose, the
game takes the pack [`hd`](#an-hd-pack-in-one-step) if there is one, else
`smooth`:

| Setting | What it is |
| --- | --- |
| `smooth` | The game's textures with mipmaps and the card's own filter, up to 16 samples along a slant. Close by they look the same; far away the ground, the gratings and the smoke no longer sparkle. |
| `game` | Texel by texel, as the software draws them and a card did in 1996. |
| a pack's name | Its pictures, and `smooth` for every texture it does not have. |

A pack is a folder of PNG files in `textures`, beside `hellbender-recomp.ini`:
`textures\my pack\MORBOS01.png`. (Our own program looks beside itself, beside the
folder it was built in, in the current one, and in the game's.) The menu lists up to twelve. `--textures`
also takes a path to a folder that is somewhere else.

## An HD pack in one step

`Make-HD-textures.cmd` on Windows, or

```sh
python3 -m pip install --user ncnn numpy pillow
python3 tools/textures.py export
python3 tools/upscale.py textures/original textures/hd
```

makes the pack `hd` out of your own game's textures: [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN)'s
`x4plus` model redraws each one twice, on the graphics card, up to 512 × 512
(`--size 256` or `1024` for others). The first run downloads about 80 MB, 45 of
them for the model, whose hash is checked. The pack takes about 1.2 GB on the
disk, or a third of that at 256, which is softer up close. An RTX 5070 Ti needs a
quarter of a second for each picture, a quarter of an hour in all. A stopped run
goes on where it was, and where Windows loses the graphics card in between, as it
has done once, the tool starts again by itself. After a new export only the
pictures that have changed are made again.

The model invents detail, and left alone it also changes what was there.
[`tools/upscale.py`](../tools/upscale.py) takes that back: each result has to have
the original's colours when it is made small again, and its grain too, as far as
the model has painted over it. How far is measured for every picture: the model
keeps the fine detail of metal, stripes and lava (a correlation of 0.77 to 0.96
with the original's), and wipes much of it from rough ground and gratings (0.50
to 0.61). No place may be brighter, darker or more coloured than the original is
around it, or a red stripe would get a cyan rim. Edges that meet, as a tile's do,
are scaled as if they went on around.

## Making a pack by hand

1. **Take the game's textures out**, all 3,751 of them, into
   `textures/original` (Python 3.10, nothing else; a quarter of a minute):

   ```sh
   python3 tools/textures.py export                          # Windows: py tools\textures.py export
   python3 tools/textures.py export --out work/ground "FDG*"  # or some, somewhere else
   ```

   They are the game's art. They are for your own copy of the game: do not
   commit them or pass them on (`/textures/` is ignored by git), and the same
   goes for pictures made from them.
2. **Paint over them, or scale them up** with any tool, into a folder of their
   own in `textures`. Keep the names and the folders.
3. **Look through the result**: `python3 tools/textures.py check "textures/my
   pack"` lists what the game cannot use, what it will change, and how many of
   its textures the pack has.

`original` is a pack too, and not quite the game's look. 192 textures were
drawn with 256 colours of their own, which the game fits into the level's; the
export has the artists' colours. The bubbles of the power-ups are blue and
violet in it, where the game has only grey. `--as-shown` writes them as the
game has them.

What a picture may be:

- **Any size** up to 4096 a side; one larger than 1024 is halved until it is
  not. The game's are 64 × 64, and 256 or 512 is plenty: 1024 is 16 pixels for
  each of the game's, and takes 5.6 MB on the card, of which a level has up to 239
  at a time. Square ones, or they are stretched.
- **PNG**, 8 or 16 bits, with a palette or without, with an alpha channel or
  without. File names in any mix of capitals.
- **Alpha** counts only on the 348 textures that the game draws see-through
  itself: the explosions, smoke, shots, engine flames, shields and power-ups.
  Without an alpha channel, those have the holes of the game's texture. All the
  others are drawn solid, and their pictures show as they are.
- **For one world or one level**, in a folder of its name: `HOTH2/NEWSKY.png`
  goes before `HOTH/NEWSKY.png`, and that before `NEWSKY.png`. Few need it. 224
  of the 256 colours are the same everywhere; 16 belong to the world, which is
  what a `.LVL` names as its palette, and 16 to the level's sky. The export has
  folders for the 72 textures that look different from place to place.

| World | Its levels |
| --- | --- |
| `FLOAT` | `FLOAT`, `FLOAT2` |
| `HOTH` | `HOTH`, `HOTH2`, `HOTH3` |
| `IOWA` | `IOWAH`, `IOWAH2`, `IOWAH3` |
| `JURASIC` | `JURASIC`, `JURASIC2`, `JURASIC3` |
| `KREASH` | `KREASH`, `KREASH2`, `KREASH3` |
| `MORBOS` | `MORBOS`, `MORBOS2`, `MORBOS3` |
| `ROID` | `ROID`, `ROID2`, `ROID3`, `ROID4` |
| `SHIP` | `SHIP`, `SHIP2` |
| `NETLVL1`, `NETLVL2`, `NETLVL3` | the multiplayer levels of those names |

Not in a pack's reach: the cockpit, its instruments and the text, which the CPU
paints; the menus, briefings and movies; and `SHADOW`, the ship's, which the game
draws anew for every frame.

## Two hidden photographs

Deep in the caves under mission 6 is a chamber with lamps, and on its floor, in
frames of brick, lie two photographs of 6 × 4 textures each: Terminal Reality's
team (`TRTEAM00` to `23`) and Microsoft's (`MSTEAM00` to `23`). In the original
they are a mess of green and orange that hardly looks like people.

They had been saved in the level's colours, but the palette each was drawn
with, its `.ACT`, stayed behind in the game's files, and the texture loader
takes an `.ACT` by a texture's name for that texture's own: it fitted every texel
into the level's colours a second time, from colours it was not in. Ten more
textures have such an `.ACT`: the eight views of the power can (`ENCA0000` to
`0007`), which got specks, a small explosion (`EXP1`) and a part of the cockpit
(`BACK2`). All 58 show as they were saved now, in every view, software too, with
a pack and without
([`00489C10_texture_size_load.c`](../src/replace/00489C10_texture_size_load.c)),
and the export has them right. `OHB_LIFTED=489C10` shows them as in 1996.

The right palette of a picture is the one in which a texel is most like its
neighbours. By that the 58 are 1.02 to 6.06 times smoother in the level's
colours than in their `.ACT`'s, and the other 192 are not smoother at all.
`tools/test_own_colours.py` measures it, and looks in the running game.

**The way there:** 555 units south-west of mission 6's start (heading 237), on the
island at (-188, -188), a shaft goes down into the caves. From its foot a tunnel
leads due west into the largest one, and the photographs are in that one's south,
from (368, -304) to (472, -272), at a depth of 51. With the controls alone it took
73 seconds from the start, under fire on the way.

## How it works

**The game's side** (addresses in the [symbol map](../symbols/hellbender_retail.csv)).
A texture for the card goes into one of 239 slots (`[0x5002B4]`), and the game
keeps its file's name beside it, 20 bytes a slot from `0x51852C`. `0x4038B0`
(command 13 of a [display list](renderer.md#display-lists)) looks for the name
among them, and else takes the next slot, `[0x5002B0]`, and calls `0x4039F0`.
`0x403D20` does the same but loads the texture in any case; only the ship's
shadow comes through it, a texture the game has just drawn (`0x4304DB`).
`0x4039F0` copies the 64 × 64 bytes out of the software renderer's texture
memory to `0x51FED8`, writes them through the palette at `0x5B3350` as 16-bit
pixels, 0 where the byte is 0, and ends in `IDirect3DTexture::Load`.

**The program's side** is [`src/portable/textures.c`](../src/portable/textures.c).
pcrecomp calls it at the end of each `Load`; it reads the slot's name, the
level's (`0x666CDC`, the heights' file, which in all 26 is named after the
level) and the world's (`0x666D2C`), and gives the texture its picture. In a
window up to four threads read the files, and the game's own texture shows for
the moment until its picture is there. A replay waits for them, so that its
pictures repeat.

**The runtime's side** (`d3d_sdlgpu.c`, `hle_d3d_texture_picture`,
`hle_d3d_texture_smooth`). The picture goes up once, when it is first drawn,
and the card makes the mipmaps. How the game draws the texture decides what its
alpha is for: solid, nothing; blended, the game expects colours that are black
where they are see-through (`SRCBLEND` one, `DESTBLEND` inverse source alpha),
so the picture's are multiplied by its alpha first.

## The files

In `GAME.POD` and `STARTUP.POD`, in the folders `ART`, `DATA`, `FOG` and
`LEVELS` ([`tools/textures.py`](../tools/textures.py) reads them):

- **`.RAW`** of 4,096 bytes: a texture, 64 rows of 64 palette numbers. 3,752
  names with `SHADOW`, 3,317 of them in `GAME.POD`; the 20 files that are in both
  archives are the same in both.
- **`.ACT`**: 256 colours, red, green and blue. A level's palette is the one its
  `.LVL` names. Where the sky is a texture, entries 192 to 207 of the sky's
  palette take the place of the last 16; where it is stars (`.VOX`, in `ROID` and
  `SHIP`) they stay (read at `0x5B3350` in flight, in six worlds). A `.ACT` named
  like a texture is that texture's own, but for [58](#two-hidden-photographs).
- **`FOG\*.MAP`**: for each world, 32 × 32 × 32 bytes, the palette number for a
  colour of 5 bits each of red, green and blue. A texture with a palette of its
  own is read through it. 414 of them, taken from the game's memory in five
  missions, are what this gives to the last texel. Nine that the game keeps from
  mission to mission also keep an earlier world's fit, so the invulnerability's
  cyan is not the same in every one.
- **`DATA\*.RAW`** of 16,384 bytes: a level's ground, 128 × 128 heights, 8 units
  apart, half a unit a step: `heights[z / 8][x / 8]`. In four worlds, 45 to 75
  of the things in the level stand on it to within half a unit, and at most 13
  if the axes are swapped or one runs backwards, except in `FLOAT`, whose ground
  is mostly flat.
- **`.RA2` and `.RA3`**, of the same size: the floor and the ceiling of the caves
  under it, `(value - 255) / 2`, and solid rock where the two meet. Where the
  ceiling is 255 it opens into the ground above, as in the shaft of mission 6.
  **`.RA0` and `.RA1`** are the bottom and the top of a box on each cell of the
  ground, half a unit a step, and **`.RA4` and `.RA5`** those of a box in the caves;
  where the two are the same there is none.
- **Which texture a face has**: `.CLR` has a word of 16 bits for each cell of the
  ground, `.CL1` two, for the caves' floor and their ceiling, and `.CL0` and `.CL2`
  six, for the sides of the boxes. The lower twelve bits are the texture's place in
  the `.TEX` list, bits 12 and 13 mirror it one way and the other, and the top two are
  quarter turns.
- **`DATA\*.LTE`**, seven bytes a cell: the light on the ground, whether it is in shadow,
  the box's corners in shadow, the light on the caves' floor and ceiling, which of
  the two are in shadow, and the cave box's corners. All of these are read by
  `src/engine/data/terrain.c`, which agrees with the game's memory in every cell of all
  23 levels (`tools/test_world_data.c`).
- **See-through or solid** is the model's choice: in a `.BIN`, a display list,
  command 13 names a texture (29 several, for an animation), and the faces after
  it are command 15, see-through, or 24 and 14, solid. The effects that the
  program puts up itself are in no file at all, and see-through. Flying through
  the 23 missions for 12 seconds each, the game drew 944 textures, 39 of them
  see-through, and none both ways; the rule is right for all 944.

## Checked

- `tools/test_textures.c`, without the game: names, folders, sizes, alpha,
  palettes, damaged files, packs changed while the threads read; also with the
  address, undefined behaviour and thread sanitizers.
- `tools/test_texture_pack.py HOST`, in the game, on the card: a pack of the
  game's own texels gives the picture of `smooth`, bit for bit, in three views
  each of two missions; the game's data are the same with every setting; a
  level's folder goes before a world's, and that before the rest.
- `tools/test_own_colours.py HOST`: which textures an `.ACT` belongs to, by the
  files, in the export's list and in the program's. In mission 6, 140 of the loaded
  ones tell the two ways apart: 84 are fitted and 56 as saved, and with
  `OHB_LIFTED=489C10` all 140 are fitted.
- pcrecomp's `d3d_sdlgpu_selftest.c`: near by, the card's filter and the
  software's agree; a distant chequered board is an even grey when smooth; a
  picture may change or go as soon as the texture is drawn.
- In a window, on Linux and under Wine, with real mouse clicks: the menu, and
  three packs, `game` and `smooth` one after another in flight.
- `tools/upscale.py`: mission 1's 171 textures at 256 and at 512, scaled up by
  the processor (2 and 6 seconds each on two cores), and a flight with either
  pack. The game's data are the same as without, and a replay, which waits for
  every picture, takes a second and a half longer to begin.
  `Make-HD-textures.cmd`'s answers and endings were tried under Wine, with a
  stand-in for Python.
- The whole pack on a PC, with an RTX 5070 Ti: two of the card's pictures, compared
  with the processor's, are within a quarter of a level on average. The first run
  ended at 3,564 of 3,888 when the driver lost the card, the second made the other
  324, and the 58 [repaired](#two-hidden-photographs) ones anew, in two minutes.
  `tools/textures.py check` has nothing to say of the result. Made small again, the
  middle picture is 2.9 levels off its original and the furthest 19, a thin
  missile. 60 of them, the furthest off and those with letters and faces, were
  looked at beside the originals: none is spoilt. For going on by itself, the
  process at work was killed in place of a lost card.

The flights were on Mesa's software Vulkan. Of the RTX 5070 Ti there are pictures
with the smooth textures, which look the same; a pack has yet to be seen on a
real card.
