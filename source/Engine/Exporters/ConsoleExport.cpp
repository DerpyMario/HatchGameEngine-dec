#include <Engine/Exporters/ConsoleExport.h>

#include <Engine/Application.h>
#include <Engine/Diagnostics/Memory.h>
#include <Engine/Filesystem/Directory.h>
#include <Engine/Filesystem/File.h>
#include <Engine/Filesystem/Path.h>
#include <Engine/Hashing/CRC32.h>
#include <Engine/IO/Compression/ZLibStream.h>
#include <Engine/ResourceTypes/ResourceManager.h>
#include <Engine/Utilities/StringUtils.h>

#include <Libraries/stb_image.h>

#include <math.h>

static void PushU16LE(vector<Uint8>* out, Uint16 value) {
    out->push_back(value & 0xFF);
    out->push_back((value >> 8) & 0xFF);
}

static void PushU32LE(vector<Uint8>* out, Uint32 value) {
    PushU16LE(out, (Uint16)(value & 0xFFFF));
    PushU16LE(out, (Uint16)(value >> 16));
}

static void PushU64LE(vector<Uint8>* out, Uint64 value) {
    PushU32LE(out, (Uint32)(value & 0xFFFFFFFFU));
    PushU32LE(out, (Uint32)(value >> 32));
}

static void PushU16BE(vector<Uint8>* out, Uint16 value) {
    out->push_back((value >> 8) & 0xFF);
    out->push_back(value & 0xFF);
}

static void PushU32BE(vector<Uint8>* out, Uint32 value) {
    PushU16BE(out, (Uint16)(value >> 16));
    PushU16BE(out, (Uint16)(value & 0xFFFF));
}

bool ConsoleExport::ReadFile(const char* path, vector<Uint8>* out) {
    FILE* f = fopen(path, "rb");
    if (!f)
        return false;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (size < 0) {
        fclose(f);
        return false;
    }

    out->resize((size_t)size);
    bool ok = size == 0 || fread(out->data(), 1, (size_t)size, f) == (size_t)size;
    fclose(f);

    return ok;
}

bool ConsoleExport::WriteFile(const char* path, const vector<Uint8>& data) {
    FILE* f = fopen(path, "wb");
    if (!f)
        return false;

    bool ok = data.size() == 0 || fwrite(data.data(), 1, data.size(), f) == data.size();
    if (fclose(f) != 0)
        ok = false;

    return ok;
}

bool ConsoleExport::WriteFile(const char* path, const std::string& text) {
    vector<Uint8> data(text.begin(), text.end());
    return WriteFile(path, data);
}

bool ConsoleExport::MakeFolder(const char* path) {
    if (!path || !path[0])
        return false;
    if (Directory::Exists(path))
        return true;

    return Directory::CreatePath(path);
}

// The runtime the export was pointed at, or failing that one sitting beside
// the engine doing the exporting, which is where a release would put it. A
// runtime can be a file or a folder.
bool ConsoleExport::FindRuntime(const char* requested, const char* fileName, std::string* out) {
    if (requested && requested[0]) {
        *out = requested;
        return Directory::Exists(requested) || File::Exists(requested);
    }

    char* base = SDL_GetBasePath();
    if (base) {
        *out = std::string(base) + fileName;
        SDL_free(base);

        if (Directory::Exists(out->c_str()) || File::Exists(out->c_str()))
            return true;
    }

    *out = fileName;
    return false;
}

