#include <Engine/Exporters/SwitchExporter.h>

#include <Engine/Application.h>
#include <Engine/Utilities/StringUtils.h>

#define DATA_FILE_NAME "Data.hatch"

// The start of an .nro: a branch past the header, with where MOD0 is beside
// it, and then the header proper, which says how long the program is. The
// asset section, if there is one, starts where the program ends.
#define NRO_MOD_OFFSET 0x4
#define NRO_MAGIC_OFFSET 0x10
#define NRO_SIZE_OFFSET 0x18
#define NRO_MINIMUM_SIZE 0x80

#define ASSET_HEADER_SIZE 0x38

#define NACP_SIZE 0x4000
#define NACP_LANGUAGES 16
#define NACP_LANGUAGE_SIZE 0x300
#define NACP_NAME_SIZE 0x200
#define NACP_AUTHOR_SIZE 0x100
#define NACP_DISPLAY_VERSION_OFFSET 0x3060
#define NACP_DISPLAY_VERSION_SIZE 0x10
#define NACP_TITLES_DATA_FORMAT_OFFSET 0x3215

// The Homebrew Menu only shows an icon that is a 256x256 JPEG.
#define ICON_SIZE 256
#define ICON_QUALITY 90

#define ROMFS_HEADER_SIZE 0x50
#define ROMFS_DATA_OFFSET 0x200
#define ROMFS_NONE 0xFFFFFFFFU

// libounce marks what it links with the machine it was built for: a block
// after MOD0's header, past libnx's own.
#define MOD0_HEADER_SIZE 0x1C
#define MOD0_EXTENSION_SIZE 0xC
#define MOD0_EXTENSIONS_MAX 8

enum {
    SWITCH_PLATFORM_LIBNX = 0,
    SWITCH_PLATFORM_SWITCH1 = 1,
    SWITCH_PLATFORM_SWITCH2 = 2
};

static Uint32 ReadU32(const Uint8* data) {
    return (Uint32)data[0] | ((Uint32)data[1] << 8) | ((Uint32)data[2] << 16) | ((Uint32)data[3] << 24);
}

static Uint64 ReadU64(const Uint8* data) {
    return (Uint64)ReadU32(data) | ((Uint64)ReadU32(data + 4) << 32);
}

static void PutU32(Uint8* out, Uint32 value) {
    out[0] = value & 0xFF;
    out[1] = (value >> 8) & 0xFF;
    out[2] = (value >> 16) & 0xFF;
    out[3] = (value >> 24) & 0xFF;
}

static void PushU32(vector<Uint8>* out, Uint32 value) {
    Uint8 bytes[4];
    PutU32(bytes, value);
    out->insert(out->end(), bytes, bytes + 4);
}

static void PushU64(vector<Uint8>* out, Uint64 value) {
    PushU32(out, (Uint32)(value & 0xFFFFFFFFU));
    PushU32(out, (Uint32)(value >> 32));
}

static void PadTo(vector<Uint8>* out, size_t alignment) {
    while (out->size() % alignment)
        out->push_back(0);
}

// The hash libnx uses to find a name in a RomFS directory: the parent's
// offset, folded with each byte of the name.
static Uint32 RomFSHash(Uint32 parent, const char* name, size_t length) {
    Uint32 hash = parent ^ 123456789U;
    for (size_t i = 0; i < length; i++) {
        hash = (hash >> 5) | (hash << 27);
        hash ^= (Uint8)name[i];
    }
    return hash;
}

