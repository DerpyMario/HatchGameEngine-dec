# The PlayStation 4, as homebrew built with the OpenOrbis PS4 toolchain; see
# cmake/Toolchains/PS4.cmake, which sets PS4 and brings the build here.
#
# OpenOrbis ships SDL2 (a port by znullptr) in its own lib/ and include/, so
# there is nothing else to build first. The engine draws with its own software
# renderer and SDL2 puts the result on the screen.

add_executable(${PROJECT_NAME} ${HATCH_SOURCES})
target_compile_definitions(${PROJECT_NAME} PRIVATE -DPLAYSTATION4 -DCONSOLE_FILESYSTEM)

set(USING_OPENGL OFF)
set(USE_OPEN_ASSET_IMPORT_LIBRARY OFF)

# The system modules SDL2's PS4 port calls into, as stubs OpenOrbis generated,
# and SceNet, which the C library's name lookups go through.
set(SDL2_INCLUDE_DIRS "${OO_PS4_TOOLCHAIN}/include/SDL2")
set(SDL2_LIBRARIES
  "${OO_PS4_TOOLCHAIN}/lib/libSDL2.a"
  -lSceUserService -lSceSystemService -lSceVideoOut -lSceAudioOut -lScePad
  -lSceSysmodule -lSceNet)

# A PS4 runs eboot.bin: the ELF, converted by OpenOrbis's create-fself. It goes
# in a runtime folder, HatchGameEngine-PS4, with what else every package has to
# carry -- OpenOrbis's stand-ins for two system modules, and its right.sprx --
# and the engine's icon. --export-ps4 makes a game's package project from that
# folder. create-fself will not start without the toolchain's location in its
# environment, so it is given it rather than left to the shell's.
set(OO_CREATE_FSELF "${OO_PS4_TOOLCHAIN}/bin/linux/create-fself")
if(CMAKE_HOST_APPLE)
  set(OO_CREATE_FSELF "${OO_PS4_TOOLCHAIN}/bin/macos/create-fself")
endif()
set(PS4_RUNTIME_DIR "${CMAKE_BINARY_DIR}/HatchGameEngine-PS4")
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${PS4_RUNTIME_DIR}/sce_module" "${PS4_RUNTIME_DIR}/sce_sys/about"
  COMMAND ${CMAKE_COMMAND} -E env "OO_PS4_TOOLCHAIN=${OO_PS4_TOOLCHAIN}"
    "${OO_CREATE_FSELF}" "-in=$<TARGET_FILE:${PROJECT_NAME}>"
    "-out=$<TARGET_FILE:${PROJECT_NAME}>.oelf" --eboot "${PS4_RUNTIME_DIR}/eboot.bin" --paid 0x3800000000000011
  COMMAND ${CMAKE_COMMAND} -E copy "${OO_PS4_TOOLCHAIN}/src/modules/libc.prx"
    "${OO_PS4_TOOLCHAIN}/src/modules/libSceFios2.prx" "${PS4_RUNTIME_DIR}/sce_module/"
  COMMAND ${CMAKE_COMMAND} -E copy "${OO_PS4_TOOLCHAIN}/src/modules/right.sprx" "${PS4_RUNTIME_DIR}/sce_sys/about/"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/meta/playstation/icon0.png" "${PS4_RUNTIME_DIR}/sce_sys/"
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
  COMMENT "Making the PS4 runtime folder"
  VERBATIM)
set_target_properties(${PROJECT_NAME} PROPERTIES SUFFIX ".elf")