// Every file under the folder, as a .hatch: the same archive the engine reads a
// shipped game from, and so the same one it reads an exported game from. An
// entry is named by the CRC-32 of its path inside the folder, which is what the
// engine looks it up by; it is kept compressed when that makes it smaller.
bool ConsoleExport::PackFolder(const char* folder, vector<Uint8>* out, int* fileCount, size_t* dataBytes, char* error, size_t errorSize) {
    std::vector<std::filesystem::path> found;
    Directory::GetFiles(&found, folder, "*", true);

    std::string root = Path::Normalize(Path::ToAbsolute(std::string(folder)));
    if (root.size() && root.back() != '/')
        root += '/';

    struct Entry {
        Uint32 Hash;
        Uint64 Size;
        vector<Uint8> Stored;
    };
    vector<Entry> entries;
    size_t totalBytes = 0;

    for (size_t i = 0; i < found.size(); i++) {
        std::string path = Path::Normalize(Path::ToAbsolute(Path::ToString(found[i])));
        if (!StringUtils::StartsWith(path.c_str(), root.c_str()))
            continue;

        std::string name = path.substr(root.size());

        // Hidden files are the operating system's or a tool's, not the game's.
        std::string filename = StringUtils::GetFilename(name.c_str());
        if (filename.size() == 0 || filename[0] == '.')
            continue;

        vector<Uint8> data;
        if (!ReadFile(path.c_str(), &data)) {
            snprintf(error, errorSize, "Could not read \"%s\".", path.c_str());
            return false;
        }

        Entry entry;
        entry.Hash = CRC32::EncryptString(name.c_str());
        entry.Size = data.size();

        void* compressed = nullptr;
        size_t compressedSize = 0;
        if (data.size() && ZLibStream::Compress(data.data(), data.size(), &compressed, &compressedSize) &&
            compressedSize < data.size()) {
            entry.Stored.assign((Uint8*)compressed, (Uint8*)compressed + compressedSize);
        }
        else {
            // The reader takes an entry whose two sizes match to be stored
            // as it is, so one that would not shrink is kept that way.
            entry.Stored = data;
        }
        if (compressed)
            Memory::Free(compressed);

        for (size_t e = 0; e < entries.size(); e++) {
            if (entries[e].Hash == entry.Hash) {
                snprintf(error, errorSize,
                    "\"%s\" has the same name hash as another file, so the engine could not tell them apart.",
                    name.c_str());
                return false;
            }
        }

        totalBytes += data.size();
        entries.push_back(entry);
    }

    if (entries.size() == 0) {
        snprintf(error, errorSize, "There are no files in \"%s\" to pack.", folder);
        return false;
    }
    if (entries.size() > 0xFFFF) {
        snprintf(error, errorSize, "%d files is more than a .hatch can list (65535).", (int)entries.size());
        return false;
    }

    // Magic, version 1.0.0, the file count, then a 32-byte table entry for
    // each file, then the files.
    const char magic[] = { 'H', 'A', 'T', 'C', 'H' };
    out->insert(out->end(), magic, magic + sizeof(magic));
    out->push_back(1);
    out->push_back(0);
    out->push_back(0);
    PushU16LE(out, (Uint16)entries.size());

    Uint64 offset = out->size() + 32 * entries.size();
    for (size_t e = 0; e < entries.size(); e++) {
        PushU32LE(out, entries[e].Hash);
        PushU64LE(out, offset);
        PushU64LE(out, entries[e].Size);
        PushU32LE(out, 0); // not encrypted
        PushU64LE(out, entries[e].Stored.size());

        offset += entries[e].Stored.size();
    }

    for (size_t e = 0; e < entries.size(); e++)
        out->insert(out->end(), entries[e].Stored.begin(), entries[e].Stored.end());

    *fileCount = (int)entries.size();
    *dataBytes = totalBytes;

    return true;
}

// The game that is open, as the Data.hatch an exported game carries: its
// Resources folder packed, or the .hatch it was started from as it is.
bool ConsoleExport::PackGame(vector<Uint8>* out, ConsoleExportResult* result) {
    if (ResourceManager::DataFolderPath[0]) {
        if (!PackFolder(ResourceManager::DataFolderPath, out, &result->FileCount, &result->DataBytes,
                result->Message, sizeof(result->Message)))
            return false;
    }
    else if (ResourceManager::DataFilePath[0]) {
        if (!ReadFile(ResourceManager::DataFilePath, out)) {
            snprintf(result->Message, sizeof(result->Message), "Could not read \"%s\".", ResourceManager::DataFilePath);
            return false;
        }
        result->DataBytes = out->size();
    }
    else {
        StringUtils::Copy(result->Message,
            "There is no game loaded to export. Point the engine at one with --project-dir or --resource-file.",
            sizeof(result->Message));
        return false;
    }

    result->PackedBytes = out->size();
    return true;
}

const char* ConsoleExport::Title() {
    return Application::GameTitle[0] ? Application::GameTitle : DEFAULT_GAME_TITLE;
}

const char* ConsoleExport::ShortTitle() {
    return Application::GameTitleShort[0] ? Application::GameTitleShort : Title();
}

