#!/usr/bin/env python3
"""The game's call graph, read from the lifted C (src/recomp/gen): who calls
whom, which Windows functions each one reaches, how big each one is.

    python3 tools/callgraph.py info 0x43BA10
    python3 tools/callgraph.py callees 0x43BA10 --depth 2
    python3 tools/callgraph.py callers 0x4A9581 --depth 3
    python3 tools/callgraph.py imports 0x438620 --depth 2
    python3 tools/callgraph.py who-imports BitBlt StretchBlt
    python3 tools/callgraph.py callees 0x43BA10 --profile run.prof --phase 19:30

The lifted C says it all: `RECOMP_CALL(sub_X)` is a call, `RECOMP_ITAIL(0xX)`
a jump into another function, `RECOMP_ICALL(MEM32(0xA))` a call through the
dword at A (an import when A is in the exe's import table, else a function
pointer the game keeps), and any other `RECOMP_ICALL` an indirect call: a
virtual function, or a pointer in a register. Alias stubs (entries into the
middle of a function) count as their function. The import names come from
the exe's own import table (--exe, default game/HELLBEND.EXE).

With --profile FILE (src/trace/profile.c) and --phase T0:T1, each function
shows how often it ran a second in that part of the run, and the trees keep
to the functions that ran (--all for every one).
"""
import argparse
import csv
import glob
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..')

DEF = re.compile(r'^void sub_([0-9A-F]{8})\(void\) \{(.*)$')
ALIAS = re.compile(r'g_alias_entry = 0x([0-9A-F]{8})u; sub_([0-9A-F]{8})\(\); \}')
CALL = re.compile(r'RECOMP_CALL\(sub_([0-9A-F]{8})\)')
ITAIL_CONST = re.compile(r'RECOMP_ITAIL\(0x([0-9A-F]{8})u\)')
ICALL_MEM = re.compile(r'RECOMP_ICALL(?:_SS)?\(MEM32\(0x([0-9A-F]+)u?\)\)')
ICALL_ANY = re.compile(r'RECOMP_ICALL(?:_SS)?\((.*)\); /\*')
INSN = re.compile(r'/\* 0x([0-9A-F]{8}): ')


def read_imports(exe):
    """{iat_slot_va: 'DLL!Name'} from the exe's import table."""
    try:
        d = open(exe, 'rb').read()
    except OSError:
        return {}
    pe = struct.unpack_from('<I', d, 0x3C)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    optsz = struct.unpack_from('<H', d, pe + 20)[0]
    opt = pe + 24
    base = struct.unpack_from('<I', d, opt + 28)[0]
    secs = []
    for i in range(nsec):
        o = opt + optsz + 40 * i
        vsz, va, rsz, raw = struct.unpack_from('<IIII', d, o + 8)
        secs.append((va, max(vsz, rsz), raw))

    def off(rva):
        for va, size, raw in secs:
            if va <= rva < va + size:
                return raw + rva - va
        raise ValueError('rva %x outside the sections' % rva)

    def cstr(o):
        return d[o:d.index(b'\0', o)].decode('latin-1')

    out = {}
    o = off(struct.unpack_from('<I', d, opt + 104)[0])
    while True:
        oft, _, _, name, ft = struct.unpack_from('<IIIII', d, o)
        if not name:
            break
        dll = cstr(off(name)).split('.')[0].upper()
        t = off(oft or ft)
        k = 0
        while True:
            e = struct.unpack_from('<I', d, t + 4 * k)[0]
            if not e:
                break
            sym = '#%d' % (e & 0xFFFF) if e & 0x80000000 else cstr(off(e) + 2)
            out[base + ft + 4 * k] = '%s!%s' % (dll, sym)
            k += 1
        o += 20
    return out


