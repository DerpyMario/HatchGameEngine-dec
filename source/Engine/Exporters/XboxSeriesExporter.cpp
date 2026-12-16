#include <Engine/Exporters/XboxSeriesExporter.h>

#include <Engine/Application.h>
#include <Engine/Filesystem/Directory.h>
#include <Engine/Filesystem/Path.h>
#include <Engine/Utilities/StringUtils.h>

#define DATA_FILE_NAME "Data.hatch"
#define MANIFEST_FILE_NAME "AppxManifest.xml"

// What packing and signing make afresh, so nothing of the runtime's is kept.
static const char* GeneratedFiles[] = {
    "AppxBlockMap.xml",
    "AppxSignature.p7x",
    "[Content_Types].xml",
};
#define GENERATED_FOLDER "AppxMetadata/"

static std::string EscapeXML(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        switch (text[i]) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&apos;"; break;
        default: out += text[i]; break;
        }
    }
    return out;
}

// The first <element ...> tag, by its full name.
static bool FindTag(const std::string& xml, const char* element, size_t* start, size_t* end) {
    std::string open = std::string("<") + element;
    size_t at = 0;
    while ((at = xml.find(open, at)) != std::string::npos) {
        char next = xml[at + open.size()];
        if (next == ' ' || next == '\t' || next == '\r' || next == '\n' || next == '>' || next == '/') {
            *start = at;
            *end = xml.find('>', at);
            return *end != std::string::npos;
        }
        at += open.size();
    }
    return false;
}

bool XboxSeriesExporter::SetAttribute(std::string* xml, const char* element, const char* attribute, const std::string& value) {
    size_t start, end;
    if (!FindTag(*xml, element, &start, &end))
        return false;

    std::string tag = xml->substr(start, end - start);
    std::string key = std::string(" ") + attribute + "=\"";
    size_t at = tag.find(key);
    if (at == std::string::npos) {
        // The attribute may follow a line break rather than a space.
        for (const char* gap : { "\n", "\r", "\t" }) {
            key = std::string(gap) + attribute + "=\"";
            at = tag.find(key);
            if (at != std::string::npos)
                break;
        }
    }
    if (at == std::string::npos)
        return false;

    size_t valueStart = start + at + key.size();
    size_t valueEnd = xml->find('"', valueStart);
    if (valueEnd == std::string::npos || valueEnd > end)
        return false;

    xml->replace(valueStart, valueEnd - valueStart, EscapeXML(value));
    return true;
}

bool XboxSeriesExporter::SetElementText(std::string* xml, const char* element, const std::string& text) {
    size_t start, end;
    if (!FindTag(*xml, element, &start, &end) || (*xml)[end - 1] == '/')
        return false;

    std::string close = std::string("</") + element + ">";
    size_t closeAt = xml->find(close, end);
    if (closeAt == std::string::npos)
        return false;

    xml->replace(end + 1, closeAt - end - 1, EscapeXML(text));
    return true;
}

// A package's name is its identity on the console: two packages with the same
// one replace each other. It is made from the game's identifier, which stays
// the same from one export of a game to the next and differs between games,
// in the letters, digits, points and hyphens a package name may have.
std::string XboxSeriesExporter::MakePackageName() {
    const char* identifier = Application::GetGameIdentifier();
    if (!identifier)
        identifier = ConsoleExport::Title();

    std::string name = "Hatch.";
    for (const char* c = identifier; *c && name.size() < 50; c++) {
        if ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '.' || *c == '-')
            name += *c;
        else if (*c == '_' || *c == ' ')
            name += '-';
    }
    if (name.size() == 6)
        name += "Game";
    while (name.back() == '.')
        name.pop_back();

    return name;
}

