#include "control/link_bridge_setup.hpp"

#include "core/archive.hpp"
#include "core/log.hpp"
#include "core/sha256.hpp"
#include "scene3d/scene_pack.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <mutex>

namespace nvj::linkbridge {

namespace {

constexpr double kStopWaitSeconds = 5.0;
constexpr const char* kWindowsHash = "52ad64a427188f09b3e18d38827f8fe6a4d072af7a594a9f77a42d59b5147fe7";
constexpr const char* kLinuxHash = "87d190f294cb924e685e9d10dbc23a5fd74ba826fbf536f092e1262b40b5b44b";
constexpr unsigned long long kWindowsSize = 223563ull;
constexpr unsigned long long kLinuxSize = 187734ull;
constexpr const char* kVersionFile = "version.txt";

std::string readSmall(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::string();
    }
    std::string text;
    char buffer[64];
    in.read(buffer, sizeof(buffer));
    text.assign(buffer, static_cast<size_t>(in.gcount()));
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) {
        text.pop_back();
    }
    return text;
}

bool plainVersion(const std::string& text) {
    if (text.empty() || text.size() > 16) {
        return false;
    }
    for (char c : text) {
        if (!(c == '.' || (c >= '0' && c <= '9'))) {
            return false;
        }
    }
    return true;
}

}

std::string platformKey() {
#if defined(_WIN32) && (defined(_M_X64) || defined(__x86_64__))
    return "windows-x64";
#elif defined(__linux__) && defined(__x86_64__)
    return "linux-x64";
#else
    return std::string();
#endif
}

bool choosePackage(const std::string& platform, Package& package, std::string& reason) {
    package = Package();
    package.version = kBridgeVersion;
    package.platform = platform;
    if (platform == "windows-x64") {
        package.sha256 = kWindowsHash;
        package.size = kWindowsSize;
    } else if (platform == "linux-x64") {
        package.sha256 = kLinuxHash;
        package.size = kLinuxSize;
    } else {
        reason = "There is no ready made Link bridge for this system. It can be built from its source.";
        return false;
    }
    package.folderName = std::string("nyrexvj-link-bridge-") + kBridgeVersion + "-" + platform;
    package.assetName = package.folderName + ".zip";
    package.url = std::string(kReleaseBase) + "v" + kBridgeVersion + "/" + package.assetName;
    return true;
}

bool trustedUrl(const std::string& url) {
    const std::string prefix = kReleaseBase;
    if (url.size() <= prefix.size() || url.compare(0, prefix.size(), prefix) != 0) {
        return false;
    }
    const std::string rest = url.substr(prefix.size());
    const size_t slash = rest.find('/');
    if (slash == std::string::npos || slash == 0 || slash + 1 >= rest.size()) {
        return false;
    }
    if (rest.find('/', slash + 1) != std::string::npos) {
        return false;
    }
    for (char c : rest) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_' || c == '/';
        if (!ok) {
            return false;
        }
    }
    return rest.find("..") == std::string::npos;
}

std::string consentKey() {
    return std::string(kLicenseId) + " " + kBridgeVersion;
}

std::string sourceUrl() {
    return std::string(kRepositoryUrl) + "/tree/v" + kBridgeVersion;
}

std::string releaseUrl() {
    return std::string(kRepositoryUrl) + "/releases/tag/v" + kBridgeVersion;
}

std::string programName(const std::string& platform) {
    return platform.compare(0, 7, "windows") == 0 ? "nyrexvj-link-bridge.exe" : "nyrexvj-link-bridge";
}

std::filesystem::path installFolder(const std::filesystem::path& dataDir) {
    return dataDir / "link-bridge";
}

std::filesystem::path locate(const std::filesystem::path& folder, std::string& version) {
    version.clear();
    const std::string platform = platformKey();
    if (platform.empty() || folder.empty()) {
        return std::filesystem::path();
    }
    std::error_code ec;
    const std::filesystem::path program = folder / programName(platform);
    if (!std::filesystem::is_regular_file(program, ec)) {
        return std::filesystem::path();
    }
    const std::string text = readSmall(folder / kVersionFile);
    if (!plainVersion(text)) {
        return std::filesystem::path();
    }
    version = text;
    return program;
}

