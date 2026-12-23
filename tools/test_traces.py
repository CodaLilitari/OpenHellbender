#!/usr/bin/env python3
"""The engine's collision against the original's, in the running game.

    test_traces.py HOST GAME [FROM TO]

HOST is a program built with -DHELLBENDER_TEST_TRACES=ON (tools/test_trace_live.c),
GAME an installed copy of the game. It flies through the missions FROM to TO, 1
to 23, and prints what the probe says of each: how many ways it tried, how many
of them hit what, and how many answers differed, which has to be none. "unsure"
are those where the original goes by what its stack held.
"""
import re
import sys

import ohb_agent


def main():
    if len(sys.argv) not in (3, 5):
        sys.exit(__doc__)
    first, last = (int(sys.argv[3]), int(sys.argv[4])) if len(sys.argv) == 5 else (1, 23)
    bad, seen = 0, 0
    with ohb_agent.Game(sys.argv[1], sys.argv[2]) as game:
        for _ in range(90):
            if game.state()['in_flight']:
                break
            game.step(1000, tap=['enter'])
        game.step(3000)
        for mission in range(first, last + 1):
            if mission > 1:
                game.go_to_mission(mission)
            game.step(1500, ['accelerate', 'fire'])
            game.step(1500, ['left'])
            lines = [l for l in game.log(400).splitlines() if '[probe]' in l and 'traces' in l]
            print(mission, lines[-1] if lines else 'nothing yet', flush=True)
            if lines:
                bad, seen = int(re.search(r'(\d+) BAD', lines[-1]).group(1)), int(re.search(r'(\d+) traces', lines[-1]).group(1))
    print('traces: %s' % ('ok' if seen and not bad else 'FAILED'))
    return 0 if seen and not bad else 1


if __name__ == '__main__':
    sys.exit(main())
