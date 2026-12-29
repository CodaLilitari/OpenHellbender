#!/usr/bin/env python3
"""Nothing that the game can call may be missing from the function catalog.

    py -3 tools/check_catalog.py                      # game/HELLBEND.EXE and work/hellbender.functions.json
    py -3 tools/check_catalog.py --exe X --catalog Y

The executable is relocatable, so its relocations list every address in it,
and calls and jumps between functions are relative. With both, all that can
be reached is known, whatever found the functions (tools/catalog.py, after a
change to the toolkit):

- a call goes to a function's start, a jump into some function;
- an address in the data that lies in the code is a function's start;
- an address in the code that lies in the code is in a function, or is a
  switch's table, or the handler of a C++ frame (`mov eax, FuncInfo; jmp`),
  which the runtime reads and never calls.

What only code outside the catalog refers to is dead, and is counted. Exit
code 1 if something is missing.
"""
import argparse
import collections
import json
import os
import struct
import sys

import capstone
import pefile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--exe', default=os.path.join(ROOT, 'game', 'HELLBEND.EXE'))
    ap.add_argument('--catalog', default=os.path.join(ROOT, 'work', 'hellbender.functions.json'))
    a = ap.parse_args()
    pe = pefile.PE(a.exe)
    base, img = pe.OPTIONAL_HEADER.ImageBase, pe.get_memory_mapped_image()
    code = [(base + x.VirtualAddress, base + x.VirtualAddress + x.Misc_VirtualSize)
            for x in pe.sections if x.Characteristics & 0x20000000]
    in_code = lambda v: any(lo <= v < hi for lo, hi in code)
    functions = {x['address']: x for x in json.load(open(a.catalog))['functions']}
    covered = set()
    for f in functions.values():
        covered.update(range(f['address'], f['end']))
    slots = {base + r.rva: struct.unpack_from('<I', img, r.rva)[0]
             for block in pe.DIRECTORY_ENTRY_BASERELOC for r in block.entries if r.type == 3}

    refs = collections.defaultdict(list)
    for at, v in slots.items():
        refs[v].append(at)

    def live(at):
        """The address at `at` is in a function, or in a table that a function refers to."""
        if at in covered:
            return True
        while at - 4 in slots:
            at -= 4
        return any(x in covered for x in refs[at])

    missing, count, seen = [], collections.Counter(), set()
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    for f in functions.values():
        if f['entry_kind'] != 'start':
            continue
        for i in md.disasm(img[f['address'] - base:f['end'] - base], f['address']):
            if i.address in seen or i.address in slots:
                break                                   # a table: no more code here
            seen.add(i.address)
            if (i.mnemonic == 'call' or i.mnemonic[0] == 'j') and i.operands[0].type == capstone.x86.X86_OP_IMM:
                v = i.operands[0].imm & 0xFFFFFFFF
                if not in_code(v):
                    break                               # a table of bytes, read as code
                count['calls and jumps'] += 1
                if (v not in functions) if i.mnemonic == 'call' else (v not in covered):
                    missing.append('0x%08X: %s to 0x%08X' % (i.address, i.mnemonic, v))
    for at, v in slots.items():
        if not in_code(v):
            continue
        if not in_code(at):
            count['addresses in the data'] += 1
            if v not in functions:
                missing.append('0x%08X in the data points at 0x%08X' % (at, v))
        elif not live(at):
            count['from dead code'] += 1
        else:
            count['addresses in the code'] += 1
            b = img[v - base:v - base + 6]
            handler = b[0] == 0xB8 and b[5] == 0xE9
            if v not in covered and v not in slots and not handler and max(b) > 0x7F:
                missing.append('0x%08X in the code points at 0x%08X' % (at, v))
    print('%d functions; %s; %d missing' % (len(functions), ', '.join('%d %s' % (n, k) for k, n in sorted(count.items())), len(missing)))
    for m in missing[:40]:
        print('  ' + m)
    return 1 if missing else 0


if __name__ == '__main__':
    sys.exit(main())