std::vector<std::string> bridgeArguments(int port, bool allowTempo, bool startStop) {
    std::vector<std::string> arguments = {"--port", std::to_string(port), "--quiet"};
    if (allowTempo) {
        arguments.push_back("--allow-tempo");
    }
    if (startStop) {
        arguments.push_back("--start-stop");
    }
    return arguments;
}

std::string archiveMap(const Package& package, const std::string& entryName) {
    const std::string prefix = package.folderName + "/";
    if (entryName.size() <= prefix.size() || entryName.compare(0, prefix.size(), prefix) != 0) {
        return std::string();
    }
    const std::string rest = entryName.substr(prefix.size());
    if (rest.empty() || rest.back() == '/' || !archive::safeRelativePath(rest)) {
        return std::string();
    }
    return rest;
}

bool uninstall(const std::filesystem::path& folder, std::string& error) {
    error.clear();
    std::error_code ec;
    if (!std::filesystem::exists(folder, ec)) {
        return true;
    }
    std::filesystem::remove_all(folder, ec);
    if (ec) {
        error = "The Link bridge folder cannot be removed. Close the bridge and try again.";
        return false;
    }
    return true;
}

struct Setup::Impl {
    mutable std::mutex mutex;
    mutable std::condition_variable finished;
    SetupState state;
    std::atomic<bool> cancel{false};
    bool active = false;
    Fetcher fetcher;
    Package package;
    std::filesystem::path folder;
    bool packageGiven = false;

    void set(SetupStage stage, const std::string& message, const std::string& detail = std::string()) {
        std::lock_guard<std::mutex> lock(mutex);
        state.stage = stage;
        state.message = message;
        state.detail = detail;
    }

