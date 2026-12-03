#include "core/frame_stats.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace nvj {

FrameStats::FrameStats(size_t capacity) : values_(std::max<size_t>(capacity, 1), 0.0) {}

void FrameStats::add(double milliseconds) {
    values_[next_] = milliseconds;
    next_ = (next_ + 1) % values_.size();
    filled_ = std::min(filled_ + 1, values_.size());
}

void FrameStats::clear() {
    std::fill(values_.begin(), values_.end(), 0.0);
    next_ = 0;
    filled_ = 0;
}

double FrameStats::last() const {
    if (filled_ == 0) {
        return 0.0;
    }
    return values_[(next_ + values_.size() - 1) % values_.size()];
}

FrameSummary FrameStats::summary() const {
    FrameSummary result;
    if (filled_ == 0) {
        return result;
    }
    std::vector<double> sorted;
    sorted.reserve(filled_);
    double sum = 0.0;
    for (size_t i = 0; i < filled_; ++i) {
        const double value = values_[(next_ + values_.size() - filled_ + i) % values_.size()];
        sorted.push_back(value);
        sum += value;
    }
    std::sort(sorted.begin(), sorted.end());
    const auto pick = [&](double fraction) { return sorted[static_cast<size_t>(fraction * static_cast<double>(sorted.size() - 1))]; };
    result.count = static_cast<int>(filled_);
    result.avg = sum / static_cast<double>(filled_);
    result.min = sorted.front();
    result.p50 = pick(0.5);
    result.p95 = pick(0.95);
    result.p99 = pick(0.99);
    result.max = sorted.back();
    return result;
}

double FrameStats::overBudgetFraction(double budgetMilliseconds) const {
    if (filled_ == 0) {
        return 0.0;
    }
    size_t over = 0;
    for (size_t i = 0; i < filled_; ++i) {
        if (values_[(next_ + values_.size() - filled_ + i) % values_.size()] > budgetMilliseconds) {
            ++over;
        }
    }
    return static_cast<double>(over) / static_cast<double>(filled_);
}

std::vector<float> FrameStats::ordered() const {
    std::vector<float> out;
    out.reserve(filled_);
    for (size_t i = 0; i < filled_; ++i) {
        out.push_back(static_cast<float>(values_[(next_ + values_.size() - filled_ + i) % values_.size()]));
    }
    return out;
}

namespace {

double bucketLogRatio() {
    return std::log(LogHistogram::kBucketRatio);
}

size_t bucketTotal() {
    return static_cast<size_t>(std::ceil(std::log(LogHistogram::kMaxMs / LogHistogram::kMinMs) / bucketLogRatio()));
}

}

LogHistogram::LogHistogram() : buckets_(bucketTotal(), 0ull) {}

void LogHistogram::add(double milliseconds) {
    if (std::isnan(milliseconds)) {
        return;
    }
    const double value = std::clamp(milliseconds, 0.0, kMaxMs);
    if (value > kMinMs) {
        ++buckets_[std::min(static_cast<size_t>(std::log(value / kMinMs) / bucketLogRatio()), buckets_.size() - 1)];
    } else {
        ++low_;
    }
    if (count_ == 0) {
        min_ = value;
        max_ = value;
    } else {
        min_ = std::min(min_, value);
        max_ = std::max(max_, value);
    }
    sum_ += value;
    ++count_;
}

void LogHistogram::clear() {
    std::fill(buckets_.begin(), buckets_.end(), 0ull);
    low_ = 0;
    count_ = 0;
    sum_ = 0.0;
    min_ = 0.0;
    max_ = 0.0;
}

double LogHistogram::relativeError() {
    return std::sqrt(kBucketRatio) - 1.0;
}

FrameSummary LogHistogram::summary() const {
    FrameSummary result;
    if (count_ == 0) {
        return result;
    }
    const auto pick = [&](double fraction) {
        const unsigned long long rank = static_cast<unsigned long long>(fraction * static_cast<double>(count_ - 1));
        if (rank < low_) {
            return min_;
        }
        unsigned long long seen = low_;
        for (size_t i = 0; i < buckets_.size(); ++i) {
            seen += buckets_[i];
            if (seen > rank) {
                const double middle = kMinMs * std::exp((static_cast<double>(i) + 0.5) * bucketLogRatio());
                return std::clamp(middle, min_, max_);
            }
        }
        return max_;
    };
    result.count = static_cast<int>(std::min<long long>(count_, std::numeric_limits<int>::max()));
    result.avg = sum_ / static_cast<double>(count_);
    result.min = min_;
    result.p50 = pick(0.5);
    result.p95 = pick(0.95);
    result.p99 = pick(0.99);
    result.max = max_;
    return result;
}

int clampBudgetFps(int fps) {
    return std::clamp(fps, kMinBudgetFps, kMaxBudgetFps);
}

double budgetMilliseconds(int fps) {
    return 1000.0 / static_cast<double>(clampBudgetFps(fps));
}

RenderCost estimateRenderCost(const Composition& comp) {
    RenderCost cost;
    bool anySolo = false;
    for (const Layer& layer : comp.layers) {
        anySolo = anySolo || layer.solo;
    }
    const auto countEffects = [](const std::array<EffectSlot, kEffectSlots>& slots) {
        int count = 0;
        for (const EffectSlot& slot : slots) {
            if (slot.enabled && slot.effect >= 0) {
                ++count;
            }
        }
        return count;
    };
    for (const Layer& layer : comp.layers) {
        if (layer.bypass || (anySolo && !layer.solo) || layer.activeColumn < 0 || layer.activeColumn >= kColumnCount) {
            continue;
        }
        if (layer.cells[static_cast<size_t>(layer.activeColumn)] < 0) {
            continue;
        }
        ++cost.sources;
        cost.layerEffects += countEffects(layer.fx);
        ++cost.composites;
        ++cost.previews;
    }
    cost.masterEffects = countEffects(comp.master.fx);
    return cost;
}

}
