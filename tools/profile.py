#!/usr/bin/env python3
"""Read a --profile file (src/trace/profile.c): which lifted functions the
game enters, how often, in which part of a run.

    python3 tools/profile.py run.prof
    python3 tools/profile.py run.prof --phase menus=0:10 --phase flight=20:30
    python3 tools/profile.py run.prof --phase flight=20:30 --steady
    python3 tools/profile.py run.prof --series 0x43BA10,0x451E30
    python3 tools/profile.py run.prof --phase ... --markdown > profile.md

A phase NAME=T0:T1 takes the intervals that end after T0 seconds and by T1.
For each phase it prints the calls a second, the functions entered, the
busiest functions, and the functions no earlier phase entered. --steady lists
the functions entered in every interval of a phase a near-constant number of
times: the game's frame and tick rates show up there. Names come from the
symbol map (symbols/hellbender_retail.csv).
"""
import argparse
import csv
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_SYMBOLS = os.path.join(HERE, '..', 'symbols', 'hellbender_retail.csv')


def read_profile(path):
    """[(end_seconds, {va: (first_thread, others)})] in file order."""
    blocks, cur = [], None
    with open(path) as f:
        for n, line in enumerate(f, 1):
            p = line.split()
            if not p or p[0].startswith('#'):
                continue
            if p[0] == 't':
                cur = {}
                blocks.append((float(p[1]), cur))
            elif cur is not None and len(p) == 3:
                cur[int(p[0], 16)] = (int(p[1]), int(p[2]))
            else:
                sys.exit('%s:%d: not a profile line: %s' % (path, n, line.strip()))
    if not blocks:
        sys.exit('%s: no intervals' % path)
    return blocks


def read_symbols(path):
    names = {}
    if path and os.path.exists(path):
        with open(path, newline='') as f:
            for row in csv.DictReader(line for line in f if not line.startswith('#')):
                try:
                    names[int(row['address'], 16)] = row['name']
                except (KeyError, ValueError):
                    pass
    return names


def parse_phase(text):
    try:
        name, span = text.split('=', 1)
        t0, t1 = (float(x) for x in span.split(':', 1))
    except ValueError:
        raise argparse.ArgumentTypeError('a phase is NAME=T0:T1, in seconds: %r' % text)
    if t1 <= t0:
        raise argparse.ArgumentTypeError('%s: T1 must be after T0' % text)
    return name, t0, t1


class Phase:
    def __init__(self, name, t0, t1, blocks):
        self.name, self.t0, self.t1 = name, t0, t1
        prev = 0.0
        self.blocks = []
        for end, b in blocks:
            if t0 < end <= t1:
                self.blocks.append((end - prev, b))
            prev = end
        self.seconds = sum(d for d, _ in self.blocks)
        self.totals = {}
        for _, b in self.blocks:
            for va, (first, others) in b.items():
                a = self.totals.setdefault(va, [0, 0])
                a[0] += first
                a[1] += others

    def calls(self):
        return sum(a + b for a, b in self.totals.values())

    def first_share(self):
        c = self.calls()
        return sum(a for a, _ in self.totals.values()) / c if c else 0.0

    def per_second(self, n):
        return n / self.seconds if self.seconds else 0.0

    def steady(self, spread):
        """Functions entered in every interval about as often, steadiest first."""
        full = [b for d, b in self.blocks if d > 0.5 * max(x for x, _ in self.blocks)]
        if len(full) < 2:
            return []
        out = []
        for va in set.intersection(*(set(b) for b in full)):
            c = [sum(b[va]) for b in full]
            lo, hi = min(c), max(c)
            if hi <= lo * (1 + spread):
                d = [dur for dur, b in self.blocks if b in full]
                out.append((sum(c) / sum(d), lo, hi, va))
        return sorted(out)


def fmt_n(x):
    return '{:,.0f}'.format(x) if x >= 10 else '{:.1f}'.format(x)


def name_of(names, va):
    return names.get(va, '')


