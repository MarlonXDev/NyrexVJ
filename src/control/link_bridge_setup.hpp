#pragma once

#include "core/stoppable_thread.hpp"
#include "platform/platform.hpp"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nvj::linkbridge {

constexpr const char* kBridgeVersion = "1.1.1";
constexpr const char* kLicenseId = "GPL-2.0-or-later";
constexpr const char* kRepositoryUrl = "https://github.com/MarlonXDev/nyrexvj-link-bridge";
constexpr const char* kReleaseBase = "https://github.com/MarlonXDev/nyrexvj-link-bridge/releases/download/";
constexpr unsigned long long kMaxPackBytes = 16ull * 1024ull * 1024ull;
constexpr unsigned long long kMinPackBytes = 16ull * 1024ull;
constexpr int kDefaultPort = 20812;
constexpr const char* kIndexUrl = "https://github.com/MarlonXDev/nyrexvj-link-bridge/releases/latest/download/bridge-index.json";
constexpr const char* kIndexSignatureUrl = "https://github.com/MarlonXDev/nyrexvj-link-bridge/releases/latest/download/bridge-index.json.sig";
constexpr const char* kSigningKeyHex = "ae76b12aaa02fade7b27ea9ec886cc7c494574b94d6f162bbbdeac39911f085d";
constexpr unsigned long long kMaxIndexBytes = 16ull * 1024ull;
constexpr int kAdapterRevision = 2;
constexpr int kProtocolVersion = 1;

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

struct IndexAsset {
    std::string name;
    std::string sha256;
    unsigned long long size = 0;
};

struct ReleaseIndex {
    std::string version;
    int protocol = 0;
    int revision = 0;
    int minAdapterRevision = 0;
    std::string license;
    std::vector<std::pair<std::string, IndexAsset>> assets;
};

std::string platformKey();
int compareVersions(const std::string& a, const std::string& b);
bool parseReleaseIndex(const std::string& text, ReleaseIndex& out, std::string& error);
bool checkReleaseIndex(const std::string& text, const std::string& signature, const std::string& keyHex, ReleaseIndex& out, std::string& error);
bool packageFromIndex(const ReleaseIndex& index, const std::string& platform, Package& package, std::string& reason);
std::string consentKey(const std::string& version);
bool consentGiven(const std::string& stored, const std::string& version);
std::string addConsent(const std::string& stored, const std::string& version);
bool prepareAccessToken();
bool accessTokenSet();
std::filesystem::path previousFolder(const std::filesystem::path& folder);
bool rollback(const std::filesystem::path& folder, std::string& version, std::string& error);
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

struct IndexCheckState {
    bool done = false;
    bool ok = false;
    ReleaseIndex index;
    std::string error;
};

class IndexCheck {
public:
    explicit IndexCheck(Fetcher fetcher = Fetcher(), std::string keyHex = kSigningKeyHex, std::filesystem::path scratch = std::filesystem::path());
    ~IndexCheck();
    IndexCheck(const IndexCheck&) = delete;
    IndexCheck& operator=(const IndexCheck&) = delete;

    void start();
    bool running() const;
    IndexCheckState state() const;

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
    StoppableThread thread_;
};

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
