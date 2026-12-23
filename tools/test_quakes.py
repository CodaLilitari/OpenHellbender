#!/usr/bin/env python3
"""The engine's quakes, ground and boxes that move, against the original's, in the running game.

    test_quakes.py HOST GAME [FROM TO]

HOST is a program built with -DHELLBENDER_TEST_QUAKES=ON (tools/test_quake_live.c),
GAME an installed copy of the game. It goes to the missions FROM to TO, 1 to 23,
and prints what the probe says at the start of each: in how many steps something
moved, and how often the map was not the same after them, which has to be never.
"""
import re
import sys

import ohb_agent


def main():
    if len(sys.argv) not in (3, 5):
        sys.exit(__doc__)
    first, last = (int(sys.argv[3]), int(sys.argv[4])) if len(sys.argv) == 5 else (1, 23)
    bad, moved = 0, 0
    with ohb_agent.Game(sys.argv[1], sys.argv[2]) as game:
        for _ in range(90):
            if game.state()['in_flight']:
                break
            game.step(1000, tap=['enter'])
        game.step(3000)
        for mission in range(first, last + 1):
            if mission > 1:
                game.go_to_mission(mission)
            game.step(200)
            lines = [l for l in game.log(400).splitlines() if '[probe]' in l and 'quakes' in l]
            print(mission, lines[-1] if lines else 'nothing yet', flush=True)
            if lines:
                bad, moved = int(re.search(r'(\d+) BAD', lines[-1]).group(1)), int(re.search(r'in (\d+) of', lines[-1]).group(1))
    print('quakes: %s' % ('ok' if moved and not bad else 'FAILED'))
    return 0 if moved and not bad else 1


if __name__ == '__main__':
    sys.exit(main())
