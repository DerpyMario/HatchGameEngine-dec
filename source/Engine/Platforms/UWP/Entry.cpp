#ifdef UWP

// Where a UWP app starts: SDL2 runs the app's window and its event loop for
// the engine, and calls the engine's main -- which SDL_main.h has renamed
// SDL_main -- from there. SDL2 does not build this part for UWP itself, so the
// app has it, and it has to be compiled as C++/CX (/ZW), which
// cmake/Platforms/WindowsStore.cmake asks for this file alone.
//
// It is the same as SDL2's own src/main/winrt/SDL_winrt_main_NonXAML.cpp.

#include <SDL_main.h>
#undef main
#include <wrl.h>

// The attribute sets the threading model; the warning it brings is not one.
#ifdef _MSC_VER
#pragma warning(disable : 4447)
#endif

[Platform::MTAThread]
int main(Platform::Array<Platform::String ^> ^) {
	return SDL_WinRTRunApp(SDL_main, NULL);
}

#endif /* UWP */
