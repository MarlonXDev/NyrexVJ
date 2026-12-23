#include "core/stall_watchdog.hpp"

#include "core/guarded.hpp"

#include <algorithm>
#include <chrono>

namespace nvj {

long long StallWatchdog::nowNanoseconds() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

StallWatchdog::~StallWatchdog() {
    stop();
}

void StallWatchdog::start(double stallSeconds, double pollSeconds, Notice onStall) {
    stop();
    stallSeconds_ = std::max(stallSeconds, 0.05);
    pollSeconds_ = std::clamp(pollSeconds, 0.01, 5.0);
    onStall_ = std::move(onStall);
    stop_.store(false);
    stalled_.store(false);
    alarms_.store(0);
    resumeNanoseconds_.store(0);
    lastBeat_.store(nowNanoseconds());
    running_.store(true);
    thread_ = std::thread(guarded("Stall watch", [this]() { run(); }));
}

void StallWatchdog::stop() {
    if (!thread_.joinable()) {
        running_.store(false);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_.store(true);
    }
    wake_.notify_all();
    thread_.join();
    running_.store(false);
}

void StallWatchdog::beat() {
    const long long now = nowNanoseconds();
    const long long previous = lastBeat_.exchange(now);
    if (stalled_.exchange(false)) {
        resumeNanoseconds_.store(std::max(now - previous, 1ll));
    }
}

bool StallWatchdog::takeResume(double& stalledSeconds) {
    const long long value = resumeNanoseconds_.exchange(0);
    if (value <= 0) {
        return false;
    }
    stalledSeconds = static_cast<double>(value) / 1.0e9;
    return true;
}

void StallWatchdog::run() {
    std::unique_lock<std::mutex> lock(mutex_);
    while (!stop_.load()) {
        wake_.wait_for(lock, std::chrono::duration<double>(pollSeconds_), [this]() { return stop_.load(); });
        if (stop_.load()) {
            break;
        }
        const double silent = static_cast<double>(nowNanoseconds() - lastBeat_.load()) / 1.0e9;
        if (silent >= stallSeconds_ && !stalled_.load()) {
            stalled_.store(true);
            alarms_.fetch_add(1);
            if (onStall_) {
                lock.unlock();
                onStall_(silent);
                lock.lock();
            }
        }
    }
}

}
