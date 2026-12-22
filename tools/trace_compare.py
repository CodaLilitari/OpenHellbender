#!/usr/bin/env python3
"""Compare two runs recorded with --replay (docs/traces.md).

    python3 tools/trace_compare.py ref.frames new.frames
    python3 tools/trace_compare.py --dumps ref_258.bin new_258.bin [--top 40]

Frame logs (--frame-log): the first frame at which the runs part, and, for
each thing a line records (the time, the picture, the game's data, the
watched dwords), the first frame it differs at. Exit status 0 when the logs
agree. Require complete version 3 logs with matching watch lists.

State dumps (--state-dump F FILE, the exe's .data and .bss from 0x500000):
the addresses whose dwords differ, gathered into ranges, each named after
the nearest symbol at or below it in the symbol map.
"""
import argparse
import bisect
import csv
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DATA_LO = 0x00500000
DATA_SIZE = 0x00878360 - DATA_LO
FIELDS = ['time', 'picture', 'data', 'watched']


# Keep in sync with replay_start, replay_frame and advance in src/portable/replay.c.
HEADER = '# OpenHellbender frame log 3: frame, virtual ms, picture hash, data hash (FNV-1a 64), watched:'
END = re.compile(r"# the end at ([0-9]+\.[0-9]{3}) ms: the game's data [0-9a-f]{16}")


def read_frames(path):
    rows, watched, end = [], None, None
    with open(path, encoding='ascii') as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line:
                continue
            if watched is None:
                if not line.startswith(HEADER + ' '):
                    raise ValueError(f'{path}:{n}: expected a version 3 frame log header')
                watched = line[len(HEADER):].split()
                if not 1 <= len(watched) <= 16 or any(not re.fullmatch('[0-9A-F]{8}', w) for w in watched):
                    raise ValueError(f'{path}:{n}: invalid watched addresses')
                continue
            if end is not None:
                raise ValueError(f'{path}:{n}: unexpected content after the end')
            finish = END.fullmatch(line)
            if finish:
                if rows and float(finish[1]) < float(rows[-1][0]):
                    raise ValueError(f'{path}:{n}: replay ended before its last frame')
                end = line[2:]
                continue
            p = line.split()
            if p[0] != str(len(rows) + 1):
                raise ValueError(f'{path}:{n}: expected frame {len(rows) + 1}')
            if (len(p) != 4 + len(watched) or not re.fullmatch(r'[0-9]+\.[0-9]{3}', p[1])
                    or not all(re.fullmatch('[0-9a-f]{16}', h) for h in p[2:4])
                    or not all(re.fullmatch('-?[0-9]{1,10}', w) and -2**31 <= int(w) < 2**31
                               for w in p[4:])):
                raise ValueError(f'{path}:{n}: invalid frame or wrong number of watched dwords')
            if rows and float(p[1]) < float(rows[-1][0]):
                raise ValueError(f'{path}:{n}: replay time went backwards')
            rows.append((p[1], p[2], p[3], ' '.join(p[4:])))
    if not rows or end is None:
        raise ValueError(f'{path}: need at least one frame and the replay end record')
    return rows, watched, end


def compare_frames(a_path, b_path, out):
    a, a_watch, a_end = read_frames(a_path)
    b, b_watch, b_end = read_frames(b_path)
    if a_watch != b_watch:
        out.write('watched addresses differ: %s | %s\n' % (' '.join(a_watch), ' '.join(b_watch)))
        return 1
    first = {}
    for frame, (x, y) in enumerate(zip(a, b), 1):
        for i, k in enumerate(FIELDS):
            if k not in first and x[i] != y[i]:
                first[k] = frame
    if not first and len(a) == len(b) and a_end == b_end:
        out.write('the same: %d frames, %s\n' % (len(a), a_end))
        return 0
    if first:
        f = min(first.values())
        out.write('they part at frame %d (%s ms in the first, %s in the second)\n'
                  % (f, a[f-1][0], b[f-1][0]))
        for i, k in enumerate(FIELDS):
            if k in first:
                g = first[k]
                out.write('  %-8s from frame %d: %s | %s\n' % (k, g, a[g-1][i], b[g-1][i]))
            else:
                out.write('  %-8s the same over shared frames\n' % k)
    if len(a) != len(b):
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


def read_dump(path):
    with open(path, 'rb') as f:
        data = f.read(DATA_SIZE + 1)
    if len(data) != DATA_SIZE:
        raise ValueError(f'{path}: expected a state dump of exactly {DATA_SIZE} bytes')
    return data


def compare_dumps(a_path, b_path, top, symbols, out):
    a, b = read_dump(a_path), read_dump(b_path)
    if a == b:
        out.write('the same: %d bytes\n' % len(a))
        return 0
    # Even a uniform shift can be a real change, e.g. a table of floats.
    count = 0
    ranges = []                       # [first dword, last dword], gaps of up to 3 dwords joined
    for i, (x, y) in enumerate(zip(struct.iter_unpack('<I', a), struct.iter_unpack('<I', b))):
        if x == y:
            continue
        count += 1
        if ranges and i - ranges[-1][1] <= 4:
            ranges[-1][1] = i
        else:
            ranges.append([i, i])
    syms = read_symbols(symbols)
    keys = [s[0] for s in syms]
    out.write('%d dwords differ in %d ranges\n' % (count, len(ranges)))
    if len(ranges) > top:
        out.write('Showing the first %d ranges\n' % top)
    for lo, hi in ranges[:top]:
        va = DATA_LO + 4 * lo
        size = 4 * (hi - lo + 1)
        label = name_at(syms, keys, va)
        if hi - lo < 3:
            vals = ', '.join('%08X>%08X' % (struct.unpack_from('<I', a, 4*i)[0],
                                             struct.unpack_from('<I', b, 4*i)[0]) for i in range(lo, hi + 1))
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
    try:
        if args.dumps:
            sys.exit(compare_dumps(args.a, args.b, args.top, args.symbols, sys.stdout))
        sys.exit(compare_frames(args.a, args.b, sys.stdout))
    except BrokenPipeError:
        raise
    except (ValueError, OSError) as exc:
        ap.error(str(exc))


if __name__ == '__main__':
    try:
        main()
    except BrokenPipeError:   # the output piped into head, say
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())
        sys.exit(1)
