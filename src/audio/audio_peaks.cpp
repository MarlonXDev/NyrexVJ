#include "audio/audio_peaks.hpp"

#include "core/guarded.hpp"
#include "audio/clip_audio_source.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>

namespace nvj {

namespace {

constexpr size_t kMaxEntries = 48;
constexpr int kMaxRunning = 2;

}

float AudioPeaks::peakAt(double seconds) const {
    if (peaks.empty() || !std::isfinite(seconds) || seconds < 0.0) {
        return 0.0f;
    }
    const size_t index = static_cast<size_t>(seconds * perSecond);
    return index < peaks.size() ? peaks[index] : 0.0f;
}

float AudioPeaks::peakOver(double from, double to) const {
    if (peaks.empty() || !std::isfinite(from) || !std::isfinite(to)) {
        return 0.0f;
    }
    if (to < from) {
        std::swap(from, to);
    }
    const double first = std::max(0.0, from * perSecond);
    const double last = std::max(first, to * perSecond);
    if (first >= static_cast<double>(peaks.size())) {
        return 0.0f;
    }
    const size_t a = static_cast<size_t>(first);
    const size_t b = std::min(peaks.size() - 1, static_cast<size_t>(last));
    float best = 0.0f;
    for (size_t i = a; i <= b; ++i) {
        best = std::max(best, peaks[i]);
    }
    return best;
}

bool computeAudioPeaks(const std::string& pathUtf8, AudioPeaks& out, std::string& error, const std::atomic<bool>* cancel) {
    out = AudioPeaks();
    std::unique_ptr<NativeAudioReader> reader = openNativeAudio(pathUtf8, error);
    if (!reader || !reader->ok()) {
        if (error.empty()) {
            error = "The file could not be opened";
        }
        return false;
    }
    AudioFileSource source(std::move(reader));
    if (!source.ok()) {
        error = source.error();
        return false;
    }
    const double duration = source.duration();
    if (!std::isfinite(duration) || duration <= 0.0) {
        error = "the file contains no sound";
        return false;
    }
    out.duration = std::min(duration, kMaxPeakSeconds);
    const size_t framesPerPeak = static_cast<size_t>(std::max(1.0, static_cast<double>(kClipAudioRate) / out.perSecond));
    const size_t wanted = static_cast<size_t>(std::ceil(out.duration * out.perSecond));
    out.peaks.reserve(wanted);
    std::vector<float> stereo(framesPerPeak * 2);
    while (out.peaks.size() < wanted) {
        if (cancel != nullptr && cancel->load()) {
            error = "Stopped";
            return false;
        }
        const size_t got = source.read(stereo.data(), framesPerPeak);
        if (got == 0) {
            break;
        }
        float peak = 0.0f;
        for (size_t i = 0; i < got * 2; ++i) {
            const float v = std::fabs(stereo[i]);
            peak = std::isfinite(v) ? std::max(peak, v) : peak;
        }
        out.peaks.push_back(std::min(peak, 1.0f));
        if (source.atEnd()) {
            break;
        }
    }
    if (out.peaks.empty()) {
        error = "the file contains no sound";
        return false;
    }
    return true;
}

AudioPeakCache::~AudioPeakCache() {
    cancel_->store(true);
    for (int i = 0; i < 200 && running_->load() > 0; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

std::shared_ptr<AudioPeakCache::Entry> AudioPeakCache::find(const std::string& path, bool start) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = map_.find(path);
    if (it != map_.end()) {
        if (it->second->state.load() == 0 && start && running_->load() < kMaxRunning) {
            it->second->state.store(1);
        } else {
            return it->second;
        }
    } else {
        if (!start || path.empty()) {
            return nullptr;
        }
        if (map_.size() >= kMaxEntries) {
            for (auto e = map_.begin(); e != map_.end(); ++e) {
                if (e->second->state.load() != 1) {
                    map_.erase(e);
                    break;
                }
            }
        }
        auto entry = std::make_shared<Entry>();
        it = map_.emplace(path, entry).first;
        if (running_->load() >= kMaxRunning) {
            return entry;
        }
        entry->state.store(1);
    }
    std::shared_ptr<Entry> entry = it->second;
    std::shared_ptr<std::atomic<bool>> cancel = cancel_;
    std::shared_ptr<std::atomic<int>> running = running_;
    running->fetch_add(1);
    std::thread(guarded("Audio waveform", [entry, path, cancel, running]() {
        auto data = std::make_shared<AudioPeaks>();
        std::string error;
        const bool ok = computeAudioPeaks(path, *data, error, cancel.get());
        if (ok) {
            entry->data = data;
            entry->state.store(2);
        } else {
            entry->error = error;
            entry->state.store(3);
        }
        running->fetch_sub(1);
    })).detach();
    return entry;
}

AudioPeakCache::State AudioPeakCache::state(const std::string& path) {
    const std::shared_ptr<Entry> entry = find(path, true);
    if (!entry) {
        return State::Missing;
    }
    switch (entry->state.load()) {
    case 1:
        return State::Loading;
    case 2:
        return State::Ready;
    case 3:
        return State::Failed;
    default:
        return State::Loading;
    }
}

std::shared_ptr<const AudioPeaks> AudioPeakCache::peaks(const std::string& path) {
    const std::shared_ptr<Entry> entry = find(path, true);
    if (!entry || entry->state.load() != 2) {
        return nullptr;
    }
    return entry->data;
}

void AudioPeakCache::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto it = map_.begin(); it != map_.end();) {
        if (it->second->state.load() == 1) {
            ++it;
        } else {
            it = map_.erase(it);
        }
    }
}

size_t AudioPeakCache::entries() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return map_.size();
}

}
