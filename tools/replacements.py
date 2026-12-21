#!/usr/bin/env python3
"""Make the lifted C agree with src/replace (docs/replacements.md).

A hand-written replacement is a file src/replace/XXXXXXXX_name.c that
defines sub_XXXXXXXX. The lifted function it takes the place of is renamed
sub_XXXXXXXX_lifted in src/recomp/gen, kept for entries into its middle and
for comparing (OHB_LIFTED=XXXXXXXX runs it instead). A replacement taken out
of src/replace gets its lifted function's name back.

run_lift.py runs this after each lift, and CMake at configure time; it
writes only the files that disagree.

    python3 tools/replacements.py [--check]
"""
import argparse
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..')
REPLACE = os.path.join(ROOT, 'src', 'replace')
GEN = os.path.join(ROOT, 'src', 'recomp', 'gen')
DEF = re.compile(r'^void sub_([0-9A-F]{8})(_lifted)?\(void\) \{', re.M)
BEGIN = '/* replaced by hand (tools/replacements.py): the lifted bodies */\n'
END = '/* end of the replaced */\n'


def replaced():
    out = set()
    for path in glob.glob(os.path.join(REPLACE, '*.c')):
        m = re.match(r'([0-9A-F]{8})_\w+\.c$', os.path.basename(path))
        if m:
            out.add(int(m.group(1), 16))
    return out


def put(path, text):
    if open(path, newline='').read() != text:
        with open(path, 'w', newline='\n') as f:
            f.write(text)
        return True
    return False


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--check', action='store_true', help='change nothing; exit 1 when anything disagrees')
    a = ap.parse_args()
    want = replaced()
    chunks = sorted(glob.glob(os.path.join(GEN, '*', 'recomp_*.c')))
    if not chunks:
        sys.exit('no lifted C in %s: run the lift first' % GEN)
    found, changed = set(), []
    for path in chunks:
        text = open(path, newline='').read()

        def fix(m):
            va = int(m.group(1), 16)
            found.add(va)
            return 'void sub_%08X%s(void) {' % (va, '_lifted' if va in want else '')
        new = DEF.sub(fix, text)
        if new != text:
            changed.append(path)
            if not a.check:
                put(path, new)
    missing = want - found
    if missing:
        sys.exit('src/replace names functions the lift does not have: %s'
                 % ', '.join('%08X' % v for v in sorted(missing)))
    hdr = os.path.join(GEN, 'recomp_funcs.h')
    text = open(hdr, newline='').read()
    if BEGIN in text:
        text = text[:text.index(BEGIN)] + text[text.index(END) + len(END):]
    if want:
        text += BEGIN + ''.join('void sub_%08X_lifted(void);\n' % v for v in sorted(want))
        # Every address OHB_LIFTED may name (src/replace/replace.c).
        text += '#define OHB_REPLACED %s\n' % ', '.join('0x%08Xu' % v for v in sorted(want)) + END
    if open(hdr, newline='').read() != text:
        changed.append(hdr)
        if not a.check:
            put(hdr, text)
    if a.check:
        if changed:
            print('the lifted C disagrees with src/replace: run tools/replacements.py')
        sys.exit(1 if changed else 0)
    print('replacements: %d (%s); %d files updated' % (len(want), ' '.join('%08X' % v for v in sorted(want)) or 'none',
                                                       len(changed)))


if __name__ == '__main__':
    main()
