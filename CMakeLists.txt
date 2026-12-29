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
set(PPC_BIN "/opt/ppc-amigaos/bin" CACHE PATH "Directory with a PowerPC ELF GCC (ppc-amigaos-gcc)")
find_program(PPCLIB_PUP_PPCCC ppc-amigaos-gcc HINTS "${PPC_BIN}")
if(NOT PPCLIB_PUP_PPCCC)
    message(FATAL_ERROR "A PowerPC ELF GCC is needed for the PowerPC side (set PPC_BIN)")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(S "${CMAKE_CURRENT_SOURCE_DIR}")
set(G "${CMAKE_CURRENT_BINARY_DIR}/gen")
# The PowerPC side: one relocatable ELF object, carried inside the library as a byte array and loaded by
# the library's own ELF loader. Only the object format is used from that compiler, nothing of its system.
add_custom_command(
    OUTPUT "${G}/glue_elf.h"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${G}"
    COMMAND "${PPCLIB_PUP_PPCCC}" -O1 -mcpu=750 -ffreestanding -fno-pic -msdata=none -fno-asynchronous-unwind-tables
            -fno-builtin -Wall -c "${S}/src/glue_ppc.c" -o "${G}/glue_ppc.o"
    COMMAND "${Python3_EXECUTABLE}" "${S}/tools/bin2c.py" "${G}/glue_ppc.o" "${G}/glue_elf.h" glue_elf
    DEPENDS "${S}/src/glue_ppc.c" "${S}/tools/bin2c.py"
    COMMENT "ppc.library: PowerPC side"
    VERBATIM)
add_custom_command(
    OUTPUT "${PPCLIB_PUP_OUT}/ppc.library"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${PPCLIB_PUP_OUT}"
    COMMAND ${CMAKE_COMMAND} -E env "PATH=${M68K_BIN}:$ENV{PATH}" "${PPCLIB_PUP_CC}" -m68020-60 -O1 -Wall -Wno-pointer-sign
            -fno-toplevel-reorder -fno-builtin -nostartfiles -nostdlib -I${PPCCORE_INCLUDE} -I${G}
            -o "${PPCLIB_PUP_OUT}/ppc.library" "${S}/src/ppclib.c" "${S}/src/elfload.c" -lgcc
    DEPENDS "${S}/src/ppclib.c" "${S}/src/elfload.c" "${S}/src/elfload.h" "${G}/glue_elf.h" "${PPCCORE_INCLUDE}/ppccore/ppccore.h"
    COMMENT "ppc.library"
    VERBATIM)
# The command that opens the library at system start (a program: GPL-2.0-only).
add_custom_command(
    OUTPUT "${PPCLIB_PUP_OUT}/LoadPPCLib"
    COMMAND ${CMAKE_COMMAND} -E env "PATH=${M68K_BIN}:$ENV{PATH}" "${PPCLIB_PUP_CC}" -noixemul -m68020 -O1 -Wall
            -o "${PPCLIB_PUP_OUT}/LoadPPCLib" "${S}/tools/LoadPPCLib.c"
    DEPENDS "${S}/tools/LoadPPCLib.c"
    COMMENT "LoadPPCLib"
    VERBATIM)
add_custom_target(ppclib ALL DEPENDS "${PPCLIB_PUP_OUT}/ppc.library" "${PPCLIB_PUP_OUT}/LoadPPCLib")
