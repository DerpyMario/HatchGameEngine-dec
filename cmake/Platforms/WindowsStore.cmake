# The engine as a UWP app: how it runs on an Xbox Series X|S, or an Xbox One,
# in Developer Mode, and on Windows 10 and 11. CMake builds for UWP when told
# the system is WindowsStore:
#
#   cmake -S . -B build -G "Visual Studio 17 2022" -A x64 \
#     -DCMAKE_SYSTEM_NAME=WindowsStore -DCMAKE_SYSTEM_VERSION=10.0
#
# Everything here comes with Visual Studio and the Windows SDK, which anyone
# can download; none of it is the GDK with Xbox Extensions, which targets the
# consoles natively and is only for licensed partners under NDA.
#
# SDL2 is built for UWP first (see the README), and found through the CMake
# package that build installs. There is no OpenGL in a UWP app, so the engine
# draws with its own software renderer and SDL2 shows the result through
# Direct3D 11, as on the PlayStations.

add_executable(${PROJECT_NAME} WIN32 ${HATCH_SOURCES})
target_compile_definitions(${PROJECT_NAME} PRIVATE
  -DWIN32 -D_WINDOWS -DUWP -DWINAPI_FAMILY=WINAPI_FAMILY_APP
  -D_CRT_SECURE_NO_WARNINGS)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /wd4244 /wd4267 /wd4305 /wd4717 /EHsc")

set(USING_OPENGL OFF)
set(USE_OPEN_ASSET_IMPORT_LIBRARY OFF)

find_package(SDL2 CONFIG REQUIRED)
if(TARGET SDL2::SDL2-static)
  set(SDL2_LIBRARIES SDL2::SDL2-static)
else()
  set(SDL2_LIBRARIES SDL2::SDL2)
endif()
set(SDL2_INCLUDE_DIRS "")

# SDL2 starts a UWP app itself, from a main written in C++/CX; it is the only
# file of the engine's compiled that way.
set_source_files_properties(source/Engine/Platforms/UWP/Entry.cpp PROPERTIES COMPILE_FLAGS "/ZW")

target_link_libraries(${PROJECT_NAME} Ws2_32.lib)

# The package: its manifest, the images the Xbox dashboard and the Start menu
# show, and, when one is given, the game it carries and the certificate it is
# signed with.
set(UWP_PACKAGE_NAME "HatchGameEngine" CACHE STRING "The package's identity name")
set(UWP_DISPLAY_NAME "Hatch Game Engine" CACHE STRING "The name the dashboard shows")
set(UWP_DESCRIPTION "Hatch Game Engine" CACHE STRING "The package's description")
set(UWP_PUBLISHER "CN=HatchGameEngine" CACHE STRING "The publisher: the subject of the certificate the package is signed with")
set(UWP_PUBLISHER_DISPLAY_NAME "Hatch Game Engine" CACHE STRING "The publisher's name as shown")
set(UWP_PACKAGE_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}.0")
set(UWP_CERTIFICATE "" CACHE FILEPATH "A .pfx to sign the package with")
set(UWP_GAME_DATA "" CACHE FILEPATH "A Data.hatch to put in the package beside the engine")

configure_file("${CMAKE_SOURCE_DIR}/meta/uwp/Package.appxmanifest.in"
  "${CMAKE_BINARY_DIR}/Package.appxmanifest" @ONLY)
target_sources(${PROJECT_NAME} PRIVATE "${CMAKE_BINARY_DIR}/Package.appxmanifest")

file(GLOB UWP_ASSETS "${CMAKE_SOURCE_DIR}/meta/uwp/*.png")
target_sources(${PROJECT_NAME} PRIVATE ${UWP_ASSETS})
set_source_files_properties(${UWP_ASSETS} PROPERTIES
  VS_DEPLOYMENT_CONTENT 1 VS_DEPLOYMENT_LOCATION "Assets")

if(UWP_GAME_DATA)
  target_sources(${PROJECT_NAME} PRIVATE "${UWP_GAME_DATA}")
  set_source_files_properties("${UWP_GAME_DATA}" PROPERTIES VS_DEPLOYMENT_CONTENT 1)
endif()

if(UWP_CERTIFICATE)
  target_sources(${PROJECT_NAME} PRIVATE "${UWP_CERTIFICATE}")
endif()
