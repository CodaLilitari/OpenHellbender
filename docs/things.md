# The things of a mission

A level's `.DEF` file lists its things: first the types, each with a kind, models, a gun, speeds
and distances, then where each thing stands. What a thing does is up to its type's **kind**. The 23
missions have 26 kinds, and this is what the original does with them, read from `0x40BB00` and
what it calls. The same code, in plain C, is `src/engine/battle`: [OpenHellbender's own
program](standalone.md) runs it, and so does the recompiled game, where it was [compared with the
original's](replacements.md#the-things).

## Who does something

Once a frame, `0x406650` goes through all things. One that is not **near** does nothing, is not
drawn, and cannot be hit. It is near when it is within 80 units of the eye, along x and along z, and

- both are above the ground or both in the caves, or there is a hole ahead through which one sees
  from the one into the other (`0x41A8C0`);
- if it is in the caves, one gets to its cell from the ship's, through cells within 10 of it
  (`0x475D70`).

What has a guardian's mark (`!NewAtakRet`, the third number) is there only while the objective is
a guardian. The things step one after the other, so each sees where those before it have just
gone, and is there for shots and for the others only after its own step.

No two are quite alike: by its number a thing belongs to one of four, which are up to half a unit
a second faster or slower, and it begins with a random part of its reloading time.

## Kinds

"Him" is the player; or his ship where it was last seen, while he is cloaked; or the friend of
kind 50 that he has to escort.

| Kind | In | What it does |
| ---: | --- | --- |
| 0 | all | Nothing: a building |
| 1 | IOWAH, ROID | A gun that turns all ways, to where he will be when its bolt gets there |
| 3 | JURASIC | A gun that turns to where he is, and shoots within 40 units |
| 7 | FLOAT, JURASIC, KREASH | A fighter (below), which one hears go by |
| 9 | all | A bunker: with nothing left it stays as a ruin, which has twice as much |
| 10 | all but ROID4 | A gun that only turns round |
| 11 | ROID3 | A gun that only turns up and down |
| 14 | FLOAT, HOTH, ROID, SHIP2 | Something with a gun on it, which turns as 1 does. It shoots the way that it stands itself |
| 17 | FLOAT, KREASH, MORBOS | A pod: once he is near it rises, 4 units a second, into the clouds, and is gone |
| 18 | ROID4 | A rock that falls out of the clouds, 64 units a second, blows up, and falls again somewhere near. What it hits is no more |
| 26 | KREASH3, ROID | Hangs in the air, goes up and down and turns: a rock, a mine |
| 35 | ROID3, SHIP | As 14, and turns |
| 47 | most but FLOAT and SHIP | Goes along a path (`.CRS`) on the ground, and shoots |
| 50 | IOWAH2, IOWAH3 | Flies along a path. At its end it has got away. A friend is one to escort |
| 51 | IOWAH2, ROID3 | A shuttle: rises for 4 seconds, flies to the end of its path, lands, waits 4 seconds, flies back |
| 52 | FLOAT | The same once, and then it flies into the clouds, and he has failed |
| 53 | HOTH, IOWAH, MORBOS, ROID, SHIP | A fighter |
| 54 | IOWAH3, ROID3 | A fighter that backs away from one who is slow and close, and blows itself up when it is hit then: a quarter of his hull within 32 units |
| 55 | FLOAT2, HOTH, ROID | Flies 24 units ahead of him and leaves a mine there, which lasts 8 seconds |
| 56 | HOTH, IOWAH, MORBOS, ROID | Comes down on him from the clouds, shoots from beside him, and goes up again |
| 58 | MORBOS | Waits at its place till he is near, comes at him, backs off while it shoots, and does not go far from its place. Within 4 units it blows itself up, for half his hull |
| 59 | FLOAT, HOTH2, JURASIC, KREASH3, MORBOS | The same in the caves. Up to four of a group wait at different heights |
| 60 | HOTH, IOWAH, MORBOS, ROID4, SHIP | The swarm (below) |
| 62 | SHIP2 | As 47, and leans as the ground does: the last guardian |
| 63 | IOWAH3, JURASIC3, ROID3 | A fighter that flies off into the clouds after 30 seconds |
| 64 | SHIP | A fighter that hides from a missile, for 5 seconds at most, and the missile loses it: a guardian |

### Flying

Most of what flies steers with `0x4944C0`. It looks at how far off its nose the place is that it
wants to get to, leans into the turn when it is fast and not almost there, and accelerates by 8
units a second each second till it has its type's speed. It keeps its own size away from the ground and from what is above, and those
that come within 8 units of one another push off to the sides. Shots turn it.

### A fighter's mind (`0x4967B0`)

| State | | Till |
| ---: | --- | --- |
| 200 | Attacks; from beside him it aims at where he will be, and does not fly faster than he does | nearer than its type's second distance, or nose to nose within 32 units: 201. Nearer than its tightest turn is wide: 2000 |
| 201 | Leaves, at least twice as fast as he flies, in wide turns | farther than its type's first distance: 200 |
| 2000 | Dodges, the same way, in tight ones | the same |
| 2008, 2009, 2011 | He is right behind it: it breaks to the left, the right or up, 16 units from him, twice as fast as he flies | at once: 2012 |
| 2012 | Goes there | it does not come nearer to that any more: 201 |
| 600 | Falls, burning. One in four does when it has nothing left | it meets the ground |

It shoots when it has him within 15 degrees of its nose, and nearer than the first distance.

### The swarm (`0x4999A0`)

They come through the caves, and gather about him: three at a time, the first at his place, the
others 8 units from it, one to each side. Which cells one can fly through is worked out when a level is loaded
(`0x4763D0`, `0x498F60`): those that are 5 units high at two corners, and not blocked by a
box. In each frame each of them looks for the way anew (`0x498FD0`), from cell to cell through the 21 × 21 about him, in one of four orders, so
that they do not all come the same way. Each comes to within 64 units, stays there and shoots; for every three seconds in which it has not
hurt him it comes 8 units nearer. Within 4 units it blows itself up.

In the original they lose their way after the first mission. It means to clear the map of cells for
each level, but clears another map twice instead (`0x4763DE` and `0x4763E0`), so that a level's cells
are mixed with those of all the levels played before it since the program was started; from the fourth
mission on hardly anything of it is right. Both our programs [clear it](replacements.md#repairs).

## Beginnings (`0x404F60`, `0x404E90`)

- On **Hard** everything has half as much again, on **Hellbent** twice as much. The rest is the same
  on all levels of difficulty; on **Easy** he feels half of what hits him.
- A model of parts has what its parts have, and the file's number does not count.
- The original has a function that brings in another fighter every four seconds while no more than one, two
  or four are near, by the difficulty (`0x406330`). Nothing calls it.
