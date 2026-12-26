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
  large as the window has room for with their shape kept, twice as wide and as high by a curve through four pixels each way, and
  the graphics card does the rest.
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

## What was checked

- All 32 films, 21,299 pictures and their sound, against [FFmpeg](https://ffmpeg.org/)'s decoder: every pixel and every sample the same.
  `tools/test_film.c --raw` writes them to compare again.
- `tools/test_film.c` makes a film of two pictures itself, reads it, and then 1,200 times with damage. CTest's `film`, no game files.
- All 32 through the program with sanitizers.
- The scenes next to the recompiled game's, picture by picture: the same places at the same seconds. CTest's `battle` has both in a made-up world.
- In a window: a new campaign with its seven films, past each of them; the settings over one; out of a jump zone, the menu, the next
  mission; the campaign's end with its credits.
