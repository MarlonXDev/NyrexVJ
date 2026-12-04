#pragma once

#include <atomic>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

namespace nvj {

class StallWatchdog {
public:
    using Notice = std::function<void(double stalledSeconds)>;

    StallWatchdog() = default;
    ~StallWatchdog();
    StallWatchdog(const StallWatchdog&) = delete;
    StallWatchdog& operator=(const StallWatchdog&) = delete;

    void start(double stallSeconds, double pollSeconds, Notice onStall);
    void stop();
    void beat();
    bool running() const { return running_.load(); }
    bool stalled() const { return stalled_.load(); }
    int alarms() const { return alarms_.load(); }
    bool takeResume(double& stalledSeconds);

private:
    void run();
    static long long nowNanoseconds();

    double stallSeconds_ = 1.0;
    double pollSeconds_ = 0.25;
    Notice onStall_;
    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stop_{false};
    std::atomic<bool> stalled_{false};
    std::atomic<int> alarms_{0};
    std::atomic<long long> lastBeat_{0};
    std::atomic<long long> resumeNanoseconds_{0};
};

}
