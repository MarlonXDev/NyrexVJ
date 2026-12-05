#include "control/tunnel_setup.hpp"

#include "core/log.hpp"
#include "core/sha256.hpp"
#include "scene3d/scene_pack.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>

namespace nvj::tunnel {

namespace {

constexpr double kStopWaitSeconds = 5.0;
constexpr unsigned long long kMinPackBytes = 1024ull * 1024ull;

}

struct Setup::Impl {
    mutable std::mutex mutex;
    mutable std::condition_variable finished;
    SetupState state;
    std::atomic<bool> cancel{false};
    bool active = false;
    Fetcher fetcher;
    Package package;
    std::filesystem::path target;
    bool packageGiven = false;
    bool targetGiven = false;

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
        std::filesystem::path file = target;
        if (!packageGiven) {
            std::string reason;
            if (!choosePackage(platformKey(), chosen, reason)) {
                finish(SetupStage::Failed, "There is no ready made file for this system", reason);
                return;
            }
        }
        if (!targetGiven) {
            file = installFile(chosen.platform);
        }
        if (!trustedUrl(chosen.url)) {
            finish(SetupStage::Failed, "The address of the file is not trusted");
            return;
        }
        std::error_code ec;
        std::filesystem::create_directories(file.parent_path(), ec);
        const std::filesystem::path part = std::filesystem::path(file).concat(".part");
        std::filesystem::remove(part, ec);
        set(SetupStage::Downloading, "Downloading cloudflared");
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
        if (ec || size < kMinPackBytes || size > chosen.maxBytes || !sha256FileHex(part, hex) || hex != chosen.sha256) {
            std::filesystem::remove(part, ec);
            finish(SetupStage::Failed, "The downloaded file is not the expected one");
            return;
        }
#ifndef _WIN32
        std::filesystem::permissions(part, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write | std::filesystem::perms::owner_exec | std::filesystem::perms::group_read | std::filesystem::perms::group_exec | std::filesystem::perms::others_read | std::filesystem::perms::others_exec, ec);
#endif
        std::filesystem::remove(file, ec);
        std::filesystem::rename(part, file, ec);
        if (ec) {
            std::filesystem::remove(part, ec);
            finish(SetupStage::Failed, "The file cannot be saved");
            return;
        }
        logLine("tunnel: downloaded and verified " + chosen.assetName + " " + chosen.version);
        finish(SetupStage::Done, "cloudflared is ready");
    }
};

Setup::Setup(Fetcher fetcher, Package package, std::filesystem::path target)
    : impl_(std::make_shared<Impl>()) {
    impl_->fetcher = fetcher ? std::move(fetcher) : Fetcher([](const std::string& url, const std::string& destination, unsigned long long maxBytes, const platform::DownloadProgressFn& progress, platform::DownloadResult& result) {
        return platform::httpDownload(url, destination, maxBytes, progress, result);
    });
    impl_->packageGiven = !package.url.empty();
    impl_->package = std::move(package);
    impl_->targetGiven = !target.empty();
    impl_->target = std::move(target);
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
