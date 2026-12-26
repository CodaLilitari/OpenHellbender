#!/bin/sh
# Configure and build the native Linux host: the lifted C on pcrecomp's
# runtime/win32hle (src/portable), with no Windows and no Wine.
#
#   ./build-linux.sh                       # -> build-linux/hellbender
#   build-linux/hellbender --run           # with the game in ./game
#   BITS=32 ./build-linux.sh               # -> build-linux32: the same host in 32 bits, to compare with
#
# Needs the lift (tools/catalog.py, run_lift.py), gcc, cmake, ninja, and SDL3
# and SDL3_ttf, which are built from source where the system has none
# (cmake/sdl3.cmake). See docs/recompiled.md for dependencies.
# The toolkit is $PCRECOMP, else ../pcrecomp.
set -e
cd "$(dirname "$0")"
PCRECOMP=${PCRECOMP:-$(cd .. && pwd)/pcrecomp}
if [ "${BITS:-64}" = 32 ]; then
  BUILD_DIR=${BUILD_DIR:-build-linux32}
  CMAKE_ARGS="-DCMAKE_TOOLCHAIN_FILE=cmake/linux-i386.cmake $CMAKE_ARGS"
else
  BUILD_DIR=${BUILD_DIR:-build-linux}
  # A folder left by the 32-bit build this one used to be starts over.
  if grep -qs 'CMAKE_TOOLCHAIN_FILE.*linux-i386' "$BUILD_DIR/CMakeCache.txt"; then
    echo "$BUILD_DIR held a 32-bit build: starting over"
    rm -rf "$BUILD_DIR/CMakeCache.txt" "$BUILD_DIR/CMakeFiles"
  fi
fi
# shellcheck disable=SC2086  # CMAKE_ARGS is a list of flags
cmake -S . -B "$BUILD_DIR" -G Ninja -DOHB_STANDALONE=OFF -DPCRECOMP="$PCRECOMP" $CMAKE_ARGS
cmake --build "$BUILD_DIR" "$@"