class Func:
    __slots__ = ('va', 'insns', 'calls', 'tails', 'imports', 'pointers', 'indirect')

    def __init__(self, va):
        self.va = va
        self.insns = 0
        self.calls = []      # direct calls, in order (repeats kept)
        self.tails = []      # jumps into other functions
        self.imports = []    # import names
        self.pointers = []   # calls through a dword the game keeps
        self.indirect = []   # other indirect calls: the expression


def read_gen(gen_dir, imports):
    funcs, alias = {}, {}
    files = sorted(glob.glob(os.path.join(gen_dir, '*.c')))
    if not files:
        sys.exit('no lifted C in %s (tools/catalog.py, run_lift.py)' % gen_dir)
    for path in files:
        cur = None
        with open(path, encoding='latin-1') as f:
            for line in f:
                m = DEF.match(line)
                if m:
                    va = int(m.group(1), 16)
                    a = ALIAS.search(m.group(2))
                    if a:
                        alias[va] = int(a.group(2), 16)
                        cur = None
                    else:
                        cur = funcs[va] = Func(va)
                    continue
                if cur is None:
                    continue
                if line.startswith('}'):
                    cur = None
                    continue
                if INSN.search(line):
                    cur.insns += 1
                for m in CALL.finditer(line):
                    cur.calls.append(int(m.group(1), 16))
                for m in ITAIL_CONST.finditer(line):
                    t = int(m.group(1), 16)
                    if t != cur.va:
                        cur.tails.append(t)
                m = ICALL_MEM.search(line)
                if m:
                    slot = int(m.group(1), 16)
                    if slot in imports:
                        cur.imports.append(imports[slot])
                    else:
                        cur.pointers.append(slot)
                    continue
                m = ICALL_ANY.search(line)
                if m:
                    cur.indirect.append(m.group(1).strip())
    return funcs, alias


def read_symbols(path):
    names = {}
    if os.path.exists(path):
        with open(path, newline='') as f:
            for row in csv.DictReader(line for line in f if not line.startswith('#')):
                try:
                    names[int(row['address'], 16)] = row['name']
                except (KeyError, ValueError):
                    pass
    return names


def read_rates(path, t0, t1):
    """{va: entries a second} over the profile's intervals ending in (t0, t1]."""
    rates, prev, seconds, cur = {}, 0.0, 0.0, None
    with open(path) as f:
        for line in f:
            p = line.split()
            if not p or p[0].startswith('#'):
                continue
            if p[0] == 't':
                end = float(p[1])
                cur = end > t0 and end <= t1
                if cur:
                    seconds += end - prev
                prev = end
            elif cur:
                va = int(p[0], 16)
                rates[va] = rates.get(va, 0) + int(p[1]) + int(p[2])
    if not seconds:
        sys.exit('the profile has no intervals between %g and %g s' % (t0, t1))
    return {va: n / seconds for va, n in rates.items()}


class Graph:
    def __init__(self, funcs, alias, names, rates, show_all):
        self.funcs, self.alias, self.names = funcs, alias, names
        self.rates, self.show_all = rates, show_all
        self.callers = {}
        for f in funcs.values():
            for t in set(map(self.resolve, f.calls + f.tails)):
                self.callers.setdefault(t, set()).add(f.va)

    def resolve(self, va):
        return self.alias.get(va, va)

    def label(self, va):
        va = self.resolve(va)
        s = '%08X' % va
        if va in self.names:
            s += ' ' + self.names[va]
        f = self.funcs.get(va)
        if f:
            s += '  [%d insns' % f.insns
            if self.rates is not None:
                s += ', %s/s' % fmt_rate(self.rates.get(va, 0))
            s += ']'
        else:
            s += '  [not lifted]'
        return s

    def ran(self, va):
        return self.rates is None or self.show_all or self.rates.get(self.resolve(va), 0) > 0

    def callees_of(self, va):
        f = self.funcs.get(self.resolve(va))
        if not f:
            return []
        seen, out = set(), []
        for t in f.calls + f.tails:
            t = self.resolve(t)
            if t not in seen:
                seen.add(t)
                out.append(t)
        return out


