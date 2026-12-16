# A profile of mission 1

Which of the game's lifted functions run, and how often, from the start into
mission 1's flight. It is the starting map for the renderer survey
([handoff](handoff.md), item 3): it says where the work is, not yet what it
is. Addresses are in the retail `HELLBEND.EXE`
([symbol map](../symbols/hellbender_retail.csv)); names get added as the
survey finds them.

## How it was made

A traced Linux build ([usage](usage.md#tracing)), the game as installed, a
scripted run with `--profile`:

```sh
BUILD_DIR=build-linux-trace CMAKE_ARGS=-DHELLBENDER_TRACE=ON ./build-linux.sh
K=""; for t in 6 8 10 12 14 16 18; do K="$K --key 0x1B@$t"; done
build-linux-trace/hellbender --run --headless --mute --start new \
    --key 0x0D@3 $K --watchdog 30 --profile mission1.prof
python3 tools/profile.py mission1.prof --phase "start=0:1" \
    --phase "intro movies=1:10" --phase "loading=10:12" --phase "movies=12:16" \
    --phase "flyover=16:18" --phase "flight=19:30" --top 12 --markdown
```

The phases come from screenshots taken in the same run: the intro movies
(Escape skips some), a loading screen with a progress bar, two more movies
and the mission's loading screen, the camera flying over the base in the 3D
engine, then the cockpit. The times are wall-clock seconds on a cloud
machine with two cores, in a traced build, so they move from run to run
(the handoff's deterministic replay is the fix): about 113 frames a second
in flight here.

## The phases

| Phase | Seconds | Functions | Calls a second | On the first thread |
|---|---:|---:|---:|---:|
| start (0–1 s) | 1 | 1001 | 395,504 | 100% |
| intro movies (1–10 s) | 9 | 150 | 4,593 | 100% |
| loading (10–12 s) | 2 | 313 | 1,373,908 | 100% |
| movies (12–16 s) | 4 | 160 | 5,339 | 100% |
| flyover (16–18 s) | 2 | 299 | 3,380,924 | 100% |
| flight (19–30 s) | 11 | 305 | 2,860,629 | 100% |


All but 0.2% of the entries are on the game's first thread. The other is
the game's sound thread: `0x439EB0` starts it at `0x46F750`, which mixes and
writes the sound buffers (`0x488FC0`) and sleeps 50 ms, until `[0x512634]`
is set. From the flyover on it runs the group entered about 58 times a
second (below), with `0x452550` under it, about 5,700 times a second.

- **The movies and the menus run almost none of the game's code**, about
  5,000 entries a second: Smacker playback is the runtime's
  (`runtime/win32hle/smack.c`), and the game waits in its message loop.
- **Loading** is four functions at `0x4AE960`–`0x4AEA60`, half of its 1.4
  million entries a second, with `0x4ABCF0` and `0x4ABD30` next.
- **The 3D engine** is the flyover and the flight: about 300 functions,
  close to 3 million entries a second; 117 of them start in the flyover and
  102 more in flight.

### flight

The 12 busiest functions:

| Address | Name | Calls a second | Share |
|---|---|---:|---:|
| `004A9581` | span_call | 530,067 | 18.5% |
| `004A7C18` | span_textured | 465,223 | 16.3% |
| `004ABDDC` |  | 143,362 | 5.0% |
| `0041BA40` |  | 127,075 | 4.4% |
| `0041BA30` |  | 127,075 | 4.4% |
| `0042A690` | vertex_transform | 123,022 | 4.3% |
| `004564B0` | dl_origin | 122,309 | 4.3% |
| `00437B20` |  | 76,774 | 2.7% |
| `0048B550` |  | 63,935 | 2.2% |
| `0048B1E0` |  | 59,510 | 2.1% |
| `0042BC10` |  | 59,509 | 2.1% |
| `004A76AC` |  | 51,125 | 1.8% |

102 functions no earlier phase entered.

Two functions, `0x4A9581` and `0x4A7C18`, take a third of flight's entries,
about half a million a second each: the call for each span of a polygon and
the textured span routine ([renderer survey](renderer.md#scan-conversion-and-spans)).

## Rhythms in flight

Functions entered in every second of flight about as often (within 15%)
show the game's clocks:

| Address | Name | A second | Fewest | Most |
|---|---|---:|---:|---:|
| `0043BA10` |  | 10.7 | 10 | 11 |
| `0049E340` |  | 10.7 | 10 | 11 |
| `004C7A73` |  | 10.7 | 10 | 11 |
| `004C8AD7` |  | 10.7 | 10 | 11 |
| `004C9344` |  | 10.7 | 10 | 11 |
| `004CC1FD` |  | 10.7 | 10 | 11 |
| `004CC53C` |  | 10.7 | 10 | 11 |
| `004DEEEC` |  | 10.7 | 10 | 11 |
| `004DF0D6` |  | 10.7 | 10 | 11 |
| `00488FC0` | sound_submit | 18.5 | 18 | 19 |
| `004CB264` |  | 21.5 | 20 | 22 |
| `004CBCF9` |  | 21.5 | 20 | 22 |
| `004DF27E` |  | 21.5 | 20 | 22 |
| `004C7AC0` |  | 42.9 | 40 | 44 |
| `004C8A7C` |  | 42.9 | 40 | 44 |
| `004E532F` |  | 42.9 | 40 | 44 |
| `00451E30` |  | 58.4 | 53 | 60 |
| `00452580` |  | 58.4 | 53 | 60 |
| `004532E0` |  | 58.4 | 53 | 60 |
| `00453D40` |  | 58.4 | 53 | 60 |
| `004AD4A0` |  | 58.4 | 53 | 60 |
| `004AD600` |  | 58.4 | 53 | 60 |
| `004C707D` |  | 64.4 | 60 | 66 |
| `004CB226` |  | 64.4 | 60 | 66 |
| `004C6FEC` |  | 274.3 | 255 | 289 |
| `004AD660` |  | 642.0 | 583 | 660 |
| `00452550` |  | 5719.6 | 5194 | 5880 |

Leads for the survey, not findings yet:

- **About 10.7 a second**: `0x43BA10` and `0x49E340`. `0x43BA10` makes
  virtual calls (`[eax+0xCC]`, `[eax+0xC8]`, `[eax+0x64]` ...), so it
  belongs to a C++ object. It is not the frame, as this page first guessed:
  the [renderer survey](renderer.md#the-frame) found the frame at
  `0x4811E0`, which is not on this list because its rate moves with the
  frame rate, about 113 a second here.
- **About 58 a second, on the sound thread**: `0x451E30`, `0x452580`,
  `0x4532E0`, `0x453D40` and `0x4AD4A0`, the sound mixer, under
  `0x488FC0`. (This page first guessed a simulation tick; reading
  `0x46F750` settled it.)
- **`0x488FC0`, about 18.5 a second**, calls `waveOutWrite`: the sound
  buffers, once each time the sound thread wakes from its 50 ms sleep.
- **`0x438620`, about 104 a second over 19–30 s**: it calls `BitBlt`,
  `StretchBlt` and `RealizePalette`, so it puts the picture on the window,
  once a frame. `0x46F160`, which reads `timeGetTime`, runs exactly as
  often.
