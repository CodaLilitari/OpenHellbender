# Several who fly

What the game of 1996 does when up to eight people fly against each other over a local network, and what
[our own program](standalone.md) does instead. The recompiled game still plays as the original does.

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
window does not offer. The first is four times as large as one's own ship is from outside (`0x431158`), and that much easier to hit. A ship with less than a quarter of its hull flashes once a second, and one that is cloaked is not drawn at all (`0x435090`).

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
| Together | nobody is against anybody: for missions with several, which cannot be flown yet |
| Shots | 640 at a time instead of 256, and 96 missiles instead of 16: eight who hold the trigger down would not have had enough |

**A pilot who is a program** (`bot.c`) asks for what a player can ask for, at four levels of skill, and sees no one who is cloaked. He knows no way through caves: in `NETLVL2` he finds only who is in the same one.

## What was checked

- CTest's `match`, in a world made up: shots at rivals and friends, missiles and the cloak, who is counted for what, beginning again, being crushed, the end of a fight.
- Eight programs fly for two minutes in each of the three arenas and in `MORBOS`, in two flights with different cockpits, and one of them is taken back from its own bytes every second: the same sums of all that is in them throughout.
- One who flies alone flies as before: `tools/test_flight.c` gives the same to the last digit in all 23 worlds, and `tools/test_campaign.c` in all but one, where he now
  feels it when he is crushed between the ground and a ceiling, as in the original (`0x429980`).
- The recompiled game with these files: its reference flights and its agent's give the same sums ([traces](traces.md)).