// The images the dashboard and the Start menu show, from the game's icon:
// three squares, and a wide tile and a splash screen with the icon in the
// middle on its own corner's colour. They take the place of the engine's,
// under the same names, so the package's resource index still finds them.
bool XboxSeriesExporter::MakeIcons(const char* iconPath, vector<std::string>* names, vector<vector<Uint8>>* contents, char* error, size_t errorSize) {
    ConsoleExportImage icon;
    if (!ConsoleExport::ReadImage(iconPath, &icon)) {
        snprintf(error, errorSize, "Could not read the icon \"%s\"; it has to be a PNG or a JPEG.", iconPath);
        return false;
    }

    struct Square {
        const char* Name;
        int Size;
    };
    static const Square squares[] = {
        { "Assets/Square150x150Logo.png", 150 },
        { "Assets/Square44x44Logo.png", 44 },
        { "Assets/StoreLogo.png", 50 },
    };
    for (size_t i = 0; i < sizeof(squares) / sizeof(squares[0]); i++) {
        ConsoleExportImage scaled;
        ConsoleExport::Scale(icon, squares[i].Size, squares[i].Size, &scaled);

        vector<Uint8> png;
        ConsoleExport::EncodePNG(scaled, true, &png);
        names->push_back(squares[i].Name);
        contents->push_back(png);
    }

    struct Wide {
        const char* Name;
        int Width;
        int Height;
    };
    static const Wide wides[] = {
        { "Assets/Wide310x150Logo.png", 310, 150 },
        { "Assets/SplashScreen.png", 620, 300 },
    };
    Uint32 background = icon.Pixels[0] | 0xFF;
    for (size_t i = 0; i < sizeof(wides) / sizeof(wides[0]); i++) {
        ConsoleExportImage scaled;
        ConsoleExport::Scale(icon, wides[i].Height, wides[i].Height, &scaled);
        ConsoleExport::Flatten(&scaled, background >> 8);

        ConsoleExportImage canvas;
        canvas.Width = wides[i].Width;
        canvas.Height = wides[i].Height;
        canvas.Pixels.assign((size_t)canvas.Width * canvas.Height, background);
        int left = (canvas.Width - scaled.Width) / 2;
        for (int y = 0; y < scaled.Height; y++) {
            for (int x = 0; x < scaled.Width; x++)
                canvas.Pixels[(size_t)y * canvas.Width + left + x] = scaled.Pixels[(size_t)y * scaled.Width + x];
        }

        vector<Uint8> png;
        ConsoleExport::EncodePNG(canvas, false, &png);
        names->push_back(wides[i].Name);
        contents->push_back(png);
    }

    return true;
}

