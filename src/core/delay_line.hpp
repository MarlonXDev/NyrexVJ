#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <deque>
#include <utility>

namespace nvj {

template <class T>
class DelayLine {
public:
    static constexpr double kMaxSeconds = 30.0;

    explicit DelayLine(size_t capacity) : capacity_(capacity) {}

    void setDelay(double seconds) {
        const double clean = std::isfinite(seconds) ? std::clamp(seconds, 0.0, kMaxSeconds) : 0.0;
        if (clean != delay_) {
            delay_ = clean;
            if (clean == 0.0) {
                entries_.clear();
            }
        }
    }

    bool active() const { return delay_ > 0.0; }
    double delay() const { return delay_; }
    size_t size() const { return entries_.size(); }
    void clear() { entries_.clear(); }

    void push(double now, T value) {
        if (!entries_.empty() && now < entries_.back().time) {
            entries_.clear();
        }
        if (entries_.size() >= capacity_) {
            entries_.pop_front();
        }
        entries_.push_back({now, std::move(value)});
    }

    bool pop(double now, T& value, double& late) {
        if (entries_.empty() || now - entries_.front().time < delay_) {
            return false;
        }
        late = now - entries_.front().time - delay_;
        value = std::move(entries_.front().value);
        entries_.pop_front();
        return true;
    }

private:
    struct Entry {
        double time = 0.0;
        T value{};
    };

    std::deque<Entry> entries_;
    size_t capacity_ = 0;
    double delay_ = 0.0;
};

}
