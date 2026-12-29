# OpenHellbender's own program

`openhellbender` flies through the worlds of Hellbender without `HELLBEND.EXE`: it reads
your copy's files and does the rest itself, on the graphics card. It is the [fourth phase
of the plan](roadmap.md#phase-4-standalone-started), and it has reached its milestones:
all 23 missions are there to fly, to fight in and to win, one after the other, from the original's cockpit, with their films, their sounds and their
music, and a flight can be saved at any time. Up to eight can [fight each other](multiplayer.md). To play the game as it was, take the recompiled one ([usage.md](usage.md)).

<table>
<tr>
<td width="43%"><img src="screenshots/own-chimera-1996.png" alt="The start of mission 14 in the original's picture, through the cockpit: a red sky over dark ground that ends in fog a little way ahead, and two specks in it"></td>
<td width="57%"><img src="screenshots/own-chimera.jpg" alt="The same place in OpenHellbender's own program, from behind the ship: hills, a base with towers on platforms, a paved field and more buildings beyond it, under the same sky"></td>
</tr>
</table>

The start of mission 14, in 1996 and here. The base was always there, in the fog.

<img src="screenshots/own-hoth.jpg" alt="The player's ship from behind, over the black and blue towers of a city in the snow: an explosion on a roof ahead, pieces flying off it, and the next rocket on its way. In the corners are the ship's hull, shield and energy, and what is left of its rockets" width="100%">

A gun on a roof in the city of mission 19, and the rocket that it was hit by.

<img src="screenshots/own-eyrie.jpg" alt="The player's ship from behind, firing, over a green sea and a lake: two islands of rock with bases on top float in the air, and a panel at the top says Destroy Target, 90, with an arrow to the left and the words of the objective below it" width="100%">

Eyrie, mission 4, with the first thing to do there. ([How the pictures were
taken](screenshots/README.md#openhellbenders-own-program))

## What it does now

- **All 23 missions' worlds**, from **New game > Begin at**: ground, boxes, caves, buildings,
  sky, fog, stars, rain, snow and lightning, lamps that light the caves and blink,
  textures that move, and ground that does: waves, lifts, gates.
- **The ship flies as the original's**, to the last bit of its numbers, and stops at walls
  as it did.
- **[From the cockpit](cockpit.md)**, as wide as the window is, with E.V.E. at the stick; with a small display of our own instead, or nothing (`I`); or
  from behind the ship (`O`). One can look to the sides and back. `M` opens a map.
- **All its weapons**, which do what they did: how fast a bolt is, what it takes from what it
  hits, whom a missile goes after and how sharply it turns. What has nothing left blows up, with the
  original's pictures, pieces and sparks, and lights up what is near. Doors and switches open to a shot. The
  turbo, the cloak, the energy that goes to the weapons or the shield (`,` and `.`), the missiles'
  next target (`V`), the headlight for the caves (`L`).
- **Who is against him does what he did**: fighters attack, break away when he gets behind them, and fall burning
  out of the sky; guns turn to where he will be; others lie in wait, lay mines in his way, ram him, come
  through the caves in a swarm, drive about on their roads. All [26 kinds](things.md) of the 23 missions, the
  guardians among them.
- **There is [something to do](objectives.md)**: each mission's objectives in their order, with an arrow and the distance at the top
  of the picture and a mark where it is. `Tab` goes to the next and `Shift+Tab` to the one before, `N` keeps the words there, and `B`
  drops a beacon. What is destroyed leaves weapons, repairs and energy to pick up.
- **A mission is won, failed or lost**, and a menu says so, with what was done of the list. After a victory one
  flies on into the next mission with the arms that are left; after the other two one can try again.
- **[The story](films.md)**: all 32 films in their places, before the campaign, between the worlds and at its end, and the two
  scenes that the game flies by itself, down to the ship as a mission begins and off into space from the jump zone. `Esc` goes past one.
- **[Saved games](saves.md)**: the flight as it is, with a picture of it, by name or with `F5` (`F9` goes back to it), and the campaign's place by itself.
  Those of the [original game](saves.md#from-the-original-game) go on, too.
- **The ship can be lost**: when its hull is gone it falls, or is gone at once, and then the mission is
  over. Four levels of difficulty, in **New game**.
- **[One hears it](sound.md)**: weapons, explosions, doors and whoever flies past, from where they are; thunder, some time
  after the lightning; the warning of a missile; the tune of each world, and of each guardian. E.V.E. says what she
  said, and it can be read too. **Settings > Sound** has how loud all of that is.
- **Keys, mouse and controller**, as in the recompiled game: the arrows, `X` and `Z` for the
  throttle, the mouse toward its mark. All in **Settings**.
  The [first connected controller](../src/standalone/input.c) steers, controls the menus and
  skips movies. Unplug it to switch to another connected controller.
- **It sees farther**: four times as far as in 1996 at first, up to seven times. Any size of
  window, full screen (`Alt+Enter` or `F11`), smooth edges with up to 8 samples, and
  light worked out for each pixel.
- **[Texture packs](textures.md)**, the recompiled game's: `hd` is on by itself if it is there. The level
  begins with the game's textures, and the pack's take their places as they are read.

- **[Multiplayer](multiplayer.md#playing)**. Up to eight pilots can fight in the three arenas of 1996, each against all or in teams,
  or fly [the campaign together](multiplayer.md#missions-together). The host can put bots in empty seats in either game.
  One's own ship answers at once, whatever the line is like.

## Final picture

**Settings > Picture > Final picture** starts at **Original**.

- **Clear** reduces shimmer on sloping surfaces in motion. The
  [world shader](../src/standalone/shaders/world.frag) takes four samples across
  each textured pixel with half-size gradients, keeping mipmaps and anisotropy.
  Color ramps and cutouts keep their original sampling.
- **Lifted** starts with Clear. A [final pass](../src/standalone/shaders/finish.frag)
  brightens shadow detail after the world resolves and before the cockpit, HUD
  and menus. It scales the color channels together and leaves black and white alone.
  The [renderer](../src/standalone/draw.c) uses one more color target for this
  pass and falls back to Clear if it cannot create it.

Both work with [texture packs](textures.md) and without multisampling. They leave
films alone. Try the rainy slopes in MORBOS, then the snow on HOTH. Use Original
if the extra texture samples cost too much on your graphics card.

Under **Settings > Picture > [Cinematics](films.md#cinematics)**, choose Original,
Enhanced for a live filter, or Remastered for private movie packs. The separate
**Films** switch decides whether to play the movies. Under **Settings > Sound**,
[HD audio](sound.md#hd-audio) works independently.
The [settings file](../src/standalone/host.c) stores `final_picture`, `cinematics` and `hd_audio`.
Command line overrides apply to the current run. Older settings files need no edits.

## Build and run

The [standalone agent](agent.md#standalone) uses this same executable over private pipes.
The `--agent` switch is for the Python and MCP clients. It begins a paused campaign
flight in `--mission N` (1–23). With `--state-only` it needs no graphics driver. To
capture pictures, let the client start the offscreen renderer. Regular play and
timed flights need none of those switches.

See [installation and upgrades](install.md) for the Windows installer, the portable ZIP
and the two source setup commands. A packaged game requires no build tools. It looks for
both archives in a single installation and skips incomplete candidates. You can also run
the engine directly.

```sh
cmake -S . -B ../build-standalone-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build ../build-standalone-linux
../build-standalone-linux/openhellbender --game /path/to/hellbender
```

```bat
py -3 tools\build_windows.py --standalone --install
..\build-standalone-windows\openhellbender.exe --game D:\Games\Hellbender
```

The game folder contains `GAME.POD` and `STARTUP.POD` directly or in `system` or `data`.
Without `--game` the search starts with the current folder and `game` below it, then
the program's folder and its `game` subfolder. If `HELLBEND.EXE` is present,
[E.V.E.'s words](sound.md#in-our-own-program) can be read from it as data. Setup leaves
that file behind. The graphics card needs Vulkan. Settings and [saves](saves.md)
stay beside the program when possible.

| Option | |
| --- | --- |
| `--help` | show the basic launch options, including where to put the archives |
| `--check-game` | check the two archive directories and all 23 mission entries, then exit without opening video or audio |
| `--level NAME` | begin there and not at the title: `MORBOS`, `HOTH2`, `SHIP`, ... |
| `--load FILE` | go on from this save, a `.ohb` or a [`.hel` of the original game](saves.md#from-the-original-game) |
| `--size 1920x1080` | the window's size, or the picture's |
| `--sight 4`, `--antialias 4`, `--textures hd` | for this run, not the settings'; a pack's name or folder, or `smooth` for the game's own textures |
| `--picture original`, `--picture clear`, `--picture lifted` | choose the [final picture](#final-picture) |
| `--cinematics original`, `--cinematics enhanced`, `--cinematics remastered` | choose the [movie presentation](films.md#cinematics) |
| `--film-pack FOLDER` | use a folder of private movie packs and select Remastered for this run |
| `--audio hd`, `--audio original` | choose [HD audio](sound.md#hd-audio) or the original mix |
| `--sound-pack FILE.pod` | use this sound pack and enable HD audio for this run |
| `--join ADDRESS` | to somebody's [game](multiplayer.md#playing): `192.168.1.5`, `example.org:2000`, `[2001:db8::5]:1996` |
| `--host NAME` | a game of one's own, and its fight at once, in `--level NETLVL1` to `NETLVL3`; `--serve NAME` the same without a window or a ship, until it is stopped |
| `--bots 3 --skill 2`, `--kills 10`, `--minutes 5`, `--teams`, `--port 1996`, `--internet` | what is hosted, and whether the router is asked to [let others in](multiplayer.md#the-way-in); skill is 0 to 3, and 0 kills or minutes are no limit |
| `--together --level MORBOS --difficulty 1` | with `--host` or `--serve`, the [campaign for several](multiplayer.md#missions-together) from that mission on. Add `--bots 3 --skill 2` for three wingmen. |
| `--name NAME`, `--ship 2` | who one is, in which of nine ships |

**Without a window**, for tests and pictures: `--shot FILE.png` draws one picture and ends.
`--run SECONDS` flies first, in steps of a 60th of a second, with `--hold NAME@FROM:FOR` for
what is held, in milliseconds (the names are `engine/data/controls.c`'s: `faster`, `left`,
`fire`, `viper`). `--start X,Y,Z,HEADING` begins the flight somewhere else, `--objective 5` as if
what comes before that one in the list were done, `--difficulty 0` to `3`
is this flight's, `--display` draws the display too, and `--wav FILE.wav` writes what one would hear. `--frames FILE` writes a picture for each 30th
of a second, 32 bits a pixel, one after the other, to make a film of it (`ffmpeg -f rawvideo -pix_fmt bgra -video_size 1280x720 -framerate 30 -i FILE -i FILE.wav`). Supply a positive `--run` duration in seconds for flight audio or frames.
In a [timed multiplayer flight](../src/standalone/fight.c), `--run` and `--hold` count steps flown
here. Joining a mission in progress starts the recording at zero. Replaying predicted
steps adds no extra frames.
A failed capture leaves the previous file in place. `--film NAME` is a film instead, and `--scene arrives` or `leaves` one of the [scenes](films.md#the-scenes). `--view cockpit`, `ship` (the same place without it) or `behind`; `--map 32` opens the map, so many cells wide; `--at X,Y,Z --look
PITCH,BANK,HEADING --tall 0.75` takes the picture from anywhere else. With `--host` it is a fight, by a clock of its own, in which nobody can join: the same each time, with
`--autopilot` for a program that flies one's own ship. In a [private campaign run](handoff.md#an-offline-flight-with-equipment-carried-forward)
it prints the result at the end of each mission and finishes at the last victory or the time limit, whichever comes first.
With `--port` or `--join` it goes by everybody's clock. On a machine without a
screen, `SDL_VIDEODRIVER=offscreen`.

## How it is made

`src/engine` is the game, in plain C: no Windows, no SDL, no memory of the original's. A piece
of it is written once and used twice: `src/replace` puts it into the recompiled game, where
a flight has to give the same numbers as the original's code ([replacements.md](replacements.md)),
and `src/standalone` flies with the same file.

| | |
| --- | --- |
| `engine/data` | the files: `.POD`, `.LVL`, heights, palettes, textures, models, what stands where, objectives, sounds, films |
| `engine/world` | a level as it is flown through: heights, caves, [collisions](#what-stops-the-ship), faces for the card, lamps, animations, weather |
| `engine/flight` | the ship's flight, the view from it, and the [scenes](films.md#the-scenes) that fly by themselves |
| `engine/battle` | [what is shot, what becomes of it](#the-battle), [what the things do](#the-things), and [what there is to do](#the-mission) |
| `engine/net` | [a fight's machines](multiplayer.md#between-the-machines): who hosts, who joins, and how all of them fly the same |
| `engine/sound` | [the mixer, the tunes, E.V.E.'s sentences](sound.md) |
| `engine/ui` | the menus, the [cockpit](cockpit.md), the small display, what is read of the others, and a ship as lines of light |
| `standalone/draw.c`, `pictures.c` | the picture, through SDL3's GPU interface (`shaders/`, SPIR-V), and its textures |
| `standalone/show.c` | what is in the picture besides the world: the ship, the things, shots, explosions |
| `standalone/instruments.c` | the cockpit's pictures out of `STARTUP.POD`, and the map's |
| `standalone/audio.c` | what is heard of a step, and the device |
| `standalone/films.c`, `saves.c` | [the films](films.md), one after the other; [saved games](saves.md) |
| `standalone/udp.c`, `party.c` | sockets; a fight with others, its worlds, and who hosts in the house |
| `standalone/router.c`, `gateway.c` | [the way in](multiplayer.md#the-way-in) from the internet |
| `standalone/lobby.c`, `fight.c`, `server.c` | multiplayer's screens; a fight from this machine's side; a house without a window |
| `standalone/input.c`, `host.c` | keys, mouse, controller; settings |
| `standalone/main.c`, `flying.c`, `view.c`, `options.c`, `stills.c` | the window and its loop; a flight's steps; what is seen of it; the command line; flights without a window |

**A picture.** The map is 128 × 128 cells of 8 units and goes round at its edges. Each 16 × 16
of them are one buffer of corners, made once, and a corner is 12 bytes; the vertex shader puts
each cell where it is nearest to the eye. All of a level's textures are one array, the clouds
among them, and what a face has is a number in a table of layers, so an animated texture or a
lamp that goes out is one changed number. With a pack the array has the size of the pack's
largest picture, up to 1024, or less where all of the level's would not fit into 768 MB; the
card scales the game's own up into it, and threads read the pack's (`pictures.c`). Models are drawn part by part, all of one part at once. The depth is
reversed, 1 near and 0 far.

**The steps** are a 60th of a second each, whatever the screen does, and a picture is drawn
between the last two.

### What stops the ship

`engine/world/collide.c` is the original's `0x4279B0`, `0x4277C0` and `0x427280`: a way from one place to
another, against the two triangles of a cell's ground, its box, the caves' floor and ceiling, walls
where those meet, and a box about each building. The ship is a cube of two units: from where it
was, eight ways to where its corners want to be, and it slides along what they hit. In the original's
answers a stack's leftovers have a say when a way goes along a plane (level flight over level
ground, say). There ours finds nothing, and in the recompiled game the original's code answers.
A way that goes very nearly along one meets it too far off for 32 bits. The original goes on with the low ones, and so do we:
until 29 December ours took it for a wall right there, and ships [stuck to some slopes](handoff.md#ships-that-stuck-to-slopes-29-december-2026).

### What moves

`engine/world/quakes.c` is the original's `0x4122A0`: ground, caves and boxes that rise and fall, in
a file of their own for each level (`DATA\*.QKE`). A ground quake moves a rectangle of the map's
corners between two heights, each corner on its own way: waves on water are hundreds of them, one for
each corner. A box quake moves one cell's box: a door, a lift, a gate. Some go for ever; others
wait for a shot, for an objective, or for another quake with a number, so that a switch opens
a door and shows by its colour whether it is open.

The world counts how often each patch of 16 × 16 cells has changed, and `draw.c` makes a patch's faces
again when it is in sight and its count is not the one that it knows. The collisions look at the
same heights, so there is nothing to tell them.

### The battle

`engine/battle` is bolts, missiles, mines, explosions with their pieces, sparks and smoke, the weapons and
the energy they take, what a thing loses when it is hit, and what the player does. Its lists have
the original's records, to the byte, so the same code steps the original's own memory in the
recompiled game ([how that is compared](replacements.md#the-battle)). What it cannot do itself, it asks
of a host: a number by chance, a sound, a light, what is in a shot's way.

`scene.c` is the host for our own program. It has the memory for the lists, makes the level's things out of
its files, and keeps a list of what was heard and lit in a step. A step goes in the original's order: the ship,
the ground that moves, what is in sight, the weapons' keys, bolts, explosions, missiles, pieces, then the things,
sparks, smoke, mines.

**Drawn** they are the original's too: a shot is a model with a picture that glows or changes, or a laser with
colours of its own ([the files' commands](renderer.md#display-lists)); `blast1.raw` to `blast16.raw` in the air, `bigex1.raw` to `bigex16.raw`
standing on the ground, sparks in two of the palette's ramps, a missile's smoke with `puff4.raw`, all from
`STARTUP.POD`, or from a texture pack. The original's light of a shot is one lamp more for a frame. Ours is
a list of up to 16 for each picture, the nearest, and each pixel adds them up.

### The things

[things.md](things.md) has what each kind does. In the code, `doings.c` steps one of them (the original's
`0x40BB00`) and has the small kinds; `gunners.c` is guns that turn, and shooting; `pilots.c` flying; `fighters.c`,
`lurkers.c`, `swarm.c` and `walkers.c` what goes on in the minds of the rest. `world/caves.c` knows which caves are in sight, and
through which one can fly.

As in 1996 only those within 80 units do anything. Ours sees four times as far and more, so one that flies grows out
of the distance within the last 8 of them, where the original had it come out of the fog. Buildings and guns are
there from afar.

### The mission

[objectives.md](objectives.md) has the kinds of objective and what one can pick up; `goals.c` and `gifts.c` do it in the original's
way. After each step `ohb_flight_end` says whether the mission is over, and `main.c` opens the menu for it. Into the next mission go
the arms (`ohb_player_goes_on`), and a mission that is flown again begins with a new pilot's, as in 1996.

### Light

A face has the sun's light by the way it looks, or only what is everywhere where the level's files
say it is in shadow. **Lamps** (`DATA\*.GLT`) are faces with a lamp's texture: each lights what is
within 45 degrees of straight ahead of it, as far as its kind reaches, and a cell or so around
it. The original adds that up at each corner of a face; the shader does it for each pixel, from
a list of the lamps that reach each cell, with the edge as soft as the original's came out.

## What was checked

- **The files:** the readers against the original's memory in all 23 levels
  (`tools/test_world_data.py`), about 1.7 million numbers: level file, heights, boxes, caves, textures'
  names, kinds of thing, things, models' boxes, objectives, and every lamp. In 12 levels nothing
  differs, and in the others only ground, boxes and flying things that have moved by then.
- **The flight:** the recompiled game with the engine's ship, heights and collisions in it ends the
  reference flights with the same data, and so do 120 random steps in two missions.
- **The collisions:** 3.6 million random ways in all 23 missions, 181,000 of which hit something: the
  original's 14 numbers every time (`tools/test_traces.py`). 4% were ones where its stack answers.
- **What moves:** 1,849 quakes in all 23 missions, for 103,500 steps with random shots among them: the
  same map, quakes and sounds as the original's after each ([replacements.md](replacements.md#quakes)).
- **Eleven hours of flight at random** through all worlds (`tools/test_flight.c`): the ship was never
  inside anything at the speeds that the game has. At nine times its speed, a word that one types, it was
  once.
- **The battle**: every call of 15 of the original's functions made twice, by its code and by ours, from the
  same memory, in all 23 missions, with random weapons, places and targets: the same memory after each.
  They call the others ([replacements.md](replacements.md#the-battle)). The things' beginnings, 1,758 kinds and 7,542 things, against the
  original's memory in all levels: models' boxes and middles are the same to the bit, but for the 57 models
  of moving parts, which are within 1/600 of a unit. Without game files, CTest's `battle`.
- **What the things do**: every call of `0x40BB00`, twice as well, in all 23 missions
  ([replacements.md](replacements.md#the-things)). Which cells of the caves one can fly through, against the original's memory in
  all levels: the same. Without game files, CTest's `things`.
- **What there is to do, and what one picks up**: the same twice over
  ([replacements.md](replacements.md#objectives-and-pickups)), and the lists that ours begins with against the original's memory in all
  levels ([objectives.md](objectives.md#what-was-checked)). `tools/test_campaign.c` does all 23 missions, one after the other, objective by
  objective: each can be won, by one, and by [several together](multiplayer.md#what-was-checked). Without game files, CTest's `goals`.
- **What one hears**: a tune's notes against a record of the original, to the bit, and where 102,612 sounds are and how loud, in all 23
  missions ([sound.md](sound.md#what-was-checked)). Without game files, CTest's `sound`.
- **The pictures**, beside the original's from the same place, at the start of all 23
  missions and in a lit cave: see the [comparison](#beside-the-original).

### Beside the original

With `--sight 1` the two agree in the ground, the boxes, the sky, the fog, the models and the light,
above and in the caves. The original's fog goes by depth, so that things at the picture's sides come
out of it as one turns; ours does with `--sight 1`, and goes by distance when it sees farther. The
original also leaves out what is more than 10 cells away, which its fog hides anyway.
