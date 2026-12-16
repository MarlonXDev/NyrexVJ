#pragma once

#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace nvj {

constexpr double kPeaksPerSecond = 50.0;
constexpr double kMaxPeakSeconds = 4.0 * 3600.0;

struct AudioPeaks {
    double duration = 0.0;
    double perSecond = kPeaksPerSecond;
    std::vector<float> peaks;
    float peakAt(double seconds) const;
    float peakOver(double from, double to) const;
};

bool computeAudioPeaks(const std::string& pathUtf8, AudioPeaks& out, std::string& error, const std::atomic<bool>* cancel = nullptr);

class AudioPeakCache {
public:
    enum class State { Missing, Loading, Ready, Failed };

    ~AudioPeakCache();
    State state(const std::string& path);
    std::shared_ptr<const AudioPeaks> peaks(const std::string& path);
    void clear();
    size_t entries() const;

private:
    struct Entry {
        std::atomic<int> state{0};
        std::shared_ptr<AudioPeaks> data;
        std::string error;
    };
    std::shared_ptr<Entry> find(const std::string& path, bool start);

    mutable std::mutex mutex_;
    std::unordered_map<std::string, std::shared_ptr<Entry>> map_;
    std::shared_ptr<std::atomic<bool>> cancel_ = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<std::atomic<int>> running_ = std::make_shared<std::atomic<int>>(0);
};

}
