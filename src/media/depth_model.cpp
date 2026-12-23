#include "media/depth_model.hpp"

#include "core/guarded.hpp"
#include "core/log.hpp"
#include "core/onnx_lite.hpp"
#include "core/sha256.hpp"
#include "platform/platform.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <fstream>
#include <iterator>
#include <limits>
#include <thread>

namespace nvj::depth {

namespace {

std::filesystem::path pathOf(const std::string& utf8) {
#if defined(_WIN32)
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
#else
    return std::filesystem::path(utf8);
#endif
}

std::string utf8Of(const std::filesystem::path& path) {
#if defined(_WIN32)
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
#else
    return path.string();
#endif
}

struct CheckCache {
    std::mutex mutex;
    bool valid = false;
    std::filesystem::path file;
    std::uintmax_t size = 0;
    std::filesystem::file_time_type time{};
    FileStatus status = FileStatus::Missing;
    std::string problem;
};

CheckCache& checkCache() {
    static CheckCache cache;
    return cache;
}

}

const ModelInfo& modelInfo() {
    static const ModelInfo info = [] {
        ModelInfo value;
        value.title = "MiDaS v2.1 small (relative depth from one picture)";
        value.licence = "MIT";
        value.licenceUrl = "https://github.com/isl-org/MiDaS/blob/master/LICENSE";
        value.projectUrl = "https://github.com/isl-org/MiDaS";
        value.downloadUrl = "https://github.com/isl-org/MiDaS/releases/download/v2_1/model-small.onnx";
        value.sha256 = "2d8c6cb8f415229daf1eb041024208e2608c9f98e17c81cc7c6ecb449c56fd58";
        value.fileName = "midas_v21_small.onnx";
        value.sizeBytes = 66764249ull;
        return value;
    }();
    return info;
}

std::filesystem::path modelFolder() {
    return pathOf(userDataDir()) / "models" / "depth";
}

std::filesystem::path modelFile() {
    return modelFolder() / modelInfo().fileName;
}

FileStatus checkModelFile(const std::filesystem::path& file, std::string& problem) {
    problem.clear();
    std::error_code ec;
    if (!std::filesystem::exists(file, ec)) {
        return FileStatus::Missing;
    }
    const auto size = std::filesystem::file_size(file, ec);
    const auto time = std::filesystem::last_write_time(file, ec);
    if (ec) {
        problem = "the model file cannot be read";
        return FileStatus::Damaged;
    }
    CheckCache& cache = checkCache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    if (cache.valid && cache.file == file && cache.size == size && cache.time == time) {
        problem = cache.problem;
        return cache.status;
    }
    FileStatus status = FileStatus::Ready;
    std::string note;
    if (size != modelInfo().sizeBytes) {
        status = FileStatus::Damaged;
        note = "the model file has an unexpected size";
    } else {
        std::string hex;
        if (!sha256FileHex(file, hex)) {
            status = FileStatus::Damaged;
            note = "the model file cannot be read";
        } else if (hex != modelInfo().sha256) {
            status = FileStatus::Damaged;
            note = "the model file does not have the expected checksum";
        }
    }
    cache.valid = true;
    cache.file = file;
    cache.size = size;
    cache.time = time;
    cache.status = status;
    cache.problem = note;
    problem = note;
    return status;
}

void normalizeDepth(std::vector<float>& values) {
    float low = std::numeric_limits<float>::max();
    float high = std::numeric_limits<float>::lowest();
    for (float v : values) {
        if (std::isfinite(v)) {
            low = std::min(low, v);
            high = std::max(high, v);
        }
    }
    const float span = high - low;
    for (float& v : values) {
        if (!std::isfinite(v) || !(span > 1e-6f)) {
            v = 0.0f;
        } else {
            v = std::clamp((v - low) / span, 0.0f, 1.0f);
        }
    }
}

void rgbaToPlanar(const std::uint8_t* rgba, int width, int height, std::vector<float>& planar) {
    const std::size_t plane = static_cast<std::size_t>(std::max(width, 0)) * static_cast<std::size_t>(std::max(height, 0));
    planar.assign(plane * 3, 0.0f);
    if (rgba == nullptr) {
        return;
    }
    for (int y = 0; y < height; ++y) {
        const int sourceRow = height - 1 - y;
        for (int x = 0; x < width; ++x) {
            const std::uint8_t* p = rgba + (static_cast<std::size_t>(sourceRow) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 4;
            const std::size_t at = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
            planar[at] = static_cast<float>(p[0]) / 255.0f;
            planar[plane + at] = static_cast<float>(p[1]) / 255.0f;
            planar[plane * 2 + at] = static_cast<float>(p[2]) / 255.0f;
        }
    }
}

constexpr double kIdleUnloadSeconds = 60.0;

struct Estimator::Impl {
    mutable std::mutex mutex;
    std::condition_variable wake;
    std::thread worker;
    bool stopping = false;
    bool hasJob = false;
    bool wanted = false;
    std::vector<std::uint8_t> job;
    std::vector<float> result;
    std::uint64_t sequence = 0;
    double lastSubmit = -1e9;
    Status status;
    std::unique_ptr<onnx::Model> model;
    std::atomic<bool> loadTried{false};

    std::mutex downloadMutex;
    DownloadState download;
    std::atomic<bool> downloadCancel{false};
    std::thread downloader;

    ~Impl() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
        }
        wake.notify_all();
        if (worker.joinable()) {
            worker.join();
        }
        downloadCancel.store(true);
        if (downloader.joinable()) {
            downloader.join();
        }
    }

