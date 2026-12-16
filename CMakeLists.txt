# =============================================================================
# Hellbender (1996) - static recompilation host, 32-bit, on pcrecomp
#
#   py -3 tools/catalog.py && py -3 run_lift.py     # -> src/recomp/gen/
#   build.cmd                 # Windows: vcvarsall amd64_x86 + Ninja -> build/hellbender.exe (runtime/native32)
#   ./build-linux.sh          # Linux: gcc -m32 + SDL2 -> build-linux/hellbender (runtime/win32hle, no Wine)
#
# The toolkit is ../pcrecomp on hellbender-linux-needs, or -DPCRECOMP=<checkout>.
# =============================================================================
cmake_minimum_required(VERSION 3.20)
# The C runtime linked in: a test VM has no 32-bit VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(hellbender C)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "the host must be 32-bit: build.cmd (vcvarsall amd64_x86) on Windows, build-linux.sh on Linux")
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

set(PCRECOMP "${CMAKE_SOURCE_DIR}/../pcrecomp" CACHE PATH "pcrecomp checkout (hellbender-linux-needs)")
if(NOT EXISTS "${PCRECOMP}/cmake/pcrecomp_gen.cmake")
  message(FATAL_ERROR "no pcrecomp at ${PCRECOMP}: git clone -b hellbender-linux-needs https://github.com/CodaLilitari/pcrecomp next to this folder, or -DPCRECOMP=<checkout>")
endif()
include(${PCRECOMP}/cmake/pcrecomp_gen.cmake)

# pcrecomp's function tracing (--calltrace, --firsthit, --watch ...: README,
# Tracing). Off by default: every lifted function's entry then pays for it.
option(HELLBENDER_TRACE "build with pcrecomp's function tracing" OFF)

# ---- native Linux: the lifted C on runtime/win32hle (src/linux, cmake/linux-i386.cmake)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
  pkg_check_modules(SDL2_TTF REQUIRED IMPORTED_TARGET SDL2_ttf)
  set(HLE ${PCRECOMP}/runtime/win32hle)
  set(CDDA ${PCRECOMP}/runtime/cdda)
  file(GLOB HLE_SOURCES CONFIGURE_DEPENDS "${HLE}/*.c")
  list(FILTER HLE_SOURCES EXCLUDE REGEX "_selftest\\.c$")   # includes ui_paint.c, comctl32_ps.c, smack.c, dplay1_sp.c
  set(LINUX_HOST_SOURCES
    src/linux/main.c
    src/linux/replay.c
    src/linux/config_linux.c
    src/linux/pad_linux.c
    src/linux/filedlg_linux.c
  )
  add_executable(hellbender ${LINUX_HOST_SOURCES} ${HLE_SOURCES} ${CDDA}/cdda.c)
  pcrecomp_gen_sources(hellbender)
  target_include_directories(hellbender PRIVATE src/linux src/recomp/gen ${HLE} ${CDDA} ${PCRECOMP}/runtime/recomp32)
  target_compile_definitions(hellbender PRIVATE RECOMP_RETADDR=0u RECOMP_FLAT_MEMORY RECOMP_LOCAL_REGS)
  # 64-bit file offsets: a 32-bit stat fails with EOVERFLOW on a disk with
  # 64-bit inode numbers (XFS, Btrfs, WSL's /mnt), and the game's files with it.
  set_source_files_properties(${LINUX_HOST_SOURCES} ${HLE_SOURCES} ${CDDA}/cdda.c PROPERTIES COMPILE_DEFINITIONS "_FILE_OFFSET_BITS=64")
  target_compile_options(hellbender PRIVATE -fno-strict-aliasing -fwrapv)
  target_link_libraries(hellbender PRIVATE PkgConfig::SDL2 PkgConfig::SDL2_TTF pthread m)
  # --replay's virtual clock: the runtime's own clock calls go through
  # src/linux/replay.c, which passes them on unless the clock is virtual.
  target_link_options(hellbender PRIVATE -Wl,--wrap=hle_ticks_ms -Wl,--wrap=hle_mono_ns)
  if(HELLBENDER_TRACE)
    # The tracer is Windows code; the two calls it makes come from
    # src/linux/compat/windows.h, which only it sees.
    set(TRACE_C ${PCRECOMP}/runtime/recomp32/recomp_trace.c)
    target_sources(hellbender PRIVATE ${TRACE_C} src/trace/profile.c)
    target_include_directories(hellbender PRIVATE src/trace)
    set_source_files_properties(${TRACE_C} PROPERTIES
      INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/src/linux/compat)
    # host_lite.c and the tracer both define g_cur_import, the name of the last
    # native call: with -fcommon the tracer's definition is the one both use.
    set_source_files_properties(${HLE}/host_lite.c PROPERTIES COMPILE_OPTIONS -fcommon)
    target_compile_definitions(hellbender PRIVATE RECOMP_TRACE=1)
  endif()
  return()
endif()

# ---- Windows: runtime/native32 (MSVC x86 inline assembly: MSVC or clang-cl)
if(NOT MSVC)
  message(FATAL_ERROR "runtime/native32 is MSVC x86 inline assembly (MSVC or clang-cl)")
endif()

add_executable(hellbender
  src/runtime/host.c
  src/runtime/pad.c
  src/runtime/sound.c
  ${PCRECOMP}/runtime/native32/native32.c
  ${PCRECOMP}/runtime/native32/modules32.c
  ${PCRECOMP}/runtime/native32/mcicd32.c
  ${PCRECOMP}/runtime/native32/dplay1_sp.c
  ${PCRECOMP}/runtime/cdda/cdda.c
  ${PCRECOMP}/runtime/recomp32/image_loader.c
  ${PCRECOMP}/runtime/recomp32/recomp_trace.c
)
# The generated C at /Od (-DPCRECOMP_GEN_OPT=ON for /O2).
pcrecomp_gen_sources(hellbender)
# The window: the shared presenter (Direct3D 11, F10, F11, hellbender-recomp.ini, the pad).
include(${PCRECOMP}/cmake/pcrecomp_present.cmake)
pcrecomp_present(hellbender)
target_include_directories(hellbender PRIVATE
  src/runtime src/recomp/gen ${PCRECOMP}/runtime ${PCRECOMP}/runtime/native32 ${PCRECOMP}/runtime/cdda ${PCRECOMP}/runtime/recomp32)
target_compile_definitions(hellbender PRIVATE RECOMP_RETADDR=0u _CRT_SECURE_NO_WARNINGS
                                              RECOMP_FLAT_MEMORY RECOMP_LOCAL_REGS)
# Linked high and not relocatable, so the guest's 0x00400000.. range is free.
# /NXCOMPAT: a native call into guest code faults, and that fault is the
# callback trampoline.
target_link_options(hellbender PRIVATE /BASE:0x60000000 /FIXED:NO /DYNAMICBASE:NO
                                       /NXCOMPAT /LARGEADDRESSAWARE /STACK:0x40000
                                       /MANIFESTUAC:NO)
set_source_files_properties(src/runtime/host.c src/runtime/pad.c src/runtime/sound.c PROPERTIES COMPILE_OPTIONS "/W3")
target_link_libraries(hellbender PRIVATE user32 gdi32 kernel32 winmm advapi32 comdlg32 dbghelp ws2_32)

if(HELLBENDER_TRACE)
  target_compile_definitions(hellbender PRIVATE RECOMP_TRACE=1)
endif()
