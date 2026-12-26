#!/bin/bash
# Linux setup: the same steps as Setup-Recompiled.cmd, built as a native Linux program
# (build-linux.sh, pcrecomp's win32hle: no Wine).
#
#   ./setup-recompiled.sh --game-dir DIR  # your Hellbender folder (HELLBEND.EXE, system/GAME.POD)
#   ./setup-recompiled.sh                 # game/ already there, or asks
#   ./setup-recompiled.sh --force         # redo every step
#
# It links game/ to your folder (nothing is copied; the game keeps its
# settings there), clones pcrecomp beside this folder if it is missing,
# catalogs and lifts HELLBEND.EXE, builds build-linux/hellbender, and leaves
# Hellbender.sh here. A rerun skips the finished steps.
set -eo pipefail
cd "$(dirname "$0")"
ROOT=$PWD
FORCE=0 YES=0
GAME_ARG=""
while [ $# -gt 0 ]; do
  case "$1" in
    --force) FORCE=1 ;;
    --yes) YES=1 ;;
    --game-dir) GAME_ARG=$2; shift ;;
    *) echo "usage: ./setup-recompiled.sh [--game-dir DIR] [--force] [--yes]" >&2; exit 2 ;;
  esac
  shift
done
say()  { printf '%s\n' "$*"; }
STEP=0 STEPS=5
step() { STEP=$((STEP + 1)); printf '\n\033[36m[%d/%d] %s\033[0m\n' "$STEP" "$STEPS" "$*"; }
fail() { printf '\n\033[31mSetup stopped: %s\033[0m\n' "$*" >&2; exit 1; }

step "Checking the tools"
need=()
for t in python3 gcc cmake ninja pkg-config git; do command -v $t >/dev/null || need+=("$t"); done
python3 -c 'import pefile, capstone' 2>/dev/null || need+=("python3-pefile python3-capstone")
# SDL3 and SDL3_ttf: packages, or built with the game (cmake/sdl3.cmake),
# which takes the desktop's own headers.
if ! pkg-config --exists 'sdl3 >= 3.2' sdl3-ttf 2>/dev/null; then
  if pkg-config --exists freetype2 x11 xext xcursor xi xrandr xfixes xscrnsaver xtst wayland-client xkbcommon egl 2>/dev/null \
     && { pkg-config --exists alsa || pkg-config --exists libpulse; }; then
    say "  no SDL3 packages here: SDL3 3.4.22 and SDL3_ttf 3.2.2 are built with the game (git, about 270 MB in build-linux)"
  else
    need+=("SDL3 and SDL3_ttf, or the headers to build them")
  fi
