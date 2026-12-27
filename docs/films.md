# Films, and the scenes that the game flies by itself

The game tells its story in 32 films, `system\Story\*.SMK`, 24 minutes of them, and in two scenes that it
draws itself: the eye comes down on the ship before a mission, and goes round it as it leaves a world. All are in
[our own program](#in-our-own-program), which reads the films with its own code.

## The films

Smacker files of 1996 (`SMK2`): 320 × 240, 15 pictures a second, 256 colors that may change with each picture, and one
channel of 8-bit sound with 11,025 samples a second (`MSLOGO`: 22,050). `src/engine/data/film.h` has the format in a few lines. The
original plays them through `SMACKW32.DLL` (`film_play`, `0x49F920`), and `Esc` or `Enter` goes past one.

Which one comes when stands in each mission's `LEVELS\*.LVL`, five names and two more, or `null`:

| When | Where it stands | |
| --- | --- | --- |
| A new campaign begins (`0x4834C0`) | in the program | `mslogo`, `tri`, `hell`, `intro` |
| Before a mission, the first time only (`0x45B9F0`) | the third name, then the first | the story, and the way there |
| Before a mission, each time (`0x45BA90`) | line 37 | the briefing, for the first mission of a world |
| When it is won (`0x45BA50`) | the second name | |
| When it has failed (`0x45BAD0`) | line 38 | what became of the others; after `eyrdie`, `iowahdie` and `kreshdie` also `youdie` |
| When the ship is lost (`0x45BAD0`) | in the program | `youdie`, but `eject` in ROID4's last fight, and the campaign goes on |
| The campaign is won (`0x49A490`) | in the program | `ending`, `credits` |

| Mission | Before | Briefing | Won | Failed |
| --- | --- | --- | --- | --- |
| 1, MORBOS | `morbos1`, `morbin` | `morbbrf` | | `youdie` |
| 4, FLOAT | `eyrie1` | `eyrbrf` | | `eyrdie` (5 too) |
| 6, IOWAH | `iowah1` | `iowbrf` | | `youdie` (7 and 8: `iowahdie`) |
| 9, KREASH | `kresh1` | `kreshbrf` | | `kreshdie` (10 and 11 too) |
| 12, JURASIC | `chimera1` | `chimbrf` | | `youdie` |
| 15, ROID | `astroid1`, `astrin` | | | `youdie` |
| 18, ROID4 | | | `astrout` | `eject` |
| 19, HOTH | `snowin` | `snowbrf` | | `youdie` |
| 21, HOTH3 | | | `snowout` | `youdie` |
| 22, SHIP | `shiv1in` | | `shiv1out` | `youdie` |
| 23, SHIP2 | | | `shiv2out` | `shiv2die` |

The fourth and the fifth name would be films over a still picture (`vel2.raw`, `planet.raw`; `0x45B850`). No mission has one.

## The scenes

Both are left out with the films (`[Game] cinemaFlag`), in caves, in the demo and in multiplayer.

<img src="screenshots/own-leaving.jpg" alt="The player's ship from behind and above, its nose up, over a landing place with the coalition's emblem among dark hills, a base to the right" width="100%">

The ship leaves mission 1, in our own program.

**Arriving** (`0x45A740`), before each mission. The eye looks straight down on the ship from half the clouds' height above the
ground, comes down 16 units a second and turns by a quarter in each, till it is two units above it: 2.9 seconds for most. The things
stand still meanwhile (`[0x5125DC]`).

**Leaving** (`0x45A2A0`), when the ship is in the jump zone, or has won ROID4's last fight. Eleven seconds:

| Seconds | |
| --- | --- |
| 0 | The nose goes up by a quarter turn in a second, till the ship climbs away from the ground at full throttle. The eye stays two units from it and goes round it once in four seconds. It rises as it does, till it looks down on the ship after two seconds. |
| 4 | It sinks below the ship, twice as fast, and looks up after it. The stars are out above the clouds. |
| 7 | `blast4.wav`. |
| 8 | It stays where it is, and the ship flies away from it. |
| 8.5 | The ship's shield lights up, as when it is hit: that is the leap. The eye begins to turn. |
| 9 | The ship is gone. |
| 11 | The film, if there is one, and the next mission. |

## In our own program

For a [scripted movie](../src/standalone/stills.c), `--film NAME --shot FILE.png` takes the first frame.
Use `--run SECONDS` to advance through it or `--wav FILE.wav` for the whole soundtrack.
This uses a software renderer and can run without a display, Vulkan or a sound device.
Missing movies, short reads and failed writes return a failure status. The
[synthetic test](../tools/test_standalone_data.py) checks timing and output in a Unicode game folder.

- `src/engine/data/film.c` reads a film: its pictures and its sound, one after the other. `src/standalone/films.c` shows them, as
  large as the window has room for with their shape kept. The default doubles the picture along each axis by a curve
  through four pixels, and the graphics card does the rest. See [Cinematics](#cinematics) for the optional treatments.
- `src/engine/flight/cinema.c` has the two scenes. The ship, the battle and the ground are those of the flight, with nobody at the stick.
- `Esc`, `Enter`, `Space`, a mouse button or a controller's lower or right button goes past a film or a scene; any other key
  says so. `F10` opens the settings over it. Both wait while the window is not the one in front.
- **Settings > Picture > Films** leaves all of them out.
- What is different: after a lost mission **Try again** goes straight to the arrival, without the briefing. The menu stands between a won mission
  and the films of the next one. While it does, one hears the title's tune, as the original has it when it asks whether to try again.
- The films come from the `Story` folder, in the game's folder or in its `system`. A copy that was installed without them
  goes without; they are on the disc, in `system\Story`.

`openhellbender --film morbos1` plays one. Without a window `--film morbbrf --run 20 --shot FILE.png --wav FILE.wav` writes its
picture after 20 seconds and what is heard till then, and `--level MORBOS --scene leaves --run 3 --shot FILE.png` one of a scene.

## Cinematics

**Settings > Picture > Cinematics** controls the Story movies in the standalone player.
The **Films** switch still skips them. **Final picture** affects the 3D world.
**HD audio** still controls sound. Try F10 during a film to switch treatments on a paused frame.

| Setting | What the player displays |
| --- | --- |
| Original (default) | The usual 640 × 480 cubic interpolation of the original 320 × 240 picture. |
| Enhanced | A 1280 × 960 live filter. No pack or model needed. |
| Remastered | A matching private 1280 × 960 pack for each film. Any absent or incompatible pack falls back to Enhanced. |

[Playback](../src/standalone/films.c) fits all three pictures inside the window at 4:3.
A wider screen has bars at the sides. The original SMK supplies the audio, frame number,
and time per frame (0.06666 seconds on the CD). There are no invented intermediate frames.
A movie pack alone cannot play. If a picture is damaged, the player draws that frame
and the rest of the movie from the SMK. If the reader runs late, the player uses Enhanced
for the affected frames and resumes Remastered as soon as the data arrives. The Cinematics
help in F10 shows which one you see. Other sizes of SMK retain their usual presentation.

[Enhanced](../src/engine/data/film_scale.c) reduces small palette steps, holds isolated bright
points and thin straight lines, and interpolates along supported diagonals. The briefing
text and side panel bypass the noise filter. It cannot recover detail missing from the CD.

To try a single setting without changing the saved preference, use any of these commands.
Append `--game FOLDER` if the player needs help finding the archives.

```sh
openhellbender --film MORBIN --cinematics original
openhellbender --film MORBIN --cinematics enhanced
openhellbender --film MORBIN --cinematics remastered --audio hd
openhellbender --film MORBBRF --film-pack "/path/to/cinematics"
```

The normal folder is `cinematics` beside the engine. `OHB_FILM_PACK` selects
another folder without enabling it. The Linux launcher also reads a single absolute path
from `film-folder.txt` beside the launcher if that variable is unset. `--film-pack FOLDER`
overrides both and selects Remastered for that run. Pack filenames use the uppercase
film stem, for example `cinematics/MORBIN.ohm` on a case-sensitive disk.
Choose Original to turn all movie enhancement off. Moving the pack away while
Remastered is selected leaves the live Enhanced filter on.

### Building a private pack

Only the [offline builder](../tools/upscale_films.py) needs Python, FFmpeg and the model.
Keep the output, virtual environment and model outside Git. Keep your own Story files
in place. Do not distribute the generated pictures with the player.

1. Install Python 3.10+ and FFmpeg 5.1+ or use the bundled FFmpeg provided by
   `imageio-ffmpeg`. In your Python environment run
   `python -m pip install numpy opencv-python-headless pillow ncnn imageio-ffmpeg`.
2. From Xintao Wang's [Real-ESRGAN v0.2.5.0](https://github.com/xinntao/Real-ESRGAN/releases/tag/v0.2.5.0),
   use the `realesrgan-ncnn-vulkan-20220424-windows.zip` archive. Extract **only**
   `models/realesr-animevideov3-x4.param` and `models/realesr-animevideov3-x4.bin`
   into the models folder, on either system. The builder checks their SHA-256 hashes.
   No executable from the archive is needed. The builder never downloads or uploads anything.
3. Try one short film, then run the same command without `--film MORBIN` for all 32.
   Substitute your own paths. The output may take several GiB and hours on a CPU.
   By default one model thread runs on the CPU. `--gpu 0` selects the first Vulkan device.

```sh
python tools/upscale_films.py "/path/to/system/Story" "/path/to/cinematics" --models "/path/to/models" --film MORBIN
python tools/upscale_films.py "/path/to/system/Story" "/path/to/cinematics" --models "/path/to/models"
python tools/upscale_films.py "/path/to/system/Story" "/path/to/cinematics" --verify
```

Completed films are checked and reused. Each new file is decoded in full before it
replaces a previous copy. Use `--replace` to rebuild one deliberately, `--reserve-mib N`
to check for N MiB of free space plus a 4 MiB buffer before each picture write,
and `--verify` for a read-only check. A failed or stopped
conversion can be restarted at film boundaries. Temporary `.part` files never play.

The builder treats the [4× video model](https://github.com/xinntao/Real-ESRGAN/blob/master/docs/anime_video_model.md)
as an estimate. It corrects the result toward each original picture's colours,
protects points of light and selected overlays, and tests motion in both directions
before allowing either adjacent picture to contribute. A cut or poor match rejects
that contribution. The briefing panel and cyan credit lettering use spatial interpolation.
After decoding the pack, the player draws those areas directly from the original
SMK to avoid compression around the letters. For maps, message cards and camera
displays, the player uses the colour of the border and the lettering that goes
with it. The border is visible even before the first letter appears, so typing a
word need not change the outline of the whole diagram. Without a border it looks
for short strokes in a repeated palette colour. It draws matching colours from
the SMK. This can miss small captions or treat a similar detail as lettering.
No face replacement or text generation runs.
Some texture, especially in dark scenes or fast movement, can still be inferred incorrectly.

### Storage and checks

[The reader](../src/standalone/movie_pack.c) accepts independent RGB [WebP](https://developers.google.com/speed/webp/docs/api)
pictures, one per SMK frame, in an `.ohm` file. The 32-byte header contains
`OHBMOV1` and a zero byte, then six little-endian 32-bit words giving width, height,
frame count, source byte count, source CRC-32 and index CRC-32. The index contains a
byte count and CRC-32 per picture, followed by the pictures in order. The engine
checks the source, index and file length, then checks each requested picture's bytes,
dimensions and format before display. Use your own trusted packs. The checksums
detect accidental damage and mismatches.

During live playback the player tries to read the [compressed SMK](../src/engine/data/film.c)
before the clock starts. All three modes can share that copy for pictures,
sound and the source check. It keeps one 320 × 240 movie at a time, up to
32 MiB, and releases it at the end of the movie. Larger files, low memory
and scripted captures in Original mode use direct file reads.

A background reader keeps up to four groups of compressed pack pictures in memory,
each at most 2 MiB. The first group loads before the soundtrack starts. Switching to
Remastered while paused starts at the current picture. During play a late group
never holds up the clock. Scripted captures wait for the actual pack pictures.
Small packs, very large individual pictures and systems without enough memory or a
spare thread use direct reads. Slow direct reads or slow decoding can still cost frames.

- With `-DOHB_STANDALONE_TESTS=ON`, CTest's `standalone_films` exercises the live filter,
  a paused switch, texture sizes, the clock and sound starts/stops using synthetic data.
  It also checks the edge and first stroke of a red and a green diagram before
  and after the other strokes appear.
  With WebP enabled it also jumps ahead of the reader, checks that the live picture
  still appears and verifies that the next capture uses the same open pack.
- `python tools/test_standalone_data.py PROGRAM` tests two coloured frames, a missing
  pack, incorrect dimensions, damaged pictures, file lengths, a different source and Unicode paths.
  A seven-picture file exercises reusing a read-ahead slot, closing early and
  switching to Enhanced on a damaged last picture.
- `python tools/test_upscale_films.py` runs the builder tests in its Python environment
  without the model, an original game or a GPU.
- `test_standalone_films GAME PACK MORBIN.SMK MORBBRF.SMK` reads every picture of
  those films through the player's own code and fails on fallback. It compares
  protected briefing panels and cyan credit ink against a full spatial pass. Supply more names
  to check other films. It also switches away and back near the start and three quarters
  of the way through each film, checking the clock, picture number and displayed pixels.

## What was checked

The Windows and Linux [film tests](../tools/test_standalone_films.c) read
all 32 private packs, 21,299 pictures. Each film produced the same rolling
picture checksum on both platforms. For example, the final credit sequence
reported `CREDITS.SMK 1028 frames 0ba6fcd9` with the local packs. Other
conversions can give different checksums. The tests compared the panels across
3,180 briefing frames and the cyan credit ink across 1,028 frames. They also
switched to Original and back twice per film. The 32 Original samples matched the
earlier player at 640 × 480. Use `--shot` and `--run` to compare a selected
frame, and `--wav` for a whole movie's audio.

Earlier checks of the original decoder and game scenes follow.

- All 32 films, 21,299 pictures and their sound, against [FFmpeg](https://ffmpeg.org/)'s decoder: every pixel and every sample the same.
  `tools/test_film.c --raw` writes them to compare again.
- `tools/test_film.c` makes a film of two pictures itself, reads it, and then 1,200 times with damage. CTest's `film`, no game files.
- All 32 through the program with sanitizers.
- The scenes next to the recompiled game's, picture by picture: the same places at the same seconds. CTest's `battle` has both in a made-up world.
- In a window: a new campaign with its seven films, past each of them; the settings over one; out of a jump zone, the menu, the next
  mission; the campaign's end with its credits.
