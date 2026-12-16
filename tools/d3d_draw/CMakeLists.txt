# d3d_draw - draw a --d3d-record off screen with OpenGL 3.3 (EGL, no
# window: Mesa's surfaceless platform where there is no display), one
# picture a batch, for tools/d3d_record_compare.py to set against the
# runtime's (worklist item 8c). Standalone and 64-bit: the recorder in
# the 32-bit host writes an architecture-neutral record; this reads it.
#
#   cmake -S tools/d3d_draw -B tools/d3d_draw/build
#   cmake --build tools/d3d_draw/build
#   tools/d3d_draw/build/d3d_draw RECORD.d3dframes OUTDIR
#
# Linux needs EGL and GL development files (libegl-dev, libgl-dev).
cmake_minimum_required(VERSION 3.20)
project(d3d_draw C)

find_package(PkgConfig REQUIRED)
pkg_check_modules(EGL REQUIRED IMPORTED_TARGET egl)
pkg_check_modules(GL REQUIRED IMPORTED_TARGET gl)

add_executable(d3d_draw d3d_draw.c)
target_link_libraries(d3d_draw PRIVATE PkgConfig::EGL PkgConfig::GL m)
target_compile_options(d3d_draw PRIVATE -Wall -Wextra)