ConsoleExportResult XboxSeriesExporter::Export(const char* outputFolder, const char* runtimeFolder, const char* iconPath) {
    ConsoleExportResult result;
    memset(&result, 0, sizeof(result));

    // ---- the runtime ----

    std::string runtime;
    if (!ConsoleExport::FindRuntime(runtimeFolder, "HatchGameEngine-XboxSeries", &runtime) || !Directory::Exists(runtime.c_str())) {
        snprintf(result.Message, sizeof(result.Message),
            "No Xbox runtime folder at \"%s\". It is the engine's UWP package, unzipped; pass it with --xbox-series-runtime.",
            runtime.c_str());
        return result;
    }

    std::string manifestPath = Path::Concat(runtime, MANIFEST_FILE_NAME);
    vector<Uint8> manifestData;
    if (!ConsoleExport::ReadFile(manifestPath.c_str(), &manifestData)) {
        snprintf(result.Message, sizeof(result.Message),
            "\"%s\" has no %s, so it is not an unzipped UWP package.", runtime.c_str(), MANIFEST_FILE_NAME);
        return result;
    }
    std::string manifest(manifestData.begin(), manifestData.end());

    // ---- the manifest ----

    const char* description = ConsoleExport::Description();
    if (!description[0])
        description = ConsoleExport::Title();

    std::string packageName = MakePackageName();
    if (!SetAttribute(&manifest, "Identity", "Name", packageName) ||
        !SetElementText(&manifest, "DisplayName", ConsoleExport::Title()) ||
        !SetAttribute(&manifest, "uap:VisualElements", "DisplayName", ConsoleExport::Title()) ||
        !SetAttribute(&manifest, "uap:VisualElements", "Description", description)) {
        snprintf(result.Message, sizeof(result.Message),
            "%s in \"%s\" is not laid out the way the engine's is.", MANIFEST_FILE_NAME, runtime.c_str());
        return result;
    }
    SetElementText(&manifest, "PublisherDisplayName", ConsoleExport::Developer());

    // ---- the files ----

    vector<std::string> names;
    vector<vector<Uint8>> contents;

    vector<std::string> icons;
    vector<vector<Uint8>> iconData;
    if (iconPath && iconPath[0] && !MakeIcons(iconPath, &icons, &iconData, result.Message, sizeof(result.Message)))
        return result;

    std::vector<std::filesystem::path> found;
    Directory::GetFiles(&found, runtime.c_str(), "*", true);

    std::string root = Path::Normalize(Path::ToAbsolute(runtime));
    if (root.size() && root.back() != '/')
        root += '/';

    for (size_t i = 0; i < found.size(); i++) {
        std::string path = Path::Normalize(Path::ToAbsolute(Path::ToString(found[i])));
        if (!StringUtils::StartsWith(path.c_str(), root.c_str()))
            continue;
        std::string name = path.substr(root.size());

        bool skip = name == MANIFEST_FILE_NAME || name == DATA_FILE_NAME || StringUtils::StartsWith(name.c_str(), GENERATED_FOLDER);
        for (size_t g = 0; g < sizeof(GeneratedFiles) / sizeof(GeneratedFiles[0]); g++)
            skip = skip || name == GeneratedFiles[g];
        for (size_t c = 0; c < icons.size(); c++)
            skip = skip || name == icons[c];
        if (skip)
            continue;

        vector<Uint8> data;
        if (!ConsoleExport::ReadFile(path.c_str(), &data)) {
            snprintf(result.Message, sizeof(result.Message), "Could not read \"%s\".", path.c_str());
            return result;
        }
        if (name.size() > 4 && name.compare(name.size() - 4, 4, ".exe") == 0)
            result.RuntimeBytes += data.size();

        names.push_back(name);
        contents.push_back(data);
    }

    if (result.RuntimeBytes == 0) {
        snprintf(result.Message, sizeof(result.Message), "\"%s\" has no program in it.", runtime.c_str());
        return result;
    }

    for (size_t c = 0; c < icons.size(); c++) {
        names.push_back(icons[c]);
        contents.push_back(iconData[c]);
    }

    names.push_back(MANIFEST_FILE_NAME);
    contents.push_back(vector<Uint8>(manifest.begin(), manifest.end()));

    vector<Uint8> dataHatch;
    if (!ConsoleExport::PackGame(&dataHatch, &result))
        return result;
    names.push_back(DATA_FILE_NAME);
    contents.push_back(dataHatch);

    // ---- the folder ----

    for (size_t i = 0; i < names.size(); i++) {
        std::string to = Path::Concat(std::string(outputFolder), names[i]);

        size_t slash = to.find_last_of('/');
        if (slash != std::string::npos && !ConsoleExport::MakeFolder(to.substr(0, slash).c_str())) {
            snprintf(result.Message, sizeof(result.Message), "Could not make the folder \"%s\".", to.substr(0, slash).c_str());
            return result;
        }
        if (!ConsoleExport::WriteFile(to.c_str(), contents[i])) {
            snprintf(result.Message, sizeof(result.Message), "Could not write \"%s\".", to.c_str());
            return result;
        }
        result.OutputBytes += contents[i].size();
    }

    ConsoleExport::Report(&result, outputFolder);

    size_t used = strlen(result.Message);
    snprintf(result.Message + used, sizeof(result.Message) - used,
        " Package %s; makeappx packs it and signtool signs it.", packageName.c_str());

    return result;
}
