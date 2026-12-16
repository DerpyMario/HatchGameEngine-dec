#include <Engine/Diagnostics/Log.h>
#include <Engine/Filesystem/Path.h>
#include <Engine/Includes/Standard.h>

#ifdef WIN32
#include <windows.h>
#endif

#ifdef MACOSX
extern "C" {
#include <Engine/Platforms/MacOS/Filesystem.h>
}
#include <Engine/Filesystem/Directory.h>
#include <Engine/Includes/StandardSDL2.h>
#include <unistd.h>
#endif

#ifdef ANDROID
#include <android/log.h>
#endif

#ifdef N3DS
#include <Engine/Platforms/3DS/System.h>
#endif

#ifdef SWITCH
// For svcOutputDebugString, by way of the header that includes libnx's (or
// libounce's) <switch.h> the way the rest of the engine needs it.
#include <Engine/Includes/StandardSDL2.h>
#endif

#include <stdarg.h>

#define DEFAULT_LOG_FILENAME TARGET_NAME ".log"

int Log::LogLevel = -2;
#ifdef EMSCRIPTEN
// A browser's filesystem lasts as long as the page, so a log file there is
// written and then thrown away when the tab closes. The console the messages
// already go to is where a browser is read anyway.
bool Log::WriteToFile = false;
#else
bool Log::WriteToFile = true;
#endif
FILE* Log::File = nullptr;
bool Log::Initialized = false;
char* Log::Buffer = nullptr;
size_t Log::BufferSize = 0;
size_t Log::MaxHistory = 1024;

// Every message is also kept here so the editor's console panel can show the
// log without the user needing a terminal attached.
static std::vector<std::string> HistoryText;
static std::vector<int> HistorySeverity;

#if (WIN32 && !defined(UWP)) || LINUX
#define USING_COLOR_CODES 1
#endif

void Log::Init() {
	Initialized = true;
}

void Log::OpenFile(const char* filename) {
	if (!Initialized || !WriteToFile) {
		return;
	}

	std::string pathToLogFile;
	bool pathIsValid;

	const char* logFilename = filename;
	if (logFilename == nullptr || logFilename[0] == '\0') {
		logFilename = DEFAULT_LOG_FILENAME;
	}

	pathIsValid = Path::FromLocation(logFilename, PathLocation::LOGFILE, pathToLogFile, true, false);
	if (pathToLogFile.size() > 0) {
		logFilename = pathToLogFile.c_str();
	}
	else {
		pathIsValid = false;
	}

	if (pathIsValid) {
		Log::Print(Log::LOG_VERBOSE, "Log file: %s", logFilename);

		File = fopen(logFilename, "w");
	}

	if (!File) {
		Log::Print(Log::LOG_ERROR, "Couldn't open log file '%s' for writing!", logFilename);
		WriteToFile = false;
	}
}

void Log::SetLogLevel(int sev) {
	Log::LogLevel = sev;
}

void Log::Close() {
	if (File) {
		fclose(File);
		File = nullptr;
	}
	free(Buffer);
}

bool Log::ResizeBuffer(int written_chars) {
	BufferSize = written_chars + 1024;
	Buffer = (char*)realloc(Buffer, BufferSize * sizeof(char));

	// If the reallocation failed, try again with a smaller buffer
	// size
	if (Buffer == nullptr) {
		BufferSize = 1024;
		Buffer = (char*)realloc(Buffer, BufferSize * sizeof(char));

		// If that failed too, just give up.
		if (!Buffer) {
			return false;
		}
	}

	return true;
}

void Log::Remember(int sev, const char* text) {
	if (Log::MaxHistory == 0) {
		return;
	}

	HistoryText.push_back(std::string(text));
	HistorySeverity.push_back(sev);

	// Drop the oldest messages in one go rather than shifting the whole vector
	// on every single line once the buffer is full.
	if (HistoryText.size() > Log::MaxHistory * 2) {
		size_t excess = HistoryText.size() - Log::MaxHistory;
		HistoryText.erase(HistoryText.begin(), HistoryText.begin() + excess);
		HistorySeverity.erase(HistorySeverity.begin(), HistorySeverity.begin() + excess);
	}
}

size_t Log::GetHistoryCount() {
	return HistoryText.size();
}

const char* Log::GetHistoryText(size_t index) {
	if (index >= HistoryText.size()) {
		return "";
	}

	return HistoryText[index].c_str();
}

int Log::GetHistorySeverity(size_t index) {
	if (index >= HistorySeverity.size()) {
		return Log::LOG_INFO;
	}

	return HistorySeverity[index];
}

void Log::ClearHistory() {
	HistoryText.clear();
	HistorySeverity.clear();
}

