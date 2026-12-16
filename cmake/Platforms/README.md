# CMake platform files

This folder contains platform specific directives for CMake build.

## Porting to a new platform

New platforms must follow the naming convention `${CMAKE_SYSTEM_NAME}.cmake` so that they can be loaded automatically from the main `CMakeLists.txt` file.

The exceptions are machines whose toolchain names a system that says nothing
about which machine it is: nxdk calls the Xbox `Generic`, and the PS4 and PS5
toolchains both call theirs `FreeBSD`. `CMakeLists.txt` picks `Xbox.cmake`,
`PS4.cmake` and `PS5.cmake` by name for those. The Switch 2 needs no file of
its own: libounce's toolchain keeps the name `NintendoSwitch`.
