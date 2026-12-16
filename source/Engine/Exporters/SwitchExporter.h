#ifndef ENGINE_EXPORTERS_SWITCHEXPORTER_H
#define ENGINE_EXPORTERS_SWITCHEXPORTER_H

#include <Engine/Exporters/ConsoleExport.h>

// A game for the Nintendo Switch or the Switch 2, as one .nro the Homebrew
// Menu can run.
//
// An .nro is the engine's code with, optionally, an asset section after it:
// an icon, a NACP -- the title, author and version the menu shows -- and a
// RomFS, a read-only filesystem the program mounts as romfs:/. The runtime is
// an .nro built from the engine, with libnx for the Switch or with libounce
// for the Switch 2; this keeps its code, and gives it the game's NACP and a
// RomFS holding the game, where the engine looks for a Data.hatch when it
// starts.
class SwitchExporter {
private:
    static void BuildRomFS(const char* name, const vector<Uint8>& data, vector<Uint8>* out);
    static void BuildNACP(const Uint8* runtimeNACP, vector<Uint8>* out);
    static int  GetPlatform(const vector<Uint8>& runtime);

public:
    static ConsoleExportResult Export(const char* outputPath, const char* runtimePath, const char* iconPath);
};

#endif /* ENGINE_EXPORTERS_SWITCHEXPORTER_H */
