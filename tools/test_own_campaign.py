"""Fly all 23 missions with a local autopilot and three wingmen.

    python3 tools/test_own_campaign.py PROGRAM GAME

PROGRAM is the standalone openhellbender executable. GAME is the folder with
the player's files. This needs a graphics device, but opens no window or port.
The flight can take several minutes. --run also exits successfully when its
time limit is reached, even if the pilots are still on the first map.

A mission is lost when all four ships are down at the same time, or three
friends of theirs. The game then flies it again, and so may they, twice in
the whole campaign. The last line says how often. A flight that ends in the
middle of a mission is a pilot who got stuck.
"""

import argparse
import re
import subprocess
import sys
from pathlib import Path

LEVELS = """morbos morbos2 morbos3 float float2 iowah iowah2 iowah3
            kreash kreash2 kreash3 jurasic jurasic2 jurasic3
            roid roid2 roid3 roid4 hoth hoth2 hoth3 ship ship2""".split()
MAY_LOSE = 2


def check(text):
    """Check the host report in standalone/stills.c, including the time in the room between missions."""
    results = re.findall(r"^(\S+) (won|failed) at step (\d+) \(total (\d+)\)$", text, re.M)
    previous, wins, lost = 0, 0, []
    for i, (level, outcome, steps, total) in enumerate(results):
        if wins == len(LEVELS):
            raise ValueError("flight continued after the last mission")
        if level.lower() != LEVELS[wins]:
            raise ValueError(f"expected {LEVELS[wins]} after {wins} wins, got {level}")
        pause = 600 if i else 0
        if int(steps) <= 0 or previous + pause + int(steps) != int(total):
            raise ValueError(f"unexpected elapsed time on {level} at step {steps}, total {total}")
        previous = int(total)
        if outcome == "won":
            wins += 1
        else:
            lost.append(level.lower())
    if wins != len(LEVELS):
        raise ValueError(f"no win on {LEVELS[wins]} after {wins} wins and {len(lost)} losses")
    if len(lost) > MAY_LOSE:
        raise ValueError(f"lost too often: {' '.join(lost)}")
    if len(re.findall(r"^.+: \d+ destroyed, \d+ lost, hull ", text, re.M)) != 4:
        raise ValueError("expected four pilots at the end of the flight")
    samples = re.findall(r"^sum ([0-9a-f]{8}) of step (\d+)$", text, re.M)
    if len(samples) != 1 or int(samples[0][1]) != int(results[-1][2]) // 60 * 60:
        raise ValueError("missing or stale last one-second checksum")
    again = f", {' and '.join(lost)} flown again" if lost else ""
    return f"{wins} wins in {previous} steps{again}, last sum {samples[0][0]}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("program", type=Path)
    parser.add_argument("game", type=Path)
    args = parser.parse_args()
    try:
        run = subprocess.run(
            [str(args.program.resolve()), "--game", str(args.game.resolve()), "--host", "Practice",
             "--together", "--level", "MORBOS", "--difficulty", "1", "--autopilot", "--bots", "3",
             "--skill", "3", "--run", "20000"],
            timeout=1800, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            encoding="utf-8", errors="replace", check=False)
        print(run.stdout, end="", flush=True)
        run.check_returncode()
        print(check(run.stdout))
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(f"campaign test failed: {error}")


if __name__ == "__main__":
    main()
