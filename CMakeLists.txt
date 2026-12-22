# =============================================================================
# Hellbender (1996) - static recompilation host on pcrecomp
#
#   py -3 tools/catalog.py && py -3 run_lift.py     # -> src/recomp/gen/
#   build.cmd                 # Windows: vcvarsall amd64_x86 + Ninja -> build/hellbender.exe (runtime/native32)
#   ./build-linux.sh          # Linux: gcc + SDL3, 64-bit -> build-linux/hellbender (runtime/win32hle, no Wine);
#                             # BITS=32 in front -> build-linux32/ (cmake/linux-i386.cmake)
#
# The toolkit is ../pcrecomp on win32hle-d3d-dx3, or -DPCRECOMP=<checkout>.
# =============================================================================
cmake_minimum_required(VERSION 3.20)
# The C runtime linked in: a test VM has no 32-bit VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(hellbender C)

set(OHB_GEOMETRY_SOURCES src/engine/math/projection.c
    src/engine/renderer/polygon.c src/engine/renderer/scan.c src/engine/renderer/span.c)
option(HELLBENDER_GEOMETRY_ONLY "Build portable geometry and tests without a game install" OFF)
if(HELLBENDER_GEOMETRY_ONLY)
  add_library(ohb_geometry STATIC ${OHB_GEOMETRY_SOURCES})
  target_include_directories(ohb_geometry PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/engine")
  target_compile_features(ohb_geometry PUBLIC c_std_11)
  include(CTest)
  if(BUILD_TESTING)
    foreach(test IN ITEMS projection polygon span)
      add_executable(test_${test} tools/test_${test}.c)
      target_link_libraries(test_${test} PRIVATE ohb_geometry)
      add_test(NAME ${test} COMMAND test_${test})
    endforeach()
    if(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
      add_executable(test_span_stream tools/test_span_stream.c)
      target_link_libraries(test_span_stream PRIVATE ohb_geometry)
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      add_executable(test_polygon_live tools/test_polygon_live.c)
      target_link_libraries(test_polygon_live PRIVATE ohb_geometry)
    endif()
  endif()
  return()
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4 AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "the native32 host must be 32-bit: build.cmd (vcvarsall amd64_x86)")
endif()
# Where the game's memory is. In a 32-bit host its addresses are the host's;
# in a 64-bit one its 4 GB is one block at a fixed address (win32hle's
# README, Guest memory).
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  set(GUEST_MEMORY RECOMP_FLAT_MEMORY)
else()
  set(GUEST_MEMORY RECOMP_MEM_BASE=0x100000000000ull)
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

set(PCRECOMP "${CMAKE_SOURCE_DIR}/../pcrecomp" CACHE PATH "pcrecomp checkout (win32hle-d3d-dx3)")
if(NOT EXISTS "${PCRECOMP}/cmake/pcrecomp_gen.cmake")
  message(FATAL_ERROR "no pcrecomp at ${PCRECOMP}: git clone -b win32hle-d3d-dx3 https://github.com/CodaLilitari/pcrecomp next to this folder, or -DPCRECOMP=<checkout>")
endif()
include(${PCRECOMP}/cmake/pcrecomp_gen.cmake)

# Hand-written replacements for lifted functions (src/replace,
# docs/replacements.md): the lifted ones they take the place of are renamed
# sub_XXXXXXXX_lifted, here at configure time as after each lift.
file(GLOB REPLACE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/replace/*.c")
list(APPEND REPLACE_SOURCES ${OHB_GEOMETRY_SOURCES})
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  execute_process(COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/replacements.py
                  RESULT_VARIABLE REPLACE_RESULT)
  if(NOT REPLACE_RESULT EQUAL 0)
    message(FATAL_ERROR "tools/replacements.py failed")
  endif()
else()
  message(WARNING "no Python 3: the lifted C may not agree with src/replace (tools/replacements.py)")
endif()

# pcrecomp's function tracing (--calltrace, --firsthit, --watch ...: README,
# Tracing). Off by default: every lifted function's entry then pays for it.
option(HELLBENDER_TRACE "build with pcrecomp's function tracing" OFF)

# ---- native Linux: the lifted C on runtime/win32hle (src/linux)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  include(cmake/sdl3.cmake)
  set(HLE ${PCRECOMP}/runtime/win32hle)
  set(CDDA ${PCRECOMP}/runtime/cdda)
  file(GLOB HLE_SOURCES CONFIGURE_DEPENDS "${HLE}/*.c")
  list(FILTER HLE_SOURCES EXCLUDE REGEX "_selftest\\.c$")   # includes ui_paint.c, comctl32_ps.c, smack.c, dplay1_sp.c
  set(LINUX_HOST_SOURCES
    src/linux/main.c
    src/linux/replay.c
    src/linux/replay_heap.c
    src/linux/d3d_log.c
    src/linux/d3d_record.c
    src/linux/wide_panel.c
    src/linux/config_linux.c
    src/linux/pad_linux.c
    src/linux/filedlg_linux.c
  )
  add_executable(hellbender ${LINUX_HOST_SOURCES} ${HLE_SOURCES} ${CDDA}/cdda.c ${REPLACE_SOURCES})
  pcrecomp_gen_sources(hellbender)
  target_include_directories(hellbender PRIVATE src/linux src/replace src/recomp/gen ${HLE} ${CDDA} ${PCRECOMP}/runtime/recomp32)
  target_compile_definitions(hellbender PRIVATE RECOMP_RETADDR=0u ${GUEST_MEMORY} RECOMP_LOCAL_REGS HLE_SDL3)
  option(HELLBENDER_AGENT "Enable local lockstep replay control via a private socket" OFF)
  if(HELLBENDER_AGENT)
    target_sources(hellbender PRIVATE src/linux/agent.c)
    target_compile_definitions(hellbender PRIVATE OHB_AGENT)
  endif()
  option(HELLBENDER_TEST_POLYGONS "Instrument command 37 for the local polygon comparison" OFF)
  if(HELLBENDER_TEST_POLYGONS)
    target_sources(hellbender PRIVATE tools/test_polygon_live.c)
    set_source_files_properties(tools/test_polygon_live.c PROPERTIES COMPILE_DEFINITIONS OHB_POLYGON_PROBE)
    target_link_options(hellbender PRIVATE -Wl,--wrap=sub_004597D0 -Wl,--wrap=sub_00437F90
      -Wl,--wrap=sub_004261F0 -Wl,--wrap=sub_004A9581)
  endif()
  option(HELLBENDER_TEST_SPANS "Compare each software mode 5 span with the local lift" OFF)
  if(HELLBENDER_TEST_SPANS)
    target_sources(hellbender PRIVATE tools/test_span_live.c tools/test_span_stream.c)
    set_source_files_properties(tools/test_span_stream.c PROPERTIES COMPILE_DEFINITIONS OHB_SPAN_PROBE)
    target_link_options(hellbender PRIVATE -Wl,--wrap=sub_004A7C18
      -Wl,--wrap=sub_004A7C18_lifted -Wl,--wrap=hle_exit)
    if(HELLBENDER_TRACE)
      target_link_options(hellbender PRIVATE -Wl,--wrap=recomp_trace_enter)
    endif()
  endif()
  # 64-bit file offsets: a 32-bit stat fails with EOVERFLOW on a disk with
  # 64-bit inode numbers (XFS, Btrfs, WSL's /mnt), and the game's files with it.
  set_source_files_properties(${LINUX_HOST_SOURCES} ${HLE_SOURCES} ${CDDA}/cdda.c PROPERTIES COMPILE_DEFINITIONS "_FILE_OFFSET_BITS=64")
  target_compile_options(hellbender PRIVATE -fno-strict-aliasing -fwrapv)
  target_link_libraries(hellbender PRIVATE SDL3_ttf::SDL3_ttf SDL3::SDL3 pthread m)
  # --replay (src/linux/replay.c, replay_heap.c): the runtime's clock calls,
  # and its heap calls, go through the host, which passes them on unless a
  # replay is running.
  target_link_options(hellbender PRIVATE -Wl,--wrap=hle_ticks_ms -Wl,--wrap=hle_mono_ns
    -Wl,--wrap=hle_heap_alloc -Wl,--wrap=hle_heap_realloc -Wl,--wrap=hle_heap_free
    -Wl,--wrap=hle_alloc -Wl,--wrap=hle_free -Wl,--wrap=hle_guest_strdup
    -Wl,--wrap=hle_scratch -Wl,--wrap=hle_scratch_copy -Wl,--wrap=hle_scratch_mark
    -Wl,--wrap=hle_scratch_release)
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
  ${REPLACE_SOURCES}
)
# The generated C at /Od (-DPCRECOMP_GEN_OPT=ON for /O2).
pcrecomp_gen_sources(hellbender)
# The window: the shared presenter (Direct3D 11, F10, F11, hellbender-recomp.ini, the pad).
include(${PCRECOMP}/cmake/pcrecomp_present.cmake)
pcrecomp_present(hellbender)
target_include_directories(hellbender PRIVATE
  src/runtime src/replace src/recomp/gen ${PCRECOMP}/runtime ${PCRECOMP}/runtime/native32 ${PCRECOMP}/runtime/cdda ${PCRECOMP}/runtime/recomp32)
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