// Which machine the runtime's libounce was built for, or none when it was
// linked with libnx, which marks nothing.
int SwitchExporter::GetPlatform(const vector<Uint8>& runtime) {
    size_t size = runtime.size();
    if (size < NRO_MAGIC_OFFSET)
        return SWITCH_PLATFORM_LIBNX;

    size_t mod0 = ReadU32(&runtime[NRO_MOD_OFFSET]);
    if (mod0 > size || size - mod0 < MOD0_HEADER_SIZE || memcmp(&runtime[mod0], "MOD0", 4) != 0)
        return SWITCH_PLATFORM_LIBNX;

    size_t offset = mod0 + MOD0_HEADER_SIZE;
    for (int i = 0; i < MOD0_EXTENSIONS_MAX && size - offset >= MOD0_EXTENSION_SIZE; i++) {
        if (memcmp(&runtime[offset], "OUN0", 4) == 0)
            return (int)ReadU32(&runtime[offset + 4]);
        if (memcmp(&runtime[offset], "LNY", 3) != 0)
            break;
        offset += MOD0_EXTENSION_SIZE;
    }

    return SWITCH_PLATFORM_LIBNX;
}

// A RomFS holding one file at its root, laid out the way devkitPro's
// build_romfs lays one out:
//
//   header
//   file data, from 0x200
//   directory hash table, directory entries   (just the root)
//   file hash table, file entries             (just the one)
//
// This is the Switch's own RomFS, not the 3DS's: the header's numbers are 64
// bits wide and names are UTF-8.
void SwitchExporter::BuildRomFS(const char* name, const vector<Uint8>& data, vector<Uint8>* out) {
    const Uint32 nameLength = (Uint32)strlen(name);
    const Uint32 buckets = 3;

    // The root, at offset 0 of the directory table.
    vector<Uint8> dirTable;
    PushU32(&dirTable, 0);          // parent: the root is its own
    PushU32(&dirTable, ROMFS_NONE); // next sibling
    PushU32(&dirTable, ROMFS_NONE); // first child directory
    PushU32(&dirTable, 0);          // first file: the one at offset 0
    PushU32(&dirTable, ROMFS_NONE); // next in its hash bucket
    PushU32(&dirTable, 0);          // name length

    // The file, at offset 0 of the file table, its data at offset 0 of the
    // data.
    vector<Uint8> fileTable;
    PushU32(&fileTable, 0);          // parent: the root
    PushU32(&fileTable, ROMFS_NONE); // next sibling
    PushU64(&fileTable, 0);          // data offset
    PushU64(&fileTable, data.size());
    PushU32(&fileTable, ROMFS_NONE); // next in its hash bucket
    PushU32(&fileTable, nameLength);
    fileTable.insert(fileTable.end(), name, name + nameLength);
    PadTo(&fileTable, 4);

    vector<Uint32> dirHash(buckets, ROMFS_NONE);
    dirHash[RomFSHash(0, "", 0) % buckets] = 0;
    vector<Uint32> fileHash(buckets, ROMFS_NONE);
    fileHash[RomFSHash(0, name, nameLength) % buckets] = 0;

    Uint64 dirHashOffset = ((Uint64)ROMFS_DATA_OFFSET + data.size() + 3) & ~(Uint64)3;
    Uint64 dirTableOffset = dirHashOffset + buckets * 4;
    Uint64 fileHashOffset = dirTableOffset + dirTable.size();
    Uint64 fileTableOffset = fileHashOffset + buckets * 4;

    out->clear();
    PushU64(out, ROMFS_HEADER_SIZE);
    PushU64(out, dirHashOffset);
    PushU64(out, buckets * 4);
    PushU64(out, dirTableOffset);
    PushU64(out, dirTable.size());
    PushU64(out, fileHashOffset);
    PushU64(out, buckets * 4);
    PushU64(out, fileTableOffset);
    PushU64(out, fileTable.size());
    PushU64(out, ROMFS_DATA_OFFSET);

    out->resize(ROMFS_DATA_OFFSET, 0);
    out->insert(out->end(), data.begin(), data.end());
    PadTo(out, 4);

    for (size_t i = 0; i < dirHash.size(); i++)
        PushU32(out, dirHash[i]);
    out->insert(out->end(), dirTable.begin(), dirTable.end());
    for (size_t i = 0; i < fileHash.size(); i++)
        PushU32(out, fileHash[i]);
    out->insert(out->end(), fileTable.begin(), fileTable.end());
}