    bool ensureModel() {
        if (model) {
            return true;
        }
        if (loadTried) {
            return false;
        }
        loadTried = true;
        std::string problem;
        if (checkModelFile(modelFile(), problem) != FileStatus::Ready) {
            std::lock_guard<std::mutex> lock(mutex);
            status.error = problem.empty() ? "the depth model is not downloaded yet" : problem;
            return false;
        }
        std::ifstream file(modelFile(), std::ios::binary);
        std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        onnx::Limits limits;
        limits.maxFileBytes = kModelFileLimit;
        limits.maxLiveBytes = 256u * 1024u * 1024u;
        std::string error;
        model = onnx::Model::load(bytes.data(), bytes.size(), limits, error);
        std::lock_guard<std::mutex> lock(mutex);
        if (!model) {
            status.error = "the depth model could not be read: " + error;
            logLine("depth model: " + status.error);
            return false;
        }
        status.loaded = true;
        status.error.clear();
        return true;
    }

    void unloadModel() {
        if (!model) {
            return;
        }
        model.reset();
        std::lock_guard<std::mutex> lock(mutex);
        status.loaded = false;
        std::vector<float>().swap(result);
        std::vector<std::uint8_t>().swap(job);
        loadTried = false;
        logLine("depth model: unloaded because it is not used");
    }

    void loop() {
        platform::setCurrentThreadBackground(true);
        std::vector<std::uint8_t> picture;
        for (;;) {
            bool idle = false;
            {
                std::unique_lock<std::mutex> lock(mutex);
                const auto ready = [this] { return stopping || hasJob || (!wanted && status.loaded); };
                if (status.loaded) {
                    idle = !wake.wait_for(lock, std::chrono::duration<double>(kIdleUnloadSeconds), ready);
                } else {
                    wake.wait(lock, ready);
                }
                if (stopping) {
                    return;
                }
                if (!wanted) {
                    hasJob = false;
                    idle = true;
                }
                if (!idle) {
                    picture.swap(job);
                    hasJob = false;
                    status.busy = true;
                }
            }
            if (idle) {
                unloadModel();
                std::vector<std::uint8_t>().swap(picture);
                continue;
            }
            if (!ensureModel()) {
                std::lock_guard<std::mutex> lock(mutex);
                status.busy = false;
                continue;
            }
            onnx::Tensor tensor;
            tensor.shape = {1, 3, kInputSize, kInputSize};
            rgbaToPlanar(picture.data(), kInputSize, kInputSize, tensor.data);
            onnx::Tensor output;
            onnx::RunStats stats;
            std::string error;
            bool ok = false;
            try {
                ok = model->run(tensor, 0, output, stats, error);
            } catch (const std::exception& problem) {
                error = problem.what();
            }
            std::lock_guard<std::mutex> lock(mutex);
            status.busy = false;
            if (!ok || output.data.size() != static_cast<std::size_t>(kInputSize) * static_cast<std::size_t>(kInputSize)) {
                status.error = ok ? "the depth model gave a result of an unexpected size" : "the depth model failed: " + error;
                continue;
            }
            normalizeDepth(output.data);
            result = std::move(output.data);
            ++sequence;
            ++status.runs;
            status.lastMilliseconds = stats.milliseconds;
            status.error.clear();
        }
    }
};

Estimator::Estimator() : impl_(std::make_shared<Impl>()) {}

Estimator::~Estimator() = default;

Estimator& Estimator::instance() {
    static Estimator estimator;
    return estimator;
}

