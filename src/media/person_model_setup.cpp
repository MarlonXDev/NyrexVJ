#include "media/person_model_setup.hpp"

#include "core/log.hpp"
#include "core/person_model.hpp"
#include "core/sha256.hpp"
#include "scene3d/scene_pack.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>

namespace nvj {

namespace {

constexpr double kStopWaitSeconds = 5.0;
constexpr unsigned long long kSlackBytes = 1024ull * 1024ull;

}

struct PersonModelSetup::Impl {
    mutable std::mutex mutex;
    mutable std::condition_variable finished;
    ModelSetupState state;
    std::atomic<bool> cancel{false};
    bool active = false;
    ModelFetcher fetcher;
    std::filesystem::path target;

    void set(ModelSetupStage stage, const std::string& message, const std::string& detail = std::string()) {
        std::lock_guard<std::mutex> lock(mutex);
        state.stage = stage;
        state.message = message;
        state.detail = detail;
    }

    void finish(ModelSetupStage stage, const std::string& message, const std::string& detail = std::string()) {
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
        const person::ModelInfo& info = person::modelInfo();
        std::error_code ec;
        std::filesystem::create_directories(target.parent_path(), ec);
        const std::filesystem::path part = std::filesystem::path(target).concat(".part");
        std::filesystem::remove(part, ec);
        set(ModelSetupStage::Downloading, "Downloading the model");
        platform::DownloadResult result;
        const bool downloaded = fetcher(info.downloadUrl, pathToUtf8(part), info.sizeBytes + kSlackBytes, [this, &info](unsigned long long received, unsigned long long total) {
            {
                std::lock_guard<std::mutex> lock(mutex);
                state.received = received;
                state.total = total > 0 ? total : info.sizeBytes;
            }
            return !cancel.load();
        }, result);
        if (!downloaded) {
            std::filesystem::remove(part, ec);
            if (result.cancelled || cancel.load()) {
                finish(ModelSetupStage::Cancelled, "The download was cancelled");
            } else {
                finish(ModelSetupStage::Failed, "The download failed", result.error);
            }
            return;
        }
        set(ModelSetupStage::Verifying, "Checking the download");
        const auto size = std::filesystem::file_size(part, ec);
        std::string hex;
        if (ec || size != info.sizeBytes || !sha256FileHex(part, hex) || hex != info.sha256) {
            std::filesystem::remove(part, ec);
            finish(ModelSetupStage::Failed, "The downloaded file is not the expected one");
            return;
        }
        std::filesystem::rename(part, target, ec);
        if (ec) {
            std::filesystem::remove(part, ec);
            finish(ModelSetupStage::Failed, "The model cannot be saved");
            return;
        }
        logLine("person model: downloaded and verified " + info.fileName);
        finish(ModelSetupStage::Done, "The model is ready");
    }
};

PersonModelSetup::PersonModelSetup(ModelFetcher fetcher, std::filesystem::path target)
    : impl_(std::make_shared<Impl>()) {
    impl_->fetcher = fetcher ? std::move(fetcher) : ModelFetcher([](const std::string& url, const std::string& destination, unsigned long long maxBytes, const platform::DownloadProgressFn& progress, platform::DownloadResult& result) {
        return platform::httpDownload(url, destination, maxBytes, progress, result);
    });
    impl_->target = target.empty() ? person::modelFile() : std::move(target);
}

PersonModelSetup::~PersonModelSetup() {
    impl_->cancel = true;
    thread_.stop(kStopWaitSeconds);
}

bool PersonModelSetup::start() {
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->active) {
            return false;
        }
        impl_->active = true;
        impl_->cancel = false;
        impl_->state = ModelSetupState();
    }
    thread_.stop(kStopWaitSeconds);
    thread_.start([keep = impl_]() { keep->run(); });
    return true;
}

void PersonModelSetup::cancel() {
    impl_->cancel = true;
}

bool PersonModelSetup::running() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->active;
}

ModelSetupState PersonModelSetup::state() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->state;
}

bool PersonModelSetup::waitUntilFinished(int milliseconds) const {
    std::unique_lock<std::mutex> lock(impl_->mutex);
    return impl_->finished.wait_for(lock, std::chrono::milliseconds(milliseconds), [this] { return !impl_->active; });
}

}