// A game that never set a description has the engine's placeholder, which is
// not something to put under its name.
const char* ConsoleExport::Description() {
    if (Application::GameDescription[0] && strcmp(Application::GameDescription, DEFAULT_GAME_DESCRIPTION) != 0)
        return Application::GameDescription;

    return "";
}

const char* ConsoleExport::Developer() {
    return Application::GameDeveloper[0] ? Application::GameDeveloper : "Unknown";
}

// Anything stb_image reads -- PNG and JPEG among it -- as 8-bit RGBA.
bool ConsoleExport::ReadImage(const char* path, ConsoleExportImage* out) {
    vector<Uint8> data;
    if (!ReadFile(path, &data) || data.size() == 0 || data.size() > 0x7FFFFFFF)
        return false;

    int width = 0, height = 0, channels = 0;
    Uint8* pixels = stbi_load_from_memory(data.data(), (int)data.size(), &width, &height, &channels, 4);
    if (!pixels)
        return false;

    out->Width = width;
    out->Height = height;
    out->Pixels.resize((size_t)width * height);
    for (size_t i = 0; i < out->Pixels.size(); i++) {
        const Uint8* p = pixels + i * 4;
        out->Pixels[i] = ((Uint32)p[0] << 24) | ((Uint32)p[1] << 16) | ((Uint32)p[2] << 8) | p[3];
    }

    stbi_image_free(pixels);

    return width > 0 && height > 0;
}

// Averaged down, or repeated up, to the size. Colour is weighed by how opaque
// it is, so that what is see-through does not darken the edges around it.
void ConsoleExport::Scale(const ConsoleExportImage& image, int width, int height, ConsoleExportImage* out) {
    ConsoleExportImage scaled;
    scaled.Width = width;
    scaled.Height = height;
    scaled.Pixels.resize((size_t)width * height);

    for (int y = 0; y < height; y++) {
        int y0 = (int)((Sint64)y * image.Height / height);
        int y1 = (int)((Sint64)(y + 1) * image.Height / height);
        if (y1 <= y0)
            y1 = y0 + 1;

        for (int x = 0; x < width; x++) {
            int x0 = (int)((Sint64)x * image.Width / width);
            int x1 = (int)((Sint64)(x + 1) * image.Width / width);
            if (x1 <= x0)
                x1 = x0 + 1;

            Uint64 r = 0, g = 0, b = 0, a = 0, count = 0;
            for (int sy = y0; sy < y1; sy++) {
                for (int sx = x0; sx < x1; sx++) {
                    Uint32 pixel = image.Pixels[(size_t)sy * image.Width + sx];
                    Uint32 alpha = pixel & 0xFF;
                    r += ((pixel >> 24) & 0xFF) * alpha;
                    g += ((pixel >> 16) & 0xFF) * alpha;
                    b += ((pixel >> 8) & 0xFF) * alpha;
                    a += alpha;
                    count++;
                }
            }

            Uint32 outA = (Uint32)((a + count / 2) / count);
            Uint32 outR = 0, outG = 0, outB = 0;
            if (a) {
                outR = (Uint32)((r + a / 2) / a);
                outG = (Uint32)((g + a / 2) / a);
                outB = (Uint32)((b + a / 2) / a);
            }

            scaled.Pixels[(size_t)y * width + x] = (outR << 24) | (outG << 16) | (outB << 8) | outA;
        }
    }

    *out = scaled;
}

// Laid over a colour (0xRRGGBB), for the formats that have no transparency.
void ConsoleExport::Flatten(ConsoleExportImage* image, Uint32 background) {
    Uint32 br = (background >> 16) & 0xFF, bg = (background >> 8) & 0xFF, bb = background & 0xFF;

    for (size_t i = 0; i < image->Pixels.size(); i++) {
        Uint32 pixel = image->Pixels[i];
        Uint32 a = pixel & 0xFF;
        Uint32 r = (((pixel >> 24) & 0xFF) * a + br * (255 - a) + 127) / 255;
        Uint32 g = (((pixel >> 16) & 0xFF) * a + bg * (255 - a) + 127) / 255;
        Uint32 b = (((pixel >> 8) & 0xFF) * a + bb * (255 - a) + 127) / 255;
        image->Pixels[i] = (r << 24) | (g << 16) | (b << 8) | 0xFF;
    }
}

