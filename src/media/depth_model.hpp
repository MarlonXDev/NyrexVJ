#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace nvj::depth {

constexpr int kInputSize = 256;
constexpr int kMinRate = 1;
constexpr int kMaxRate = 15;
constexpr std::size_t kModelFileLimit = 96u * 1024u * 1024u;

struct ModelInfo {
    std::string title;
    std::string licence;
    std::string licenceUrl;
    std::string projectUrl;
    std::string downloadUrl;
    std::string sha256;
    std::string fileName;
    unsigned long long sizeBytes = 0;
};

const ModelInfo& modelInfo();
std::filesystem::path modelFolder();
std::filesystem::path modelFile();

enum class FileStatus { Missing = 0, Ready = 1, Damaged = 2 };
FileStatus checkModelFile(const std::filesystem::path& file, std::string& problem);

void normalizeDepth(std::vector<float>& values);
void rgbaToPlanar(const std::uint8_t* rgba, int width, int height, std::vector<float>& planar);

enum class DownloadStage { Idle = 0, Downloading, Verifying, Done, Failed, Cancelled };

struct DownloadState {
    DownloadStage stage = DownloadStage::Idle;
    unsigned long long received = 0;
    unsigned long long total = 0;
    std::string message;
    std::string detail;
};

struct Status {
    bool enabled = false;
    bool loaded = false;
    bool busy = false;
    std::string error;
    double lastMilliseconds = 0.0;
    unsigned long long runs = 0;
};

class Estimator {
public:
    static Estimator& instance();

    void setEnabled(bool enabled, int rate);
    bool enabled() const { return enabled_.load(std::memory_order_relaxed); }
    int rate() const { return rate_.load(std::memory_order_relaxed); }
    bool wantsPicture(double now) const;
    bool submit(const std::uint8_t* rgba, int width, int height, double now);
    bool latest(std::vector<float>& out, std::uint64_t& sequence) const;
    Status status() const;

    bool startDownload();
    void cancelDownload();
    DownloadState downloadState() const;

private:
    struct Impl;
    Estimator();
    ~Estimator();
    std::shared_ptr<Impl> impl_;
    std::atomic<bool> enabled_{false};
    std::atomic<int> rate_{5};
};

}