def report(phases, names, top, steady, spread, md, out):
    w = out.write
    if md:
        w('| Phase | Seconds | Functions | Calls a second | On the first thread |\n')
        w('|---|---:|---:|---:|---:|\n')
        for p in phases:
            w('| %s (%g–%g s) | %g | %d | %s | %.0f%% |\n' % (
                p.name, p.t0, p.t1, p.seconds, len(p.totals),
                fmt_n(p.per_second(p.calls())), 100 * p.first_share()))
    else:
        w('%-14s %8s %10s %14s %8s\n' % ('phase', 'seconds', 'functions', 'calls/s', 'first'))
        for p in phases:
            w('%-14s %8g %10d %14s %7.0f%%\n' % (
                p.name, p.seconds, len(p.totals), fmt_n(p.per_second(p.calls())),
                100 * p.first_share()))
    seen = set()
    for p in phases:
        busy = sorted(p.totals.items(), key=lambda kv: -sum(kv[1]))[:top]
        new = [va for va in p.totals if va not in seen]
        calls = p.calls() or 1
        if md:
            w('\n### %s\n\nThe %d busiest functions:\n\n' % (p.name, len(busy)))
            w('| Address | Name | Calls a second | Share |\n|---|---|---:|---:|\n')
            for va, (a, b) in busy:
                w('| `%08X` | %s | %s | %.1f%% |\n' % (
                    va, name_of(names, va), fmt_n(p.per_second(a + b)), 100.0 * (a + b) / calls))
            w('\n%d functions no earlier phase entered.\n' % len(new))
        else:
            w('\n== %s (%g-%g s): busiest\n' % (p.name, p.t0, p.t1))
            for va, (a, b) in busy:
                w('  %08X %-24s %12s/s %5.1f%%%s\n' % (
                    va, name_of(names, va), fmt_n(p.per_second(a + b)),
                    100.0 * (a + b) / calls, '  (others %d)' % b if b else ''))
            w('  %d functions no earlier phase entered\n' % len(new))
        if steady:
            rows = p.steady(spread)
            if md:
                w('\nEntered in every interval, about as often (%d):\n\n' % len(rows))
                w('| Address | Name | A second | Fewest | Most |\n|---|---|---:|---:|---:|\n')
                for rate, lo, hi, va in rows:
                    w('| `%08X` | %s | %.1f | %d | %d |\n' % (va, name_of(names, va), rate, lo, hi))
            else:
                w('  steady (%d): a second, fewest-most an interval\n' % len(rows))
                for rate, lo, hi, va in rows:
                    w('    %08X %-24s %10.1f  %d-%d\n' % (va, name_of(names, va), rate, lo, hi))
        seen.update(p.totals)


def series(blocks, vas, names, out):
    out.write('%8s' % 'end' + ''.join(' %10s' % ('%06X' % va) for va in vas) + '\n')
    for end, b in blocks:
        out.write('%8.3f' % end + ''.join(' %10d' % sum(b.get(va, (0, 0))) for va in vas) + '\n')
    for va in vas:
        if va in names:
            out.write('# %08X %s\n' % (va, names[va]))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('profile')
    ap.add_argument('--phase', action='append', type=parse_phase, default=[],
                    metavar='NAME=T0:T1', help='a part of the run, in seconds (repeatable)')
    ap.add_argument('--top', type=int, default=20, help='busiest functions a phase (20)')
    ap.add_argument('--steady', action='store_true', help='functions entered at a steady rate')
    ap.add_argument('--spread', type=float, default=0.2,
                    help='--steady: most entries an interval at most (1 + SPREAD) x fewest (0.2)')
    ap.add_argument('--series', help='VA,VA,...: entries an interval for these functions')
    ap.add_argument('--markdown', action='store_true', help='GitHub tables')
    ap.add_argument('--symbols', default=DEFAULT_SYMBOLS, help='symbol map CSV')
    a = ap.parse_args()
    blocks = read_profile(a.profile)
    names = read_symbols(a.symbols)
    if a.series:
        series(blocks, [int(x, 16) for x in a.series.split(',')], names, sys.stdout)
        return
    phases = [Phase(n, t0, t1, blocks) for n, t0, t1 in a.phase] or \
        [Phase('all', 0.0, blocks[-1][0], blocks)]
    for p in phases:
        if not p.blocks:
            sys.exit('phase %s (%g-%g s) has no intervals' % (p.name, p.t0, p.t1))
    report(phases, names, a.top, a.steady, a.spread, a.markdown, sys.stdout)


if __name__ == '__main__':
    try:
        main()
    except BrokenPipeError:   # the output piped into head, say
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())
        sys.exit(1)
