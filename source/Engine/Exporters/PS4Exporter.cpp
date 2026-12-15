#include <Engine/Exporters/PS4Exporter.h>

#include <Engine/Application.h>
#include <Engine/Filesystem/Directory.h>
#include <Engine/Filesystem/Path.h>
#include <Engine/Hashing/CRC32.h>
#include <Engine/Utilities/StringUtils.h>

#include <time.h>

#define DATA_FILE_NAME "Data.hatch"
#define ICON_FILE_NAME "sce_sys/icon0.png"
#define ICON_SIZE 512

// What a package needs from the runtime. The modules are OpenOrbis's stand-ins
// for ones every package carries; right.sprx is the same.
struct PS4RuntimeFile {
    const char* Path;
    bool        Required;
};

static const PS4RuntimeFile RuntimeFiles[] = {
    { "eboot.bin", true },
    { "sce_module/libc.prx", true },
    { "sce_module/libSceFios2.prx", true },
    { "sce_sys/about/right.sprx", true },
    { ICON_FILE_NAME, false },
    { "sce_sys/pic0.png", false },
    { "sce_sys/pic1.png", false },
};

// What create-fself starts eboot.bin with: a SELF's magic number.
static const Uint8 SELFMagic[4] = { 0x4F, 0x15, 0x3D, 0x1D };

// PARAM.SFO's value types.
#define SFO_UTF8 0x0204
#define SFO_INTEGER 0x0404

static void PutU16(vector<Uint8>* out, size_t at, Uint16 value) {
    (*out)[at] = value & 0xFF;
    (*out)[at + 1] = (value >> 8) & 0xFF;
}

static void PutU32(vector<Uint8>* out, size_t at, Uint32 value) {
    PutU16(out, at, (Uint16)(value & 0xFFFF));
    PutU16(out, at + 2, (Uint16)(value >> 16));
}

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

// A title ID is four capital letters and five digits. One the export was not
// given is made from the game's identifier, so that it stays the same from one
// export of a game to the next and differs between games -- two packages with
// the same one replace each other when installed.
bool PS4Exporter::MakeTitleID(const char* requested, std::string* out, char* error, size_t errorSize) {
    if (requested && requested[0]) {
        bool valid = strlen(requested) == 9;
        for (int i = 0; valid && i < 9; i++) {
            char c = requested[i];
            valid = i < 4 ? (c >= 'A' && c <= 'Z') : (c >= '0' && c <= '9');
        }
        if (!valid) {
            snprintf(error, errorSize,
                "\"%s\" is not a PS4 title ID, which is four capital letters and five digits, like HTCH00001.", requested);
            return false;
        }

        *out = requested;
        return true;
    }

    const char* identifier = Application::GetGameIdentifier();
    if (!identifier)
        identifier = ConsoleExport::Title();

    char titleID[16];
    snprintf(titleID, sizeof(titleID), "HTCH%05u", (unsigned)(CRC32::EncryptString(identifier) % 100000));
    *out = titleID;
    return true;
}

