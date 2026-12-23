#pragma once

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace nvj::platform {

struct HttpResult {
    int status = 0;
    std::vector<unsigned char> body;
    std::string error;
};

using ProgressFn = std::function<void(size_t received, size_t total)>;

struct DownloadResult {
    int status = 0;
    unsigned long long bytes = 0;
    bool cancelled = false;
    std::string error;
};

using DownloadProgressFn = std::function<bool(unsigned long long received, unsigned long long total)>;

struct SystemInfo {
    std::string os;
    std::string osVersion;
    std::string architecture;
    std::string cpuName;
    int logicalCores = 0;
    unsigned long long memoryBytes = 0;
};

SystemInfo systemInfo();
bool updatesSupported();
bool httpGet(const std::string& url, HttpResult& result, const ProgressFn& progress = nullptr);
bool httpDownload(const std::string& url, const std::string& destinationUtf8, unsigned long long maxBytes, const DownloadProgressFn& progress, DownloadResult& result);
std::string currentExePath();
enum class ReplaceMode { InPlace, Deferred };

bool replaceExecutable(const std::string& exePath, const std::vector<unsigned char>& newBinary, ReplaceMode& mode, std::string& error);
bool startDeferredUpdate(const std::string& exePath, unsigned long waitPid, std::string& error);
void removeStaleFiles(const std::string& exePath);
bool handleUpdateHelper(int argc, char** argv, int& exitCode);
bool replaceSelf(const std::vector<unsigned char>& newBinary, std::string& error);
bool relaunchSelf();
void cleanupOldBinary();
bool openUrl(const std::string& url);
bool openFolder(const std::string& path);
bool revealFile(const std::string& path);
enum class PickKind { OpenFile, SaveFile, Folder };
std::string pickPath(PickKind kind, const std::string& title, const std::string& filterName, const std::string& patterns, const std::string& start);
struct ClipboardImage {
    std::vector<unsigned char> png;
    std::vector<unsigned char> rgba;
    int width = 0;
    int height = 0;
};
bool copyImageToClipboard(const std::vector<unsigned char>& rgbaTopDown, int width, int height, const std::string& pngPath);
bool readClipboardImage(ClipboardImage& out);
unsigned long clipboardChangeCount();
bool clipboardHasText();
size_t processMemoryBytes();
bool gpuPreferenceSupported();
bool gpuPreferenceHigh();
bool setGpuPreferenceHigh(bool on);
unsigned long long availableMemoryBytes();
double processCpuSeconds();
int processThreadCount();
int processHandleCount();
void sleepPrecise(double seconds);
void setModalLoopTick(void* nativeWindow, const std::function<void()>& tick);
void watchModalLoop(void* nativeWindow, bool watch);
void setCurrentThreadBackground(bool background);
bool flushToDisk(const std::filesystem::path& file);
unsigned long currentProcessId();
bool processAlive(unsigned long pid);
bool secureRandomBytes(unsigned char* out, size_t size);
bool setEnvironmentVariable(const char* name, const char* value);

#ifdef __linux__
void setCurlLibraryForTesting(const std::string& path);
#endif

#ifdef __APPLE__
void preventAppNap();
#endif

}
