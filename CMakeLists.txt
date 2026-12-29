# =============================================================================
# OpenHellbender (1996 game data, standalone engine by default)
#
#   cmake -S . -B ../ohb -G Ninja && cmake --build ../ohb
#
# For the optional static recompilation (-DOHB_STANDALONE=OFF):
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
# What else of the engine the replacements in src/replace use.
set(OHB_WORLD_SOURCES src/engine/data/pod.c src/engine/data/art.c src/engine/data/lines.c
    src/engine/world/ground.c src/engine/world/caves.c src/engine/world/collide.c src/engine/world/quakes.c
    src/engine/battle/blasts.c src/engine/battle/shots.c src/engine/battle/weapons.c src/engine/battle/actors.c
    src/engine/battle/player.c src/engine/battle/doings.c src/engine/battle/fighters.c src/engine/battle/swarm.c src/engine/battle/gunners.c src/engine/battle/pilots.c
    src/engine/battle/lurkers.c src/engine/battle/walkers.c src/engine/battle/gifts.c src/engine/battle/goals.c src/engine/battle/others.c
    src/engine/flight/ship.c src/engine/math/angle.c src/engine/math/trig.c)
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
    # The menus, with a made-up program behind them.
    add_executable(test_menu tools/test_menu.c src/engine/ui/menu.c src/engine/ui/ui.c
      src/engine/data/pod.c src/engine/data/campaign.c src/engine/data/controls.c)
    target_include_directories(test_menu PRIVATE src/engine/ui src/engine/data)
    if(UNIX)
      target_link_libraries(test_menu PRIVATE m)
    endif()
    add_test(NAME menu COMMAND test_menu)
    add_executable(test_display tools/test_display.c src/engine/ui/display.c src/engine/ui/cockpit.c src/engine/ui/others.c src/engine/ui/hologram.c src/engine/ui/ui.c
      src/engine/data/model.c src/engine/data/lines.c src/engine/data/pod.c src/engine/math/angle.c src/engine/math/projection.c src/engine/math/trig.c)
    target_include_directories(test_display PRIVATE src/engine/ui src/engine/data src/engine/math)
    if(UNIX)
      target_link_libraries(test_display PRIVATE m)
    endif()
    add_test(NAME display COMMAND test_display)
    # What is said to a router and read of its answers.
    add_executable(test_gateway tools/test_gateway.c src/standalone/gateway.c)
    target_include_directories(test_gateway PRIVATE src/standalone)
    add_test(NAME gateway COMMAND test_gateway)
    # The world on a made-up map: heights, collisions, lamps, the ship's flight.
    add_executable(test_world tools/test_world.c src/engine/world/collide.c src/engine/world/ground.c src/engine/world/lamps.c
      src/engine/world/quakes.c src/engine/flight/ship.c src/engine/data/pod.c src/engine/data/lines.c src/engine/data/terrain.c
      src/engine/math/angle.c src/engine/math/projection.c src/engine/math/trig.c)
    target_include_directories(test_world PRIVATE src/engine/data src/engine/flight src/engine/math src/engine/world)
    if(UNIX)
      target_link_libraries(test_world PRIVATE m)
      target_compile_options(test_world PRIVATE -ffp-contract=off -fwrapv)
    endif()
    add_test(NAME world COMMAND test_world)
    # A flight that shoots, what the things of a mission do, and several who fly against each other, in made-up worlds too.
    file(GLOB FLOWN src/engine/battle/*.c src/engine/flight/*.c src/engine/world/*.c)
    # Compile the common simulation once for the small tests and the optional
    # archive checks. All of them must agree about fixed point wrap and rounding.
    set(MATCH ${FLOWN} src/engine/data/pod.c src/engine/data/lines.c src/engine/data/level.c
      src/engine/data/terrain.c src/engine/data/art.c src/engine/data/things.c src/engine/data/model.c src/engine/data/objectives.c
      src/engine/data/paths.c src/engine/data/pickups.c src/engine/data/hel.c src/engine/math/angle.c src/engine/math/projection.c src/engine/math/trig.c)
    set(FLIGHT_INCLUDES src/engine/battle src/engine/data src/engine/flight src/engine/math src/engine/world tools)
    add_library(ohb_test_flights STATIC ${MATCH} src/engine/data/campaign.c)
    target_include_directories(ohb_test_flights PUBLIC ${FLIGHT_INCLUDES})
    if(UNIX)
      target_link_libraries(ohb_test_flights PUBLIC m)
      target_compile_options(ohb_test_flights PUBLIC -ffp-contract=off -fwrapv)
    endif()
    foreach(test IN ITEMS battle things goals match ways)
      add_executable(test_${test} tools/test_${test}.c)
      target_link_libraries(test_${test} PRIVATE ohb_test_flights)
      add_test(NAME ${test} COMMAND test_${test})
    endforeach()
    # These need the player's own archives. Build only when explicitly requested.
    foreach(test IN ITEMS bots keep flight campaign original)
      add_executable(test_${test} EXCLUDE_FROM_ALL tools/test_${test}.c)
      target_link_libraries(test_${test} PRIVATE ohb_test_flights)
    endforeach()
    # Several machines in one. Keep the long network simulation optimized
    # even in an otherwise unoptimized build.
    file(GLOB NET src/engine/net/*.c)
    add_executable(test_net tools/test_net.c ${NET} ${MATCH})
    target_include_directories(test_net PRIVATE ${FLIGHT_INCLUDES} src/engine/net)
    if(UNIX)
      target_link_libraries(test_net PRIVATE m)
      target_compile_options(test_net PRIVATE -O2 -ffp-contract=off -fwrapv)
    endif()
    add_test(NAME net COMMAND test_net)
    # What one hears, without a device.
    add_executable(test_sound tools/test_sound.c src/engine/sound/resample.c src/engine/sound/mixer.c src/engine/sound/speech.c src/engine/data/wave.c src/engine/data/pod.c)
    target_include_directories(test_sound PRIVATE src/engine/battle src/engine/data src/engine/math src/engine/sound)
    if(UNIX)
      target_link_libraries(test_sound PRIVATE m)
    endif()
    add_test(NAME sound COMMAND test_sound)
    add_executable(test_film tools/test_film.c src/engine/data/film.c)
    target_include_directories(test_film PRIVATE src/engine/data)
    add_test(NAME film COMMAND test_film)
    add_executable(test_models tools/test_models.c src/engine/data/model.c src/engine/data/pod.c src/engine/data/lines.c src/engine/math/angle.c
      src/engine/math/projection.c src/engine/math/trig.c)
    target_include_directories(test_models PRIVATE src/engine/data src/engine/math)
    if(UNIX)
      target_link_libraries(test_models PRIVATE m)
    endif()
    add_test(NAME models COMMAND test_models)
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

# Our own program instead of the recompiled one.
option(OHB_STANDALONE "Build src/standalone, which needs no HELLBEND.EXE and no lift, and nothing else" ON)
if(OHB_STANDALONE)
  include(cmake/standalone.cmake)
  return()
endif()

if(MSVC AND NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "the native32 host must be 32-bit: build.cmd (vcvarsall amd64_x86)")
endif()
if(WIN32 AND NOT MSVC AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "the portable host is 64-bit on Windows: a 32-bit one is native32's, with MSVC")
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
list(APPEND REPLACE_SOURCES ${OHB_GEOMETRY_SOURCES} ${OHB_WORLD_SOURCES})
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

# ---- the portable host: the lifted C on runtime/win32hle (src/portable), for
# Linux, and for 64-bit Windows with a mingw-w64 compiler
if(NOT MSVC)
  include(cmake/sdl3.cmake)
  set(HLE ${PCRECOMP}/runtime/win32hle)
  # The toolkit's last change this host needs, found by a line it added.
  file(STRINGS "${HLE}/win32hle.h" OHB_TOOLKIT REGEX "hle_screen_scan_code" LIMIT_COUNT 1)
  if(NOT OHB_TOOLKIT)
    message(FATAL_ERROR "the pcrecomp at ${PCRECOMP} is too old. Update it: git -C ${PCRECOMP} pull, on branch win32hle-d3d-dx3")
  endif()
  set(CDDA ${PCRECOMP}/runtime/cdda)
  file(GLOB HLE_SOURCES CONFIGURE_DEPENDS "${HLE}/*.c")
  list(FILTER HLE_SOURCES EXCLUDE REGEX "_selftest\\.c$")   # includes ui_paint.c, comctl32_ps.c, smack.c, dplay1_sp.c
  set(HOST_SOURCES
    src/portable/main.c
    src/portable/os.c
    src/portable/agent.c
    src/portable/replay.c
    src/portable/replay_heap.c
    src/portable/d3d_log.c
    src/portable/d3d_record.c
    src/portable/wide_panel.c
    src/portable/pack.c
    src/portable/textures.c
    src/portable/config.c
    src/portable/pad.c
    src/portable/filedlg.c
    src/portable/settings.c
    src/portable/menus.c
    src/portable/ui_sdl.c
    src/engine/ui/ui.c
    src/engine/ui/menu.c
    src/engine/ui/emblem.c
    src/engine/data/campaign.c
    src/engine/data/controls.c
  )
  # The menus' typefaces (assets/fonts, NOTICE), in the program.
  include(cmake/embed.cmake)
  ohb_embed(HOST_SOURCES assets/fonts/Michroma-Regular.ttf ohb_font_sign assets/fonts/Barlow-Medium.ttf ohb_font_text)
  set(WRITTEN_SOURCES ${HOST_SOURCES} ${HLE_SOURCES} ${CDDA}/cdda.c ${REPLACE_SOURCES})   # by hand, not lifted
  add_executable(hellbender)
  # The FPU's angles are the project's own (src/engine/math/trig.h), so that
  # every C library gives the game the same.
  pcrecomp_gen_sources(hellbender OPTIONS -DOHB_TRIG_LIFTED -include "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/math/trig.h")
  target_include_directories(hellbender PRIVATE src/portable src/replace src/engine/ui src/engine/data src/recomp/gen ${HLE} ${CDDA} ${PCRECOMP}/runtime/recomp32)
  target_compile_definitions(hellbender PRIVATE RECOMP_RETADDR=0u ${GUEST_MEMORY} RECOMP_LOCAL_REGS HLE_SDL3 OHB_AGENT)
  option(HELLBENDER_TEST_POLYGONS "Instrument command 37 for the local polygon comparison" OFF)
  if(HELLBENDER_TEST_POLYGONS)
    list(APPEND WRITTEN_SOURCES tools/test_polygon_live.c)
    set_source_files_properties(tools/test_polygon_live.c PROPERTIES COMPILE_DEFINITIONS OHB_POLYGON_PROBE)
    target_link_options(hellbender PRIVATE -Wl,--wrap=sub_004597D0 -Wl,--wrap=sub_00437F90
      -Wl,--wrap=sub_004261F0 -Wl,--wrap=sub_004A9581)
  endif()
  option(HELLBENDER_TEST_TRACES "Compare random collision traces with the local lift" OFF)
  if(HELLBENDER_TEST_TRACES)
    list(APPEND WRITTEN_SOURCES tools/test_trace_live.c)
    target_link_options(hellbender PRIVATE -Wl,--wrap=sub_004279B0)
  endif()
  option(HELLBENDER_TEST_QUAKES "Compare moving ground, shot at at random, with the local lift" OFF)
  if(HELLBENDER_TEST_QUAKES)
    list(APPEND WRITTEN_SOURCES tools/test_quake_live.c)
    target_link_options(hellbender PRIVATE -Wl,--wrap=sub_004122A0)
  endif()
  option(HELLBENDER_TEST_BOTH "Run replacements and the original's functions from the same memory, and compare what they leave" OFF)
  if(HELLBENDER_TEST_BOTH)
    list(APPEND WRITTEN_SOURCES tools/test_both.c)
    target_compile_definitions(hellbender PRIVATE OHB_TEST_BOTH)
    target_link_options(hellbender PRIVATE -Wl,--wrap=sub_0040E700 --coverage)
    file(GLOB OHB_SHOWN "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/battle/*.c")   # which lines of these have run: gcov
    set_source_files_properties(${OHB_SHOWN} PROPERTIES COMPILE_OPTIONS --coverage)
  endif()
  option(HELLBENDER_TEST_SPANS "Compare each software mode 5 span with the local lift" OFF)
  if(HELLBENDER_TEST_SPANS)
    list(APPEND WRITTEN_SOURCES tools/test_span_live.c tools/test_span_stream.c)
    set_source_files_properties(tools/test_span_stream.c PROPERTIES COMPILE_DEFINITIONS OHB_SPAN_PROBE)
    target_link_options(hellbender PRIVATE -Wl,--wrap=sub_004A7C18
      -Wl,--wrap=sub_004A7C18_lifted -Wl,--wrap=hle_exit)
    if(HELLBENDER_TRACE)
      target_link_options(hellbender PRIVATE -Wl,--wrap=recomp_trace_enter)
    endif()
  endif()
  # 64-bit file offsets: a 32-bit stat fails with EOVERFLOW on a disk with
  # 64-bit inode numbers (XFS, Btrfs, WSL's /mnt), and the game's files with it.
  set_source_files_properties(${HOST_SOURCES} ${HLE_SOURCES} ${CDDA}/cdda.c PROPERTIES COMPILE_DEFINITIONS "_FILE_OFFSET_BITS=64")
  # No fused multiply-adds: they round once where the game's FPU rounds twice,
  # and only some processors have them.
  target_compile_options(hellbender PRIVATE -fno-strict-aliasing -fwrapv -ffp-contract=off)
  target_link_libraries(hellbender PRIVATE SDL3_ttf::SDL3_ttf SDL3::SDL3 pthread m)
  if(HELLBENDER_TRACE)
    # The tracer is Windows code; the two calls it makes come from
    # src/portable/compat/windows.h, which only it sees.
    set(TRACE_C ${PCRECOMP}/runtime/recomp32/recomp_trace.c)
    target_sources(hellbender PRIVATE ${TRACE_C})
    list(APPEND WRITTEN_SOURCES src/trace/profile.c)
    target_include_directories(hellbender PRIVATE src/trace)
    set_source_files_properties(${TRACE_C} PROPERTIES
      INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/src/portable/compat)
    # host_lite.c and the tracer both define g_cur_import, the name of the last
    # native call: with -fcommon the tracer's definition is the one both use.
    set_property(SOURCE ${HLE}/host_lite.c APPEND PROPERTY COMPILE_OPTIONS -fcommon)
    target_compile_definitions(hellbender PRIVATE RECOMP_TRACE=1)
  endif()
  target_sources(hellbender PRIVATE ${WRITTEN_SOURCES})
  if(WIN32)
    # The POSIX the runtime and the host use, on Windows (win32hle's win/).
    # The game runs on the first thread, and lifted code nests deep: Windows'
    # 1 MB of stack becomes 16 (Linux has 8). No compiler DLLs to ship.
    file(GLOB HLE_WIN_SOURCES CONFIGURE_DEPENDS "${HLE}/win/*.c")
    target_sources(hellbender PRIVATE ${HLE_WIN_SOURCES})
    target_include_directories(hellbender PRIVATE ${HLE}/win)
    set_property(SOURCE ${WRITTEN_SOURCES} ${HLE_WIN_SOURCES} APPEND PROPERTY COMPILE_OPTIONS -include posix.h)
    target_link_libraries(hellbender PRIVATE ws2_32)
    target_link_options(hellbender PRIVATE -static -Wl,--stack,16777216)
  endif()
  # --replay (src/portable/replay.c, replay_heap.c): calls to the runtime's
  # clock and heap go to the host's __wrap_X, which passes them on to the
  # runtime's own, __real_X, unless a replay is running. That is what GNU ld's
  # --wrap does; naming them as each file is compiled works with any linker.
  set(WRAP_kernel32.c hle_ticks_ms)
  set(WRAP_host_lite.c hle_mono_ns)
  set(WRAP_guest_mem.c hle_heap_alloc hle_heap_realloc hle_heap_free hle_alloc hle_free hle_guest_strdup
    hle_scratch hle_scratch_copy hle_scratch_mark hle_scratch_release)
  foreach(home kernel32.c host_lite.c guest_mem.c)
    foreach(f ${WRAP_${home}})
      set_property(SOURCE ${WRITTEN_SOURCES} APPEND PROPERTY COMPILE_OPTIONS -D${f}=__wrap_${f})
      set_property(SOURCE ${HLE}/${home} APPEND PROPERTY COMPILE_OPTIONS -U${f} -D${f}=__real_${f})
    endforeach()
  endforeach()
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
  src/runtime src/replace src/engine/data src/recomp/gen ${PCRECOMP}/runtime ${PCRECOMP}/runtime/native32 ${PCRECOMP}/runtime/cdda ${PCRECOMP}/runtime/recomp32)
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
