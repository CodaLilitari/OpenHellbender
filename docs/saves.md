# Saved games of our own program

[OpenHellbender's own program](standalone.md) saves a flight just as it is, and goes on with it: every thing, shot and
spark, doors on their way, lamps, the weather, and what chance will bring. Flights that [the game of 1996 has
saved](#from-the-original-game) go on in it, too.

| | |
| --- | --- |
| **Save game**, in the pause | under a name of yours, or over another one |
| `F5` or `Ctrl+S` | "Quick save", without leaving the flight |
| `F9` | back to it, without a question |
| "Automatic" | written as a new campaign begins and after each mission that is won: the next one, with the arms that he has |
| **Continue**, in the title | the newest of all of them |
| `Del` (`X` on a controller), in a list of them | deletes one, after a question |
| `openhellbender --load FILE` | on from that one, without the menus |

They are in the folder `saves` beside the program, or, where nothing can be written there, in the one that the system has for such things
(`%APPDATA%\OpenHellbender`, `~/.local/share/OpenHellbender`), as `openhellbender.ini` is.

The [save list](../src/standalone/saves.c) shows the 48 most recent saves. It keeps the quick save
and automatic checkpoint available even if they are older. Earlier files stay on disk. **Continue**
takes the first entry. If you type a name already on the list, the [menu](../src/engine/ui/menu.c)
asks before replacing that save, including when only the capitalization differs.

[Loading](../src/standalone/main.c) checks the whole file before changing the flight.
A broken quick save leaves the current flight running. Try **Load game** and choose another save.
If a checkpoint is good, its difficulty applies from the start of the mission.

## From the original game

The game of 1996 and the [recompiled edition](recompiled.md) save with `Ctrl+S` into `NAME.hel`. **Load game** has these flights after our
own, the newest 40, with "(original game)" beside the mission. It finds them in the `DATA` folder beside the game's
files, or beside the folder `system` that they are in. The [Windows setup](install.md#bring-your-game-files) brings them along
from your old copy. You can also put them into our `saves`.

One goes on from there as it was: the ship and everything around it, what is done, weapons, energy, open doors, broken
lamps, a guardian's tune. We only read these files. They cannot be saved over or deleted here, and what
you save from then on is one of ours. **Continue** takes one only when there is none of ours.

Three things are not in such a file:

- **How fast the ship was.** It begins at rest and speeds up to its throttle by itself.
- **What you had as the mission began.** If you start the mission again, you have what you had in the save.
- **A picture.**

### What is in it

Every file has 1,342,616 bytes ([`hel.c`](../src/engine/data/hel.c)):

| Bytes | |
| --- | --- |
| 0 to 111 | the pilot's name and callsign (20 bytes each), `hellbender`, at 60 the file with E.V.E.'s voice, at 100 the mission from 0 on, its world and which of that world's missions it is, from 1 on |
| 112 to 1,244,311 | 69 pieces of the original's memory, in the order of the list that `0x41E420` makes: 500 things of 404 bytes, shots, rockets, blasts, pickups, the ship, objectives, lamps, sparks, the map, waves, doors, and many single numbers |
| 1,244,312 to the end | three times 128 × 128 heights of two bytes, by columns: the ground, and the floors and ceilings of the caves (`0x41E890`) |

`0x41EA80` writes it, and `0x41E9E0` reads it into a mission that has just begun. Our records of a flight are the original's to
the byte, so [`original.c`](../src/engine/flight/original.c) mostly has to find each one's place. A file of another size or
level, or one in which a number points at nothing that the level has, is refused.

## A file

`saves\NAME.ohb`: lines of text, an empty one, a picture (PNG, 480 × 270), the flight, and eight bytes that all the others add up to (FNV-1a, 64 bits).
A new file takes the place of an old one only when it is whole.

```text
OpenHellbender save 1
name=kresh 2
level=KREASH2
difficulty=1
when=1798046721
nanos=382000000
picture=167477
flight=244560
arms=65535 32768 ...
```

`when` still counts whole seconds. The optional `nanos` line orders saves made in the same
second. Earlier files count as zero nanoseconds. The [writer](../src/standalone/replace.h) closes
a separate file in the same folder before replacing the old one. Settings use the same approach.

`arms` is what he had when he came into the mission, all 78 numbers of `OhbArms`; it is missing for a new pilot. `flight` is 0 in an automatic
one, which is only a place in the campaign.

**The flight** is what `src/engine/flight/keep.c` makes of it, 180 to 550 KB: the records of the battle as they are, each part with its name and its size
before it, and of the world only what has changed since the level began. So it needs the same records and the same level. When a part is
missing or has another size, as it will be after some change of the program, or when a number points at something that the level has not, the mission begins again from
its beginning, with the arms of the first lines.

A switch learns which door to watch when it first sets it in motion.
[Single-player saves](../src/engine/flight/keep.c) now keep this link. In each
`quake` record the low byte of `ways` still holds the movement flags. The upper
bytes store the watched box's index plus one. Zero means unknown, as in older
saves. Those files still load, but a switch that already fired may need to fire
again to learn the link. Multiplayer snapshots keep their existing format.

## What was checked

- [`tools/test_original.py`](../tools/test_original.py), with the recompiled game, in all 23 missions, twice with other luck. It flies about
  at random for 20 seconds and saves with its own `Ctrl+S`. Our program takes that up and gives it back to the byte, and both go on for two
  seconds with nobody at the stick. Then 20 seconds of our own go the other way. In 88 of 92 such comparisons the two ships are at the same place
  to a thousandth of a unit, with the same hull. In the other four a hit had jolted one or both.
- [`tools/test_original.c`](../tools/test_original.c), with the game's files: a save of each mission, and eight copies of each that are damaged on
  purpose, with sanitizers. Of these 184, 66 are taken, and nothing falls over with them.
- [SDL file tests](../tools/test_standalone_host.c) include checksums, renamed files, cancelled
  writes and saves beyond the first page. [Menu tests](../tools/test_menu.c) exercise keeping
  and replacing a save by name. See the [release checks](release-checks.md) to run them.

- `tools/test_keep.c`, with the game's files: in each of the 23 worlds somebody flies and shoots at random, the flight is kept, and a new one goes on from the bytes.
  From then on both do the same, and every second what is kept of them is compared: 20 and 60 seconds before and after, three different ways, not a byte otherwise.
- The same with bytes that are damaged on purpose, 40 times in each world, with sanitizers: about half are refused, and nothing falls over with the others.
- CTest's [battle](../tools/test_battle.c) does it without game files. It also
  checks a switch watching box zero, an unknown link and an out-of-range link, and
  makes up a file of the original's, goes on from it, and has 15 wrong ones refused.
- In a window: a quick save, another one by name, back to each, on from the title, and one with a changed byte.
