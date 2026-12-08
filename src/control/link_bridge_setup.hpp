#pragma once

#include "core/stoppable_thread.hpp"
#include "platform/platform.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nvj::linkbridge {

constexpr const char* kBridgeVersion = "1.0.0";
constexpr const char* kLicenseId = "GPL-2.0-or-later";
constexpr const char* kRepositoryUrl = "https://github.com/MarlonXDev/nyrexvj-link-bridge";
constexpr const char* kReleaseBase = "https://github.com/MarlonXDev/nyrexvj-link-bridge/releases/download/";
constexpr unsigned long long kMaxPackBytes = 16ull * 1024ull * 1024ull;
constexpr unsigned long long kMinPackBytes = 16ull * 1024ull;
constexpr int kDefaultPort = 20812;

struct Package {
    std::string version;
    std::string platform;
    std::string assetName;
    std::string folderName;
    std::string url;
    std::string sha256;
    unsigned long long size = 0;
    unsigned long long maxBytes = kMaxPackBytes;
};

std::string platformKey();
bool choosePackage(const std::string& platform, Package& package, std::string& reason);
bool trustedUrl(const std::string& url);
std::string consentKey();
std::string sourceUrl();
std::string releaseUrl();
std::string programName(const std::string& platform);
std::filesystem::path installFolder(const std::filesystem::path& dataDir);
std::filesystem::path locate(const std::filesystem::path& folder, std::string& version);
std::vector<std::string> bridgeArguments(int port, bool allowTempo, bool startStop);
std::string archiveMap(const Package& package, const std::string& entryName);
bool uninstall(const std::filesystem::path& folder, std::string& error);
const char* gplText();

enum class SetupStage { Idle = 0, Downloading = 1, Verifying = 2, Unpacking = 3, Done = 4, Failed = 5, Cancelled = 6 };

struct SetupState {
    SetupStage stage = SetupStage::Idle;
    unsigned long long received = 0;
    unsigned long long total = 0;
    std::string message;
    std::string detail;
};

using Fetcher = std::function<bool(const std::string& url, const std::string& destination, unsigned long long maxBytes, const platform::DownloadProgressFn& progress, platform::DownloadResult& result)>;

class Setup {
public:
    explicit Setup(std::filesystem::path folder, Fetcher fetcher = Fetcher(), Package package = Package());
    ~Setup();
    Setup(const Setup&) = delete;
    Setup& operator=(const Setup&) = delete;

    bool start();
    void cancel();
    bool running() const;
    SetupState state() const;
    bool waitUntilFinished(int milliseconds) const;

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
    StoppableThread thread_;
};

}
