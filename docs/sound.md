# Sound

What one hears in Hellbender: how the original does it, read from its code and checked against what
it plays, and how [OpenHellbender's own program](standalone.md) does it (`src/engine/sound`, `src/standalone/audio.c`). The
recompiled game plays with the original's own mixer.

## Files

| | |
| --- | --- |
| `SOUND\*.WAV` | 332: 17 in `GAME.POD` (doors, switches, stations) and 315 in `STARTUP.POD`, most of them E.V.E.'s. Eight bits, one channel, 11,025 samples a second but for five of them |
| `MUSIC\*.MOD` | 15 tunes: the title's in `STARTUP.POD`, the others in `GAME.POD`. A level's file names its own, and an objective that is a guardian another |
| `HELLBEND.EXE` | which file each of E.V.E.'s 300 sentences is, and its words: 36 bytes each at `0x505C20` |

The loader (`0x41ECA0`) keeps each sound that it has read: 36 bytes from `0x674D80`, its name first, the rate at `+0x14`, the
length at `+0x18` and the samples at `+0x1C`.

## The original's mixer

A thread of its own mixes at 11,025 samples a second and hands the result to Windows, 2,048 bytes at a time (`0x46F750`,
[profile](profile-mission1.md)). It works in the tune's ticks, 58 a second in mission 1: the tune's notes (`0x451E30`), then where all sounds are
(`0x452580`), then the samples (`0x4532E0` in stereo, `0x452E60` in mono, `0x4537F0` for a surround decoder).

**32 channels** of 96 bytes from `0x655240`: the samples, how far it is in them (`+0x4`, 256ths) and how far it goes with
each of the mixer's (`+0x8`), whether it goes round (`+0x1C`), how loud it is left and right (`+0x30`, `+0x34`: 0 to 63), its place
(`+0x40` z, `+0x44` x, `+0x48` y; all three -1 in the cockpit), and what kind of sound it is (`+0x58`).

`0x41F0B0(name, kind, place)` begins one, and `0x41F030(name)` one in the cockpit. What is heard in the cockpit
already begins again instead of a second time. Of kind 1, his shots, and of kind 2, theirs, there is only ever one, so that
the next one takes the place of the last. The other kinds are 0 for explosions, 3 for what passes him, 4 for
what is near, 5 for the turbo, and 32 for E.V.E.

**How loud.** Straight in front of the eye both sides have half, 32 of 63. To a side it is two for every unit, so that from 16 units
on nearly all is on one side: half of the distance to the right in quarter units, held to 63, is taken from the left and
given to the right. Then all of it gets less with the distance, evenly, till nothing is left at 64 units. In the cockpit it is 63 on both sides.
While E.V.E. speaks everything else is half as loud, and she is twice as loud as in her files.

**The sum** of all sounds and the tune is held to 13 bits and a sign and loses its last six, since what comes out has eight.

## Tunes

They are Amiga modules with six channels (`6CHN`). Every note has its sample and its period; of the format's effects
the tunes use the volume (`C`), one tempo (`F`) and one jump (`B`) each. No sample goes round.

- A period of 428 is 8,264 samples a second: the clock is 3,536,900, where an Amiga's in Europe had 3,546,895.
- A sample that stands in a row without a note begins again with the last note, as loud as it is by itself, or as `C` says. Players for
  Amigas only change the volume there.
- Channels 1, 3 and 5 are on the left and half as loud on the right, and the others the other way round.
- A volume of 64 is played as 63.

With the game's disc in the drive the music came from its audio tracks instead (`0x44B4F0`). The recompiled game does the same with a
disc image that has them ([usage.md](usage.md)).

## E.V.E.

A sentence is up to three pieces: one or two files with their words, another sentence, a number, a time. `0x454460`
puts it together, sound and words, and `0x454730` says it. All that are said in missions are one file, but for those of weapons that one
picks up: "secured", a pause of a tenth of a second and which key brings them out.

If she is speaking already, only the words change. They stay for four seconds and one more for every 20 letters.

What she says and when: energy and hull that run low, what is picked up, what an objective's file says when it is done or near,
20 seconds left and the last ten of a time, and that all is done and the jump zone waits ([objectives.md](objectives.md)).

## Who else is heard

| | |
| --- | --- |
| each weapon, and each thing that shoots | its own sound, in its table |
| `whiz3.wav` | their bolts that pass near him |
| `exp1.wav` to `exp5.wav` | explosions |
| `flyby56.wav`, `60`, `80`, `81` | fighters that go past |
| `blast7.wav`, `engine4.wav`, `shut-dn7.wav` | the turbo: when it begins, while it burns, when it ends |
| `cloak-b.wav`, `uncloak2.wav`, `power-1.wav`, `buzz.wav` | the cloak; something picked up; nothing left to fire |
| `m-lock7.wav` | a missile is after him: round and round, with "Enemy Missile Lock" on the display |
| `warning.wav` | a guardian is ahead |
| `lghtng.wav`, `thun-c.wav` | lightning, as high as the eye, and its thunder from where it left the clouds, one second later for about 20 units |
| `text-2.wav`, `scrn2u.wav`, `scrn2d.wav`, `beep.wav` | the navigation computer writes; it opens and closes; a second less of a time that runs out |
| the quakes' and the models' files | doors, lifts, gates, and what [display list command 29](renderer.md#display-lists) names |

`scream1.wav` (things of kind 12), `electric.wav` and the taunts belong to things that no mission has, to films and to multiplayer.

## In our own program

`engine/battle/scene.c` and `engine/world/world.c` note what is heard and said in a step. `standalone/audio.c` gives it to
`engine/sound/mixer.c`, which mixes at 48,000 samples a second in floating point, and SDL3 has the device. The sounds are
where they were and as loud as they were. The rest is not as in 1996:

- **Between two samples** there is a curve through four of them; the original repeated the last one until it had the next, and what came out
  had 8 bits at 11,025.
- **Nothing clicks**: sounds change their place, end and get louder or softer within 10 ms, and a note that is cut off by
  the next one dies away in one or two.
- **What is too loud bends** instead of being cut off: nothing below three quarters of the greatest value changes.
- **She finishes her sentence.** The next one waits, for up to four seconds.
- **A pause holds the flight's sounds**, and the tune goes on. When another window has the keyboard, nothing is heard.
- **Settings > Sound** has how loud sounds and music are, whether E.V.E. is heard, and whether her words are shown. The music begins at 60%.

**Her words** are the game's when `HELLBEND.EXE` lies beside the archives or up to two folders above them, and only its table is read. Without it
the program knows the numbers that our own code uses, with words of ours, and what she says of an objective is heard but not shown.

`--wav FILE.wav`, with `--run`, writes what one would hear of a flight without a window, as seen by `--view`.

**Not there:** the disc's music, the settings for mono and for swapped sides (the mixer can do both), sound packs.

## What was checked

- **The tunes.** `tools/test_sound.c --as-1996` plays a tune's notes, as our player reads them, with the whole numbers that the original
  reckons in, and compares that with a record of the recompiled game (`--wav`). Mission 1's tune, four minutes of it, past
  its end and on from its beginning: 2,513,699 of 2,651,136 samples are the same, to the bit, from its first note on, and the others are where
  shots and explosions are heard as well.
- **Where sounds are and how loud.** For all of the 102,612 sounds from places in a flight through all 23 missions, 15,035 of
  them near enough to be heard, our numbers beside the original's after each call of `0x452580`: never more than 2 of 63 apart, which is what the
  original loses in whole numbers.
- **The files.** All 332 sounds and 15 tunes can be read, and each of the 273 sentences that has a file has one that is there:
  `test_sound GAME.POD STARTUP.POD HELLBEND.EXE`.
- **What asks for a sound** is compared with the rest of what the [replaced functions](replacements.md) do, since the channels are in the
  same memory.
- **Without game files**, CTest's `sound`: files that are cut short or nonsense, the notes of a made-up tune, sides, distances, the
  world's edge, a full house, the pause.
