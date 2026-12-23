# What there is to do

A mission is a list of objectives, and it is over when one gets to its jump zone or has done them all. This is
what the 23 missions' lists have in them, what ends each kind, what one can pick up on the way, and what the game does when
a mission is won, failed or lost. It is what `src/engine/battle/goals.c` and `gifts.c` do, for the [recompiled
game](replacements.md#objectives-and-pickups) and for [our own program](standalone.md) alike.

## Objectives

`DATA\*.NAV` has a level's list (`0x470BD0` reads it), and `0x471DF0` looks once a frame at the present one, `[0x6283BC]`. A record
at `0x625140` has 256 bytes; `OhbGoal` in [battle.h](../src/engine/battle/battle.h) names its fields.

| Kind | In the missions | What it is | Done when |
| --- | --- | --- | --- |
| 0 | 179, in all 23 | things to destroy, up to 16 | none of them is left |
| 1 | 17 in 14 | a way down | he is under the ground, within 40 units of it |
| 2 | 61 in 22 | a checkpoint | he is within 40 units of it, at any height |
| 3 | 16 in 16 | the jump zone | he is within 15 units of it and up to 20 above it: the mission is won |
| 4 | 14 in 12 | a way up | he is over the ground, within 40 units |
| 5 | 5 in 4 | a guardian | it is destroyed |
| 6 | 23 in 23 | where the mission begins | at once |
| 7 | 69 in 23 | a gate in the list | all before it is done |
| 8 | 2 in 1 (FLOAT) | a place for a beacon | he drops one there, within 8 units: `B` |
| 9 | 23 in 23 | the end of the list | never: it only ends it |
| 10 | none | throws him somewhere else | |
| 11 | none | a beacon of his own | he comes back to it |
| 12 | 3 in 2 (IOWAH2, IOWAH3) | a shuttle to escort | it has got away; when it is destroyed, he has failed |
| 13 | 1 (MORBOS3) | a message pod | he has picked it up |
| 14 | 1 (ROID4) | one to destroy, and only that | it is destroyed: the mission is won at once |
| 15 | none | multiplayer's | |

**Gates.** `Tab` goes to the next objective that is not done and `Shift+Tab` to the one before, so what stands between two
gates can be done in any order. What is behind a gate is out of reach until everything before it is done. The files have the gates: the
loader would put one before a way down, a way up and a jump zone, and one after a way up, but 29 of
the 69 are called "Sync point: auto added" in the files already.

**Beacons.** Up to ten, each one more objective behind the end of the list; the eleventh takes the place of
the oldest. One has got back to it within 40 units, at 20 above or below it.

**Time.** Two objectives have to be done in time, from when they come up: IOWAH3's jump zone within 32.3 seconds and
SHIP2's last checkpoint within 38.9. E.V.E. says when there are 20 seconds left and counts the last ten. Then the mission has
failed. While the time runs, `Tab` does nothing.

**Guardians** are [there only while](things.md) the present objective is one: before that they are not seen, do
nothing and cannot be hit. The list says which music comes on for them.

**What it says.** Within 60 units the display's words get another colour, and within 80 E.V.E. says an objective's
sentence for being near, once. Each has another for when it is done.

**What it opens.** An objective that is done can set off [ground that moves](standalone.md#what-moves): a gate, a lift.

**With several** who [fly a mission together](multiplayer.md#missions-together), in our own program alone, the list is one for all of them. Each has a present one of his own, and a time that runs is everybody's.

Two slips of the original's are kept. A guardian's record gets the place of the level's first thing instead of its own, which
nobody sees, because the display goes by the guardian itself. And a line of text can have a space at its end.

## Pickups

What is destroyed can leave something, and one gets it by flying through it. How likely that is stands in the level's file. The
weapons bunkers, 1,207 in the 23 missions, are sure to leave what they hold, and the target camera says what that is.
`DATA\*.PUP` could put pickups into a level from the start, but only MORBOS3's has one: the message pod.

| | What it gives | Things that can leave it | On average |
| --- | --- | --- | --- |
| Rapid fire laser | 100 shots | 619 | 21% |
| Dispersion cannon | 100 | 136 | 72% |
| Sledgehammer rockets | 20 | 174 | 68% |
| Viper missiles | 20 | 602 | 34% |
| Scorcher missiles | 5 | 82 | 65% |
| Legion missiles | 10 | 298 | 47% |
| Independence missile | 1 | 102 | 78% |
| Hellion missile | 1 | 48 | 100% |
| Mines | 5 | 93 | 60% |
| Hull, a quarter, half or all of it | what is missing, up to that | 563, 110, 116 | 27%, 67%, 38% |
| Energy, a quarter, half or all of it | the same | 1,324, 442, 112 | 15%, 29%, 43% |

Hull and energy stay where they are when there is nothing to mend or to fill, and E.V.E. says so. The original's table
(models' names at `0x502288`) has seven more that no mission uses, turbo fuel and a cloaking device among them.

### The super weapon

Eight of the bunkers hold a piece of one more weapon. None of them is an objective, and all but the
fourth and the eighth are under the ground:

| Piece | Mission | Where (x, height, z) |
| --- | --- | --- |
| 1 | 1, MORBOS | 152, −40, 481 |
| 2 | 5, FLOAT2 | 488, −90, −360 |
| 3 | 7, IOWAH2 | −128, −28, −496 |
| 4 | 11, KREASH3 | 472, 40, −228 |
| 5 | 14, JURASIC3 | 344, −48, −496 |
| 6 | 18, ROID4 | 132, −50, −236 |
| 7 | 20, HOTH2 | −152, −94, −368 |
| 8 | 22, SHIP | 334, 4, −156 |

With all eight he has it, without end, for the rest of the campaign. It is a missile, slower than the
others, and four times in a frame everything within 16 units of it takes a quarter of its harm. The pieces are the bits of
`[0x62D634]`. They go with him from mission to mission, but a mission that is flown again begins with a new
pilot's arms, and without them (`0x426E90`; only ROID4's last fight leaves him the pieces).

## The end of a mission

- **Won** (`[0x5125C8]`): he is at the jump zone, or has destroyed the one of kind 14. **All done** (`[0x5125CC]`):
  nothing in the list is left, as in the seven missions without a jump zone. Then come the films, and the next mission with the
  arms that he has and a whole hull.
- **Failed** (`[0x512720]`): the time is over, the shuttle that he escorts is destroyed, or a transport that he should
  have stopped has got away. "Your mission failed" stands there for three seconds.
- **Lost**: his hull is gone, and five seconds have passed.

After the last two the game asks whether to try again. Before it asks, and between two missions, come the [films](films.md), and
from the jump zone the ship leaps away.

ROID4's last fight is won either way: with the hull the fight is over at once, he ejects (`eject.smk`), and the campaign goes on with
the arms of a new pilot and the pieces of the super weapon (`0x4825B3`).

## What was checked

- Every call of the five functions made twice, by the original's code and by ours, from the same memory
  ([replacements.md](replacements.md#objectives-and-pickups)).
- The lists that ours begins with, against the original's memory in all 23 levels: kinds, places, texts, times, sounds, things. The only
  differences are spaces at the ends of six texts, and one sentence that the original had already said.
- `tools/test_campaign.c` does the whole campaign in our own program, mission after mission, as somebody who can be anywhere and
  destroys whatever he hits: each of the 23 can be won, with every objective done in its turn.
- Without the game, CTest's `goals`.