// The runtime's NACP, if it has one, with the game's name, author and
// version in place of the engine's; everything else in it stays. Without one,
// the rest is what devkitPro's nacptool would have put there.
void SwitchExporter::BuildNACP(const Uint8* runtimeNACP, vector<Uint8>* out) {
    out->assign(NACP_SIZE, 0);
    Uint8* nacp = out->data();

    if (runtimeNACP) {
        memcpy(nacp, runtimeNACP, NACP_SIZE);
    }
    else {
        static const Uint8 ratings[0x20] = {
            0x0C, 0xFF, 0xFF, 0x0A, 0xFF, 0x0C, 0x0C, 0x0C, 0x0C, 0x0C, 0x0D, 0x0D, 0xFF, 0xFF, 0xFF, 0xFF,
            0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
        };

        PutU32(nacp + 0x3024, 0x100);     // the user picks an account on starting
        PutU32(nacp + 0x302C, 0xBFF);     // the languages
        PutU32(nacp + 0x3034, 0x10000);   // asks before losing data
        memcpy(nacp + 0x3040, ratings, sizeof(ratings));
        PutU32(nacp + 0x3080, 0x3E00000); // save data size
        PutU32(nacp + 0x3088, 0x180000);  // and its journal
        PutU32(nacp + 0x30F0, 0x102);     // logo type and handling
    }

    // The same text in every language: the menu shows whichever matches the
    // system's, and the game only has the one.
    for (int i = 0; i < NACP_LANGUAGES; i++) {
        char* entry = (char*)nacp + i * NACP_LANGUAGE_SIZE;
        ConsoleExport::CopyText(entry, NACP_NAME_SIZE, ConsoleExport::Title());
        ConsoleExport::CopyText(entry + NACP_NAME_SIZE, NACP_AUTHOR_SIZE, ConsoleExport::Developer());
    }

    const char* version = Application::GameVersion[0] ? Application::GameVersion : DEFAULT_GAME_VERSION;
    ConsoleExport::CopyText((char*)nacp + NACP_DISPLAY_VERSION_OFFSET, NACP_DISPLAY_VERSION_SIZE, version);

    // The names are stored plainly, not compressed.
    nacp[NACP_TITLES_DATA_FORMAT_OFFSET] = 0;
}

