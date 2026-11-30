#include "core/person_model.hpp"

#include "core/log.hpp"
#include "core/onnx_lite.hpp"
#include "core/sha256.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <fstream>
#include <mutex>
#include <thread>

namespace nvj::person {

namespace {

std::atomic<unsigned long long> g_fileChecks{0};
std::atomic<unsigned long long> g_loads{0};
std::atomic<unsigned long long> g_runs{0};
std::atomic<unsigned long long> g_held{0};

struct FileOverride {
    std::mutex mutex;
    std::filesystem::path file;
    bool verify = true;
    bool active = false;
};

FileOverride& fileOverride() {
    static FileOverride value;
    return value;
}

std::atomic<double> g_delayMilliseconds{0.0};

constexpr float kMean[3] = {0.485f, 0.456f, 0.406f};
constexpr float kDeviation[3] = {0.229f, 0.224f, 0.225f};

float smoothStep(float low, float high, float x) {
    const float t = std::clamp((x - low) / (high - low), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

bool readFile(const std::filesystem::path& file, std::vector<unsigned char>& bytes, std::size_t limit, std::string& problem) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    if (ec) {
        problem = "the model file cannot be read";
        return false;
    }
    if (size == 0 || size > limit) {
        problem = "the model file has an unexpected size";
        return false;
    }
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        problem = "the model file cannot be read";
        return false;
    }
    bytes.resize(static_cast<std::size_t>(size));
    stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (static_cast<std::size_t>(stream.gcount()) != bytes.size()) {
        problem = "the model file cannot be read";
        return false;
    }
    return true;
}

struct CheckCache {
    std::mutex mutex;
    std::filesystem::path file;
    unsigned long long size = 0;
    std::filesystem::file_time_type time;
    ModelStatus status = ModelStatus::Missing;
    std::string problem;
    bool valid = false;
};

CheckCache& checkCache() {
    static CheckCache cache;
    return cache;
}

Provenance modelProvenance() {
    Provenance info;
    info.id = modelInfo().id;
    info.title = modelInfo().title;
    info.licence = modelInfo().licence;
    info.origin = "downloaded once after the person agreed, from " + modelInfo().downloadUrl + ", checked with SHA-256";
    info.needsModel = true;
    info.usesNetwork = false;
    info.deterministic = true;
    return info;
}

class ModelBackend final : public Backend {
public:
    ModelBackend(std::unique_ptr<Backend> fallback, std::filesystem::path file, bool verifyChecksum)
        : fallback_(std::move(fallback)), file_(std::move(file)), verify_(verifyChecksum) {
    }

    ~ModelBackend() override {
        release();
    }

    Provenance provenance() const override {
        return usingFallback() && fallback_ ? fallback_->provenance() : modelProvenance();
    }

    bool segment(const Picture& picture, const Params& params, std::vector<std::uint8_t>& score, std::string& problem) override {
        if (!picture.valid() || static_cast<long long>(picture.width) * picture.height > kMaxPicturePixels) {
            problem = "the analysis picture is empty or too large";
            return false;
        }
        if (!attempted_) {
            load();
        }
        if (usingFallback()) {
            return fallback_->segment(picture, params, score, problem);
        }
        if (!model_) {
            problem = notice_.empty() ? "the model is not available" : notice_;
            return false;
        }
        std::string error;
        if (run(picture, params, score, error)) {
            failures_ = 0;
            return true;
        }
        ++failures_;
        if (failures_ >= kModelFailuresBeforeFallback) {
            switchToFallback("the model failed several times in a row, using the background difference");
            if (usingFallback()) {
                return fallback_->segment(picture, params, score, problem);
            }
        }
        problem = error;
        return false;
    }

    void learn() override {
        if (usingFallback()) {
            fallback_->learn();
        }
    }

    void reset() override {
        failures_ = 0;
        if (fallback_) {
            fallback_->reset();
        }
    }

    bool learning() const override {
        return usingFallback() && fallback_->learning();
    }

    bool sceneChanged() const override {
        return usingFallback() && fallback_->sceneChanged();
    }

    std::string method() const override {
        return usingFallback() ? "difference-fallback" : "model";
    }

    std::string notice() const override {
        return notice_;
    }

