#include "core/frame_lock.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

struct LineFit {
    bool ok = false;
    double slope = 0.0;
    double standardError = 0.0;
};

template <typename X, typename Y>
LineFit fitLine(int count, X x, Y y) {
    LineFit fit;
    if (count < 3) {
        return fit;
    }
    double meanX = 0.0;
    double meanY = 0.0;
    for (int i = 0; i < count; ++i) {
        meanX += x(i);
        meanY += y(i);
    }
    meanX /= static_cast<double>(count);
    meanY /= static_cast<double>(count);
    double sxx = 0.0;
    double sxy = 0.0;
    for (int i = 0; i < count; ++i) {
        const double dx = x(i) - meanX;
        sxx += dx * dx;
        sxy += dx * (y(i) - meanY);
    }
    if (!(sxx > 0.0)) {
        return fit;
    }
    fit.slope = sxy / sxx;
    double residual = 0.0;
    for (int i = 0; i < count; ++i) {
        const double error = (y(i) - meanY) - fit.slope * (x(i) - meanX);
        residual += error * error;
    }
    fit.standardError = std::sqrt(residual / static_cast<double>(count - 2) / sxx);
    fit.ok = true;
    return fit;
}

}

int clampDelay(int frames) {
    return std::clamp(frames, 0, kMaxDelayFrames);
}

int syncBarValue(long long frame, int delayFrames) {
    long long value = frame - clampDelay(delayFrames);
    if (value < 0) {
        value = 0;
    }
    return static_cast<int>(value & ((1LL << kSyncBarBits) - 1));
}

bool syncBarBit(int value, int column) {
    if (column < 0 || column >= kSyncBarBits) {
        return false;
    }
    return ((value >> (kSyncBarBits - 1 - column)) & 1) != 0;
}

void FrameHistory::configure(int maxDelay) {
    maxDelay = clampDelay(maxDelay);
    if (maxDelay == maxDelay_) {
        return;
    }
    maxDelay_ = maxDelay;
    clear();
}

void FrameHistory::clear() {
    head_ = -1;
    filled_ = 0;
}

int FrameHistory::push() {
    const int count = slots();
    if (count == 0) {
        return -1;
    }
    head_ = (head_ + 1) % count;
    filled_ = std::min(filled_ + 1, count);
    return head_;
}

int FrameHistory::slotFor(int delay) const {
    const int count = slots();
    if (count == 0 || filled_ == 0) {
        return -1;
    }
    const int age = std::min(clampDelay(delay), filled_ - 1);
    return (head_ - age + count) % count;
}

void SkewTracker::add(double milliseconds) {
    if (milliseconds < 0.0) {
        milliseconds = 0.0;
    }
    values_[static_cast<size_t>(next_)] = milliseconds;
    next_ = (next_ + 1) % kSkewWindow;
    count_ = std::min(count_ + 1, kSkewWindow);
    ++total_;
    last_ = milliseconds;
}

void SkewTracker::reset() {
    next_ = 0;
    count_ = 0;
    total_ = 0;
    last_ = 0.0;
}

double SkewTracker::minimum() const {
    if (count_ == 0) {
        return 0.0;
    }
    return *std::min_element(values_.begin(), values_.begin() + count_);
}

double SkewTracker::average() const {
    if (count_ == 0) {
        return 0.0;
    }
    double sum = 0.0;
    for (int i = 0; i < count_; ++i) {
        sum += values_[static_cast<size_t>(i)];
    }
    return sum / static_cast<double>(count_);
}

double SkewTracker::maximum() const {
    if (count_ == 0) {
        return 0.0;
    }
    return *std::max_element(values_.begin(), values_.begin() + count_);
}


const SwapTimingTracker::Sample& SwapTimingTracker::Ring::at(int index) const {
    return samples[static_cast<size_t>((next - count + index + kTimingWindow) % kTimingWindow)];
}

const SwapTimingTracker::Sample& SwapTimingTracker::Ring::last() const {
    return at(count - 1);
}

void SwapTimingTracker::Ring::push(const Sample& sample) {
    samples[static_cast<size_t>(next)] = sample;
    next = (next + 1) % kTimingWindow;
    count = std::min(count + 1, kTimingWindow);
}

void SwapTimingTracker::Ring::drop() {
    next = 0;
    count = 0;
}

void SwapTimingTracker::setNominalHz(int output, int hz) {
    if (output < 0 || output >= kTimingOutputs) {
        return;
    }
    rings_[static_cast<size_t>(output)].nominalHz = std::clamp(hz, 0, kMaxRefreshHz);
}

void SwapTimingTracker::addFrame(const std::array<double, kTimingOutputs>& seconds, unsigned mask) {
    std::array<bool, kTimingOutputs> accepted{};
    int first = -1;
    for (int k = 0; k < kTimingOutputs; ++k) {
        if ((mask & (1u << k)) == 0) {
            continue;
        }
        const Ring& ring = rings_[static_cast<size_t>(k)];
        const double time = seconds[static_cast<size_t>(k)];
        if (!std::isfinite(time) || (ring.count > 0 && time <= ring.last().seconds)) {
            ++rejected_;
            continue;
        }
        accepted[static_cast<size_t>(k)] = true;
        if (first < 0) {
            first = k;
        }
    }
    if (first < 0) {
        return;
    }
    if (reference_ < 0) {
        reference_ = first;
    }
    ++frames_;
    const bool referenceHere = accepted[static_cast<size_t>(reference_)];
    const double referenceTime = referenceHere ? seconds[static_cast<size_t>(reference_)] : 0.0;
    for (int k = 0; k < kTimingOutputs; ++k) {
        if (!accepted[static_cast<size_t>(k)]) {
            continue;
        }
        Sample sample;
        sample.seconds = seconds[static_cast<size_t>(k)];
        sample.paired = referenceHere;
        sample.offset = referenceHere ? sample.seconds - referenceTime : 0.0;
        rings_[static_cast<size_t>(k)].push(sample);
    }
}