fi
if [ ${#need[@]} -gt 0 ]; then
  say "  Missing: ${need[*]}"
  say "  Debian 13, Ubuntu 25.04 and later:"
  say "    sudo apt install gcc cmake ninja-build pkg-config git python3 python3-pefile python3-capstone \\"
  say "         fonts-liberation libsdl3-dev libsdl3-ttf-dev"
  say "  Ubuntu 24.04, Debian 12 (no SDL3 packages: it is built from source):"
  say "    sudo apt install gcc cmake ninja-build pkg-config git python3 python3-pefile python3-capstone \\"
  say "         fonts-liberation libfreetype-dev libx11-dev libxext-dev libxcursor-dev libxi-dev libxrandr-dev \\"
  say "         libxfixes-dev libxss-dev libxtst-dev libwayland-dev libxkbcommon-dev libegl-dev libasound2-dev \\"
  say "         libpulse-dev libudev-dev libdbus-1-dev"
  say "  Fedora: sudo dnf install gcc cmake ninja-build pkgconf git python3-pefile python3-capstone SDL3-devel SDL3_ttf-devel"
  say "  Arch: sudo pacman -S gcc cmake ninja pkgconf git python-pefile python-capstone ttf-liberation sdl3 sdl3_ttf"
  fail "install those, then run ./setup-recompiled.sh again."
fi

# The toolkit: PCRECOMP, else ../pcrecomp (cloned there if it is missing).
PCRECOMP=${PCRECOMP:-$(cd .. && pwd)/pcrecomp}
PCRECOMP_URL=${PCRECOMP_URL:-https://github.com/CodaLilitari/pcrecomp}
PCRECOMP_BRANCH=${PCRECOMP_BRANCH:-win32hle-d3d-dx3}
if [ ! -d "$PCRECOMP/runtime/win32hle" ]; then
  say "  cloning pcrecomp ($PCRECOMP_URL @ $PCRECOMP_BRANCH) into $PCRECOMP"
  git clone -q --depth 1 -b "$PCRECOMP_BRANCH" "$PCRECOMP_URL" "$PCRECOMP" || fail "could not clone pcrecomp into $PCRECOMP"
fi
grep -q u_TranslateMDISysAccel "$PCRECOMP/runtime/win32hle/user32.c" \
  && grep -q wout_retire "$PCRECOMP/runtime/win32hle/winmm.c" \
  && grep -q hle_ui_present_frame "$PCRECOMP/runtime/win32hle/ui_paint.c" \
  && grep -q hle_smack_register "$PCRECOMP/runtime/win32hle/smack.c" \
  && grep -q hle_dplay1_set_bind "$PCRECOMP/runtime/win32hle/dplay1_sp.c" \
  && grep -q cdda_open "$PCRECOMP/runtime/cdda/cdda.c" \
  && grep -q hle_d3d_render_size "$PCRECOMP/runtime/win32hle/d3d.c" \
  && grep -q hle_d3d_render_wide "$PCRECOMP/runtime/win32hle/d3d.c" \
  && grep -q hle_d3d_composite_hook "$PCRECOMP/runtime/win32hle/d3d.c" \
  && grep -q ini_keyline "$PCRECOMP/runtime/win32hle/kernel32_ext.c" \
  && [ -f "$PCRECOMP/runtime/win32hle/hle_sdl.h" ] \
  && grep -q p_MessageBox "$PCRECOMP/runtime/win32hle/user32.c" \
  && grep -q hle_d3d_layer_hook "$PCRECOMP/runtime/win32hle/win32hle.h" \
  || fail "$PCRECOMP is missing required win32hle/cdda support (ui_paint, smack, dplay1_sp, cdda, DirectX 3's d3d with enhanced/widescreen rendering, the in-place .ini writer, SDL3, message boxes, drawing on the graphics card): update it to $PCRECOMP_BRANCH (git -C $PCRECOMP pull) or set PCRECOMP"
export PCRECOMP
say "  pcrecomp: $PCRECOMP"

step "Finding Hellbender"
is_hb() { [ -f "$1/HELLBEND.EXE" ] && { [ -f "$1/system/GAME.POD" ] || [ -f "$1/SYSTEM/GAME.POD" ] || [ -f "$1/GAME.POD" ]; }; }
if ! is_hb game || [ -n "$GAME_ARG" ]; then
  found=$GAME_ARG
  if [ -z "$found" ] && [ "$YES" = 0 ]; then read -r -p "  Where is Hellbender? The folder with HELLBEND.EXE: " found; fi
  [ -n "$found" ] && is_hb "$found" || fail "no Hellbender there: ./setup-recompiled.sh --game-dir DIR (the folder with HELLBEND.EXE and system/GAME.POD; a small install leaves GAME.POD on the CD: copy the CD's system/GAME.POD in)"
  found=$(cd "$found" && pwd -P)
  if ! [ game -ef "$found" ]; then
    [ ! -e game ] || [ -L game ] || fail "game is a real folder; leave it in place or move it yourself before relinking"
    ln -sfnT "$found" game
  fi
fi
say "  game -> $(readlink game || echo game)"

step "Cataloging HELLBEND.EXE (about a minute)"
catalog_args=()
lift_args=(--if-needed)
if [ "$FORCE" = 1 ]; then catalog_args=(--force); lift_args=(); fi
python3 tools/catalog.py "${catalog_args[@]}"

step "Lifting (about a minute)"
python3 run_lift.py "${lift_args[@]}" | tail -3

step "Building (several minutes)"
sh ./build-linux.sh

cat > Hellbender.sh <<EOF
#!/bin/sh
cd "$ROOT" && exec build-linux/hellbender --run "\$@"
EOF
chmod +x Hellbender.sh
printf '\n\033[32mDone: ./Hellbender.sh\033[0m\n'
