#include <Engine/Exporters/PS5Exporter.h>

#include <Engine/Filesystem/Directory.h>
#include <Engine/Filesystem/Path.h>
#include <Engine/Utilities/StringUtils.h>

#define DATA_FILE_NAME "Data.hatch"
#define PROGRAM_FILE_NAME "eboot.elf"
#define ICON_FILE_NAME "sce_sys/icon0.png"
#define SCRIPT_FILE_NAME "homebrew.js"
#define ICON_SIZE 512

// Text as a JavaScript string. Everything past ASCII is escaped too, so the
// script means the same whatever the launcher takes its encoding to be.
static std::string JavaScriptString(const char* text) {
    std::string out = "\"";
    char escaped[16];

    while (text && *text) {
        int length = 1;
        int codepoint = StringUtils::DecodeUTF8Char(text, length);
        if (codepoint < 0 || length < 1) {
            codepoint = '?';
            length = 1;
        }

        if (codepoint == '"' || codepoint == '\\') {
            out += '\\';
            out += (char)codepoint;
        }
        else if (codepoint == '\n') {
            out += "\\n";
        }
        else if (codepoint < 0x20 || codepoint == 0x7F || codepoint == '<' || codepoint == '>') {
            snprintf(escaped, sizeof(escaped), "\\u%04X", codepoint);
            out += escaped;
        }
        else if (codepoint < 0x80) {
            out += (char)codepoint;
        }
        else if (codepoint < 0x10000) {
            snprintf(escaped, sizeof(escaped), "\\u%04X", codepoint);
            out += escaped;
        }
        else {
            codepoint -= 0x10000;
            snprintf(escaped, sizeof(escaped), "\\u%04X\\u%04X", 0xD800 + (codepoint >> 10), 0xDC00 + (codepoint & 0x3FF));
            out += escaped;
        }

        text += length;
    }

    return out + "\"";
}

// The launcher runs a game folder's homebrew.js, if it has one, in place of
// starting its eboot.elf as it is. This one names the game, and starts
// eboot.elf in its own folder, which is where the engine looks for
// Data.hatch, and where it keeps what the game saves.
std::string PS5Exporter::BuildLauncherScript() {
    const char* detail = ConsoleExport::Description();
    if (!detail[0])
        detail = ConsoleExport::Developer();

    std::string script;
    script += "// Written by the Hatch Game Engine's --export-ps5, for ps5-payload-websrv.\n";
    script += "// eboot.elf is the engine, and Data.hatch, beside it, the game.\n";
    script += "\n";
    script += "async function main() {\n";
    script += "    const WORKDIR = window.workingDir;\n";
    script += "\n";
    script += "    return {\n";
    script += "        mainText: " + JavaScriptString(ConsoleExport::Title()) + ",\n";
    script += "        secondaryText: " + JavaScriptString(detail) + ",\n";
    script += "        onclick: async () => {\n";
    script += "            return {\n";
    script += "                path: WORKDIR + \"/" PROGRAM_FILE_NAME "\",\n";
    script += "                cwd: WORKDIR,\n";
    script += "                env: {HOME: WORKDIR}\n";
    script += "            };\n";
    script += "        }\n";
    script += "    };\n";
    script += "}\n";

    return script;
}

