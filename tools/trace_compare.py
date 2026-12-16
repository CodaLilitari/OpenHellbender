#!/usr/bin/env python3
"""Compare two runs recorded with --replay (docs/traces.md).

    python3 tools/trace_compare.py ref.frames new.frames
    python3 tools/trace_compare.py --dumps ref_258.bin new_258.bin [--top 40]

Frame logs (--frame-log): the first frame at which the runs part, and, for
each thing a line records (the time, the picture, the game's data, the
watched dwords), the first frame it differs at. Exit status 0 when the logs
agree.

State dumps (--state-dump F FILE, the exe's .data and .bss from 0x500000):
the addresses whose dwords differ, gathered into ranges, each named after
the nearest symbol at or below it in the symbol map.
"""
import argparse
import bisect
import csv
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DATA_LO = 0x00500000
FIELDS = ['time', 'picture', 'data', 'watched']


def read_frames(path):
    rows, end = {}, None
    with open(path) as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line:
                continue
            if line.startswith('#'):
                if 'the end' in line:
                    end = line.lstrip('# ')
                continue
            p = line.split()
            try:
                frame = int(p[0])
            except ValueError:
                sys.exit('%s:%d: not a frame line' % (path, n))
            rows[frame] = {
                'time': p[1],
                'picture': p[2],
                'data': p[3] if len(p) > 3 else None,
                'watched': ' '.join(p[4:]) if len(p) > 4 else None,
            }
    return rows, end


def compare_frames(a_path, b_path, out):
    a, a_end = read_frames(a_path)
    b, b_end = read_frames(b_path)
    first = {}
    for frame in sorted(set(a) & set(b)):
        for k in FIELDS:
            if k not in first and a[frame][k] is not None and b[frame][k] is not None \
                    and a[frame][k] != b[frame][k]:
                first[k] = frame
    only = sorted(set(a) ^ set(b))
    if not first and not only and a_end == b_end:
        out.write('the same: %d frames%s\n' % (len(a), ', ' + a_end if a_end else ''))
        return 0
    if first:
        f = min(first.values())
        out.write('they part at frame %d (%s ms in the first, %s in the second)\n'
                  % (f, a[f]['time'], b[f]['time']))
        for k in FIELDS:
            if k in first:
                g = first[k]
                out.write('  %-8s from frame %d: %s | %s\n' % (k, g, a[g][k], b[g][k]))
            else:
                out.write('  %-8s the same throughout\n' % k)
    if only:
        out.write('frame counts differ: %d and %d\n' % (len(a), len(b)))
    if a_end != b_end:
        out.write('the ends differ:\n  %s\n  %s\n' % (a_end, b_end))
    return 1


def read_symbols(path):
    rows = []
    if os.path.exists(path):
        with open(path, newline='') as f:
            for row in csv.DictReader(line for line in f if not line.startswith('#')):
                try:
                    rows.append((int(row['address'], 16), row['name'], row['kind']))
                except (KeyError, ValueError):
                    pass
    rows = sorted(r for r in rows if r[2] == 'data')
    return rows


def name_at(syms, keys, va):
    """The data symbol at va, or one shortly below it (within 0x100 bytes)."""
    i = bisect.bisect_right(keys, va) - 1
    if i < 0 or va - syms[i][0] >= 0x100:
        return ''
    base, name, _ = syms[i]
    return name if base == va else '%s+0x%X' % (name, va - base)


def compare_dumps(a_path, b_path, top, symbols, out):
    a, b = open(a_path, 'rb').read(), open(b_path, 'rb').read()
    if len(a) != len(b):
        sys.exit('the dumps differ in size: %d and %d' % (len(a), len(b)))
    n = len(a) // 4
    wa, wb = struct.unpack('<%dI' % n, a[:4 * n]), struct.unpack('<%dI' % n, b[:4 * n])
    diff = [i for i in range(n) if wa[i] != wb[i]]
    if not diff:
        out.write('the same: %d bytes\n' % len(a))
        return 0
    # Two builds put the host's heap at different places: pointers into it
    # differ by one amount. When one difference covers most dwords, call it
    # that and set those aside.
    deltas = {}
    for i in diff:
        d = (wb[i] - wa[i]) & 0xFFFFFFFF
        deltas[d] = deltas.get(d, 0) + 1
    shift, count = max(deltas.items(), key=lambda kv: kv[1])
    if count >= 8 and count * 2 >= len(diff) and wa[diff[0]] > 0x00800000:
        out.write('%d dwords differ by 0x%X, the heap moved between builds: set aside\n'
                  % (count, shift))
        moved = [i for i in diff if (wb[i] - wa[i]) & 0xFFFFFFFF == shift]
        lo, hi = min(wa[i] for i in moved) - 0x100000, max(wa[i] for i in moved) + 0x100000
        # pointers the game rounded (to 64 KB, say) moved by a little more
        diff = [i for i in diff if (wb[i] - wa[i]) & 0xFFFFFFFF != shift
                and not (lo <= wa[i] < hi and lo <= (wb[i] - shift) & 0xFFFFFFFF < hi + 0x20000)]
        if not diff:
            out.write('the rest is the same\n')
            return 0
    ranges = []                       # [first dword, last dword], gaps of up to 3 dwords joined
    for i in diff:
        if ranges and i - ranges[-1][1] <= 4:
            ranges[-1][1] = i
        else:
            ranges.append([i, i])
    syms = read_symbols(symbols)
    keys = [s[0] for s in syms]
    out.write('%d dwords differ, in %d ranges%s\n' % (len(diff), len(ranges),
              '; the first %d:' % top if len(ranges) > top else ':'))
    for lo, hi in ranges[:top]:
        va = DATA_LO + 4 * lo
        size = 4 * (hi - lo + 1)
        label = name_at(syms, keys, va)
        if hi - lo < 3:
            vals = ', '.join('%08X>%08X' % (wa[i], wb[i]) for i in range(lo, hi + 1))
        else:
            vals = '%d dwords' % (hi - lo + 1)
        out.write('  %08X %5d bytes  %-28s %s\n' % (va, size, label, vals))
    return 1


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('a')
    ap.add_argument('b')
    ap.add_argument('--dumps', action='store_true', help='compare two --state-dump files')
    ap.add_argument('--top', type=int, default=40, help='ranges to list (40)')
    ap.add_argument('--symbols', default=os.path.join(HERE, '..', 'symbols', 'hellbender_retail.csv'))
    args = ap.parse_args()
    if args.dumps:
        sys.exit(compare_dumps(args.a, args.b, args.top, args.symbols, sys.stdout))
    sys.exit(compare_frames(args.a, args.b, sys.stdout))


if __name__ == '__main__':
    try:
        main()
    except BrokenPipeError:   # the output piped into head, say
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())
        sys.exit(1)