// A content ID is the title ID between a publisher's and a label of sixteen
// capital letters and digits: here, the game's identifier, as far as it is
// made of those, filled out with zeroes.
std::string PS4Exporter::MakeContentID(const std::string& titleID) {
    const char* identifier = Application::GetGameIdentifier();
    if (!identifier)
        identifier = ConsoleExport::Title();

    std::string label;
    for (const char* c = identifier; *c && label.size() < 16; c++) {
        if (*c >= 'a' && *c <= 'z')
            label += (char)(*c - 'a' + 'A');
        else if ((*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9'))
            label += *c;
    }
    if (label.size() == 0)
        label = "HATCHGAME";
    while (label.size() < 16)
        label += '0';

    return "IV0000-" + titleID + "_00-" + label;
}

// The game's version, as the PS4 writes versions: two digits, a point, two
// digits.
std::string PS4Exporter::MakeVersion() {
    const char* version = Application::GameVersion[0] ? Application::GameVersion : DEFAULT_GAME_VERSION;

    int major = 1, minor = 0;
    if (version[0] >= '0' && version[0] <= '9') {
        major = atoi(version);
        const char* point = strchr(version, '.');
        minor = point ? atoi(point + 1) : 0;
    }
    if (major < 0 || major > 99)
        major = 99;
    if (minor < 0 || minor > 99)
        minor = 99;

    char text[8];
    snprintf(text, sizeof(text), "%02d.%02d", major, minor);
    return text;
}

// PARAM.SFO: a table of named values, sorted by name. The header, then an
// index entry for each value, then the names, then the values, each in a slot
// as long as the most it may hold. These are the values OpenOrbis's own
// samples give their packages.
void PS4Exporter::BuildParamSFO(const std::string& titleID, const std::string& contentID, vector<Uint8>* out) {
    struct Value {
        const char* Name;
        Uint16      Type;
        std::string Text;
        Uint32      Number;
        Uint32      MaxLength;
    };

    std::string version = MakeVersion();

    // A title is cut short between characters if it is too long.
    char title[128];
    ConsoleExport::CopyText(title, sizeof(title), ConsoleExport::Title());

    vector<Value> values = {
        { "APP_TYPE", SFO_INTEGER, "", 1, 4 },
        { "APP_VER", SFO_UTF8, version, 0, 8 },
        { "ATTRIBUTE", SFO_INTEGER, "", 0, 4 },
        { "CATEGORY", SFO_UTF8, "gd", 0, 4 },
        { "CONTENT_ID", SFO_UTF8, contentID, 0, 48 },
        { "DOWNLOAD_DATA_SIZE", SFO_INTEGER, "", 0, 4 },
        { "SYSTEM_VER", SFO_INTEGER, "", 0, 4 },
        { "TITLE", SFO_UTF8, title, 0, 128 },
        { "TITLE_ID", SFO_UTF8, titleID, 0, 12 },
        { "VERSION", SFO_UTF8, version, 0, 8 },
    };
    std::sort(values.begin(), values.end(), [](const Value& a, const Value& b) {
        return strcmp(a.Name, b.Name) < 0;
    });

    size_t keyTableOffset = 0x14 + 0x10 * values.size();
    size_t keyTableSize = 0, dataTableSize = 0;
    for (size_t i = 0; i < values.size(); i++) {
        keyTableSize += strlen(values[i].Name) + 1;
        dataTableSize += values[i].MaxLength;
    }
    size_t dataTableOffset = (keyTableOffset + keyTableSize + 3) & ~(size_t)3;

    out->assign(dataTableOffset + dataTableSize, 0);

    const Uint8 magic[4] = { 0x00, 'P', 'S', 'F' };
    memcpy(out->data(), magic, sizeof(magic));
    PutU32(out, 0x4, 0x101); // version 1.1
    PutU32(out, 0x8, (Uint32)keyTableOffset);
    PutU32(out, 0xC, (Uint32)dataTableOffset);
    PutU32(out, 0x10, (Uint32)values.size());

    size_t keyOffset = 0, dataOffset = 0;
    for (size_t i = 0; i < values.size(); i++) {
        const Value& value = values[i];
        size_t entry = 0x14 + 0x10 * i;
        size_t nameLength = strlen(value.Name);

        Uint32 length = value.Type == SFO_INTEGER ? 4 : (Uint32)value.Text.size() + 1;

        PutU16(out, entry, (Uint16)keyOffset);
        PutU16(out, entry + 2, value.Type);
        PutU32(out, entry + 4, length);
        PutU32(out, entry + 8, value.MaxLength);
        PutU32(out, entry + 12, (Uint32)dataOffset);

        memcpy(out->data() + keyTableOffset + keyOffset, value.Name, nameLength);

        Uint8* data = out->data() + dataTableOffset + dataOffset;
        if (value.Type == SFO_INTEGER)
            PutU32(out, dataTableOffset + dataOffset, value.Number);
        else
            memcpy(data, value.Text.c_str(), value.Text.size());

        keyOffset += nameLength + 1;
        dataOffset += value.MaxLength;
    }
}

// The project file, as OpenOrbis's create-gp4 writes one: the package's
// content ID, every file in it, and the folders they are in.
struct GP4Folder {
    std::string       Name;
    vector<GP4Folder> Folders;
};

static void AddGP4Folders(GP4Folder* root, const std::string& file) {
    GP4Folder* folder = root;
    size_t start = 0, slash;
    while ((slash = file.find('/', start)) != std::string::npos) {
        std::string name = file.substr(start, slash - start);

        GP4Folder* child = nullptr;
        for (size_t i = 0; i < folder->Folders.size(); i++) {
            if (folder->Folders[i].Name == name)
                child = &folder->Folders[i];
        }
        if (!child) {
            GP4Folder added;
            added.Name = name;
            folder->Folders.push_back(added);
            child = &folder->Folders.back();
        }

        folder = child;
        start = slash + 1;
    }
}

static void WriteGP4Folders(const GP4Folder& folder, int depth, std::string* out) {
    std::string indent(depth, '\t');
    for (size_t i = 0; i < folder.Folders.size(); i++) {
        const GP4Folder& child = folder.Folders[i];
        if (child.Folders.size() == 0) {
            *out += indent + "<dir targ_name=\"" + EscapeXML(child.Name) + "\" />\n";
        }
        else {
            *out += indent + "<dir targ_name=\"" + EscapeXML(child.Name) + "\">\n";
            WriteGP4Folders(child, depth + 1, out);
            *out += indent + "</dir>\n";
        }
    }
}

std::string PS4Exporter::BuildGP4(const std::string& contentID, const vector<std::string>& files) {
    char timestamp[32];
    time_t now = time(nullptr);
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", localtime(&now));

    std::string gp4 =
        "<?xml version=\"1.0\"?>\n"
        "<psproject xmlns:xsd=\"http://www.w3.org/2001/XMLSchema\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" fmt=\"gp4\" version=\"1000\">\n"
        "\t<volume>\n"
        "\t\t<volume_type>pkg_ps4_app</volume_type>\n"
        "\t\t<volume_id>PS4VOLUME</volume_id>\n"
        "\t\t<volume_ts>" + std::string(timestamp) + "</volume_ts>\n"
        "\t\t<package content_id=\"" + EscapeXML(contentID) + "\" passcode=\"00000000000000000000000000000000\"\n"
        "\t\t\tstorage_type=\"digital50\" app_type=\"full\" />\n"
        "\t\t<chunk_info chunk_count=\"1\" scenario_count=\"1\">\n"
        "\t\t\t<chunks>\n"
        "\t\t\t\t<chunk id=\"0\" layer_no=\"0\" label=\"Chunk #0\" />\n"
        "\t\t\t</chunks>\n"
        "\t\t\t<scenarios default_id=\"0\">\n"
        "\t\t\t\t<scenario id=\"0\" type=\"sp\" initial_chunk_count=\"1\" label=\"Scenario #0\">0</scenario>\n"
        "\t\t\t</scenarios>\n"
        "\t\t</chunk_info>\n"
        "\t</volume>\n"
        "\t<files img_no=\"0\">\n";

    GP4Folder root;
    for (size_t i = 0; i < files.size(); i++) {
        std::string path = EscapeXML(files[i]);
        gp4 += "\t\t<file targ_path=\"" + path + "\" orig_path=\"" + path + "\" />\n";
        AddGP4Folders(&root, files[i]);
    }

    gp4 += "\t</files>\n";
    gp4 += "\t<rootdir>\n";
    WriteGP4Folders(root, 2, &gp4);
    gp4 += "\t</rootdir>\n";
    gp4 += "</psproject>\n";

    return gp4;
}

ConsoleExportResult PS4Exporter::Export(const char* outputFolder, const char* runtimeFolder, const char* iconPath, const char* titleIDRequested) {
    ConsoleExportResult result;
    memset(&result, 0, sizeof(result));

    // ---- the runtime ----

    std::string runtime;
    if (!ConsoleExport::FindRuntime(runtimeFolder, "HatchGameEngine-PS4", &runtime) || !Directory::Exists(runtime.c_str())) {
        snprintf(result.Message, sizeof(result.Message),
            "No PS4 runtime folder at \"%s\". Build the engine for the PS4 (see the README) and pass the folder it makes with --ps4-runtime.",
            runtime.c_str());
        return result;
    }

    // ---- the IDs ----

    std::string titleID;
    if (!MakeTitleID(titleIDRequested, &titleID, result.Message, sizeof(result.Message)))
        return result;
    std::string contentID = MakeContentID(titleID);

    // ---- the files ----

    vector<std::string> files;
    vector<vector<Uint8>> contents;

    for (size_t i = 0; i < sizeof(RuntimeFiles) / sizeof(RuntimeFiles[0]); i++) {
        const PS4RuntimeFile& file = RuntimeFiles[i];

        // An icon given to the export takes the place of the runtime's.
        if (!strcmp(file.Path, ICON_FILE_NAME) && iconPath && iconPath[0])
            continue;

        std::string from = Path::Concat(runtime, file.Path);
        vector<Uint8> data;
        if (!ConsoleExport::ReadFile(from.c_str(), &data)) {
            if (!file.Required)
                continue;

            snprintf(result.Message, sizeof(result.Message),
                "The PS4 runtime at \"%s\" has no %s. It is the folder the engine's PS4 build makes.",
                runtime.c_str(), file.Path);
            return result;
        }

        if (!strcmp(file.Path, "eboot.bin")) {
            if (data.size() < sizeof(SELFMagic) || memcmp(data.data(), SELFMagic, sizeof(SELFMagic)) != 0) {
                snprintf(result.Message, sizeof(result.Message),
                    "\"%s\" is not a PS4 executable; it should be what OpenOrbis's create-fself made.", from.c_str());
                return result;
            }
            result.RuntimeBytes = data.size();
        }

        files.push_back(file.Path);
        contents.push_back(data);
    }

    if (iconPath && iconPath[0]) {
        ConsoleExportImage image;
        if (!ConsoleExport::ReadImage(iconPath, &image)) {
            snprintf(result.Message, sizeof(result.Message), "Could not read the icon \"%s\"; it has to be a PNG or a JPEG.", iconPath);
            return result;
        }

        // The PS4's icons are 512 pixels square and opaque.
        ConsoleExport::Scale(image, ICON_SIZE, ICON_SIZE, &image);
        ConsoleExport::Flatten(&image, 0x000000);

        vector<Uint8> png;
        ConsoleExport::EncodePNG(image, false, &png);

        files.push_back(ICON_FILE_NAME);
        contents.push_back(png);
    }

    vector<Uint8> sfo;
    BuildParamSFO(titleID, contentID, &sfo);
    files.push_back("sce_sys/param.sfo");
    contents.push_back(sfo);

    vector<Uint8> dataHatch;
    if (!ConsoleExport::PackGame(&dataHatch, &result))
        return result;
    files.push_back(DATA_FILE_NAME);
    contents.push_back(dataHatch);

    // ---- the project ----

    for (size_t i = 0; i < files.size(); i++) {
        std::string to = Path::Concat(std::string(outputFolder), files[i]);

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

    std::string gp4 = BuildGP4(contentID, files);
    std::string gp4Path = Path::Concat(std::string(outputFolder), "pkg.gp4");
    if (!ConsoleExport::WriteFile(gp4Path.c_str(), gp4)) {
        snprintf(result.Message, sizeof(result.Message), "Could not write \"%s\".", gp4Path.c_str());
        return result;
    }
    result.OutputBytes += gp4.size();

    ConsoleExport::Report(&result, outputFolder);

    size_t used = strlen(result.Message);
    snprintf(result.Message + used, sizeof(result.Message) - used,
        " Content ID %s; PkgTool.Core pkg_build makes the package from its pkg.gp4.", contentID.c_str());

    return result;
}