// ---- PNG ----

static void PutPNGChunk(vector<Uint8>* out, const char* type, const vector<Uint8>& data) {
    PushU32BE(out, (Uint32)data.size());

    size_t start = out->size();
    out->insert(out->end(), type, type + 4);
    out->insert(out->end(), data.begin(), data.end());

    PushU32BE(out, CRC32::EncryptData(out->data() + start, out->size() - start));
}

static Uint8 PaethPredictor(int a, int b, int c) {
    int p = a + b - c;
    int pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    if (pa <= pb && pa <= pc)
        return (Uint8)a;
    if (pb <= pc)
        return (Uint8)b;
    return (Uint8)c;
}

// Eight bits a channel, with or without alpha. Each row gets whichever of the
// five filters leaves the smallest numbers to compress, the way libpng
// chooses.
void ConsoleExport::EncodePNG(const ConsoleExportImage& image, bool alpha, vector<Uint8>* out) {
    const size_t channels = alpha ? 4 : 3;
    const size_t stride = (size_t)image.Width * channels;

    vector<Uint8> rows;
    rows.reserve((stride + 1) * image.Height);

    vector<Uint8> previous(stride, 0), current(stride), candidate(stride), best(stride);

    for (int y = 0; y < image.Height; y++) {
        for (int x = 0; x < image.Width; x++) {
            Uint32 pixel = image.Pixels[(size_t)y * image.Width + x];
            Uint8* channel = &current[x * channels];
            channel[0] = (pixel >> 24) & 0xFF;
            channel[1] = (pixel >> 16) & 0xFF;
            channel[2] = (pixel >> 8) & 0xFF;
            if (alpha)
                channel[3] = pixel & 0xFF;
        }

        Uint64 bestSum = ~(Uint64)0;
        Uint8 bestFilter = 0;
        for (Uint8 filter = 0; filter < 5; filter++) {
            Uint64 sum = 0;
            for (size_t i = 0; i < stride; i++) {
                int left = i >= channels ? current[i - channels] : 0;
                int up = previous[i];
                int upLeft = i >= channels ? previous[i - channels] : 0;

                int predicted = 0;
                switch (filter) {
                case 1: predicted = left; break;
                case 2: predicted = up; break;
                case 3: predicted = (left + up) >> 1; break;
                case 4: predicted = PaethPredictor(left, up, upLeft); break;
                }

                candidate[i] = (Uint8)(current[i] - predicted);
                sum += (Uint64)abs((int)(Sint8)candidate[i]);
            }

            if (sum < bestSum) {
                bestSum = sum;
                bestFilter = filter;
                best = candidate;
            }
        }

        rows.push_back(bestFilter);
        rows.insert(rows.end(), best.begin(), best.end());
        previous = current;
    }

    vector<Uint8> header;
    PushU32BE(&header, (Uint32)image.Width);
    PushU32BE(&header, (Uint32)image.Height);
    header.push_back(8);             // bits a channel
    header.push_back(alpha ? 6 : 2); // RGBA or RGB
    header.push_back(0);             // deflate
    header.push_back(0);             // the five filters
    header.push_back(0);             // not interlaced

    vector<Uint8> pixels;
    void* compressed = nullptr;
    size_t compressedSize = 0;
    if (ZLibStream::Compress(rows.data(), rows.size(), &compressed, &compressedSize))
        pixels.assign((Uint8*)compressed, (Uint8*)compressed + compressedSize);
    if (compressed)
        Memory::Free(compressed);

    const Uint8 signature[] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    out->assign(signature, signature + sizeof(signature));
    PutPNGChunk(out, "IHDR", header);
    PutPNGChunk(out, "IDAT", pixels);
    PutPNGChunk(out, "IEND", vector<Uint8>());
}

// ---- JPEG ----
//
// Baseline JPEG, as JFIF: the three channels at full resolution, the example
// quantization tables from the standard scaled the way the IJG's library
// scales them, and the standard's example Huffman tables, which every decoder
// accepts. That is everything a Switch icon needs.

static const Uint8 JPEGZigZag[64] = {
    0,  1,  8,  16, 9,  2,  3,  10,
    17, 24, 32, 25, 18, 11, 4,  5,
    12, 19, 26, 33, 40, 48, 41, 34,
    27, 20, 13, 6,  7,  14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36,
    29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46,
    53, 60, 61, 54, 47, 55, 62, 63
};

