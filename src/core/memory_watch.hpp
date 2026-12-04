#pragma once

namespace nvj {

constexpr unsigned long long kMiB = 1024ull * 1024ull;

struct MemoryWatchParams {
    unsigned long long floorBytes = 512ull * kMiB;
    unsigned long long ceilingBytes = 4096ull * kMiB;
    double fraction = 0.05;
    double recoverFactor = 1.5;
    double intervalSeconds = 2.0;
};

enum class MemoryLevel { Unknown, Ok, Low };

unsigned long long memoryLowLimit(unsigned long long totalBytes, const MemoryWatchParams& params);

class MemoryWatch {
public:
    explicit MemoryWatch(const MemoryWatchParams& params = MemoryWatchParams()) : params_(params) {}

    void update(unsigned long long totalBytes, unsigned long long availableBytes);
    MemoryLevel level() const { return level_; }
    int lowEvents() const { return lowEvents_; }
    unsigned long long minAvailableBytes() const { return minAvailable_; }
    unsigned long long limitBytes() const { return limit_; }
    unsigned long long availableBytes() const { return available_; }
    bool takeChange(MemoryLevel& level);

private:
    MemoryWatchParams params_;
    MemoryLevel level_ = MemoryLevel::Unknown;
    int lowEvents_ = 0;
    unsigned long long minAvailable_ = 0;
    unsigned long long limit_ = 0;
    unsigned long long available_ = 0;
    bool changed_ = false;
    MemoryLevel changedTo_ = MemoryLevel::Unknown;
};

}