    void finish(SetupStage stage, const std::string& message, const std::string& detail = std::string()) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            state.stage = stage;
            state.message = message;
            state.detail = detail;
            active = false;
        }
        finished.notify_all();
    }

    void run() {
        Package chosen = package;
        if (!packageGiven) {
            std::string reason;
            if (!choosePackage(platformKey(), chosen, reason)) {
                finish(SetupStage::Failed, "There is no ready made Link bridge for this system", reason);
                return;
            }
        }
        if (!trustedUrl(chosen.url)) {
            finish(SetupStage::Failed, "The address of the file is not trusted");
            return;
        }
        if (folder.empty() || folder.filename().empty()) {
            finish(SetupStage::Failed, "The target folder is not valid");
            return;
        }
        std::error_code ec;
        const std::filesystem::path parent = folder.parent_path();
        std::filesystem::create_directories(parent, ec);
        const std::filesystem::path part = parent / (folder.filename().string() + ".zip.part");
        const std::filesystem::path staging = parent / (folder.filename().string() + ".staging");
        const std::filesystem::path previous = parent / (folder.filename().string() + ".previous");
        std::filesystem::remove(part, ec);
        std::filesystem::remove_all(staging, ec);
        set(SetupStage::Downloading, "Downloading the Link bridge");
        platform::DownloadResult result;
        const bool downloaded = fetcher(chosen.url, pathToUtf8(part), chosen.maxBytes, [this](unsigned long long received, unsigned long long total) {
            {
                std::lock_guard<std::mutex> lock(mutex);
                state.received = received;
                state.total = total;
            }
            return !cancel.load();
        }, result);
        if (!downloaded) {
            std::filesystem::remove(part, ec);
            if (result.cancelled || cancel.load()) {
                finish(SetupStage::Cancelled, "The download was cancelled");
            } else {
                finish(SetupStage::Failed, "The download failed", result.error);
            }
            return;
        }
        set(SetupStage::Verifying, "Checking the download");
        const auto size = std::filesystem::file_size(part, ec);
        std::string hex;
        const bool sizeOk = !ec && size >= kMinPackBytes && size <= chosen.maxBytes && (chosen.size == 0 || size == chosen.size);
        if (!sizeOk || !sha256FileHex(part, hex) || hex != chosen.sha256) {
            std::filesystem::remove(part, ec);
            finish(SetupStage::Failed, "The downloaded file is not the expected one");
            return;
        }
        if (cancel.load()) {
            std::filesystem::remove(part, ec);
            finish(SetupStage::Cancelled, "The download was cancelled");
            return;
        }
        set(SetupStage::Unpacking, "Unpacking the Link bridge");
        archive::Options options;
        options.maxTotalBytes = 64ull * 1024ull * 1024ull;
        options.maxEntryBytes = 32ull * 1024ull * 1024ull;
        options.maxEntries = 64;
        options.map = [&chosen](const std::string& name, bool) { return archiveMap(chosen, name); };
        options.progress = [this](unsigned long long, unsigned long long) { return !cancel.load(); };
        const archive::Result extracted = archive::extractZip(part, staging, options);
        std::filesystem::remove(part, ec);
        if (extracted.cancelled || cancel.load()) {
            std::filesystem::remove_all(staging, ec);
            finish(SetupStage::Cancelled, "The download was cancelled");
            return;
        }
        if (!extracted.ok) {
            std::filesystem::remove_all(staging, ec);
            finish(SetupStage::Failed, "The download cannot be unpacked", extracted.error);
            return;
        }
        const std::filesystem::path program = staging / programName(chosen.platform);
        if (!std::filesystem::is_regular_file(program, ec) || !std::filesystem::is_regular_file(staging / "LICENSE", ec)) {
            std::filesystem::remove_all(staging, ec);
            finish(SetupStage::Failed, "The download does not contain the Link bridge and its license");
            return;
        }
#ifndef _WIN32
        std::filesystem::permissions(program, std::filesystem::perms::owner_all | std::filesystem::perms::group_read | std::filesystem::perms::group_exec | std::filesystem::perms::others_read | std::filesystem::perms::others_exec, ec);
#endif
        {
            std::ofstream out(staging / kVersionFile, std::ios::binary | std::ios::trunc);
            out << chosen.version << "\n";
            if (!out) {
                std::filesystem::remove_all(staging, ec);
                finish(SetupStage::Failed, "The Link bridge cannot be saved");
                return;
            }
        }
        std::filesystem::remove_all(previous, ec);
        bool hadFolder = std::filesystem::exists(folder, ec);
        if (hadFolder) {
            std::filesystem::rename(folder, previous, ec);
            if (ec) {
                std::filesystem::remove_all(staging, ec);
                finish(SetupStage::Failed, "The Link bridge is in use and cannot be replaced. Stop it and try again.");
                return;
            }
        }
        std::filesystem::rename(staging, folder, ec);
        if (ec) {
            if (hadFolder) {
                std::error_code restore;
                std::filesystem::rename(previous, folder, restore);
            }
            std::filesystem::remove_all(staging, ec);
            finish(SetupStage::Failed, "The Link bridge cannot be saved");
            return;
        }
        std::filesystem::remove_all(previous, ec);
        logLine("link bridge: downloaded, verified and unpacked " + chosen.assetName + " (" + kLicenseId + ")");
        finish(SetupStage::Done, "The Link bridge is ready");
    }
};

Setup::Setup(std::filesystem::path folder, Fetcher fetcher, Package package)
    : impl_(std::make_shared<Impl>()) {
    impl_->fetcher = fetcher ? std::move(fetcher) : Fetcher([](const std::string& url, const std::string& destination, unsigned long long maxBytes, const platform::DownloadProgressFn& progress, platform::DownloadResult& result) {
        return platform::httpDownload(url, destination, maxBytes, progress, result);
    });
    impl_->packageGiven = !package.url.empty();
    impl_->package = std::move(package);
    impl_->folder = std::move(folder);
}

Setup::~Setup() {
    impl_->cancel = true;
    thread_.stop(kStopWaitSeconds);
}

bool Setup::start() {
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->active) {
            return false;
        }
        impl_->active = true;
        impl_->cancel = false;
        impl_->state = SetupState();
    }
    thread_.stop(kStopWaitSeconds);
    thread_.start([keep = impl_]() { keep->run(); });
    return true;
}

void Setup::cancel() {
    impl_->cancel = true;
}

bool Setup::running() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->active;
}

SetupState Setup::state() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->state;
}

bool Setup::waitUntilFinished(int milliseconds) const {
    std::unique_lock<std::mutex> lock(impl_->mutex);
    return impl_->finished.wait_for(lock, std::chrono::milliseconds(milliseconds), [this] { return !impl_->active; });
}

}
