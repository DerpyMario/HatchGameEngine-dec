#ifndef STANDARDSDL2_H
#define STANDARDSDL2_H

#if WIN32
// SDL2 includes
#include <SDL2/SDL.h>
#elif MACOSX
// SDL2 includes
#include <SDL2/SDL.h>
#elif SWITCH
// SDL2 includes
#include <SDL2/SDL.h>
// Important includes
#ifdef __SWITCH2__
// libounce, the Switch 2's libnx, calls its hardware video decoder's handle
// VideoDecoder, which is also one of the engine's classes. The engine does not
// use the decoder, so its name is changed on the way in.
#define VideoDecoder SwitchVideoDecoder
#include <switch.h>
#undef VideoDecoder
#else
#include <switch.h>
#endif
#elif IOS
// SDL2 includes
#include "SDL.h"
#elif ANDROID
// SDL2 includes
#include <SDL.h>
#include <SDL_opengles2.h>
#elif XBOX
// SDL2 includes
#include <SDL.h>
#elif EMSCRIPTEN
// SDL2 includes
#include <SDL.h>
#elif PLAYSTATION
// SDL2 includes
#include <SDL.h>
#elif N3DS
// SDL2 includes. libctru's own <3ds.h> is left to the files that need it: it
// names types like Thread and Handle that would collide with the engine's.
#include <SDL.h>
#elif LINUX
// SDL2 includes
#include <SDL.h>
#endif

// devkitARM's C library already has a uint, and it is unsigned int, where
// uint32_t there is unsigned long, so the two cannot both be declared.
#if !N3DS
typedef uint32_t uint;
#endif

#endif // STANDARDSDL2_H
