# The cockpit

What the original shows about the view from the ship, where it comes from, and what [our own program](standalone.md) makes
of it (`src/engine/ui/cockpit.c`, `src/engine/world/map.c`, `src/standalone/instruments.c`). The recompiled game has the original's own.

## The original's

`0x420A60` draws it over the picture. `[0x5125D4]` says how much: 2 the whole cockpit, 1 only its instruments, 0 nothing (the key `I`), and
`[0x512568]` whether one is in the ship at all.

**Pictures**, all in `STARTUP.POD` in the colors that every level's palette has, in three sizes for the game's three
resolutions (200, 400 and 480 lines):

| | |
| --- | --- |
| `CKPT480.RAW`, `CKPT480L`, `CKPT480B`, `CKPT480R` | the cockpit, 640 × 480: ahead, to the left, back and to the right. Color 0 is glass |
| `HNBL480.RAW` ... `HTFR480.RAW` | E.V.E., 27 times, 280 × 110 at (180, 370). The second letter is what she presses (`N` nothing, `P` the trigger, `T` the turbo's button), the third the stick (`B` back, `M`, `F` forward), the fourth its side (`L`, `M`, `R`): `[0x5018E8]`, from the table at `0x5017C8` |
| `VALK.RAW`, `D4S`, `SKL`, `F6RFL1`, `DOM4S`, `C4S`, `VIP4S`, `CLS4S`, `M4S`, `MG4S`, `F6MINE1`, `F6SUPER` | the weapons, 64 × 64: which is whose stands at `0x501868` |

**Where the instruments are**: a table at `0x5052D0`, 16 bytes each (x, y, width and height, of 640 × 480).

| | |
| --- | --- |
| the large screen, (14, 3) | the weapon's picture, its short name (4) and how many shots are left (1); or up to eight lines of what E.V.E. says, for ten seconds (`0x420080`) |
| the small one | three letters for the objective's kind, `TGT`, `CHK`, `TUN` and so on (0), and how far it is (2) |
| the round one, 101 × 101 at (507, 6) | the horizon by the ship's pitch and bank (`0x41FE70`), under the green lines, and over them an arrow to the objective (`0x475290`). In multiplayer the others are there too |
| three gauges on the left, 14 × 50 from (21, 373) | hull (7), throttle (6), turbo (8) |
| three on the right, from (547, 373) | energy of the weapons (9), of the ship (10), and the shield (11) |

A gauge has colors of the palette from its number on: 129, 97, 33, 145, 161 and 177 (`0x44E4C0`). At its upper end it is always
the brightest, and what is below gets the darker the more there is.

**The view** in the cockpit is the rows 73 to 359 of 480 (`0x486D60`), its middle 24 rows above the picture's, and what one sees is a quarter wider than without the
cockpit (`[0x512550]`).

**The map** (`M`): 160 × 120 at (479, 238), north up, 64 cells wide, or 32 or 128 (`[` and `]`), in the average color of each cell's texture
(`0x4754B0`); the caves' instead for who is in them (`0x475EF0`). He is the arrow in its middle.

## In our own program

- **The same pictures**, twice as large, with their edges followed (`ohb_double`). In a window that is wider than 4:3 the middle of the cockpit, its
  round instrument and its gauges keep their shape, and the metal between them gives, a little here and there, so that no
  edge gets a corner. The large screen gets wider too.
- **What stands on the screens** is ours: the weapon's whole name, the objective's, how far it is, and E.V.E.'s sentence while she says it.
  The gauges have names.
- **The view is as wide as without the cockpit**, and its middle 24 rows higher as well.
- **E.V.E.** moves the stick with the ship, pulls the trigger and burns the turbo.
- **The map** is made of the ground's textures as they lie, 4 × 4 pixels for each cell, with the light on the hills and the roofs of what stands there.
  Dark worlds are as easy to read as light ones. The present objective is a red mark, at the map's edge when it is farther, and
  the places that one has yet to fly to are white ones.

| Key | |
| --- | --- |
| `I` | the cockpit, our small display instead, or nothing (**Settings > Picture > Instruments**) |
| `O` | from the ship, or from behind it |
| `Insert`, `Delete`, `+` on the number pad | look left, right and back, for as long as one is held |
| `M`, `[`, `]` | the map; closer and farther |
| `N` | the objective's words |
| `T` | the crosshair |

What was chosen is there again the next time (`openhellbender.ini`).

**Not there:** the ship's compass in multiplayer, which has nobody to show yet.

## What was checked

- **Beside the original's**, at the start of mission 14: the same readings on the gauges, the same distance, the arrow the same way.

  <table>
  <tr>
  <td width="50%"><img src="screenshots/own-chimera-1996.png" alt="The original's cockpit at the start of mission 14: Obj TGT, Dist 197, an arrow up and to the left on the round instrument, and E.V.E. at the stick"></td>
  <td width="50%"><img src="screenshots/own-cockpit-4x3.jpg" alt="The same place and the same readings in OpenHellbender's own program: Destroy Target, 197"></td>
  </tr>
  </table>

- **The arrow and the map** agree: which way the objective is, by the original's reckoning (`[0x59D118]`), and by the places on the map, in eight
  worlds.
- **Without game files**, CTest's `display`: windows of seven shapes, 20,000 displays with readings at random, and what each has to say. `battle` has
  a map of a made-up world.