static const Uint8 JPEGLumaQuantization[64] = {
    16, 11, 10, 16, 24,  40,  51,  61,
    12, 12, 14, 19, 26,  58,  60,  55,
    14, 13, 16, 24, 40,  57,  69,  56,
    14, 17, 22, 29, 51,  87,  80,  62,
    18, 22, 37, 56, 68,  109, 103, 77,
    24, 35, 55, 64, 81,  104, 113, 92,
    49, 64, 78, 87, 103, 121, 120, 101,
    72, 92, 95, 98, 112, 100, 103, 99
};

static const Uint8 JPEGChromaQuantization[64] = {
    17, 18, 24, 47, 99, 99, 99, 99,
    18, 21, 26, 66, 99, 99, 99, 99,
    24, 26, 56, 99, 99, 99, 99, 99,
    47, 66, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99,
    99, 99, 99, 99, 99, 99, 99, 99
};

static const Uint8 JPEGLumaDCCounts[16] = { 0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0 };
static const Uint8 JPEGLumaDCValues[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
static const Uint8 JPEGChromaDCCounts[16] = { 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0 };
static const Uint8 JPEGChromaDCValues[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };

static const Uint8 JPEGLumaACCounts[16] = { 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7D };
static const Uint8 JPEGLumaACValues[162] = {
    0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
    0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0,
    0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28,
    0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
    0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7,
    0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5,
    0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2,
    0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8,
    0xF9, 0xFA
};

static const Uint8 JPEGChromaACCounts[16] = { 0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77 };
static const Uint8 JPEGChromaACValues[162] = {
    0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71,
    0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0,
    0x15, 0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26,
    0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48,
    0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68,
    0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
    0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5,
    0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3,
    0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA,
    0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8,
    0xF9, 0xFA
};

struct JPEGHuffman {
    Uint16 Code[256];
    Uint8  Length[256];
};

// The codes a table's counts stand for: the shortest first, each one more
// than the last, and twice as much again on going a bit longer.
static void BuildJPEGHuffman(const Uint8* counts, const Uint8* values, JPEGHuffman* table) {
    memset(table, 0, sizeof(*table));

    Uint16 code = 0;
    int k = 0;
    for (int length = 1; length <= 16; length++) {
        for (int i = 0; i < counts[length - 1]; i++) {
            table->Code[values[k]] = code++;
            table->Length[values[k]] = (Uint8)length;
            k++;
        }
        code <<= 1;
    }
}

struct JPEGBitWriter {
    vector<Uint8>* Out;
    Uint32 Bits;
    int    Count;

    void Put(Uint32 value, int length) {
        for (int i = length - 1; i >= 0; i--) {
            Bits = (Bits << 1) | ((value >> i) & 1);
            if (++Count == 8) {
                Out->push_back((Uint8)Bits);
                // A 0xFF in the data would read as the start of a marker.
                if ((Uint8)Bits == 0xFF)
                    Out->push_back(0x00);
                Bits = 0;
                Count = 0;
            }
        }
    }

    // The last byte is filled out with ones.
    void Finish() {
        if (Count)
            Put(0x7F, 8 - Count);
    }
};

// How many bits a coefficient takes, and the bits: a negative one is stored as
// one less than itself, in that many bits.
static void JPEGMagnitude(int value, int* category, Uint32* bits) {
    int magnitude = value < 0 ? -value : value;
    int length = 0;
    while (magnitude) {
        length++;
        magnitude >>= 1;
    }

    *category = length;
    *bits = (Uint32)(value < 0 ? value - 1 : value) & ((1U << length) - 1);
}

static void PutJPEGTable(vector<Uint8>* out, int tableClass, int id, const Uint8* counts, const Uint8* values, int valueCount) {
    out->push_back((Uint8)((tableClass << 4) | id));
    out->insert(out->end(), counts, counts + 16);
    out->insert(out->end(), values, values + valueCount);
}

void ConsoleExport::EncodeJPEG(const ConsoleExportImage& image, int quality, vector<Uint8>* out) {
    if (quality < 1)
        quality = 1;
    if (quality > 100)
        quality = 100;
    int scale = quality < 50 ? 5000 / quality : 200 - quality * 2;

    Uint8 quantization[2][64];
    for (int i = 0; i < 64; i++) {
        int luma = (JPEGLumaQuantization[i] * scale + 50) / 100;
        int chroma = (JPEGChromaQuantization[i] * scale + 50) / 100;
        quantization[0][i] = (Uint8)(luma < 1 ? 1 : luma > 255 ? 255 : luma);
        quantization[1][i] = (Uint8)(chroma < 1 ? 1 : chroma > 255 ? 255 : chroma);
    }

    JPEGHuffman dc[2], ac[2];
    BuildJPEGHuffman(JPEGLumaDCCounts, JPEGLumaDCValues, &dc[0]);
    BuildJPEGHuffman(JPEGChromaDCCounts, JPEGChromaDCValues, &dc[1]);
    BuildJPEGHuffman(JPEGLumaACCounts, JPEGLumaACValues, &ac[0]);
    BuildJPEGHuffman(JPEGChromaACCounts, JPEGChromaACValues, &ac[1]);

    out->clear();

    // Start of image, and JFIF 1.01 with square pixels and no thumbnail.
    const Uint8 start[] = { 0xFF, 0xD8, 0xFF, 0xE0, 0, 16, 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1, 0, 1, 0, 0 };
    out->insert(out->end(), start, start + sizeof(start));

    // The two quantization tables, in zigzag order.
    out->push_back(0xFF);
    out->push_back(0xDB);
    PushU16BE(out, 2 + 2 * 65);
    for (int t = 0; t < 2; t++) {
        out->push_back((Uint8)t);
        for (int i = 0; i < 64; i++)
            out->push_back(quantization[t][JPEGZigZag[i]]);
    }

    // The frame: eight-bit samples, and three channels, none subsampled. Y
    // uses table 0; Cb and Cr use table 1.
    out->push_back(0xFF);
    out->push_back(0xC0);
    PushU16BE(out, 8 + 3 * 3);
    out->push_back(8);
    PushU16BE(out, (Uint16)image.Height);
    PushU16BE(out, (Uint16)image.Width);
    out->push_back(3);
    for (int c = 0; c < 3; c++) {
        out->push_back((Uint8)(c + 1));
        out->push_back(0x11);
        out->push_back(c ? 1 : 0);
    }

    // The four Huffman tables.
    out->push_back(0xFF);
    out->push_back(0xC4);
    PushU16BE(out, 2 + 4 * 17 + 12 + 12 + 162 + 162);
    PutJPEGTable(out, 0, 0, JPEGLumaDCCounts, JPEGLumaDCValues, 12);
    PutJPEGTable(out, 1, 0, JPEGLumaACCounts, JPEGLumaACValues, 162);
    PutJPEGTable(out, 0, 1, JPEGChromaDCCounts, JPEGChromaDCValues, 12);
    PutJPEGTable(out, 1, 1, JPEGChromaACCounts, JPEGChromaACValues, 162);

    // The scan: all three channels, every coefficient.
    const Uint8 scan[] = { 0xFF, 0xDA, 0, 12, 3, 1, 0x00, 2, 0x11, 3, 0x11, 0, 63, 0 };
    out->insert(out->end(), scan, scan + sizeof(scan));

    // cos((2x + 1) * u * pi / 16), with the 1 / sqrt(2) the first one gets.
    const double pi = 3.14159265358979323846;
    double basis[8][8];
    for (int u = 0; u < 8; u++) {
        for (int x = 0; x < 8; x++) {
            basis[u][x] = cos((2 * x + 1) * u * pi / 16.0) * (u == 0 ? 1.0 / sqrt(2.0) : 1.0);
        }
    }

    JPEGBitWriter writer;
    writer.Out = out;
    writer.Bits = 0;
    writer.Count = 0;

    int previousDC[3] = { 0, 0, 0 };

    for (int blockY = 0; blockY < image.Height; blockY += 8) {
        for (int blockX = 0; blockX < image.Width; blockX += 8) {
            // The block in each channel, shifted to centre on zero. Past the
            // right and bottom edges the last row and column repeat.
            double samples[3][64];
            for (int y = 0; y < 8; y++) {
                int sy = blockY + y < image.Height ? blockY + y : image.Height - 1;
                for (int x = 0; x < 8; x++) {
                    int sx = blockX + x < image.Width ? blockX + x : image.Width - 1;
                    Uint32 pixel = image.Pixels[(size_t)sy * image.Width + sx];
                    double r = (pixel >> 24) & 0xFF;
                    double g = (pixel >> 16) & 0xFF;
                    double b = (pixel >> 8) & 0xFF;

                    samples[0][y * 8 + x] = 0.299 * r + 0.587 * g + 0.114 * b - 128.0;
                    samples[1][y * 8 + x] = -0.168736 * r - 0.331264 * g + 0.5 * b;
                    samples[2][y * 8 + x] = 0.5 * r - 0.418688 * g - 0.081312 * b;
                }
            }

            for (int c = 0; c < 3; c++) {
                const int table = c ? 1 : 0;

                // The DCT, across the rows and then down the columns.
                double rows[64], coefficients[64];
                for (int y = 0; y < 8; y++) {
                    for (int u = 0; u < 8; u++) {
                        double sum = 0;
                        for (int x = 0; x < 8; x++)
                            sum += samples[c][y * 8 + x] * basis[u][x];
                        rows[y * 8 + u] = sum / 2.0;
                    }
                }
                for (int u = 0; u < 8; u++) {
                    for (int v = 0; v < 8; v++) {
                        double sum = 0;
                        for (int y = 0; y < 8; y++)
                            sum += rows[y * 8 + u] * basis[v][y];
                        coefficients[v * 8 + u] = sum / 2.0;
                    }
                }

                int quantized[64];
                for (int i = 0; i < 64; i++) {
                    int index = JPEGZigZag[i];
                    double value = coefficients[index] / quantization[table][index];
                    quantized[i] = (int)(value < 0 ? value - 0.5 : value + 0.5);
                }

                // The DC coefficient, as the difference from the block
                // before it in the same channel.
                int category;
                Uint32 bits;
                JPEGMagnitude(quantized[0] - previousDC[c], &category, &bits);
                previousDC[c] = quantized[0];
                writer.Put(dc[table].Code[category], dc[table].Length[category]);
                writer.Put(bits, category);

                // The rest, as runs of zeroes and the value that ends each:
                // sixteen zeroes in a row have a code of their own, and the
                // zeroes at the end of the block are one code for all of them.
                int run = 0;
                for (int i = 1; i < 64; i++) {
                    if (quantized[i] == 0) {
                        run++;
                        continue;
                    }

                    while (run >= 16) {
                        writer.Put(ac[table].Code[0xF0], ac[table].Length[0xF0]);
                        run -= 16;
                    }

                    JPEGMagnitude(quantized[i], &category, &bits);
                    int symbol = (run << 4) | category;
                    writer.Put(ac[table].Code[symbol], ac[table].Length[symbol]);
                    writer.Put(bits, category);
                    run = 0;
                }
                if (run)
                    writer.Put(ac[table].Code[0x00], ac[table].Length[0x00]);
            }
        }
    }

    writer.Finish();

    out->push_back(0xFF);
    out->push_back(0xD9);
}

// UTF-8 into a fixed field that keeps a terminator: cut short, if it has to
// be, between characters rather than inside one.
void ConsoleExport::CopyText(char* field, size_t fieldBytes, const char* text) {
    memset(field, 0, fieldBytes);
    if (!text || fieldBytes == 0)
        return;

    size_t length = strlen(text);
    if (length > fieldBytes - 1) {
        length = fieldBytes - 1;
        while (length > 0 && ((Uint8)text[length] & 0xC0) == 0x80)
            length--;
    }

    memcpy(field, text, length);
}

void ConsoleExport::Report(ConsoleExportResult* result, const char* outputPath) {
    result->Success = true;

    if (result->FileCount) {
        snprintf(result->Message, sizeof(result->Message),
            "Wrote %s: %d file(s), %zu bytes packed into %zu, on %zu bytes of engine; %zu bytes in all.",
            outputPath,
            result->FileCount,
            result->DataBytes,
            result->PackedBytes,
            result->RuntimeBytes,
            result->OutputBytes);
    }
    else {
        snprintf(result->Message, sizeof(result->Message),
            "Wrote %s: the game's %zu-byte .hatch as it was, on %zu bytes of engine; %zu bytes in all.",
            outputPath,
            result->PackedBytes,
            result->RuntimeBytes,
            result->OutputBytes);
    }
}
