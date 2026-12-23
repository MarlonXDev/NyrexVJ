#include "core/log.hpp"

#include "core/redact.hpp"

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>

namespace nvj {

namespace {

std::mutex gMutex;
std::ofstream gFile;
std::chrono::steady_clock::time_point gStart = std::chrono::steady_clock::now();
std::string gLastLine;
double gLastWritten = 0.0;
unsigned gRepeats = 0;
std::size_t gFileBytes = 0;
constexpr std::size_t kMaxLogBytes = 16u * 1024u * 1024u;
constexpr unsigned kRepeatsShown = 5;
constexpr double kRepeatNoteSeconds = 10.0;
std::mutex gFolderMutex;
std::filesystem::path gCreatedFolder;

void createOnce(const std::filesystem::path& folder) {
    std::lock_guard<std::mutex> lock(gFolderMutex);
    if (folder == gCreatedFolder) {
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    if (!ec) {
        gCreatedFolder = folder;
    }
}

void write(const std::string& full) {
    if (gFile.is_open()) {
        if (gFileBytes > kMaxLogBytes) {
            const std::filesystem::path current = std::filesystem::path(userDataDir()) / "nyrexvj.log";
            std::error_code ec;
            gFile.close();
            std::filesystem::rename(current, std::filesystem::path(userDataDir()) / "nyrexvj.earlier.log", ec);
            gFile.open(current, std::ios::trunc);
            gFileBytes = 0;
        }
        gFile << full << '\n';
        gFile.flush();
        gFileBytes += full.size() + 1;
    }
    std::fprintf(stderr, "%s\n", full.c_str());
}

}

std::string userDataDir() {
    namespace fs = std::filesystem;
    const char* dataOverride = std::getenv("NYREXVJ_DATA_DIR");
    if (dataOverride && *dataOverride) {
        createOnce(fs::path(dataOverride));
        return fs::path(dataOverride).string();
    }
    fs::path base;
#ifdef _WIN32
    const char* appData = std::getenv("APPDATA");
    base = appData ? fs::path(appData) : fs::current_path();
#elif defined(__APPLE__)
    const char* home = std::getenv("HOME");
    base = home && *home ? fs::path(home) / "Library" / "Application Support" : fs::current_path();
#else
    const char* xdg = std::getenv("XDG_CONFIG_HOME");
    const char* home = std::getenv("HOME");
    if (xdg && *xdg) {
        base = xdg;
    } else if (home && *home) {
        base = fs::path(home) / ".config";
    } else {
        base = fs::current_path();
    }
#endif
    fs::path dir = base / "NyrexVJ";
    createOnce(dir);
    return dir.string();
}

void logInit() {
    std::lock_guard<std::mutex> lock(gMutex);
    if (gFile.is_open()) {
        return;
    }
    const std::filesystem::path current = std::filesystem::path(userDataDir()) / "nyrexvj.log";
    std::error_code ec;
    std::filesystem::rename(current, std::filesystem::path(userDataDir()) / "nyrexvj.previous.log", ec);
    gFile.open(current, std::ios::trunc);
}

void logLine(const std::string& line) {
    std::lock_guard<std::mutex> lock(gMutex);
    double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - gStart).count();
    char prefix[32];
    std::snprintf(prefix, sizeof(prefix), "[%8.3f] ", seconds);
    if (line == gLastLine) {
        ++gRepeats;
        if (gRepeats >= kRepeatsShown && seconds - gLastWritten < kRepeatNoteSeconds) {
            return;
        }
    } else {
        if (gRepeats >= kRepeatsShown) {
            write(std::string(prefix) + "The line above came " + std::to_string(gRepeats + 1) + " times");
        }
        gRepeats = 0;
        gLastLine = line;
    }
    gLastWritten = seconds;
    write(std::string(prefix) + redact::redactSecrets(line) + (gRepeats >= kRepeatsShown ? " (" + std::to_string(gRepeats + 1) + " times so far)" : std::string()));
}

}
