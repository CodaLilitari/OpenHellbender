#!/usr/bin/env python3
"""The original's saved flights in our own program, and ours in the original.

    test_original.py HOST TEST GAME [FROM TO [SECONDS [SEED]]]

HOST is the recompiled game's 64-bit program, TEST the test_original that CMake
makes (tools/test_original.c), GAME an installed copy of the game. In each of the
missions FROM to TO, 1 to 23, the recompiled game flies about at random for
SECONDS, 20 of them, and saves with its own Ctrl+S. Then

- our program takes that up, and has to give it back to the byte;
- both go on from there with nobody at the stick, and are compared;
- our program flies on at random for as long and writes that as the original
  would. The recompiled game takes it up, and again both go on from there.

After two seconds the two ships have to be within a quarter of a unit, with the
same things alive and one in twenty of them elsewhere at the most. What goes by
chance differs: a hit jolts the ship some way or other, and then only the things
count. So does what a save does not have, such as the clock by which the parts of
some things move, a pterodactyl's wings for one: those are left out.
"""
import os
import random
import shutil
import struct
import subprocess
import sys

import ohb_agent
from test_both import KEYS, TAPPED

SHIP, CLOCK, STEP = 0x5B3830, 0x512688, 0x59D14C
GROUND, CAVES, CELLS = 0x73BCC0, 0x6BDFB0, 128
UNIT = 65536


class Recompiled:
    """The recompiled game, with its Ctrl+S and Ctrl+R, which go to data/flight.hel."""

    def __init__(self, host, game, mission, parts):
        self.parts = parts
        self.game = ohb_agent.Game(host, game, extra=("--save", "flight"))
        self.game.keys.update(ctrl=0x11, save=0x53, load=0x52)
        self.file = os.path.join(self.game.temp.name, "game", "data", "flight.hel")
        for _ in range(90):
            if self.game.state()["in_flight"]:
                break
            self.game.step(1000, tap=["enter"])
        self.game.step(3000)
        if mission > 1:
            self.game.go_to_mission(mission)

    def numbers(self, address, count=1):
        return struct.unpack(f"<{count}i", self.game.read((address, 4 * count))[0])

    def fly(self, chance, seconds):
        keys, tapped = ([k for k in some if k in self.game.keys] for some in (KEYS, TAPPED))
        for _ in range(seconds * 2):
            hold = ["fire"] * (chance.random() < 0.8) + [k for k in keys if chance.random() < 0.15]
            self.game.step(500, hold, tap=[chance.choice(tapped)] if chance.random() < 0.3 else [])
        if not self.game.state()["in_flight"]:
            raise RuntimeError("he is no longer flying")

    def save(self, to):
        os.makedirs(os.path.dirname(self.file), exist_ok=True)
        if os.path.exists(self.file):
            os.remove(self.file)
        self.game.step(300, ["ctrl"])
        self.game.step(300, ["ctrl"], tap=["save"])
        self.game.step(700)
        shutil.copyfile(self.file, to)

    def away(self, place):
        gaps = [a - b for a, b in zip(self.numbers(SHIP, 3), place)]
        gaps[0], gaps[2] = (((gap + (1 << 25)) & ((1 << 26) - 1)) - (1 << 25) for gap in (gaps[0], gaps[2]))   # the map goes round
        return max(map(abs, gaps)) / UNIT

    def load(self, path):
        """Up to the first frame in which that flight is there."""
        with open(path, "rb") as file:
            saved = file.read()
        place = struct.unpack_from("<3i", saved, self.at(SHIP))
        for n in range(40):                             # it shows by where the ship is, so that has to be somewhere else before
            if self.away(place) > 12:
                break
            self.game.step(500, ["accelerate", "up" if n % 2 else "left"])
        else:
            raise RuntimeError("the ship is stuck")
        os.makedirs(os.path.dirname(self.file), exist_ok=True)
        shutil.copyfile(path, self.file)
        self.game.step(300, ["ctrl"])
        self.game.step(100, ["ctrl"], tap=["load"], frames=1)
        for _ in range(2000):
            if self.away(place) < 1.5:
                break
            self.game.step(1000, frames=1)
        else:
            raise RuntimeError("the save was not loaded")
        self.head, self.since = saved[:112], self.numbers(CLOCK)[0]

    def at(self, address):
        where = 112
        for start, size in self.parts:
            if start == address:
                return where
            where += size
        raise KeyError(hex(address))

    def later(self, seconds, path):
        """Its memory that long after the load, as it would save it; and the frames since the last time, 1/65536 seconds each."""
        frames = []
        while self.numbers(CLOCK)[0] - self.since < seconds * UNIT:
            self.game.step(1000, frames=1)
            frames.append(self.numbers(STEP)[0])
        with open(path, "wb") as file:
            file.write(self.head)
            for start, size in self.parts:
                file.write(self.memory(start, size))
            ground, caves = self.memory(GROUND, 6 * CELLS * CELLS), self.memory(CAVES, 12 * CELLS * CELLS)
            for data, size, at in ((ground, 6, 0), (caves, 12, 0), (caves, 12, 2)):
                file.write(b"".join(data[(z * CELLS + x) * size + at:][:2] for x in range(CELLS) for z in range(CELLS)))
        return frames

    def memory(self, start, size):
        return b"".join(self.game.read((start + i, min(size - i, 1 << 16)))[0] for i in range(0, size, 1 << 16))


