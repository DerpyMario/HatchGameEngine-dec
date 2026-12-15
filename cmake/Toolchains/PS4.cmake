# CMake toolchain file for the PlayStation 4, with the OpenOrbis PS4 toolchain
# -- the open-source SDK for PS4 homebrew -- and LLVM's clang and lld:
#
#   export OO_PS4_TOOLCHAIN=/path/to/OpenOrbis/PS4Toolchain
#   cmake -DCMAKE_TOOLCHAIN_FILE=cmake/Toolchains/PS4.cmake -S . -B build
#
# OpenOrbis has no CMake support of its own. This does what its sample
# Makefiles do: compile for FreeBSD 12 against its headers, and link with lld,
# its linker script and its crt1.o. cmake/Platforms/PS4.cmake then turns the
# ELF into the eboot.bin a PS4 runs.
#
# It needs OpenOrbis v0.5.2 or later, which is where C++ exceptions arrived;
# the engine reports script errors with them.

set(CMAKE_SYSTEM_NAME FreeBSD)
set(CMAKE_SYSTEM_VERSION 12)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(PS4 TRUE)

if(NOT OO_PS4_TOOLCHAIN)
  set(OO_PS4_TOOLCHAIN "$ENV{OO_PS4_TOOLCHAIN}")
endif()
if(NOT OO_PS4_TOOLCHAIN OR NOT EXISTS "${OO_PS4_TOOLCHAIN}/link.x")
  message(FATAL_ERROR "Set OO_PS4_TOOLCHAIN to the folder the OpenOrbis PS4 toolchain is in.")
endif()
set(OO_PS4_TOOLCHAIN "${OO_PS4_TOOLCHAIN}" CACHE PATH "The OpenOrbis PS4 toolchain")
# The compiler checks run in projects of their own, which need it too.
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES OO_PS4_TOOLCHAIN)

find_program(OO_CLANG NAMES clang-18 clang REQUIRED)
find_program(OO_CLANGXX NAMES clang++-18 clang++ REQUIRED)
find_program(OO_LLD NAMES ld.lld-18 ld.lld REQUIRED)
find_program(OO_AR NAMES llvm-ar-18 llvm-ar REQUIRED)
find_program(OO_RANLIB NAMES llvm-ranlib-18 llvm-ranlib REQUIRED)

set(CMAKE_C_COMPILER "${OO_CLANG}")
set(CMAKE_CXX_COMPILER "${OO_CLANGXX}")
set(CMAKE_C_COMPILER_TARGET x86_64-pc-freebsd12-elf)
set(CMAKE_CXX_COMPILER_TARGET x86_64-pc-freebsd12-elf)
set(CMAKE_LINKER "${OO_LLD}")
set(CMAKE_AR "${OO_AR}")
set(CMAKE_RANLIB "${OO_RANLIB}")

# libc++'s headers wrap the C library's, so they come first.
set(OO_COMMON_FLAGS "-fPIC -funwind-tables -isysroot ${OO_PS4_TOOLCHAIN}")
set(CMAKE_C_FLAGS_INIT "${OO_COMMON_FLAGS} -isystem ${OO_PS4_TOOLCHAIN}/include")
set(CMAKE_CXX_FLAGS_INIT
  "${OO_COMMON_FLAGS} -isystem ${OO_PS4_TOOLCHAIN}/include/c++/v1 -isystem ${OO_PS4_TOOLCHAIN}/include -fexceptions -fcxx-exceptions")

# Linked by lld itself rather than through clang, which would go looking for
# FreeBSD's own start files. crt1.o goes last, as in OpenOrbis's samples.
set(OO_LINK
  "<CMAKE_LINKER> -m elf_x86_64 -pie --script ${OO_PS4_TOOLCHAIN}/link.x --eh-frame-hdr <LINK_FLAGS> <OBJECTS> -o <TARGET> -L${OO_PS4_TOOLCHAIN}/lib <LINK_LIBRARIES>")
set(CMAKE_C_LINK_EXECUTABLE "${OO_LINK} -lc -lkernel ${OO_PS4_TOOLCHAIN}/lib/crt1.o")
set(CMAKE_CXX_LINK_EXECUTABLE "${OO_LINK} -lc++ -lc++abi -lunwind -lc -lkernel ${OO_PS4_TOOLCHAIN}/lib/crt1.o")

# Nothing can be linked before the project says what to link, so the compiler
# checks build a library instead.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH "${OO_PS4_TOOLCHAIN}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
