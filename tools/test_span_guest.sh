#!/bin/sh
# GCC + GNU ld, after preparing the local lift. BITS=-m32 or -m64.
set -eu
cd "$(dirname "$0")/.."
toolkit=${PCRECOMP:-../pcrecomp}
python3 -B tools/replacements.py --check
tmp=$(mktemp -d)
trap 'rm -f "$tmp/check"; rmdir "$tmp"' EXIT
set -- $(grep -lE '^void sub_004A7C18_lifted\(' src/recomp/gen/hellbender/recomp_*.c)
if [ "$#" -ne 1 ]; then echo "Expected one lifted span definition" >&2; exit 1; fi
"${CC:-gcc}" "${BITS:--m64}" -O1 -ffunction-sections -fdata-sections -fno-strict-aliasing -fwrapv \
    -DRECOMP_LOCAL_REGS -DRECOMP_RETADDR=0u -DOHB_SPAN_FIXTURE -Isrc/replace -Isrc/recomp/gen \
    -I"$toolkit/runtime/recomp32" tools/test_span_guest.c tools/test_span_live.c \
    src/replace/004A7C18*.c src/engine/renderer/span.c "$@" \
    -Wl,--gc-sections,--wrap=sub_004A7C18,--wrap=sub_004A7C18_lifted -lm -o "$tmp/check"
"$tmp/check"
