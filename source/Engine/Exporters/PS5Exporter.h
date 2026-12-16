#ifndef ENGINE_EXPORTERS_PS5EXPORTER_H
#define ENGINE_EXPORTERS_PS5EXPORTER_H

#include <Engine/Exporters/ConsoleExport.h>

// A game for the PlayStation 5, as a folder for ps5-payload-websrv, the PS5's
// homebrew launcher, which looks for games in /data/homebrew and in a
// homebrew folder on a USB drive.
//
// The folder holds eboot.elf, which is the engine built with ps5-payload-sdk;
// the game, packed into a Data.hatch beside it, which is where the engine
// looks for it; sce_sys/icon0.png, which the launcher shows; and homebrew.js,
// which gives the launcher the game's title and starts eboot.elf in the
// folder.
class PS5Exporter {
private:
    static std::string BuildLauncherScript();

public:
    static ConsoleExportResult Export(const char* outputFolder, const char* runtimePath, const char* iconPath);
};

#endif /* ENGINE_EXPORTERS_PS5EXPORTER_H */
