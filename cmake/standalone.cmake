# OpenHellbender's own program (src/standalone, docs/standalone.md): the engine
# in src/engine on SDL3's GPU interface. No lifted code, no pcrecomp and no
# Python: a C compiler, SDL3 and SDL3_ttf, and optionally libwebp.
set(OHB_SDL_OLDEST 3.4)        # the menus and the world on one graphics card
include(cmake/sdl3.cmake)
include(cmake/embed.cmake)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

file(GLOB OWN_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/standalone/*.c")
foreach(part battle data flight math net sound ui world)
  file(GLOB more CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/${part}/*.c")
  list(APPEND OWN_SOURCES ${more})
endforeach()
list(APPEND OWN_SOURCES src/portable/ui_sdl.c src/portable/pack.c)
ohb_embed(OWN_SOURCES assets/fonts/Michroma-Regular.ttf ohb_font_sign assets/fonts/Barlow-Medium.ttf ohb_font_text)

add_executable(openhellbender ${OWN_SOURCES})
target_compile_features(openhellbender PRIVATE c_std_11)
include(cmake/film-webp.cmake)
set(OHB_INCLUDES src/standalone src/portable
  src/engine/battle src/engine/data src/engine/flight src/engine/math src/engine/net src/engine/sound src/engine/ui src/engine/world)
target_include_directories(openhellbender PRIVATE ${OHB_INCLUDES})
target_link_libraries(openhellbender PRIVATE SDL3_ttf::SDL3_ttf SDL3::SDL3)
if(NOT MSVC)
  # The flight is the original's to the last bit, and the same on every machine: no fused
  # multiply-adds, and a number that grows too large goes round.
  target_compile_options(openhellbender PRIVATE -Wall -Wextra -ffp-contract=off -fwrapv)
  target_link_libraries(openhellbender PRIVATE m)
endif()
if(WIN32 AND NOT MSVC)
  target_link_options(openhellbender PRIVATE -static)    # no compiler's DLLs to ship
endif()
if(WIN32)
  target_link_libraries(openhellbender PRIVATE ws2_32 iphlpapi)
endif()

option(OHB_STANDALONE_TESTS "Exercise the SDL controls and save files without game data" OFF)
if(OHB_STANDALONE_TESTS)
  enable_testing()
  add_executable(test_standalone_host tools/test_standalone_host.c
    src/standalone/input.c src/standalone/saves.c src/engine/data/controls.c src/engine/data/hel.c
    src/engine/flight/ship.c src/engine/math/angle.c src/engine/math/projection.c src/engine/math/trig.c)
  add_executable(test_standalone_films tools/test_standalone_films.c
    src/standalone/films.c src/standalone/movie_pack.c src/engine/data/film.c src/engine/data/film_scale.c)
  if(TARGET ohb_movie_codec)
    target_link_libraries(test_standalone_films PRIVATE ohb_movie_codec)
  endif()
  foreach(test test_standalone_host test_standalone_films)
    target_compile_features(${test} PRIVATE c_std_11)
    target_include_directories(${test} PRIVATE ${OHB_INCLUDES})
    target_link_libraries(${test} PRIVATE SDL3::SDL3)
    if(NOT MSVC)
      target_compile_options(${test} PRIVATE -Wall -Wextra -ffp-contract=off -fwrapv)
      target_link_libraries(${test} PRIVATE m)
      if(WIN32)
        target_link_options(${test} PRIVATE -static)
      endif()
    endif()
  endforeach()
  add_test(NAME standalone_films COMMAND test_standalone_films)
  add_test(NAME standalone_controls COMMAND test_standalone_host controls)
  add_test(NAME standalone_saves COMMAND test_standalone_host saves)
endif()
