#ifndef ENGINE_EXPORTERS_XBOXSERIESEXPORTER_H
#define ENGINE_EXPORTERS_XBOXSERIESEXPORTER_H

#include <Engine/Exporters/ConsoleExport.h>

// A game for an Xbox Series X|S, or an Xbox One, in Developer Mode, as the
// contents of a UWP package: everything in the package of the engine built for
// UWP -- the runtime, unzipped -- with the game's Data.hatch beside the engine,
// and the game's name, and optionally its icon, in place of the engine's.
// makeappx then packs the folder, and signtool signs it (see the README); the
// engine does not write packages itself.
class XboxSeriesExporter {
private:
    static bool SetAttribute(std::string* xml, const char* element, const char* attribute, const std::string& value);
    static bool SetElementText(std::string* xml, const char* element, const std::string& text);
    static std::string MakePackageName();
    static bool MakeIcons(const char* iconPath, vector<std::string>* names, vector<vector<Uint8>>* contents, char* error, size_t errorSize);

public:
    static ConsoleExportResult Export(const char* outputFolder, const char* runtimeFolder, const char* iconPath);
};

#endif /* ENGINE_EXPORTERS_XBOXSERIESEXPORTER_H */
