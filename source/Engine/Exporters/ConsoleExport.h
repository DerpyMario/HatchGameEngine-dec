#ifndef ENGINE_EXPORTERS_CONSOLEEXPORT_H
#define ENGINE_EXPORTERS_CONSOLEEXPORT_H

#include <Engine/Includes/Standard.h>

// What exporting a whole game did, for the machines that run the engine
// itself.
struct ConsoleExportResult {
    bool   Success;

    int    FileCount;     // files packed into Data.hatch; none when the game was a .hatch already
    size_t DataBytes;     // what they add up to before compression
    size_t PackedBytes;   // Data.hatch itself
    size_t RuntimeBytes;  // the engine, as taken from the runtime
    size_t OutputBytes;   // everything that was written

    char   Message[512];
};

// A picture, one 0xRRGGBBAA word per pixel, left to right and top to bottom.
struct ConsoleExportImage {
    int            Width;
    int            Height;
    vector<Uint32> Pixels;
};

// What the exporters for the machines that run the engine share.
//
// Nothing about a game is converted for those: its Resources folder is packed
// into a Data.hatch, the way a game is shipped anywhere else, and that goes
// beside, or inside, a copy of the engine built for the machine -- the
// runtime. What differs between them is the wrapping, and the title and icon
// the machine's menu shows, which come from GameConfig and a PNG.
class ConsoleExport {
public:
    static bool ReadFile(const char* path, vector<Uint8>* out);
    static bool WriteFile(const char* path, const vector<Uint8>& data);
    static bool WriteFile(const char* path, const std::string& text);
    static bool MakeFolder(const char* path);
    static bool FindRuntime(const char* requested, const char* fileName, std::string* out);

    static bool PackFolder(const char* folder, vector<Uint8>* out, int* fileCount, size_t* dataBytes, char* error, size_t errorSize);
    static bool PackGame(vector<Uint8>* out, ConsoleExportResult* result);

    static const char* Title();
    static const char* ShortTitle();
    static const char* Description();
    static const char* Developer();

    static bool ReadImage(const char* path, ConsoleExportImage* out);
    static void Scale(const ConsoleExportImage& image, int width, int height, ConsoleExportImage* out);
    static void Flatten(ConsoleExportImage* image, Uint32 background);
    static void EncodePNG(const ConsoleExportImage& image, bool alpha, vector<Uint8>* out);
    static void EncodeJPEG(const ConsoleExportImage& image, int quality, vector<Uint8>* out);

    static void CopyText(char* field, size_t fieldBytes, const char* text);
    static void Report(ConsoleExportResult* result, const char* outputPath);
};

#endif /* ENGINE_EXPORTERS_CONSOLEEXPORT_H */
