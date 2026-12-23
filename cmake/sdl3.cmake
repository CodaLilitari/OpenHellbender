# SDL3 and SDL3_ttf for the portable host (src/portable): the system's packages,
# or, where there are none (Ubuntu 24.04), built into the program from their
# release tags.
#
#   -DOHB_SDL=auto     the system's if it has both, else from source (default)
#   -DOHB_SDL=system   the system's only
#   -DOHB_SDL=build    from source, whatever the system has
# OHB_SDL_OLDEST is the oldest SDL3 that will do; src/standalone wants 3.4.
set(OHB_SDL auto CACHE STRING "SDL3 and SDL3_ttf: auto, system or build")
if(NOT OHB_SDL_OLDEST)
  set(OHB_SDL_OLDEST 3.2)
endif()

if(NOT OHB_SDL STREQUAL "build")
  find_package(SDL3 ${OHB_SDL_OLDEST} CONFIG QUIET)
  find_package(SDL3_ttf 3.2 CONFIG QUIET)
endif()

if(SDL3_FOUND AND SDL3_ttf_FOUND)
  message(STATUS "SDL3 ${SDL3_VERSION}, SDL3_ttf ${SDL3_ttf_VERSION}: the system's")
  if(SDL3_VERSION VERSION_LESS 3.4)
    message(STATUS "  no graphics card with it: SDL 3.4 is the first that can draw Direct3D's bigger pictures there. -DOHB_SDL=build builds 3.4.22 in")
  endif()
elseif(OHB_SDL STREQUAL "system")
  message(FATAL_ERROR "SDL3 ${OHB_SDL_OLDEST} and SDL3_ttf 3.2 are not both installed (README, Linux), or -DOHB_SDL=build")
else()
  message(STATUS "SDL3 3.4.22 and SDL3_ttf 3.2.2: from source")
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3 GIT_REPOSITORY https://github.com/libsdl-org/SDL
    GIT_TAG release-3.4.22 GIT_SHALLOW ON OVERRIDE_FIND_PACKAGE)
  # Text needs FreeType alone: no shaping, no colour emoji.
  set(SDLTTF_HARFBUZZ OFF CACHE BOOL "" FORCE)
  set(SDLTTF_PLUTOSVG OFF CACHE BOOL "" FORCE)
  set(SDLTTF_SAMPLES OFF CACHE BOOL "" FORCE)
  set(SDLTTF_INSTALL OFF CACHE BOOL "" FORCE)
  find_package(Freetype QUIET)
  if(Freetype_FOUND)
    set(SDLTTF_VENDORED OFF CACHE BOOL "" FORCE)
    set(ttf_submodules "")
  else()
    set(SDLTTF_VENDORED ON CACHE BOOL "" FORCE)
    set(ttf_submodules external/freetype)
  endif()
  FetchContent_Declare(SDL3_ttf GIT_REPOSITORY https://github.com/libsdl-org/SDL_ttf
    GIT_TAG release-3.2.2 GIT_SHALLOW ON GIT_SUBMODULES "${ttf_submodules}")
  set(shared_was "${BUILD_SHARED_LIBS}")
  set(BUILD_SHARED_LIBS OFF)
  FetchContent_MakeAvailable(SDL3 SDL3_ttf)
  set(BUILD_SHARED_LIBS "${shared_was}")
  # A tag can be moved; these are the commits this was checked with.
  find_package(Git REQUIRED)
  foreach(pin "sdl3 4efb4a0d95e8187a77f2574d197e6843e483c5bf" "sdl3_ttf a1ce3670aec736ecbf0936c43f2f0cc53aa61e5b")
    separate_arguments(pin UNIX_COMMAND "${pin}")
    list(GET pin 0 name)
    list(GET pin 1 want)
    execute_process(COMMAND ${GIT_EXECUTABLE} -C "${${name}_SOURCE_DIR}" rev-parse HEAD
                    OUTPUT_VARIABLE have OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(NOT have STREQUAL want)
      message(FATAL_ERROR "${name}: its release tag is at ${have}, not at ${want} as when this was checked")
    endif()
  endforeach()
endif()
