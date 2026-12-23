# Screenshots

**These pictures are not under the project's license.** They show Hellbender's
art, which belongs to Microsoft Corporation and Terminal Reality, Inc. They are
here only to show what OpenHellbender does. The Apache License and its addendum
do not cover them, and no license to them is granted.

Nothing else of the game's is in the repository
([AGENTS.md](../../AGENTS.md#never-commit-game-files)). A new picture goes on this
page, is under 1 MB, and comes from one's own copy.

## Flight

`tools/readme_screenshots.py` flies the same steps twice, on the
[replay's clock](../usage.md#replays), and takes both pictures of each
moment:

| Pictures | Mission | What is flown before it |
| --- | --- | --- |
| `chimera-1996.png`, `chimera.jpg` | 12, Chimera, the first of three | nothing: the start, from behind the ship |
| `morbos-1996.png`, `morbos.jpg` | 1, Morbos, the first of three | 1.5 seconds to the right, 1.5 to the left and down, firing |
| `iowah-1996.png`, `iowah.jpg` | 6, Iowah, the first of three | the same |

- **`-1996.png`** is the game's own software picture at its best: the settings
  it comes with, which are the highest for shadows, debris, sky and image quality,
  and the display set to 640 × 480 instead of 320 × 400.
- **`.jpg`** is `--direct3d --wide --hires 1920x1080 --gpu --antialias 8
  --textures hd`: the game's Direct3D view, widened, drawn on the graphics card.
  Here the card was Mesa's software Vulkan; where the two were compared, a real
  one's picture was within one of 255 levels of it
  ([handoff.md](../handoff.md#the-cockpit-in-the-big-picture-22-december-2026)). The
  instruments and the text are the game's own pixels in both. `hd` is the pack that
  `Make-HD-textures.cmd` made of the game's textures on a PC, with Real-ESRGAN
  ([textures.md](../textures.md#an-hd-pack-in-one-step)); the pack itself is not
  here.

The ship is in the same place in both, within 0.03 of the game's units.

## OpenHellbender's own program

- **`own-chimera-1996.png`**: the start of mission 14, the third on Chimera, in the game's software
  picture, set as above.
- **`own-chimera.jpg`**: the same start in [the program that needs no
  `HELLBEND.EXE`](../standalone.md), on 23 December 2026: `--level JURASIC3 --size 1600x900 --view
  behind --sight 4 --antialias 8`, with the game's own textures.
- **`own-hoth.jpg`**: the same program on the same day over the city of mission 19, 1.1 seconds after a
  rocket has left: `--level HOTH --size 1600x900 --view behind --start 462.52,93.50,-433.09,98.3 --run 1.3
  --hold sledgehammer@50:50 --hold fire@200:2000 --display`.
- **`own-eyrie.jpg`**: the same program on the same day, four seconds into mission 4, over Eyrie: `--level FLOAT --size 1600x900
  --view behind --antialias 8 --hold faster@0:1000 --hold left@2000:1000 --hold fire@1000:5000 --run 4.08 --display`.

- **`own-cockpit.jpg`**: the same program from the cockpit, on the same day, four seconds into mission 4: `--level FLOAT --size 1600x900
  --view cockpit --antialias 8 --hold faster@0:1000 --hold left@2000:1000 --hold fire@1000:5000 --run 4.08 --display`.
- **`own-cockpit-4x3.jpg`**: the start of mission 14 as in `own-chimera-1996.png`, with the original's sight and as wide a view: `--level JURASIC3
  --size 960x720 --antialias 8 --view cockpit --tall 1.2587 --sight 1 --run 0.6 --display`.
- **`own-leaving.jpg`**: the same program on the same day, 0.7 seconds into the scene in which the ship leaves mission 1: `--level MORBOS
  --scene leaves --run 0.7 --size 1280x640 --antialias 8`.
- **`own-fight.jpg`**: the same program on the same day, 40 seconds into a [fight](../multiplayer.md) with seven bots, and one more that flies the player's ship: `--host Fight
  --level NETLVL1 --bots 7 --skill 2 --autopilot --size 1600x900 --view behind --antialias 8 --run 40.233 --display`.
- **`own-lobby.png`**: the room before a fight, in a window of 1280 × 720.

## Menus

- **`menu-settings-1996.png`** is the original's settings dialog over its title, as
  the 64-bit program draws it.
- **`menu-title.png`, `menu-pause.png`, `menu-settings.png`** are
  [the new menus](../usage.md#menus) of the 64-bit program on 23 December 2026, in
  full screen at 1920 × 1080, in one flight: mission 12, saved, paused and left. The
  view behind the pause is drawn as above, with 4 samples. The emblem is cut out of
  the game's own title picture when the program starts.