def fmt_rate(x):
    return '{:,.0f}'.format(x) if x >= 10 else ('{:.1f}'.format(x) if x else '0')


def tree(g, root, depth, step, extra, out):
    """Depth-first, each function once (later sightings say 'above')."""
    shown = set()

    def walk(va, d, prefix):
        out.write(prefix + g.label(va))
        if va in shown and d:
            out.write('  (above)\n')
            return
        out.write('\n')
        shown.add(va)
        if extra:
            for line in extra(va):
                out.write(prefix + '    ' + line + '\n')
        if d >= depth:
            return
        for t in step(va):
            if g.ran(t):
                walk(t, d + 1, prefix + '  ')

    walk(g.resolve(root), 0, '')


def info_lines(g, va):
    f = g.funcs.get(va)
    if not f:
        return []
    lines = []
    if f.imports:
        lines.append('imports: ' + ', '.join(sorted(set(i.split('!')[1] for i in f.imports))))
    if f.pointers:
        lines.append('through pointers at: ' + ', '.join('[%08X]' % p for p in sorted(set(f.pointers))))
    if f.indirect:
        lines.append('indirect: ' + ', '.join(sorted(set(f.indirect))))
    return lines


def parse_va(s):
    return int(s, 16)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('command', choices=['info', 'callees', 'callers', 'imports', 'who-imports'])
    ap.add_argument('what', nargs='+', help='addresses (hex), or import names for who-imports')
    ap.add_argument('--depth', type=int, default=1)
    ap.add_argument('--gen', default=os.path.join(ROOT, 'src', 'recomp', 'gen', 'hellbender'))
    ap.add_argument('--exe', default=os.path.join(ROOT, 'game', 'HELLBEND.EXE'))
    ap.add_argument('--symbols', default=os.path.join(ROOT, 'symbols', 'hellbender_retail.csv'))
    ap.add_argument('--profile', help='a --profile file, for rates')
    ap.add_argument('--phase', default=None, metavar='T0:T1', help='the seconds to take rates from')
    ap.add_argument('--all', action='store_true', help='with --profile: functions that did not run too')
    a = ap.parse_args()

    imports = read_imports(a.exe)
    if not imports:
        print('# no import table read from %s: imports show as pointers' % a.exe, file=sys.stderr)
    funcs, alias = read_gen(a.gen, imports)
    rates = None
    if a.profile:
        t0, t1 = (float(x) for x in (a.phase or '0:1e9').split(':'))
        rates = read_rates(a.profile, t0, t1)
    g = Graph(funcs, alias, read_symbols(a.symbols), rates, a.all)
    out = sys.stdout

    if a.command == 'who-imports':
        for name in a.what:
            hits = sorted(f.va for f in funcs.values()
                          if any(i.split('!')[1].lower() == name.lower() for i in f.imports))
            out.write('%s: %d\n' % (name, len(hits)))
            for va in hits:
                out.write('  ' + g.label(va) + '\n')
        return
    for va in map(parse_va, a.what):
        if a.command == 'info':
            out.write(g.label(va) + '\n')
            f = funcs.get(g.resolve(va))
            if f:
                out.write('  calls %d functions, %d callers\n' % (
                    len(g.callees_of(va)), len(g.callers.get(g.resolve(va), ()))))
                for line in info_lines(g, f.va):
                    out.write('  ' + line + '\n')
        elif a.command == 'callees':
            tree(g, va, a.depth, g.callees_of, None, out)
        elif a.command == 'callers':
            tree(g, va, a.depth, lambda v: sorted(g.callers.get(v, ())), None, out)
        elif a.command == 'imports':
            tree(g, va, a.depth, g.callees_of, lambda v: info_lines(g, v), out)


if __name__ == '__main__':
    try:
        main()
    except BrokenPipeError:   # the output piped into head, say
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())
        sys.exit(1)
