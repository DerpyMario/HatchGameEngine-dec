#include <Engine/Application.h>
#include <Engine/Diagnostics/Log.h>
#include <Engine/Includes/Standard.h>

#ifdef N3DS
#include <Engine/Platforms/3DS/System.h>
#endif

#if defined(WIN32) && !defined(WINDOWS_CONSOLE_APP) && !defined(_MSC_VER)
int WinMain(int argc, char* argv[]) {
#else
int main(int argc, char* argv[]) {
#endif
#if SWITCH
	Log::Init();
	socketInitializeDefault();
	nxlinkStdio();
	// A game built in, or exported with --export-switch, is in the .nro's
	// RomFS. Without one this fails, harmlessly, and the game is looked for
	// beside the .nro instead.
	romfsInit();
	// pcvInitialize();
	// pcvSetClockRate(PcvModule_CpuBus, 1581000000); // normal:
	// 1020000000, overclock: 1581000000, strong overclock:
	// 1785000000
#endif
#ifdef N3DS
	N3DS_Init();
#endif

	Application::Run(argc, argv);

#if SWITCH
// pcvSetClockRate(PcvModule_CpuBus, 1020000000);
// pcvExit();
	romfsExit();
	socketExit();
#endif
#ifdef N3DS
	N3DS_Quit();
#endif
	return 0;
}