    bool demote(const std::string& reason) override {
        if (usingFallback()) {
            return false;
        }
        switchToFallback(reason);
        return true;
    }

private:
    bool usingFallback() const {
        return fallbackActive_ && fallback_ != nullptr;
    }

    void release() {
        if (held_ > 0) {
            g_held.fetch_sub(held_);
            held_ = 0;
        }
        model_.reset();
    }

    void switchToFallback(const std::string& reason) {
        release();
        fallbackActive_ = true;
        notice_ = reason;
        logLine("person model: " + reason);
    }

    void load() {
        attempted_ = true;
        std::filesystem::path file = file_;
        bool verify = verify_;
        if (file.empty()) {
            FileOverride& active = fileOverride();
            std::lock_guard<std::mutex> lock(active.mutex);
            if (active.active) {
                file = active.file;
                verify = active.verify;
            } else {
                file = modelFile();
            }
        }
        std::vector<unsigned char> bytes;
        std::string problem;
        onnx::Limits limits;
        limits.maxFileBytes = 64u * 1024u * 1024u;
        limits.maxLiveBytes = kModelMemoryLimit;
        ++g_fileChecks;
        std::error_code ec;
        if (!std::filesystem::exists(file, ec)) {
            switchToFallback("the model file is missing, using the background difference");
            return;
        }
        if (!readFile(file, bytes, limits.maxFileBytes, problem)) {
            switchToFallback("the model file cannot be read, using the background difference");
            return;
        }
        if (verify && (bytes.size() != modelInfo().sizeBytes || sha256Hex(bytes) != modelInfo().sha256)) {
            switchToFallback("the model file is damaged or not the expected one, using the background difference");
            return;
        }
        std::string error;
        model_ = onnx::Model::load(bytes.data(), bytes.size(), limits, error);
        if (!model_) {
            switchToFallback("the model could not be started, using the background difference");
            logLine("person model: " + error);
            return;
        }
        ++g_loads;
        held_ = model_->parameterBytes();
        g_held.fetch_add(held_);
    }

    bool run(const Picture& picture, const Params& params, std::vector<std::uint8_t>& score, std::string& problem) {
        const std::size_t count = static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height);
        std::uint8_t peak = 1;
        for (std::uint8_t value : picture.rgb) {
            peak = std::max(peak, value);
        }
        input_.shape = {1, 3, picture.height, picture.width};
        input_.data.resize(count * 3u);
        const float scale = 1.0f / static_cast<float>(peak);
        for (int channel = 0; channel < 3; ++channel) {
            float* plane = input_.data.data() + static_cast<std::size_t>(channel) * count;
            const float mean = kMean[channel];
            const float inverse = 1.0f / kDeviation[channel];
            for (std::size_t i = 0; i < count; ++i) {
                plane[i] = (static_cast<float>(picture.rgb[i * 3u + static_cast<std::size_t>(channel)]) * scale - mean) * inverse;
            }
        }
        onnx::RunStats stats;
        std::string error;
        ++g_runs;
        const double delay = g_delayMilliseconds.load();
        if (delay > 0.0) {
            std::this_thread::sleep_for(std::chrono::duration<double, std::milli>(delay));
        }
        if (!model_->run(input_, 0, output_, stats, error)) {
            problem = "the model failed: " + error;
            return false;
        }
        if (output_.data.size() != count || output_.shape.size() != 4 || output_.shape[2] != picture.height || output_.shape[3] != picture.width) {
            problem = "the model returned a picture of an unexpected size";
            return false;
        }
        const std::size_t working = stats.peakBytes;
        if (working > workingBytes_) {
            g_held.fetch_add(working - workingBytes_);
            held_ += working - workingBytes_;
            workingBytes_ = working;
        }
        const float cut = 0.75f - 0.5f * std::clamp(params.sensitivity, 0.0f, 1.0f);
        score.resize(count);
        for (std::size_t i = 0; i < count; ++i) {
            const float p = output_.data[i];
            const float value = std::isfinite(p) ? smoothStep(cut - 0.2f, cut + 0.2f, p) : 0.0f;
            score[i] = static_cast<std::uint8_t>(std::clamp(value * 255.0f + 0.5f, 0.0f, 255.0f));
        }
        return true;
    }

