#!/bin/sh
# Linux GCC + GNU ld. Only the referenced functions from the lift survive.
set -eu
cd "$(dirname "$0")/.."
toolkit=${PCRECOMP:-../pcrecomp}
python3 -B tools/replacements.py --check
tmp=$(mktemp -d)
trap 'rm -f "$tmp/check"; rmdir "$tmp"' EXIT
set -- $(grep -lE '^void sub_004((0EE30|0EF80|0F0D0|0F220|0F370|0F460|0F560|0F650|0F750|0F7B0|0F8E0|261F0|37B20|37E10|37F90|57AE0|580F0|58140|58280|58500|597D0|8A310|8A6A0)_lifted|AD4A0|AD600|AD660)\(' src/recomp/gen/hellbender/recomp_*.c)
if [ "$#" -eq 0 ]; then echo "Missing lifted polygon functions" >&2; exit 1; fi
"${CC:-gcc}" "${BITS:--m64}" -O1 -ffunction-sections -fdata-sections -fno-strict-aliasing -fwrapv \
    -DRECOMP_LOCAL_REGS -DRECOMP_RETADDR=0u -Isrc/replace -Isrc/recomp/gen \
    -I"$toolkit/runtime/recomp32" tools/test_polygon_guest.c \
    src/replace/0040*_intersect_*.c src/replace/0040*_clip_poly_*.c \
    src/replace/0040F7B0*.c src/replace/0040F8E0*.c src/replace/004580F0*.c \
    src/replace/004597D0*.c src/replace/0048A310*.c src/replace/0048A6A0*.c \
    src/replace/00457AE0*.c src/replace/00458500*.c src/engine/renderer/polygon.c \
    src/replace/00458140*.c src/replace/00458280*.c \
    src/replace/00437B20*.c src/replace/00437E10*.c src/engine/renderer/scan.c \
    src/replace/004261F0*.c src/replace/00437F90*.c src/engine/math/projection.c \
    "$@" -Wl,--gc-sections,--wrap=sub_0048A150,--wrap=sub_00437F90 \
    -Wl,--wrap=sub_00403EF0,--wrap=sub_004A9581 -lm -o "$tmp/check"
"$tmp/check"
