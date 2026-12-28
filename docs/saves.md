# Saved games of our own program

[OpenHellbender's own program](standalone.md) saves a flight just as it is, and goes on with it: every thing, shot and
spark, doors on their way, lamps, the weather, and what chance will bring. The recompiled game saves as the original does, into
`data\*.hel`; the two do not read each other's yet.

| | |
| --- | --- |
| **Save game**, in the pause | under a name of yours, or over another one |
| `F5` or `Ctrl+S` | "Quick save", without leaving the flight |
| `F9` | back to it, without a question |
| "Automatic" | written as a new campaign begins and after each mission that is won: the next one, with the arms that he has |
| **Continue**, in the title | the newest of all of them |
| `Del` (`X` on a controller), in a list of them | deletes one, after a question |

They are in the folder `saves` beside the program, or, where nothing can be written there, in the one that the system has for such things
(`%APPDATA%\OpenHellbender`, `~/.local/share/OpenHellbender`), as `openhellbender.ini` is.

The [save list](../src/standalone/saves.c) shows the 48 most recent saves. It keeps the quick save
and automatic checkpoint available even if they are older. Earlier files stay on disk. **Continue**
takes the first entry. If you type a name already on the list, the [menu](../src/engine/ui/menu.c)
asks before replacing that save, including when only the capitalization differs.

[Loading](../src/standalone/main.c) checks the whole file before changing the flight.
A broken quick save leaves the current flight running. Try **Load game** and choose another save.
If a checkpoint is good, its difficulty applies from the start of the mission.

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

- [SDL file tests](../tools/test_standalone_host.c) include checksums, renamed files, cancelled
  writes and saves beyond the first page. [Menu tests](../tools/test_menu.c) exercise keeping
  and replacing a save by name. See the [release checks](release-checks.md) to run them.

- `tools/test_keep.c`, with the game's files: in each of the 23 worlds somebody flies and shoots at random, the flight is kept, and a new one goes on from the bytes.
  From then on both do the same, and every second what is kept of them is compared: 20 and 60 seconds before and after, three different ways, not a byte otherwise.
- The same with bytes that are damaged on purpose, 40 times in each world, with sanitizers: about half are refused, and nothing falls over with the others.
- CTest's [battle](../tools/test_battle.c) does it without game files. It also
  checks a switch watching box zero, an unknown link and an out-of-range link.
- In a window: a quick save, another one by name, back to each, on from the title, and one with a changed byte.