void SwapTimingTracker::clear(int output) {
    if (output < 0 || output >= kTimingOutputs) {
        return;
    }
    Ring& ring = rings_[static_cast<size_t>(output)];
    ring.drop();
    ring.nominalHz = 0;
    if (output != reference_) {
        return;
    }
    reference_ = -1;
    for (Ring& other : rings_) {
        for (Sample& sample : other.samples) {
            sample.paired = false;
        }
    }
}

void SwapTimingTracker::reset() {
    for (Ring& ring : rings_) {
        ring.drop();
    }
    reference_ = -1;
    frames_ = 0;
    rejected_ = 0;
}

OutputTiming SwapTimingTracker::timing(int output) const {
    OutputTiming result;
    if (output < 0 || output >= kTimingOutputs) {
        return result;
    }
    const Ring& ring = rings_[static_cast<size_t>(output)];
    result.nominalHz = ring.nominalHz;
    result.samples = ring.count;
    result.active = ring.count > 0;
    result.reference = result.active && output == reference_;
    if (ring.count < 2) {
        return result;
    }

    const int gapCount = ring.count - 1;
    std::array<double, kTimingWindow> gaps{};
    std::array<double, kTimingWindow> sorted{};
    double sum = 0.0;
    for (int i = 0; i < gapCount; ++i) {
        const double gap = ring.at(i + 1).seconds - ring.at(i).seconds;
        gaps[static_cast<size_t>(i)] = gap;
        sorted[static_cast<size_t>(i)] = gap;
        sum += gap;
        result.longestMs = std::max(result.longestMs, gap * 1000.0);
    }
    const auto middle = sorted.begin() + gapCount / 2;
    std::nth_element(sorted.begin(), middle, sorted.begin() + gapCount);
    const double median = *middle;
    result.intervalMs = median * 1000.0;

    const double mean = sum / static_cast<double>(gapCount);
    double variance = 0.0;
    for (int i = 0; i < gapCount; ++i) {
        const double gap = gaps[static_cast<size_t>(i)];
        variance += (gap - mean) * (gap - mean);
        if (median > 0.0 && (gap > median * kOutlierLongFactor || gap < median * kOutlierShortFactor)) {
            ++result.outliers;
        }
    }
    result.jitterMs = std::sqrt(variance / static_cast<double>(gapCount)) * 1000.0;

    if (ring.count >= kTimingMinSamples) {
        const LineFit rate = fitLine(
            ring.count,
            [](int i) { return static_cast<double>(i); },
            [&ring](int i) { return ring.at(i).seconds; });
        if (rate.ok && rate.slope > 0.0) {
            result.rateKnown = true;
            result.measuredHz = 1.0 / rate.slope;
        }
    }

    std::array<double, kTimingWindow> times{};
    std::array<double, kTimingWindow> offsets{};
    int paired = 0;
    double offsetSum = 0.0;
    for (int i = 0; i < ring.count; ++i) {
        const Sample& sample = ring.at(i);
        if (!sample.paired) {
            continue;
        }
        times[static_cast<size_t>(paired)] = sample.seconds;
        offsets[static_cast<size_t>(paired)] = sample.offset;
        offsetSum += sample.offset;
        ++paired;
    }
    if (paired > 0 && !result.reference) {
        result.phaseKnown = true;
        result.phaseMs = offsetSum / static_cast<double>(paired) * 1000.0;
    }
    if (paired >= kTimingMinSamples && !result.reference) {
        const LineFit drift = fitLine(
            paired,
            [&times](int i) { return times[static_cast<size_t>(i)]; },
            [&offsets](int i) { return offsets[static_cast<size_t>(i)]; });
        if (drift.ok) {
            result.driftKnown = true;
            result.driftPpm = drift.slope * 1e6;
            result.driftErrorPpm = drift.standardError * 1e6;
        }
    }
    return result;
}

TimingSnapshot SwapTimingTracker::snapshot() const {
    TimingSnapshot result;
    result.reference = reference_;
    int lowestHz = 0;
    int highestHz = 0;
    bool anyRate = false;
    for (int k = 0; k < kTimingOutputs; ++k) {
        const OutputTiming timed = timing(k);
        result.outputs[static_cast<size_t>(k)] = timed;
        if (!timed.active) {
            continue;
        }
        ++result.active;
        if (timed.nominalHz > 0) {
            lowestHz = anyRate ? std::min(lowestHz, timed.nominalHz) : timed.nominalHz;
            highestHz = anyRate ? std::max(highestHz, timed.nominalHz) : timed.nominalHz;
            anyRate = true;
        }
    }
    if (anyRate && static_cast<double>(highestHz - lowestHz) > kNominalMismatchHz) {
        result.warning = TimingWarning::RefreshRatesDiffer;
        return result;
    }
    for (int k = 0; k < kTimingOutputs; ++k) {
        const OutputTiming& timed = result.outputs[static_cast<size_t>(k)];
        if (!timed.driftKnown) {
            continue;
        }
        const double limit = std::max(kDriftWarningPpm, kDriftSignificance * timed.driftErrorPpm);
        if (std::abs(timed.driftPpm) > limit) {
            result.warning = TimingWarning::SwapTimesDrift;
            result.warningOutput = k;
            break;
        }
    }
    return result;
}

}
