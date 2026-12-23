#!/usr/bin/env python3
"""The engine's readers against the original's memory, in all 23 levels.

    test_world_data.py HOST GAME [FROM TO]

HOST is the recompiled game (build-linux/hellbender), GAME an installed copy of
Hellbender. It flies to the missions FROM to TO, 1 to 23, takes the game's memory
as each begins, and has tools/test_world_data.c, which it compiles with cc, read
the same level from GAME.POD and compare. The game has moved a little by then:
ground, boxes and caves that a quake moves, things that fly, objectives that
move with them, and the word on coming near one, which is said once. The test
lists those; nothing else may differ.

The files it takes are the game's, and go with the folder they are in at the end.
"""
import glob
import os
import struct
import subprocess
import sys
import tempfile

import ohb_agent

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LOW, HIGH = 0x4EB000, 0x784000                          # the program's static data
MOVES = ('cells differ', 'thing ', "objective's place", 'near sound')  # what a running game changes
SOURCES = ('tools/test_world_data.c', 'src/engine/world/*.c', 'src/engine/data/*.c', 'src/engine/math/angle.c',
           'src/engine/math/projection.c', 'src/engine/math/trig.c')


def take(game, base):
    """The static data, the kinds of thing and the things into base.bin, .types and .things."""
    data = b''.join(b for a in range(LOW, HIGH, 0x40000) for b in game.read((a, min(0x40000, HIGH - a))))
    word = lambda a: struct.unpack_from('<I', data, a - LOW)[0]
    name = data[0x666CDC - LOW:][:40].split(b'\0')[0].decode('latin1').split('.')[0].upper()
    things, types = game.read((word(0x50074C), word(0x781848) * 0x194), (word(0x500748), word(0x781850) * 0x298))
    for ending, what in (('.bin', data), ('.things', things), ('.types', types)):
        with open(base + ending, 'wb') as f:
            f.write(what)
    return name


def main():
    if len(sys.argv) not in (3, 5):
        sys.exit(__doc__)
    host, folder = sys.argv[1:3]
    first, last = (int(sys.argv[3]), int(sys.argv[4])) if len(sys.argv) == 5 else (1, 23)
    pod = [p for p in glob.glob(os.path.join(folder, '**', '*'), recursive=True) if os.path.basename(p).upper() == 'GAME.POD']
    if not pod:
        sys.exit('no GAME.POD in ' + folder)
    failed = 0
    with tempfile.TemporaryDirectory() as tmp:
        test, base = os.path.join(tmp, 'test'), os.path.join(tmp, 'memory')
        files = [f for s in SOURCES for f in sorted(glob.glob(os.path.join(ROOT, s)))]
        include = ['-I' + os.path.join(ROOT, 'src', 'engine', d) for d in ('data', 'math', 'world')]
        subprocess.run(['cc', '-std=c11', '-O1', *include, *files, '-lm', '-o', test], check=True)
        with ohb_agent.Game(host, folder) as game:
            for _ in range(90):
                if game.state()['in_flight']:
                    break
                game.step(1000, tap=['enter'])
            game.step(3000)
            for mission in range(first, last + 1):
                if mission > 1:
                    game.go_to_mission(mission)
                level = take(game, base)
                out = subprocess.run([test, pod[0], level, base], stdout=subprocess.PIPE, text=True).stdout.splitlines()
                strange = [l for l in out if l.startswith('  ') and 'have moved' not in l and not any(m in l for m in MOVES)]
                failed += bool(strange) or not out or 'checked' not in out[-1]
                print(mission, out[-1] if out else level + ': the test gave nothing', flush=True)
                for line in out[:-1]:
                    print('  ' + line, flush=True)
    print('world data: %s' % ('FAILED in %d levels' % failed if failed else 'ok'))
    return failed != 0


if __name__ == '__main__':
    sys.exit(main())