void Estimator::setEnabled(bool enabled, int rate) {
    rate_.store(std::clamp(rate, kMinRate, kMaxRate), std::memory_order_relaxed);
    enabled_.store(enabled, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->status.enabled = enabled;
        impl_->wanted = enabled;
        if (enabled && !impl_->worker.joinable()) {
            impl_->worker = std::thread(guarded("Depth model", [impl = impl_.get()] { impl->loop(); }));
        }
        if (enabled) {
            impl_->loadTried = false;
        }
    }
    impl_->wake.notify_one();
}

bool Estimator::wantsPicture(double now) const {
    if (!enabled()) {
        return false;
    }
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->hasJob || impl_->status.busy) {
        return false;
    }
    return now - impl_->lastSubmit >= 1.0 / static_cast<double>(std::max(rate(), 1));
}

bool Estimator::submit(const std::uint8_t* rgba, int width, int height, double now) {
    if (!enabled() || width != kInputSize || height != kInputSize || rgba == nullptr) {
        return false;
    }
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->hasJob || impl_->status.busy) {
            return false;
        }
        impl_->job.assign(rgba, rgba + static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);
        impl_->hasJob = true;
        impl_->lastSubmit = now;
    }
    impl_->wake.notify_one();
    return true;
}

bool Estimator::latest(std::vector<float>& out, std::uint64_t& sequence) const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->sequence == 0 || impl_->sequence == sequence) {
        return false;
    }
    out = impl_->result;
    sequence = impl_->sequence;
    return true;
}

Status Estimator::status() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->status;
}

bool Estimator::startDownload() {
    Impl& s = *impl_;
    {
        std::lock_guard<std::mutex> lock(s.downloadMutex);
        if (s.download.stage == DownloadStage::Downloading || s.download.stage == DownloadStage::Verifying) {
            return false;
        }
        s.download = DownloadState{};
        s.download.stage = DownloadStage::Downloading;
        s.download.message = "Downloading the model";
    }
    if (s.downloader.joinable()) {
        s.downloader.join();
    }
    s.downloadCancel.store(false);
    s.downloader = std::thread(guarded("Depth model", [impl = impl_.get()] {
        const ModelInfo& info = modelInfo();
        const auto finish = [impl](DownloadStage stage, const std::string& message, const std::string& detail) {
            std::lock_guard<std::mutex> lock(impl->downloadMutex);
            impl->download.stage = stage;
            impl->download.message = message;
            impl->download.detail = detail;
        };
        std::error_code ec;
        std::filesystem::create_directories(modelFolder(), ec);
        const std::filesystem::path target = modelFile();
        const std::filesystem::path part = std::filesystem::path(target).concat(".part");
        std::filesystem::remove(part, ec);
        platform::DownloadResult result;
        const bool downloaded = platform::httpDownload(info.downloadUrl, utf8Of(part), info.sizeBytes + 1024u * 1024u, [impl, &info](unsigned long long received, unsigned long long total) {
            {
                std::lock_guard<std::mutex> lock(impl->downloadMutex);
                impl->download.received = received;
                impl->download.total = total > 0 ? total : info.sizeBytes;
            }
            return !impl->downloadCancel.load();
        }, result);
        if (!downloaded) {
            std::filesystem::remove(part, ec);
            if (result.cancelled || impl->downloadCancel.load()) {
                finish(DownloadStage::Cancelled, "The download was cancelled", std::string());
            } else {
                finish(DownloadStage::Failed, "The download failed", result.error);
            }
            return;
        }
        {
            std::lock_guard<std::mutex> lock(impl->downloadMutex);
            impl->download.stage = DownloadStage::Verifying;
            impl->download.message = "Checking the download";
        }
        const auto size = std::filesystem::file_size(part, ec);
        std::string hex;
        if (ec || size != info.sizeBytes || !sha256FileHex(part, hex) || hex != info.sha256) {
            std::filesystem::remove(part, ec);
            finish(DownloadStage::Failed, "The downloaded file is not the expected one", std::string());
            return;
        }
        std::filesystem::rename(part, target, ec);
        if (ec) {
            std::filesystem::remove(part, ec);
            finish(DownloadStage::Failed, "The model cannot be saved", std::string());
            return;
        }
        {
            std::lock_guard<std::mutex> lock(impl->mutex);
            impl->loadTried = false;
        }
        logLine("depth model: downloaded and verified " + info.fileName);
        finish(DownloadStage::Done, "The model is ready", std::string());
    }));
    return true;
}

void Estimator::cancelDownload() {
    impl_->downloadCancel.store(true);
}

DownloadState Estimator::downloadState() const {
    std::lock_guard<std::mutex> lock(impl_->downloadMutex);
    return impl_->download;
}

}
