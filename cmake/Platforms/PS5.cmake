# The PlayStation 5, as a homebrew payload built with ps5-payload-sdk, the
# open-source SDK for exploited PS5s, and its SDL2 port. The SDK's toolchain
# file, $PS5_PAYLOAD_SDK/toolchain/prospero.cmake, names the system FreeBSD and
# sets PS5, which is what brings the build here.
#
# The SDK and its libraries come from ps5-payload-dev/pacbrew-repo, whose
# releases carry all of it prebuilt; the README has the commands.
#
# The engine draws with its own software renderer and SDL2 puts the result on
# the screen, as on the 3DS. SDL2's PS5 port can also reach the GPU through
# Mesa, but only where Mesa has been installed on the console as well, so the
# engine does not count on it.

add_executable(${PROJECT_NAME} ${HATCH_SOURCES})
target_compile_definitions(${PROJECT_NAME} PRIVATE -DPLAYSTATION5 -DCONSOLE_FILESYSTEM)

set(USING_OPENGL OFF)
set(USE_OPEN_ASSET_IMPORT_LIBRARY OFF)

find_package(SDL2 REQUIRED CONFIG)
if(TARGET SDL2::SDL2-static)
  set(SDL2_LIBRARIES SDL2::SDL2-static)
else()
  set(SDL2_LIBRARIES SDL2::SDL2)
endif()
set(SDL2_INCLUDE_DIRS "")

find_package(PNG)

# What the homebrew launcher runs is a file named eboot.elf in the game's
# folder, beside sce_sys/icon0.png. The build puts both in a runtime folder,
# HatchGameEngine-PS5, and --export-ps5 makes a game's folder from that.
set_target_properties(${PROJECT_NAME} PROPERTIES SUFFIX ".elf")
set(PS5_RUNTIME_DIR "${CMAKE_BINARY_DIR}/HatchGameEngine-PS5")
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E make_directory "${PS5_RUNTIME_DIR}/sce_sys"
  COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:${PROJECT_NAME}>" "${PS5_RUNTIME_DIR}/eboot.elf"
  COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/meta/playstation/icon0.png" "${PS5_RUNTIME_DIR}/sce_sys/"
  COMMENT "Making the PS5 runtime folder"
  VERBATIM)