    std::unique_ptr<Backend> fallback_;
    std::filesystem::path file_;
    bool verify_ = true;
    bool attempted_ = false;
    bool fallbackActive_ = false;
    int failures_ = 0;
    std::string notice_;
    std::unique_ptr<onnx::Model> model_;
    onnx::Tensor input_;
    onnx::Tensor output_;
    unsigned long long held_ = 0;
    std::size_t workingBytes_ = 0;
};

}

const ModelInfo& modelInfo() {
    static const ModelInfo info = [] {
        ModelInfo value;
        value.id = "u2netp";
        value.title = "U2-Net-P (salient object segmentation)";
        value.licence = "Apache-2.0";
        value.licenceUrl = "https://github.com/xuebinqin/U-2-Net/blob/master/LICENSE";
        value.projectUrl = "https://github.com/xuebinqin/U-2-Net";
        value.downloadUrl = "https://github.com/danielgatis/rembg/releases/download/v0.0.0/u2netp.onnx";
        value.sha256 = "309c8469258dda742793dce0ebea8e6dd393174f89934733ecc8b14c76f4ddd8";
        value.fileName = "u2netp.onnx";
        value.sizeBytes = 4574861ull;
        return value;
    }();
    return info;
}

std::filesystem::path modelFolder() {
    return std::filesystem::path(userDataDir()) / "models" / "person";
}

std::filesystem::path modelFile() {
    return modelFolder() / modelInfo().fileName;
}

ModelStatus checkModelFile(const std::filesystem::path& file, std::string& problem) {
    problem.clear();
    std::error_code ec;
    if (!std::filesystem::exists(file, ec)) {
        return ModelStatus::Missing;
    }
    const auto size = std::filesystem::file_size(file, ec);
    const auto time = std::filesystem::last_write_time(file, ec);
    if (ec) {
        problem = "the model file cannot be read";
        return ModelStatus::Damaged;
    }
    CheckCache& cache = checkCache();
    std::lock_guard<std::mutex> lock(cache.mutex);
    if (cache.valid && cache.file == file && cache.size == size && cache.time == time) {
        problem = cache.problem;
        return cache.status;
    }
    ++g_fileChecks;
    ModelStatus status = ModelStatus::Ready;
    std::string note;
    if (size != modelInfo().sizeBytes) {
        status = ModelStatus::Damaged;
        note = "the model file has an unexpected size";
    } else {
        std::string hex;
        if (!sha256FileHex(file, hex)) {
            status = ModelStatus::Damaged;
            note = "the model file cannot be read";
        } else if (hex != modelInfo().sha256) {
            status = ModelStatus::Damaged;
            note = "the model file is not the expected one";
        }
    }
    cache.file = file;
    cache.size = size;
    cache.time = time;
    cache.status = status;
    cache.problem = note;
    cache.valid = true;
    problem = note;
    return status;
}

ModelCounters modelCounters() {
    ModelCounters counters;
    counters.fileChecks = g_fileChecks.load();
    counters.loads = g_loads.load();
    counters.runs = g_runs.load();
    counters.heldBytes = g_held.load();
    return counters;
}

void resetModelCounters() {
    g_fileChecks = 0;
    g_loads = 0;
    g_runs = 0;
}

void setModelFileForTesting(const std::filesystem::path& file, bool verifyChecksum) {
    FileOverride& active = fileOverride();
    std::lock_guard<std::mutex> lock(active.mutex);
    active.file = file;
    active.verify = verifyChecksum;
    active.active = true;
}

void clearModelFileForTesting() {
    FileOverride& active = fileOverride();
    std::lock_guard<std::mutex> lock(active.mutex);
    active.active = false;
    active.file.clear();
    g_delayMilliseconds = 0.0;
}

void setModelDelayForTesting(double milliseconds) {
    g_delayMilliseconds = milliseconds;
}

std::unique_ptr<Backend> makeModelBackend(std::unique_ptr<Backend> fallback, const std::filesystem::path& file, bool verifyChecksum) {
    return std::make_unique<ModelBackend>(std::move(fallback), file, verifyChecksum);
}

}
