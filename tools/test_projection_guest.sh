#!/bin/sh
# Linux with GCC and GNU ld. The unused generated functions and their
# dependencies are discarded by the linker. No game is launched.
set -eu
cd "$(dirname "$0")/.."
toolkit=${PCRECOMP:-../pcrecomp}
python3 -B tools/replacements.py --check
tmp=$(mktemp -d)
trap 'rm -f "$tmp/check"; rmdir "$tmp"' EXIT
# Find the chunks with these bodies, even after re-numbering the catalog.
set -- $(grep -lE '^void sub_0042(9F00|A510|A690|A8C0|A9A0)_lifted\(' src/recomp/gen/hellbender/recomp_*.c)
if [ "$#" -eq 0 ]; then echo "Missing lifted projection functions" >&2; exit 1; fi
"${CC:-gcc}" "${BITS:--m64}" -O1 -ffunction-sections -fdata-sections -fno-strict-aliasing -fwrapv \
    -DRECOMP_LOCAL_REGS -DRECOMP_RETADDR=0u -Isrc/replace -Isrc/recomp/gen \
    -I"$toolkit/runtime/recomp32" tools/test_projection_guest.c \
    src/replace/00429F00_camera_matrix_build.c src/replace/0042A510_point_transform.c \
    src/replace/0042A690_vertex_transform.c src/replace/0042A8C0_vertex_project_clip.c \
    src/replace/0042A9A0_vertex_project_only.c src/replace/widescreen.c \
    src/engine/math/projection.c "$@" -Wl,--gc-sections -lm -o "$tmp/check"
"$tmp/check"