ConsoleExportResult SwitchExporter::Export(const char* outputPath, const char* runtimePath, const char* iconPath) {
    ConsoleExportResult result;
    memset(&result, 0, sizeof(result));

    // ---- the runtime ----

    std::string runtimeFile;
    if (!ConsoleExport::FindRuntime(runtimePath, "HatchGameEngine.nro", &runtimeFile)) {
        snprintf(result.Message, sizeof(result.Message),
            "No Switch runtime at \"%s\". Build the engine for the Switch or the Switch 2 (see the README) and pass its .nro with --switch-runtime.",
            runtimeFile.c_str());
        return result;
    }

    vector<Uint8> runtime;
    if (!ConsoleExport::ReadFile(runtimeFile.c_str(), &runtime) || runtime.size() < NRO_MINIMUM_SIZE ||
        memcmp(&runtime[NRO_MAGIC_OFFSET], "NRO0", 4) != 0) {
        snprintf(result.Message, sizeof(result.Message), "\"%s\" is not an .nro.", runtimeFile.c_str());
        return result;
    }

    // The program ends where its header says. Anything after that is the
    // asset section, which is what gets replaced.
    size_t programEnd = ReadU32(&runtime[NRO_SIZE_OFFSET]);
    if (programEnd < NRO_MINIMUM_SIZE || programEnd > runtime.size()) {
        snprintf(result.Message, sizeof(result.Message), "\"%s\" is shorter than its header says.", runtimeFile.c_str());
        return result;
    }

    const Uint8* runtimeIcon = nullptr;
    size_t runtimeIconSize = 0;
    const Uint8* runtimeNACP = nullptr;
    if (runtime.size() - programEnd >= ASSET_HEADER_SIZE && memcmp(&runtime[programEnd], "ASET", 4) == 0) {
        const Uint8* assets = &runtime[programEnd];
        size_t available = runtime.size() - programEnd;

        Uint64 iconOffset = ReadU64(assets + 0x8), iconSize = ReadU64(assets + 0x10);
        Uint64 nacpOffset = ReadU64(assets + 0x18), nacpSize = ReadU64(assets + 0x20);

        if (iconSize && iconOffset <= available && iconSize <= available - iconOffset) {
            runtimeIcon = assets + iconOffset;
            runtimeIconSize = (size_t)iconSize;
        }
        if (nacpSize == NACP_SIZE && nacpOffset <= available && nacpSize <= available - nacpOffset)
            runtimeNACP = assets + nacpOffset;
    }

    int platform = GetPlatform(runtime);
    if (platform != SWITCH_PLATFORM_LIBNX && platform != SWITCH_PLATFORM_SWITCH1 && platform != SWITCH_PLATFORM_SWITCH2) {
        snprintf(result.Message, sizeof(result.Message),
            "\"%s\" was built for a machine this does not know (libounce platform %d).", runtimeFile.c_str(), platform);
        return result;
    }

    result.RuntimeBytes = programEnd;

    // ---- the game ----

    vector<Uint8> dataHatch;
    if (!ConsoleExport::PackGame(&dataHatch, &result))
        return result;

    vector<Uint8> romfs;
    BuildRomFS(DATA_FILE_NAME, dataHatch, &romfs);

    vector<Uint8> nacp;
    BuildNACP(runtimeNACP, &nacp);

    vector<Uint8> icon;
    if (iconPath && iconPath[0]) {
        ConsoleExportImage image;
        if (!ConsoleExport::ReadImage(iconPath, &image)) {
            snprintf(result.Message, sizeof(result.Message), "Could not read the icon \"%s\"; it has to be a PNG or a JPEG.", iconPath);
            return result;
        }

        ConsoleExport::Scale(image, ICON_SIZE, ICON_SIZE, &image);
        ConsoleExport::Flatten(&image, 0xFFFFFF);
        ConsoleExport::EncodeJPEG(image, ICON_QUALITY, &icon);
    }
    else if (runtimeIcon) {
        icon.assign(runtimeIcon, runtimeIcon + runtimeIconSize);
    }

    // ---- the .nro ----

    // The asset header, then the icon, the NACP and the RomFS, one after
    // another, each found by its offset from the start of the header.
    vector<Uint8> output(runtime.begin(), runtime.begin() + programEnd);

    const Uint8 magic[] = { 'A', 'S', 'E', 'T' };
    Uint64 offset = ASSET_HEADER_SIZE;
    output.insert(output.end(), magic, magic + sizeof(magic));
    PushU32(&output, 0); // version
    PushU64(&output, icon.size() ? offset : 0);
    PushU64(&output, icon.size());
    offset += icon.size();
    PushU64(&output, offset);
    PushU64(&output, nacp.size());
    offset += nacp.size();
    PushU64(&output, offset);
    PushU64(&output, romfs.size());

    output.insert(output.end(), icon.begin(), icon.end());
    output.insert(output.end(), nacp.begin(), nacp.end());
    output.insert(output.end(), romfs.begin(), romfs.end());

    if (!ConsoleExport::WriteFile(outputPath, output)) {
        snprintf(result.Message, sizeof(result.Message), "Could not write \"%s\".", outputPath);
        return result;
    }

    result.OutputBytes = output.size();
    ConsoleExport::Report(&result, outputPath);

    // Which machine the runtime was built for, as libounce marks it. libnx
    // marks nothing, and builds only for the Switch.
    const char* machine = platform == SWITCH_PLATFORM_SWITCH2 ? " For the Nintendo Switch 2." : " For the Nintendo Switch.";
    size_t used = strlen(result.Message);
    StringUtils::Copy(result.Message + used, machine, sizeof(result.Message) - used);

    return result;
}
