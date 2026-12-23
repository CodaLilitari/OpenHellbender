#!/usr/bin/env python3
"""Replacements against the original's functions, in the running game.

    test_both.py HOST GAME VA[,VA...] [FROM TO [SECONDS [SEED]]]

HOST is a program built with -DHELLBENDER_TEST_BOTH=ON (tools/test_both.c), GAME an
installed copy of the game. It goes to the missions FROM to TO, 1 to 23, each in
a game of its own, and flies about there for SECONDS, 20 of them, shooting at
what there is with all weapons. Each call of a function VA (hexadecimal, as in
docs/replacements.md) is made twice, by the original's and by ours, from the same
memory; what they leave there has to be the same, byte for byte. VA/N for one
with N arguments. A replacement that another one calls is there to be seen when
OHB_LIFTED names the other.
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


def start(a, mission):
    """A game that flies in this mission: another one when the last got stuck, as in a menu when he had crashed."""
    for attempt in range(4):
        game = ohb_agent.Game(a[0], a[1], lifted=os.environ.get('OHB_LIFTED'))
        try:
            for _ in range(90):
                if game.state()['in_flight']:
                    break
                game.step(1000, tap=['enter'])
            game.step(3000)
            if mission > 1:
                game.go_to_mission(mission)
            return game
        except RuntimeError as why:
            print('%d: %s, again' % (mission, why), flush=True)
            game.close()
    raise SystemExit('both: FAILED, mission %d does not start' % mission)


def counts(text, names):
    """What the program has said last of each function: calls, those that did something, those that differ, and those that cannot be compared."""
    said = {va: re.findall(r'\[both\] %06X: (\d+) calls, (\d+) that did something, (\d+) BAD, (\d+) left' % int(va, 16), text) for va in names}
    return {va: tuple(map(int, lines[-1])) if lines else (0, 0, 0, 0) for va, lines in said.items()}


def main():
    a = sys.argv[1:]
    if len(a) not in (3, 5, 6, 7):
        sys.exit(__doc__)
    first, last = (int(a[3]), int(a[4])) if len(a) > 3 else (1, 23)
    seconds, seed = int(a[5]) if len(a) > 5 else 20, int(a[6]) if len(a) > 6 else 1
    os.environ['OHB_BOTH'], os.environ['OHB_WILD'] = a[2], str(seed)
    names = [va.split('/')[0] for va in a[2].split(',')]
    chance, bad, total = random.Random(seed), 0, {va: 0 for va in names}
    for mission in range(first, last + 1):
        os.environ['OHB_BOTH_FROM'] = str(mission)
        with start(a, mission) as game:
            keys, held, tapped = ([k for k in some if k in game.keys] for some in (KEYS, HELD, TAPPED))
            over = 0
            for _ in range(seconds * 2):
                hold = ['fire'] * (chance.random() < 0.8) + [k for k in keys if chance.random() < 0.15] + [k for k in held if chance.random() < 0.05]
                game.step(500, hold, tap=[chance.choice(tapped)] if chance.random() < 0.3 else [])
                over = 0 if game.state()['in_flight'] else over + 1
                if over > 4:                    # crashed, or won
                    break
            text = open(game.log_path, errors='replace').read()
        found = counts(text, names)
        for va, (calls, _, wrong, _) in found.items():
            total[va] += calls
            bad += wrong
        print(mission, '; '.join('%s: %d calls, %d that did something, %d BAD, %d left to chance' % ((va,) + n) for va, n in found.items()), flush=True)
        if any(n[2] for n in found.values()):
            print('\n'.join([l for l in text.splitlines() if ('[both]' in l and not l.endswith('left to chance')) or l.startswith('    0')][:80]))
    never = [va for va in names if not total[va]]
    print('both: %s' % ('FAILED' if bad else 'nobody called ' + ', '.join(never) if never else 'ok'))
    return 1 if bad or never else 0


if __name__ == '__main__':
    sys.exit(main())
