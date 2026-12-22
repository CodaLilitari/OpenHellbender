# The Linux host in 32 bits (BITS=32 ./build-linux.sh), where the guest's
# addresses are host addresses: the build the 64-bit one is compared with.
# gcc or clang with -m32 (gcc-multilib), and SDL3 for i386 or its headers.
#
#   cmake -S . -B build-linux32 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/linux-i386.cmake
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR i686)
# Floating point in doubles, as in 64 bits and as the game had it (Microsoft's
# C runtime set the x87 to 53 bits): -mfpmath=387 keeps 64 in its registers,
# and a polygon's edge then lands a pixel away now and then.
set(CMAKE_C_FLAGS_INIT "-m32 -msse2 -mfpmath=sse")
# Not position-independent: i386 PIC spends a register on the GOT, and the
# host sits at 0x08048000, clear of the guest image.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-m32 -no-pie")
set(CMAKE_POSITION_INDEPENDENT_CODE OFF)
# The 32-bit packages: Debian and Ubuntu, Arch (lib32), Fedora (/usr/lib; its
# 64-bit ones are in /usr/lib64). Searched before the system's, not instead:
# Fedora's i686 packages lean on the 64-bit .pc files of their dependencies
# (harfbuzz, zlib...), whose include paths serve both.
foreach(d i386-linux-gnu lib32)
  if(IS_DIRECTORY "/usr/lib/${d}" AND NOT CMAKE_LIBRARY_ARCHITECTURE)
    set(CMAKE_LIBRARY_ARCHITECTURE ${d})
  endif()
endforeach()
if(NOT "$ENV{PKG_CONFIG_PATH}" MATCHES "/usr/lib/i386-linux-gnu/pkgconfig")
  set(ENV{PKG_CONFIG_PATH} "$ENV{PKG_CONFIG_PATH}:/usr/lib/i386-linux-gnu/pkgconfig:/usr/lib32/pkgconfig:/usr/lib/pkgconfig")
endif()
