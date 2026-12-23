#pragma once

#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>

namespace nvj {

template <typename Result>
class BackgroundScan {
public:
    using Look = std::function<bool(Result&)>;

    explicit BackgroundScan(Look look) : look_(std::move(look)) {}

    ~BackgroundScan() {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
        }
        wake_.notify_all();
        if (thread_.joinable()) {
            thread_.join();
        }
    }

    BackgroundScan(const BackgroundScan&) = delete;
    BackgroundScan& operator=(const BackgroundScan&) = delete;

    void request() {
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            if (wanted_) {
                return;
            }
            wanted_ = true;
        }
        if (!thread_.joinable()) {
            thread_ = std::thread([this]() { run(); });
        }
        wake_.notify_all();
    }

    bool busy() const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return wanted_ || working_;
    }

    bool take(Result& result) {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (!ready_) {
            return false;
        }
        ready_ = false;
        result = std::exchange(result_, Result{});
        return true;
    }

private:
    bool look(Result& found) const {
        try {
            return look_(found);
        } catch (...) {
            return false;
        }
    }

    void run() {
        for (;;) {
            {
                std::unique_lock<std::mutex> lock(mutex_);
                wake_.wait(lock, [this]() { return stop_ || wanted_; });
                if (stop_) {
                    return;
                }
                wanted_ = false;
                working_ = true;
            }
            Result found;
            const bool complete = look(found);
            const std::lock_guard<std::mutex> lock(mutex_);
            working_ = false;
            if (complete) {
                result_ = std::move(found);
                ready_ = true;
            }
        }
    }

    Look look_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::thread thread_;
    bool wanted_ = false;
    bool working_ = false;
    bool stop_ = false;
    bool ready_ = false;
    Result result_{};
};

}
