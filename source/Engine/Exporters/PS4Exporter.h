#ifndef ENGINE_EXPORTERS_PS4EXPORTER_H
#define ENGINE_EXPORTERS_PS4EXPORTER_H

#include <Engine/Exporters/ConsoleExport.h>

// A game for the PlayStation 4, as the project for a package: a folder with
// everything the package holds, and pkg.gp4, which lists it. OpenOrbis's
// PkgTool.Core builds that into a .pkg (see the README); the engine does not
// write packages itself.
//
// The runtime is a folder the engine's PS4 build makes: eboot.bin, which is
// the engine, and the modules and the icon a package has to have. The game is
// packed into a Data.hatch beside eboot.bin, which is where the engine looks
// for it, and the title, version and IDs go in sce_sys/param.sfo.
class PS4Exporter {
private:
    static bool MakeTitleID(const char* requested, std::string* out, char* error, size_t errorSize);
    static std::string MakeContentID(const std::string& titleID);
    static std::string MakeVersion();
    static void BuildParamSFO(const std::string& titleID, const std::string& contentID, vector<Uint8>* out);
    static std::string BuildGP4(const std::string& contentID, const vector<std::string>& files);

public:
    static ConsoleExportResult Export(const char* outputFolder, const char* runtimeFolder, const char* iconPath, const char* titleID);
};

#endif /* ENGINE_EXPORTERS_PS4EXPORTER_H */
