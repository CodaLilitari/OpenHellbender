# The portable host for 64-bit Windows, with zig's C compiler: clang, its
# linker and mingw-w64's headers and libraries in one package, the same on
# every system (python -m pip install ziglang). tools/build_windows.py finds
# it and passes this file along:
#
#   cmake -S . -B build-windows -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/zig-windows.cmake -DOHB_ZIG=<the zig program>
set(OHB_ZIG "" CACHE FILEPATH "the zig program")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES OHB_ZIG)
if(NOT OHB_ZIG)
  message(FATAL_ERROR "-DOHB_ZIG=<the zig program>: tools/build_windows.py finds it")
endif()
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)
set(CMAKE_C_COMPILER "${OHB_ZIG}" cc)
set(CMAKE_CXX_COMPILER "${OHB_ZIG}" c++)        # SDL has a little C++ on Windows
set(CMAKE_RC_COMPILER "${OHB_ZIG}")
set(CMAKE_C_COMPILER_TARGET x86_64-windows-gnu)
set(CMAKE_CXX_COMPILER_TARGET x86_64-windows-gnu)
# zig checks unoptimised C for undefined behaviour unless told not to, and the
# lifted code has the game's own.
set(CMAKE_C_FLAGS_INIT "-fno-sanitize=undefined")
set(CMAKE_CXX_FLAGS_INIT "-fno-sanitize=undefined")
# zig is one program: its archiver is "zig ar", and its resource compiler
# "zig rc", which CMAKE_AR and CMAKE_RC_COMPILER have no room for.
set(CMAKE_RC_COMPILE_OBJECT "\"${OHB_ZIG}\" rc <DEFINES> <INCLUDES> <FLAGS> /fo <OBJECT> <SOURCE>")
foreach(lang C CXX)
  set(CMAKE_${lang}_ARCHIVE_CREATE "\"${OHB_ZIG}\" ar qc <TARGET> <LINK_FLAGS> <OBJECTS>")
  set(CMAKE_${lang}_ARCHIVE_APPEND "\"${OHB_ZIG}\" ar q <TARGET> <LINK_FLAGS> <OBJECTS>")
  set(CMAKE_${lang}_ARCHIVE_FINISH "\"${OHB_ZIG}\" ranlib <TARGET>")
endforeach()
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
