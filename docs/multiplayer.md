# Several who fly

What the game of 1996 does when up to eight people fly against each other over a local network, and what
[our own program](standalone.md) does instead, where they can also fly the campaign together. The recompiled game still plays as the original does.

<img src="screenshots/own-fight.jpg" alt="Box Forest from behind the player's ship: rockets fly between large steel boxes at two ships ahead, with the names Ada and Clio over them, under a violet sky. At the left is who has destroyed whom" width="100%">

Box Forest, against seven bots. ([How the pictures were taken](screenshots/README.md#openhellbenders-own-program))

## Playing

**Multiplayer** in the title of [our own program](standalone.md): up to eight in one of the three arenas of 1996, each against all or in teams, over the network or against bots.
Or all of them together, [through the campaign](#missions-together).

<img src="screenshots/own-lobby.png" alt="The room before a fight: arena, teams, how it is won and bots on the left; on the right the pilots with the colors of their teams, and the chosen ship as lines of green light" width="100%">

- **Host a game**: the arena, what wins, how many bots and how good they are. Whoever is in the same house finds the game under **Join a game**. Anybody else types the host's address, which this screen shows.
  It listens at UDP port 1996 (`host_port` in `openhellbender.ini`, or `--port`), and Windows asks the first time whether it may.
- **Over the internet**: with **Who can come in > The internet too** the game asks the host's router to [let the others in](#the-way-in), and the room before the fight shows the address to give to them (**Copy the address**).
  Where the router does not do that, it has to be told by hand to pass the port on to the host's machine, and the room says so.
- **Whoever comes later** flies right in. When all eight seats are taken and one of them by a bot, that one makes room.
- **In teams** the smaller one gets who comes; he may change over. The arrow and the map know where one's own side is.

| Key | |
| --- | --- |
| `Enter`, `F5` | say something to all of them |
| `F6` to `F12` | say one of seven things that are said often |
| `Tab`, `Shift+Tab` | the arrow points to the next of them, or the one before; at first it is whoever is nearest. In a mission it is the next objective |
| `N` | who has destroyed how many; in a mission also what you are to do now, in full |
| `Esc` | another ship or team, the settings, a new ship for this one, and out of it. The fight goes on meanwhile. In a mission: what is still to be done |
| fire | while one has no ship: another one, after a second and a half |

**A house that is always open** needs no window, no graphics card and no player: `openhellbender --game FOLDER --serve "Friday night" --level NETLVL3 --bots 3 --kills 20`, until `Ctrl+C`; with `--internet`
it asks the router too. It rests while nobody is there. Two who fought two bots cost it 13 MB and 3% of a processor here. `--host NAME` and `--join ADDRESS` go straight into a fight with a window ([all options](standalone.md#build-and-run)).

### Missions together

In 1996 one flew the campaign alone. Here up to eight can: **Who against whom > Nobody: missions**, and then which mission to begin with and how hard it is to be. When it is won the next one comes by itself, and each goes on with
what he has left.

- **One list for all.** What one of you does is done for all, and whoever was after the same goes on to what is next. Who presses nothing goes where the others go; with `Tab` you go for something else, so that you can share it out.
- **The way in.** When one has gone down into the caves the others are after the next objective too, but their arrow points to the tunnel until they are down themselves; and up the same.
- **Where time runs out**, it does so for all of you, and that objective is everybody's.
- **What lies there** is for each of you once: nobody takes anything away from another. A message pod is one for all, and a part of the super weapon is everybody's as soon as somebody has it.
- **A ship is lost:** another one after five seconds, where the mission began, as long as one of you still flies. When nobody does, the mission has failed, as it has when time is up or a friend is lost whom you were to keep safe. Then it begins once more, with what a new pilot has.
- **It is won** when the first of you is at the jump zone.
- **A beacon** (`B`) is an objective for the others too, and a mark on their maps: *come here*. The map also shows where the others are, and their names stand over their ships, through hills and walls.

**Wingmen.** Choose **Bots** and **How good they are** when hosting or in the room before takeoff. A bot follows the nearest player
still flying and helps in a fight. When time is running out it heads for the objective. You can leave the seats free with zero bots.
A player can take a bot's seat in a full game. Skill runs from 0 to 3.

To host the first mission with three wingmen, run
`openhellbender --game FOLDER --host "Friday night" --together --level MORBOS --difficulty 1 --bots 3 --skill 2`.
Use `--serve` in place of `--host` for a host without a ship or a window.

## In 1996

`multiplayer` (`0x5B3340`) is 0 when one flies alone, 1 for Dogfight, 2 for Team Dogfight and 3 for Base Defender. Code for all three is there, but the
retail game's window for a new game offers only the first: one of three planets (`NETLVL1` to `NETLVL3`), how many may play, a callsign and one of eight ships.
Each player has a number (`0x503C68`) and two records of 0x70 bytes: from `0x667110` who he is and how often he was destroyed and destroyed others, from `0x667530` where his ship is and how it is.

**Everybody is right about his own ship.** Eight times a second a machine sends where its ship is, how it lies, turns and flies, its hull, and whether it was just hit
(`0x431430`, message 1 of 24; the table is at `0x434B6C`). The others show it going on from there. There is no host's word on anything:

- **A shot counts where it was fired.** The shooter's machine alone looks whether a bolt is within the size of a ship along all three axes
  (`0x435770`), as it sees that ship. Then it draws an explosion of size 60,000 there and sends message 6, so much harm. What more it does to him within a second
  waits and goes with the next one (`0x667DC0`, `0x667510`).
- **The one who is hit** takes it from his shield and hull as from anything else, and feels nothing more for a second. When that was the end of him he says who it was (message 9), and both are counted.
- Missiles that hurt what is near do so to all others within reach (`0x435A20`), and so does a ship that flies into another one (`0x437230`).

So with 100 ms between two machines one hits where the other one was, and he is hit where he is not any more.

**The rules.** The more play, the more one begins with: five Dead-On rockets and one Viper for each player, ten mines, the turbo half full, half the ship's energy, a quarter in guns and shield (`player_begin`).
There is less in what one picks up than in the campaign, six rockets for 20, four Vipers for 20, two Scorchers for five, two Legions for ten, and it is there again after two minutes, with a flash. There is no ship that falls: it is gone at once,
and five seconds later one has another. The first time one begins at the arena's place with one's own number (each has eight), later at any of them by chance (`0x4739B0`).
The list goes by two points for each whom one has destroyed, less one for each time that it was oneself (`0x434C10`; by teams `0x434EF0`).

**What flies there.** The others' ships are `ship.bin` and `netship2.bin` to `netship9.bin`: Hellbender, War Hammer, Nemesis, Sun Fire, Sand Tiger, Behemoth, Silver Hornet, Deathbringer, and a ninth, Bounder, that the
window does not offer: by its shape it is a motor home, wheels and all. The first is four times as large as one's own ship is from outside (`0x431158`), and that much easier to hit. A ship with less than a quarter of its hull flashes once a second, and one that is cloaked is not drawn at all (`0x435090`).

**The arenas** are levels like the others, without things to do: 15, 21 and 28 weapon bunkers that leave something each time, eight places to begin at, and in the second and third ground that moves. `NETLVL2` begins in caves.

## In ours

**One flight for all.** `src/engine/flight/match.c` flies up to eight ships in one world, in steps of a 60th of a second, and every step goes by nothing but what there was before it and what each of them asks: how far his stick is and which keys he holds, 9 bytes (`OhbAsk`). The same asks
give the same flight on every machine, to the last bit. What only one of them sees or hears is kept out of that: whose cockpit it is, the weather, sparks and pieces, which take their chances from numbers of their own.

**The same battle as in the campaign.** The code in `src/engine/battle` was written for one player, and its records are the original's, to the byte. With several, `ohb_as` makes one after the other of them "the player": his ship, arms and state go into the places that the code knows, and out again. So
a rocket, a missile's way or a turret does what it does in a mission, and the recompiled game goes on using the same files. New is only what they do to each other (`others.c`): the shooter's shots, his missiles after a rival (or not, while that one is cloaked), mines, ramming, who has destroyed whom.

**Rules** are the original's, but for these:

| | |
| --- | --- |
| Another ship | after five seconds, or a second and a half when he shoots; not within 80 units of a rival, if another place is free |
| A guest | nothing hurts him for his first two seconds, until he shoots |
| A fight is over | after so many of somebody's, or of his team's, or after so many minutes, if the host wishes; the next one begins 12 seconds later |
| Teams | up to four; what one does to his own team does nothing |
| Together | nobody is against anybody, and what is counted is what one has destroyed of the enemy's ([a mission for several](#in-ours)) |
| Shots | 640 at a time instead of 256, and 96 missiles instead of 16: eight who hold the trigger down would not have had enough |

**A mission for several.** The original's code for [objectives](objectives.md) (`goals.c`) knows one player, and stays as it is: `ohb_goals_several` calls it for each pilot in his turn, with what he is after, where that is from him, and how far. The list itself is one for
all, so whatever one step of it does is done: a gate opens, a guardian wakes, the ground moves. E.V.E. says to all what is about the mission, and to each what is about him alone.

The host runs [each bot](../src/engine/flight/bot.c) and sends its controls with the players' controls
([`settle`](../src/engine/net/session.c)). Pilots use the same controls as players. They steer by
[rooms and passages](../src/engine/world/ways.c), including in `NETLVL2`, and past the buildings in them. They can wait for a gate or leave the route
to shoot a switch. If a bot loses the route entirely or cannot get off a wall it can ask for a fresh ship at most twice per mission, one bot at a time and while
all the others fly. Ships destroyed in a fight still follow the usual rules. See [the tests and their limits](handoff.md#mission-bots).

## Between the machines

`src/engine/net`. The flight comes out the same everywhere from the same asks, so the machines send each other only those.

**The host settles, and nobody waits.** One of the machines is the host. Sixty times a second he takes what has come in for the next step, and that is what each of them has asked, for good. Who is late has asked for
what he asked before (`ohb_ask_on`), and what he pressed counts for the step after. The host tells all of them, and flies the step. So a player with a bad line has a bad flight, and the others do not notice.

**The others fly twice.** One flight, the truth, goes only by what is settled. The other one is ahead of it by as many steps as it takes for one's own asks to reach the host in time, and that is what one sees: one's own ship
turns at once, and the others go on with what they did last. When something else was settled than was thought, the flight ahead is made the truth's again, and flies those
steps once more, all before the next picture. A ship that was shown elsewhere goes over to where it is within a tenth of a second or so.

**How far ahead** is the host's to say: he counts how many steps too early each one's asks came, at the least, in every half second, and that one's clock goes a little faster or slower until it is one.

**Damage and doubt.** Each packet ends with a sum of its own (FNV-1a), and one that is not right counts as lost. What has to arrive (who is there, a flight, a line of talk) goes as letters, which are sent again until the other side has them (`post.c`).
All the rest is said again in every packet until it is known to have arrived, so that a lost one costs nothing. Once a second the sum of all that is in the truth is compared with the host's. If they were ever not the same, that machine would ask for the host's flight, and go on from there.

**Coming later** is the same: one gets the flight as it is at that moment, 120 to 330 KB, packed to 17 to 47 (`pack.c`, `ohb_match_keep`), and what is settled from then on. Before that each machine lets eight programs fight for two seconds by itself, and tells the host the sum. With other
game files, or a program that flies otherwise, it is another one, and he is told so at once.

**The door.** A stranger gets back a number that only the host can have made from his address, never more bytes than he sent, and is let in when he comes with it. So nobody can knock in another's name, and there is nothing to remember of those who only knock.

### The way in

A machine behind a router is not to be reached from outside until the router passes a port on to it. The host's program asks for that when he wants it (`standalone/router.c`, in a thread of its own; `gateway.c` has the words): by
NAT-PMP (RFC 6886) at the router that the system's routes name, and when nobody answers there, by UPnP. It asks for an hour at a time, and again when half of that is over. If somebody else in the house has the port, it takes the next one. When the game is over
the router has its port back; if the program could not say so any more, after that hour. (Some routers open a port only until they are told otherwise. There it would stay.)

The address that the others type is the one that the router says it has. When that is no public one, the router is behind another one, as with providers who share an address among several customers, and nobody can come in that way. For them
it would take a server that knows both sides. Nothing is asked of any machine but the router that answered, and of its answer only an address, a port and a path are read.

### How it goes

| Line to the host | One is ahead by | Each step is flown again | Comes in, goes out | The others' ships are off by |
| --- | --- | --- | --- | --- |
| in the house | 3 steps, 50 ms | 1 to 2 times | 3 and 2 KB a second | 0.1 units |
| 90 ms and jitter of 20, 2% lost | 9 to 10 | 6 | 7 and 3 | 0.2 |
| 180 ms and jitter of 80, 5% lost | 16 to 19 | 10 | 11 to 22 and 5 to 14 | 0.3 to 0.7 |

That is `tools/test_net.c` in the arenas, with three to six machines; the ships are 4 to 5 units in size. A step takes about a tenth of a millisecond.

## What was checked

- CTest's `match`, in a world made up: shots at rivals and friends, missiles and the cloak, who is counted for what, beginning again, being crushed, the end of a fight. And a mission of eight objectives: who is after what, a tunnel, a clock, beacons,
  what is picked up, lost ships, failing, winning, and what goes along into the next one.
- **All 23 missions, won by three together** (`tools/test_campaign.c GAME.POD STARTUP.POD 600 3`), each of them after something else as far as there is so much to do at once, and with what they had left from the one before.
- Eight programs fly for two minutes in each of the three arenas and in `MORBOS`, in two flights with different cockpits, and one of them is taken back from its own bytes every second: the same sums of all that is in them throughout.
- **The program**, two of them in windows on one machine, on Linux, and one for Windows under Wine with a host on Linux: a game found, or gone to by its address, the room, the fight, talk, leaving and coming back,
  the host ending the fight and then the game. Also with the address and undefined behaviour sanitizers in both. A house without a window, with two who come and go. The sums were the same each time. Without game files, CTest's `menu` and `display` have its
  screens and what is read in flight.
- **The way in**: `tools/test_router.sh` makes a house, its router and somebody far away out of three network namespaces. The router is miniupnpd 2.3.4, which many real ones have, with Linux' own address translation. By NAT-PMP and by UPnP, for the
  Linux program and the Windows one under Wine as the host: the port is passed on, somebody comes in by the router's address and flies, and afterwards the router has its port back. Also a router that speaks neither, one without a public address, a port that
  somebody else has, and a made-up router with odd manners. CTest's `gateway` reads what other routers write, and 50,000 times something spoilt.
- CTest's `net`, and the same with the game's levels (`test_net GAME.POD STARTUP.POD NETLVL3`): up to nine machines in one program, each with its own clock, frame rate and flight, over lines that hold packets up, lose them,
  double them and turn them round. They come and go, fall silent, stand still for seconds, get another address in the middle of it. Afterwards all have the same sums, and the flight ahead, taken back, is the truth to the last byte. With damaged packets, and with 60,000 of anything at all from somebody who is in, under the address and
  undefined behaviour sanitizers: nothing breaks. In the middle of it
  four simulated players and two host bots fly together. One bot stayed from the arena and one joined for the mission.
  The Windows run won `IOWAH` in 144 seconds with no losses. All four instances agreed on the win, carried their Dead-On
  ammunition into `IOWAH2` and agreed on checksums there. See [`together`](../tools/test_net.c).
- [Mission bot checks](handoff.md#mission-bots) include a fresh start on each level and a run through the caves of `NETLVL2`.
- One who flies alone flies as before: `tools/test_flight.c` gives the same to the last digit in all 23 worlds, and `tools/test_campaign.c` in all but one, where he now
  feels it when he is crushed between the ground and a ceiling, as in the original (`0x429980`).
- The recompiled game with these files: its reference flights and its agent's give the same sums ([traces](traces.md)).

**Not tried yet:** two real machines, a router that somebody has at home, and Windows' question whether the program may be reached.
