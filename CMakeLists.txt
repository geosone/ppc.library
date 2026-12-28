# ppc.library for AmigaOS 3.x, built with m68k-amigaos-gcc.
#
#   cmake -S . -B build && cmake --build build
#
# Cache variables:
#   M68K_BIN         directory with m68k-amigaos-gcc (default /opt/amiga/bin)
#   PPCLIB_PUP_OUT   where the library goes (default <build directory>/out)
#   PPCCORE_INCLUDE  include directory of ppccore.library (default ../ppccore.library/include)
#
# The compiler is called directly (no C library, no start-up code); no CMake toolchain file is needed.
# Can be used with add_subdirectory().
cmake_minimum_required(VERSION 3.16)
project(ppc.library NONE)

set(M68K_BIN "/opt/amiga/bin" CACHE PATH "Directory with the m68k-amigaos GCC")
set(PPCLIB_PUP_OUT "${CMAKE_CURRENT_BINARY_DIR}/out" CACHE PATH "Directory for ppc.library")
set(PPCCORE_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/../ppccore.library/include" CACHE PATH "Include directory of ppccore.library")
find_program(PPCLIB_PUP_CC m68k-amigaos-gcc HINTS "${M68K_BIN}")
if(NOT PPCLIB_PUP_CC)
    message(FATAL_ERROR "m68k-amigaos-gcc is needed (set M68K_BIN)")
endif()
set(S "${CMAKE_CURRENT_SOURCE_DIR}")
add_custom_command(
    OUTPUT "${PPCLIB_PUP_OUT}/ppc.library"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PPCLIB_PUP_OUT}"
    COMMAND ${CMAKE_COMMAND} -E env "PATH=${M68K_BIN}:$ENV{PATH}" "${PPCLIB_PUP_CC}" -m68020-60 -O1 -Wall -Wno-pointer-sign
            -fno-toplevel-reorder -nostartfiles -nostdlib -I${PPCCORE_INCLUDE} -o "${PPCLIB_PUP_OUT}/ppc.library" "${S}/src/ppclib.c" -lgcc
    DEPENDS "${S}/src/ppclib.c" "${PPCCORE_INCLUDE}/ppccore/ppccore.h"
    COMMENT "ppc.library"
    VERBATIM)
add_custom_target(ppclib ALL DEPENDS "${PPCLIB_PUP_OUT}/ppc.library")