void Log::Print(int sev, const char* format, ...) {
	if (!Initialized) {
		return;
	}

#ifdef USING_COLOR_CODES
	int ColorCode = 0;
#endif

	if (sev < Log::LogLevel) {
		return;
	}

	const char* severityText = NULL;

	va_list args;
	va_start(args, format);
	int written_chars = vsnprintf(Buffer, BufferSize, format, args);
	va_end(args);

	if (written_chars <= 0) {
		return;
	}
	else if ((size_t)written_chars + 1 >= BufferSize) {
		if (!ResizeBuffer(written_chars)) {
			return;
		}

		va_start(args, format);
		vsnprintf(Buffer, BufferSize, format, args);
		va_end(args);
	}

	Log::Remember(sev, Buffer);

#if defined(ANDROID)
	switch (sev) {
	case LOG_VERBOSE:
		__android_log_print(ANDROID_LOG_VERBOSE, TARGET_NAME, "%s", Buffer);
		return;
	case LOG_INFO:
	case LOG_IMPORTANT:
	case LOG_API:
		__android_log_print(ANDROID_LOG_INFO, TARGET_NAME, "%s", Buffer);
		return;
	case LOG_WARN:
		__android_log_print(ANDROID_LOG_WARN, TARGET_NAME, "%s", Buffer);
		return;
	case LOG_ERROR:
		__android_log_print(ANDROID_LOG_ERROR, TARGET_NAME, "%s", Buffer);
		return;
	case LOG_FATAL:
		__android_log_print(ANDROID_LOG_FATAL, TARGET_NAME, "%s", Buffer);
		return;
	}
#endif

#if defined(WIN32) && !defined(UWP)
	switch (sev) {
	case LOG_VERBOSE:
		ColorCode = 0xD;
		break;
	case LOG_INFO:
		ColorCode = 0x8;
		break;
	case LOG_WARN:
		ColorCode = 0xE;
		break;
	case LOG_ERROR:
	case LOG_FATAL:
		ColorCode = 0xC;
		break;
	case LOG_IMPORTANT:
		ColorCode = 0xB;
		break;
	case LOG_API:
		ColorCode = 0x2;
		break;
	}
	CONSOLE_SCREEN_BUFFER_INFO csbi;
	HANDLE hStdOut = GetStdHandle(STD_OUTPUT_HANDLE);
	if (GetConsoleScreenBufferInfo(hStdOut, &csbi)) {
		WORD wColor = (csbi.wAttributes & 0xF0) + ColorCode;
		SetConsoleTextAttribute(hStdOut, wColor);
	}
#elif USING_COLOR_CODES
	switch (sev) {
	case LOG_VERBOSE:
		ColorCode = 94;
		break;
	case LOG_INFO:
		ColorCode = 00;
		break;
	case LOG_WARN:
		ColorCode = 93;
		break;
	case LOG_ERROR:
	case LOG_FATAL:
		ColorCode = 91;
		break;
	case LOG_IMPORTANT:
		ColorCode = 96;
		break;
	case LOG_API:
		ColorCode = 92;
		break;
	}
	printf("\x1b[%d;1m", ColorCode);
#endif

	switch (sev) {
	case LOG_VERBOSE:
		severityText = "  VERBOSE: ";
		break;
	case LOG_INFO:
		severityText = "     INFO: ";
		break;
	case LOG_WARN:
		severityText = "  WARNING: ";
		break;
	case LOG_ERROR:
		severityText = "    ERROR: ";
		break;
	case LOG_IMPORTANT:
		severityText = "IMPORTANT: ";
		break;
	case LOG_FATAL:
		severityText = "    FATAL: ";
		break;
	case LOG_API:
		severityText = "      API: ";
		break;
	}

	printf("%s", severityText);
	if (File) {
		fprintf(File, "%s", severityText);
	}

#if WIN32 && !defined(UWP)
	WORD wColor = (csbi.wAttributes & 0xF0) | 0x07;
	SetConsoleTextAttribute(hStdOut, wColor);
#elif USING_COLOR_CODES
	printf("\x1b[0m");
#endif

	printf("%s\n", Buffer);
	fflush(stdout);

	if (File) {
		fprintf(File, "%s\n", Buffer);
	}

#ifdef N3DS
	// A 3DS's standard output goes nowhere unless 3dslink is listening, so
	// the debugger gets each line too; and a game that crashes or hangs there
	// leaves nothing else behind, so the file is written out as it goes rather
	// than when the engine gets round to closing it.
	std::string line = std::string(severityText) + Buffer;
	N3DS_DebugOutput(line.c_str());

	if (File) {
		fflush(File);
	}
#elif defined(SWITCH)
	// The same on the Switch and the Switch 2, where standard output goes
	// nowhere unless nxlink is listening. An attached debugger, or an emulator,
	// shows what is given to svcOutputDebugString.
	std::string line = std::string(severityText) + Buffer;
	svcOutputDebugString(line.c_str(), line.size());

	if (File) {
		fflush(File);
	}
#endif
}

void Log::PrintSimple(const char* format, ...) {
	va_list args;
	va_start(args, format);
	int written_chars = vsnprintf(Buffer, BufferSize, format, args);
	va_end(args);

	if (written_chars <= 0) {
		return;
	}
	else if ((size_t)written_chars + 1 >= BufferSize) {
		if (!ResizeBuffer(written_chars)) {
			return;
		}

		va_start(args, format);
		vsnprintf(Buffer, BufferSize, format, args);
		va_end(args);
	}

	printf("%s", Buffer);
	fflush(stdout);

	if (File) {
		fprintf(File, "%s", Buffer);
	}
}
