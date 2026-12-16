#include "control/link_bridge_setup.hpp"

#include "core/archive.hpp"
#include "core/ed25519.hpp"
#include "core/log.hpp"
#include "core/sha256.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <mutex>
#include <sstream>

#include <nlohmann/json.hpp>

namespace nvj::linkbridge {

namespace {

constexpr double kStopWaitSeconds = 5.0;
constexpr const char* kWindowsHash = "c3e8bacceeba4520e370b06ea55aa30630dc0dd8fd5ee92c5fc675522571bf62";
constexpr const char* kLinuxHash = "e2ad7096e6496e2002b6311e26824ca1472d5d0a53c06fa3fdfd0de81206b0c1";
constexpr const char* kMacHash = "87ae77ae84fae4c7f140b193208318bba121a0095f1fd3f50e09229671d7567d";
constexpr unsigned long long kWindowsSize = 226507ull;
constexpr unsigned long long kLinuxSize = 191051ull;
constexpr unsigned long long kMacSize = 370372ull;
constexpr const char* kTokenEnv = "NYREXVJ_LINK_BRIDGE_TOKEN";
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
#elif defined(__APPLE__) && (defined(__aarch64__) || defined(__x86_64__))
    return "macos-universal";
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
    } else if (platform == "macos-universal") {
        package.sha256 = kMacHash;
        package.size = kMacSize;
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
    return consentKey(kBridgeVersion);
}

std::string consentKey(const std::string& version) {
    return std::string(kLicenseId) + " " + version;
}

bool consentGiven(const std::string& stored, const std::string& version) {
    const std::string wanted = consentKey(version);
    std::stringstream list(stored);
    std::string item;
    while (std::getline(list, item, ';')) {
        if (item == wanted) {
            return true;
        }
    }
    return false;
}

std::string addConsent(const std::string& stored, const std::string& version) {
    if (consentGiven(stored, version)) {
        return stored;
    }
    std::vector<std::string> items;
    std::stringstream list(stored);
    std::string item;
    while (std::getline(list, item, ';')) {
        if (!item.empty()) {
            items.push_back(item);
        }
    }
    items.push_back(consentKey(version));
    while (items.size() > 4) {
        items.erase(items.begin());
    }
    std::string out;
    for (const std::string& entry : items) {
        out += (out.empty() ? "" : ";") + entry;
    }
    return out;
}

int compareVersions(const std::string& a, const std::string& b) {
    std::stringstream left(a);
    std::stringstream right(b);
    for (int i = 0; i < 4; ++i) {
        std::string x;
        std::string y;
        std::getline(left, x, '.');
        std::getline(right, y, '.');
        const long long vx = x.empty() ? 0 : std::atoll(x.c_str());
        const long long vy = y.empty() ? 0 : std::atoll(y.c_str());
        if (vx != vy) {
            return vx < vy ? -1 : 1;
        }
    }
    return 0;
}

bool parseReleaseIndex(const std::string& text, ReleaseIndex& out, std::string& error) {
    out = ReleaseIndex();
    error.clear();
    if (text.empty() || text.size() > kMaxIndexBytes) {
        error = "The release index has a wrong size";
        return false;
    }
    nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
    if (!doc.is_object() || doc.value("format", std::string()) != "nyrexvj-link-bridge-index" || doc.value("formatVersion", 0) != 1) {
        error = "The release index cannot be read";
        return false;
    }
    out.version = doc.value("version", std::string());
    out.protocol = doc.value("protocol", 0);
    out.revision = doc.value("revision", 0);
    out.minAdapterRevision = doc.value("minAdapterRevision", 0);
    out.license = doc.value("license", std::string());
    if (!plainVersion(out.version) || std::count(out.version.begin(), out.version.end(), '.') != 2) {
        error = "The release index has no valid version";
        return false;
    }
    const auto assets = doc.find("assets");
    if (assets == doc.end() || !assets->is_object()) {
        error = "The release index lists no files";
        return false;
    }
    for (auto it = assets->begin(); it != assets->end(); ++it) {
        if (!it.value().is_object()) {
            continue;
        }
        IndexAsset asset;
        asset.name = it.value().value("name", std::string());
        asset.sha256 = it.value().value("sha256", std::string());
        asset.size = it.value().value("size", 0ull);
        bool hexOk = asset.sha256.size() == 64;
        for (char c : asset.sha256) {
            hexOk = hexOk && ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
        }
        const std::string expected = "nyrexvj-link-bridge-" + out.version + "-" + it.key() + ".zip";
        if (!hexOk || asset.name != expected || asset.size < kMinPackBytes || asset.size > kMaxPackBytes) {
            continue;
        }
        out.assets.emplace_back(it.key(), asset);
    }
    return true;
}

bool checkReleaseIndex(const std::string& text, const std::string& signature, const std::string& keyHex, ReleaseIndex& out, std::string& error) {
    out = ReleaseIndex();
    if (signature.size() != 64 || !ed25519::verifyHex(signature, text, keyHex)) {
        error = "The release index has no valid signature";
        return false;
    }
    if (!parseReleaseIndex(text, out, error)) {
        return false;
    }
    if (out.license != kLicenseId) {
        error = "The license of this Link bridge version is not " + std::string(kLicenseId);
        return false;
    }
    if (out.protocol != kProtocolVersion) {
        error = "This Link bridge version speaks protocol " + std::to_string(out.protocol) + ", NyrexVJ speaks " + std::to_string(kProtocolVersion);
        return false;
    }
    if (out.minAdapterRevision > kAdapterRevision) {
        error = "This Link bridge version needs a newer NyrexVJ";
        return false;
    }
    return true;
}

bool packageFromIndex(const ReleaseIndex& index, const std::string& platform, Package& package, std::string& reason) {
    package = Package();
    for (const auto& entry : index.assets) {
        if (entry.first != platform) {
            continue;
        }
        package.version = index.version;
        package.platform = platform;
        package.folderName = "nyrexvj-link-bridge-" + index.version + "-" + platform;
        package.assetName = entry.second.name;
        package.url = std::string(kReleaseBase) + "v" + index.version + "/" + entry.second.name;
        package.sha256 = entry.second.sha256;
        package.size = entry.second.size;
        if (!trustedUrl(package.url)) {
            reason = "The address of the file is not trusted";
            return false;
        }
        return true;
    }
    reason = "This Link bridge version has no program for this system";
    return false;
}

bool prepareAccessToken() {
    unsigned char raw[32];
    if (!platform::secureRandomBytes(raw, sizeof(raw))) {
        return false;
    }
    static const char digits[] = "0123456789abcdef";
    std::string text;
    for (unsigned char c : raw) {
        text.push_back(digits[c >> 4]);
        text.push_back(digits[c & 15]);
    }
    const bool ok = platform::setEnvironmentVariable(kTokenEnv, text.c_str());
    std::fill(text.begin(), text.end(), '0');
    return ok;
}

bool accessTokenSet() {
    const char* value = std::getenv(kTokenEnv);
    return value != nullptr && std::strlen(value) == 64;
}

std::filesystem::path previousFolder(const std::filesystem::path& folder) {
    return folder.parent_path() / (folder.filename().string() + ".previous");
}

bool rollback(const std::filesystem::path& folder, std::string& version, std::string& error) {
    error.clear();
    version.clear();
    const std::filesystem::path previous = previousFolder(folder);
    std::string previousVersion;
    if (locate(previous, previousVersion).empty()) {
        error = "There is no earlier Link bridge to go back to";
        return false;
    }
    std::error_code ec;
    const std::filesystem::path failed = folder.parent_path() / (folder.filename().string() + ".failed");
    std::filesystem::remove_all(failed, ec);
    if (std::filesystem::exists(folder, ec)) {
        std::filesystem::rename(folder, failed, ec);
        if (ec) {
            error = "The Link bridge is in use and cannot be replaced";
            return false;
        }
    }
    std::filesystem::rename(previous, folder, ec);
    if (ec) {
        std::error_code restore;
        std::filesystem::rename(failed, folder, restore);
        error = "The earlier Link bridge cannot be restored";
        return false;
    }
    std::filesystem::remove_all(failed, ec);
    version = previousVersion;
    logLine("link bridge: went back to version " + previousVersion);
    return true;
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
        if (!hadFolder) {
            std::filesystem::remove_all(previous, ec);
        }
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

struct IndexCheck::Impl {
    mutable std::mutex mutex;
    IndexCheckState state;
    bool active = false;
    Fetcher fetcher;
    std::string keyHex;
    std::filesystem::path scratch;

    std::string fetchSmall(const std::string& url, const std::filesystem::path& path, std::string& error) {
        std::error_code ec;
        std::filesystem::remove(path, ec);
        platform::DownloadResult result;
        if (!fetcher(url, pathToUtf8(path), kMaxIndexBytes, [](unsigned long long, unsigned long long) { return true; }, result)) {
            error = result.error.empty() ? std::string("The download failed") : result.error;
            std::filesystem::remove(path, ec);
            return std::string();
        }
        std::ifstream in(path, std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        in.close();
        std::filesystem::remove(path, ec);
        if (text.size() > kMaxIndexBytes) {
            error = "The file is too large";
            return std::string();
        }
        return text;
    }

    void run() {
        IndexCheckState result;
        std::error_code ec;
        std::filesystem::create_directories(scratch, ec);
        std::string error;
        const std::string text = fetchSmall(kIndexUrl, scratch / "bridge-index.json.part", error);
        std::string signature;
        if (!text.empty()) {
            signature = fetchSmall(kIndexSignatureUrl, scratch / "bridge-index.json.sig.part", error);
        }
        if (text.empty()) {
            result.error = "The list of Link bridge versions cannot be loaded: " + error;
        } else if (signature.empty()) {
            result.error = "The newest Link bridge version is not signed: " + error;
        } else {
            result.ok = checkReleaseIndex(text, signature, keyHex, result.index, result.error);
        }
        result.done = true;
        std::lock_guard<std::mutex> lock(mutex);
        state = result;
        active = false;
    }
};

IndexCheck::IndexCheck(Fetcher fetcher, std::string keyHex, std::filesystem::path scratch) : impl_(std::make_shared<Impl>()) {
    impl_->fetcher = fetcher ? std::move(fetcher) : Fetcher([](const std::string& url, const std::string& destination, unsigned long long maxBytes, const platform::DownloadProgressFn& progress, platform::DownloadResult& result) {
        return platform::httpDownload(url, destination, maxBytes, progress, result);
    });
    impl_->keyHex = std::move(keyHex);
    impl_->scratch = scratch.empty() ? std::filesystem::temp_directory_path() / "nyrexvj-link-bridge-index" : std::move(scratch);
}

IndexCheck::~IndexCheck() {
    thread_.stop(kStopWaitSeconds);
}

void IndexCheck::start() {
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->active) {
            return;
        }
        impl_->active = true;
        impl_->state = IndexCheckState();
    }
    thread_.stop(kStopWaitSeconds);
    thread_.start([keep = impl_]() { keep->run(); });
}

bool IndexCheck::running() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->active;
}

IndexCheckState IndexCheck::state() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->state;
}

bool Setup::waitUntilFinished(int milliseconds) const {
    std::unique_lock<std::mutex> lock(impl_->mutex);
    return impl_->finished.wait_for(lock, std::chrono::milliseconds(milliseconds), [this] { return !impl_->active; });
}

}
