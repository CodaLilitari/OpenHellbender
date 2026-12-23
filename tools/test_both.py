#!/usr/bin/env python3
"""Replacements against the original's functions, in the running game.

    test_both.py HOST GAME VA[,VA...] [FROM TO [SECONDS [SEED]]]

HOST is a program built with -DHELLBENDER_TEST_BOTH=ON (tools/test_both.c), GAME an
installed copy of the game. It goes to the missions FROM to TO, 1 to 23, and
flies about in each for SECONDS, 20 of them, shooting at what there is with all
weapons. Each call of a function VA (hexadecimal, as in docs/replacements.md) is
made twice, by the original's and by ours, from the same memory; what they leave
there has to be the same, byte for byte. VA/N for one with N arguments.
"""
import os
import random
import re
import sys

import ohb_agent

KEYS = ('left', 'right', 'up', 'down', 'roll_left', 'roll_right', 'accelerate', 'decelerate')
HELD = ('afterburner', 'cloak')
TAPPED = ('next_weapon', 'previous_weapon', 'valkyrie', 'dispersion', 'servo_kinetic', 'rapid_fire', 'dead_on_missile', 'viper_missile', 'cruise_missile',
          'cluster_missile', 'mirv_missile', 'guided_mirv', 'mine', 'missile_lock', 'change_view', 'power_to_shields', 'power_to_weapons', 'beacon', 'next_objective')


def go(game, mission):
    """To a mission: again when he was just falling out of the sky."""
    for attempt in range(4):
        try:
            return game.go_to_mission(mission)
        except RuntimeError:
            if attempt == 3:
                raise
            game.step(4000)


def main():
    a = sys.argv[1:]
    if len(a) not in (3, 5, 6, 7):
        sys.exit(__doc__)
    first, last = (int(a[3]), int(a[4])) if len(a) > 3 else (1, 23)
    seconds, seed = int(a[5]) if len(a) > 5 else 20, int(a[6]) if len(a) > 6 else 1
    os.environ['OHB_BOTH'], os.environ['OHB_WILD'] = a[2], str(seed)
    chance, bad, calls = random.Random(seed), 0, 0
    names = [va.split('/')[0] for va in a[2].split(',')]
    with ohb_agent.Game(a[0], a[1]) as game:
        for _ in range(90):
            if game.state()['in_flight']:
                break
            game.step(1000, tap=['enter'])
        game.step(3000)
        keys, held, tapped = ([k for k in some if k in game.keys] for some in (KEYS, HELD, TAPPED))
        for mission in range(first, last + 1):
            if mission > 1:
                go(game, mission)
            said, over = [], 0
            for _ in range(seconds * 2):
                hold = ['fire'] * (chance.random() < 0.8) + [k for k in keys if chance.random() < 0.15] + [k for k in held if chance.random() < 0.05]
                game.step(500, hold, tap=[chance.choice(tapped)] if chance.random() < 0.3 else [])
                over += not game.state()['in_flight']
                if over > 4:                    # crashed, or won: from the beginning
                    go(game, mission)
                    over = 0
            text = game.log(2000)
            for va in names:
                lines = re.findall(r'\[both\] %06X: (\d+) calls, (\d+) that did something, (\d+) BAD' % int(va, 16), text)
                if lines:
                    said.append('%s: %s calls, %s that did something, %s BAD' % ((va,) + lines[-1]))
            print(mission, '; '.join(said) or 'nothing yet', flush=True)
        text = open(game.log_path, errors='replace').read()
        for va in names:
            lines = re.findall(r'\[both\] %06X: (\d+) calls, (\d+) that did something, (\d+) BAD' % int(va, 16), text)
            calls += int(lines[-1][0]) if lines else 0
            bad += int(lines[-1][2]) if lines else 1
        if bad:
            print('\n'.join([l for l in text.splitlines() if '[both]' in l or l.startswith('    0')][:80]))
    print('both: %s' % ('ok' if calls and not bad else 'FAILED'))
    return 0 if calls and not bad else 1


if __name__ == '__main__':
    sys.exit(main())