ConsoleExportResult PS5Exporter::Export(const char* outputFolder, const char* runtimePath, const char* iconPath) {
    ConsoleExportResult result;
    memset(&result, 0, sizeof(result));

    // ---- the runtime ----

    // The folder the engine's PS5 build makes, or the payload by itself.
    std::string runtime;
    if (!ConsoleExport::FindRuntime(runtimePath, "HatchGameEngine-PS5", &runtime)) {
        snprintf(result.Message, sizeof(result.Message),
            "No PS5 runtime at \"%s\". Build the engine for the PS5 (see the README) and pass the folder it makes with --ps5-runtime.",
            runtime.c_str());
        return result;
    }

    // A payload given by itself takes the icon from the folder it is in, when
    // that is the runtime folder.
    std::string program = runtime, runtimeIcon;
    if (Directory::Exists(runtime.c_str())) {
        program = Path::Concat(runtime, PROGRAM_FILE_NAME);
        runtimeIcon = Path::Concat(runtime, ICON_FILE_NAME);
    }
    else {
        size_t slash = runtime.find_last_of("/\\");
        std::string folder = slash == std::string::npos ? std::string(".") : runtime.substr(0, slash);
        runtimeIcon = Path::Concat(folder, ICON_FILE_NAME);
    }

    vector<Uint8> elf;
    if (!ConsoleExport::ReadFile(program.c_str(), &elf)) {
        snprintf(result.Message, sizeof(result.Message), "Could not read the PS5 runtime \"%s\".", program.c_str());
        return result;
    }

    // A 64-bit, little-endian x86-64 ELF: what ps5-payload-sdk makes.
    if (elf.size() < 0x40 || memcmp(elf.data(), "\x7F" "ELF", 4) != 0 || elf[4] != 2 || elf[5] != 1 ||
        elf[0x12] != 0x3E || elf[0x13] != 0) {
        snprintf(result.Message, sizeof(result.Message),
            "\"%s\" is not a PS5 payload; it should be the engine built with ps5-payload-sdk.", program.c_str());
        return result;
    }
    result.RuntimeBytes = elf.size();

    // ---- the icon ----

    vector<Uint8> icon;
    if (iconPath && iconPath[0]) {
        ConsoleExportImage image;
        if (!ConsoleExport::ReadImage(iconPath, &image)) {
            snprintf(result.Message, sizeof(result.Message), "Could not read the icon \"%s\"; it has to be a PNG or a JPEG.", iconPath);
            return result;
        }

        // The launcher is a web page, so the icon can keep what is see-through.
        ConsoleExport::Scale(image, ICON_SIZE, ICON_SIZE, &image);
        ConsoleExport::EncodePNG(image, true, &icon);
    }
    else if (runtimeIcon.size()) {
        ConsoleExport::ReadFile(runtimeIcon.c_str(), &icon);
    }

    // ---- the game ----

    vector<Uint8> dataHatch;
    if (!ConsoleExport::PackGame(&dataHatch, &result))
        return result;

    std::string script = BuildLauncherScript();

    // ---- the folder ----

    std::string folder = outputFolder;
    std::string iconFolder = Path::Concat(folder, "sce_sys");
    if (!ConsoleExport::MakeFolder(folder.c_str()) || (icon.size() && !ConsoleExport::MakeFolder(iconFolder.c_str()))) {
        snprintf(result.Message, sizeof(result.Message), "Could not make the folder \"%s\".", outputFolder);
        return result;
    }

    struct Output {
        const char*          Name;
        const vector<Uint8>* Data;
    };
    vector<Uint8> scriptData(script.begin(), script.end());
    const Output outputs[] = {
        { PROGRAM_FILE_NAME, &elf },
        { DATA_FILE_NAME, &dataHatch },
        { SCRIPT_FILE_NAME, &scriptData },
        { ICON_FILE_NAME, &icon },
    };

    for (size_t i = 0; i < sizeof(outputs) / sizeof(outputs[0]); i++) {
        if (outputs[i].Data->size() == 0)
            continue;

        std::string to = Path::Concat(folder, outputs[i].Name);
        if (!ConsoleExport::WriteFile(to.c_str(), *outputs[i].Data)) {
            snprintf(result.Message, sizeof(result.Message), "Could not write \"%s\".", to.c_str());
            return result;
        }

        result.OutputBytes += outputs[i].Data->size();
    }

    ConsoleExport::Report(&result, outputFolder);

    if (icon.size() == 0) {
        size_t used = strlen(result.Message);
        StringUtils::Copy(result.Message + used, " There was no icon to give it, so the launcher will show none.",
            sizeof(result.Message) - used);
    }

    return result;
}
