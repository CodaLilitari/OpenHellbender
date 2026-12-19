#!/usr/bin/env python3
"""Compare two traced Linux hosts on identical private copies of a game install.

The short test covers a mission change. --campaign skips through all levels
without Story movies. --flight adds sustained steering and firing in software.
See docs/polygons.md and docs/spans.md for the inputs and limitations.
"""
import argparse
import collections
import filecmp
import os
from pathlib import Path
import subprocess
import sys
import tempfile

if __package__:
    from . import trace_compare
    from .private_game import SPAN_REPLAYS, span_inputs, stage
else:
    import trace_compare
    from private_game import SPAN_REPLAYS, span_inputs, stage

MODES = ("software", "d3d", "wide")
WATCH = ("611c18", "5112e8", "64fd20", "512664", "62d5e4")


def run(exe, root, source, ini, mode, campaign, flight=False):
    software = mode == "software"
    movies = mode == "wide" and not campaign
    stage(source, ini, root / "game", movies)
    replay = "flight" if flight else "campaign"
    seconds = SPAN_REPLAYS[replay] if campaign else 50 if movies else 39
    args = [exe, "--run", "--headless", "--mute", "--replay", "--start", "new",
            "--key", "0x0D@3", "--watchdog", str(seconds), "--frame-log", "run.frames",
            "--profile", "run.profile"]
    files = ["run.profile"]
    if movies:
        for t in range(6, 19, 2):
            args += ["--key", f"0x1B@{t}"]
    if campaign:
        args.extend(span_inputs(replay))
    else:
        args += ["--type", "IMSTUCK@31" if movies else "IMSTUCK@20"]
    for addr in WATCH:
        args += ["--trace-dword", addr]
    if flight:
        dumps = (578, 10000, 25000, 40000, 55000)
    elif campaign:
        dumps = (500, 5000, 15000, 25000)
    elif movies:
        dumps = (500, 1566, 1904)
    else:
        dumps = (500, 1879 if software else 1885)
    for frame in dumps:
        files.append(f"{frame}.bin")
        args += ["--state-dump", str(frame), files[-1]]
    if not software:
        files.append("run.d3d")
        args += ["--direct3d", "--d3d-log", files[-1]]
    if mode == "wide":
        files.append("run.ppm")
        args += ["--wide", "--hires", "1280x720", "--hires-shot", "41", files[-1]]
    env = os.environ.copy()
    env.pop("OHB_LIFTED", None)
    env.pop("OHB_TEST_POLYGON_PIPE", None)
    env.pop("OHB_TEST_SPAN_PIPE", None)
    env.setdefault("HLE_D3DTHREADS", "4")
    print(f"{mode} {root.name} ({seconds} virtual seconds)", flush=True)
    with (root / "host.log").open("wb") as log:
        result = subprocess.run(args, cwd=root, env=env, stdout=log,
                                stderr=subprocess.STDOUT, timeout=7200 if campaign else 900)
    if result.returncode != 4:
        print((root / "host.log").read_text(errors="replace")[-1200:], file=sys.stderr)
        raise RuntimeError(f"Expected the replay watchdog, got {result.returncode}")
    return files


def coverage(root, mode, campaign):
    rows, watched, _ = trace_compare.read_frames(root / "run.frames")
    if [int(x, 16) for x in watched] != [int(x, 16) for x in WATCH]:
        raise ValueError("Unexpected watch list")
    changes = []
    for ms, _, _, values in rows:
        level = int(values.split()[0])
        if not changes or changes[-1][1] != level:
            changes.append((float(ms) / 1000, level))
    totals = collections.Counter()
    changes.append((float(rows[-1][0]) / 1000, None))
    target = "004A9581" if mode == "software" else "004261F0"
    required = {"004597D0", "00437F90", target}
    if mode == "software":
        required.add("004A7C18")
    observed = collections.defaultdict(set)
    # Attribute only complete profile intervals inside a single level.
    start = end = 0.0
    with (root / "run.profile").open() as profile:
        for line in profile:
            if line.startswith("#"):
                continue
            fields = line.split()
            if fields[0] == "t":
                start, end = end, float(fields[1])
                continue
            hits = int(fields[1]) + int(fields[2])
            totals[fields[0]] += hits
            if fields[0] in required and hits:
                for (lo, level), (hi, _) in zip(changes, changes[1:]):
                    if start >= lo and end < hi:
                        observed[level].add(fields[0])
                        break
    levels = 23 if campaign else 2
    for level in range(levels):
        missing = required - observed[level]
        if missing:
            raise RuntimeError(f"Level index {level} lacks calls to {sorted(missing)}")
    if totals["0044BF80"] < levels:
        raise RuntimeError(f"Expected at least {levels} level loads")
    print(f"{totals['0044BF80']} loads, {totals['00437F90']} scans, "
          f"{totals[target]} calls to {target}, {totals['004A7C18']} textured spans")


def compare(options, mode):
    with tempfile.TemporaryDirectory(prefix="ohb-replay-") as temp:
        root = Path(temp).resolve()
        ref, new = root / "baseline", root / "candidate"
        ini = options.ini or options.game / "system/HELLBEND.INI"
        for exe, dest in ((options.baseline, ref), (options.candidate, new)):
            files = run(exe.resolve(strict=True), dest, options.game, ini, mode,
                        options.campaign, options.flight)
        if trace_compare.compare_frames(ref / "run.frames", new / "run.frames", sys.stdout):
            raise RuntimeError("Frame logs differ")
        for name in files:
            if not (ref / name).stat().st_size or not filecmp.cmp(ref / name, new / name, shallow=False):
                raise RuntimeError(f"Empty or differing {name}")
        coverage(new, mode, options.campaign)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path, help="earlier trace-enabled Linux executable")
    parser.add_argument("candidate", type=Path, help="new trace-enabled Linux executable")
    parser.add_argument("--game", type=Path, default=Path("game"))
    parser.add_argument("--ini", type=Path, help="override the initial HELLBEND.INI")
    parser.add_argument("--mode", choices=MODES, help="default covers all three")
    parser.add_argument("--campaign", action="store_true", help="long movie-free mission skip test")
    parser.add_argument("--flight", action="store_true",
                        help="software campaign with alternating turns, throttle and fire")
    options = parser.parse_args()
    if options.flight:
        if options.mode and options.mode != "software":
            parser.error("--flight exercises the software drawer")
        options.mode, options.campaign = "software", True
    if options.baseline.samefile(options.candidate):
        parser.error("Supply two different executable files")
    for mode in (options.mode,) if options.mode else MODES:
        compare(options, mode)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.TimeoutExpired) as exc:
        sys.exit(str(exc))