def beside(test, pods, theirs, path, folder, name):
    """Both from that save on; whether they stay together."""
    theirs.load(path)
    late = [os.path.join(folder, f"late{i}.hel") for i in range(2)]
    args = [part for i, file in enumerate(late) for part in (",".join(map(str, theirs.later(i + 1, file))), file)]
    done = subprocess.run([test, *pods, "beside", path, *args], capture_output=True, text=True)
    lines = done.stdout.splitlines()
    print("\n".join(f"  {name}: {line}" for line in lines), flush=True)
    if done.returncode or len(lines) != 2:
        return False
    word = lines[-1].split()                            # "after 2.00 s ship 0.001 hits 0 hull 65536 65536 alive 319 319 hurt 0 moved 0 of 319 goal 2 2 shots 0 0"
    ship, hits, hulls, alive, moved, all_of_them = float(word[4]), int(word[6]), word[8:10], word[11:13], int(word[16]), int(word[18])
    hit = hits or abs(int(hulls[0]) - int(hulls[1])) > UNIT // 100
    return (ship <= 0.25 or hit) and alive[0] == alive[1] and moved * 20 <= all_of_them


def main():
    a = sys.argv[1:]
    if len(a) not in (3, 5, 6, 7):
        sys.exit(__doc__)
    host, test, game = a[:3]
    first, last = (int(a[3]), int(a[4])) if len(a) > 3 else (1, 23)
    seconds, seed = int(a[5]) if len(a) > 5 else 20, int(a[6]) if len(a) > 6 else 1
    pods = [os.path.join(game, "system", name) for name in ("GAME.POD", "STARTUP.POD")]
    test = os.path.abspath(test)
    parts = [(int(line.split()[0], 16), int(line.split()[1])) for line in subprocess.run([test, "parts"], capture_output=True, text=True, check=True).stdout.splitlines()]
    bad = []
    for mission in range(first, last + 1):
        for attempt in range(5):                        # he may crash, or get stuck: then with other luck, and not for so long
            chance = random.Random(f"{seed} {mission} {attempt}")
            theirs = Recompiled(host, game, mission, parts)
            folder = theirs.game.temp.name
            saved, ours = os.path.join(folder, "saved.hel"), os.path.join(folder, "ours.hel")
            try:
                theirs.fly(chance, max(seconds * (5 - attempt) // 5, 1))
                theirs.save(saved)
                whole = subprocess.run([test, *pods, saved], capture_output=True, text=True)
                print(f"mission {mission}: {whole.stdout.strip().split(': ', 1)[-1]}", flush=True)
                ok = not whole.returncode
                ok &= beside(test, pods, theirs, saved, folder, "the original's")
                ok &= not subprocess.run([test, *pods, "on", str(seconds), str(seed + mission), saved, ours]).returncode
                ok &= beside(test, pods, theirs, ours, folder, "ours")
                break
            except (RuntimeError, FileNotFoundError) as why:
                print(f"mission {mission}: {why}, again", flush=True)
            finally:
                theirs.game.close()
        else:
            ok = False
        if not ok:
            bad.append(mission)
    print(f"original: {'FAILED in ' + ', '.join(map(str, bad)) if bad else 'ok'}")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main())
