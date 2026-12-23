#include "app/offline_sound.hpp"

#include "core/offline_render.hpp"
#include "render/engine.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr size_t kBlock = 1024;
constexpr int kPumpLimit = 4096;

FollowSettings exactFollow() {
    FollowSettings settings;
    settings.hardThreshold = 0.02;
    settings.deadZone = 0.001;
    settings.maxRateOffset = 0.05;
    settings.gainSeconds = 0.25;
    settings.filterSeconds = 0.05;
    settings.jumpThreshold = 0.03;
    settings.startTimeout = 1.5;
    settings.restartCooldown = 0.1;
    settings.stillSeconds = 0.25;
    return settings;
}

}

WavData wavAtRate(const WavData& source, int rate) {
    if (source.sampleRate == rate || source.sampleRate <= 0 || source.mono.empty()) {
        return source;
    }
    WavData out;
    out.sampleRate = rate;
    out.channels = source.channels;
    out.bits = source.bits;
    const size_t frames = static_cast<size_t>(std::llround(source.seconds() * static_cast<double>(rate)));
    const bool wide = !source.side.empty();
    out.mono.reserve(frames);
    out.side.reserve(wide ? frames : 0);
    StreamResampler resampler;
    resampler.configure(source.sampleRate, rate);
    resampler.reset();
    std::vector<float> input(kBlock * 2);
    std::vector<float> output(kBlock * 8);
    size_t at = 0;
    while (out.mono.size() < frames) {
        const size_t count = std::min(kBlock, source.mono.size() - std::min(at, source.mono.size()));
        std::fill(input.begin(), input.end(), 0.0f);
        for (size_t i = 0; i < count; ++i) {
            input[2 * i] = source.mono[at + i];
            input[2 * i + 1] = wide && at + i < source.side.size() ? source.side[at + i] : 0.0f;
        }
        at += kBlock;
        resampler.push(input.data(), kBlock);
        for (size_t got = resampler.pull(output.data(), output.size() / 2); got > 0; got = resampler.pull(output.data(), output.size() / 2)) {
            for (size_t i = 0; i < got && out.mono.size() < frames; ++i) {
                out.mono.push_back(output[2 * i]);
                if (wide) {
                    out.side.push_back(output[2 * i + 1]);
                }
            }
        }
    }
    return out;
}

void OfflineSound::begin(int fps, double startSeconds, const WavData* backing) {
    fps_ = std::max(fps, 1);
    origin_ = static_cast<int64_t>(std::llround(std::max(startSeconds, 0.0) * static_cast<double>(kRate)));
    backing_ = backing;
    driver_ = std::make_unique<ClipAudioDriver>();
    driver_->startOutputManual(0.0);
    driver_->configureFollow(exactFollow());
    driver_->setLatencySeconds(backing != nullptr ? static_cast<double>(Limiter::kLookahead) / static_cast<double>(kRate) : 0.0);
    heads_.reset();
    open_.fill(std::string());
    analyzer_ = AudioAnalyzer();
    analyzer_.configure(kRate);
    analyzer_.setActive(true);
    limiter_.prepare(kRate);
    limiter_.reset();
    stereo_.clear();
    mono_.clear();
    heard_ = false;
}

void OfflineSound::follow(Engine& engine, double seconds) {
    for (int pass = 0; pass < 2; ++pass) {
        ClipSoundRequests requests;
        heads_.build(engine, engine.comp, [this](int layer) { return driver_->feeder().status(layer); }, requests, info_);
        const TransitionSound transition = engine.transitionSound();
        driver_->setTransition(transitionRequest(transition), transition.gainDb);
        driver_->update(seconds, requests);
        for (int i = 0; i < kPumpLimit && driver_->feeder().pump(); ++i) {
        }
        bool opened = false;
        for (int layer = 0; layer < kSoundLanes; ++layer) {
            const FeedStatus status = driver_->feeder().status(layer);
            std::string& before = open_[static_cast<size_t>(layer)];
            const std::string now = status.open ? status.path : std::string();
            opened = opened || (!now.empty() && now != before);
            before = now;
        }
        if (!opened) {
            break;
        }
    }
}

void OfflineSound::render(Engine& engine, int64_t frame) {
    const int64_t from = offline::audioSamplesUpTo(frame, fps_, kRate);
    const int64_t to = offline::audioSamplesUpTo(frame + 1, fps_, kRate);
    const size_t count = static_cast<size_t>(std::max<int64_t>(to - from, 0));
    stereo_.assign(count * 2, 0.0f);
    mono_.assign(count, 0.0f);
    driver_->setMix(withMixFaders(engine.comp.audioMix, clipSoundFaders(engine.comp), engine.comp.master.mix));
    follow(engine, offline::frameTime(frame, fps_));
    for (size_t done = 0; done < count; done += kBlock) {
        driver_->mixer().render(stereo_.data() + done * 2, std::min(kBlock, count - done));
        for (int i = 0; i < kPumpLimit && driver_->feeder().pump(); ++i) {
        }
    }
    for (size_t i = 0; i < count; ++i) {
        mono_[i] = (stereo_[2 * i] + stereo_[2 * i + 1]) * 0.5f;
        heard_ = heard_ || std::fabs(mono_[i]) > 1.0e-5f;
    }
    analyzer_.push(mono_.data(), mono_.size());
    analyzer_.advance(offline::frameStep(fps_));
    analyzer_.setActive(true);
    if (backing_ == nullptr) {
        return;
    }
    const int64_t total = static_cast<int64_t>(backing_->mono.size());
    for (size_t i = 0; i < count; ++i) {
        const int64_t at = origin_ + from + static_cast<int64_t>(i) + Limiter::kLookahead;
        if (at < 0 || at >= total) {
            continue;
        }
        const size_t index = static_cast<size_t>(at);
        const float side = index < backing_->side.size() ? backing_->side[index] : 0.0f;
        stereo_[2 * i] += backing_->mono[index] + side;
        stereo_[2 * i + 1] += backing_->mono[index] - side;
    }
    limiter_.process(stereo_.data(), count);
    for (size_t i = 0; i < count; ++i) {
        mono_[i] = (stereo_[2 * i] + stereo_[2 * i + 1]) * 0.5f;
    }
}

std::array<float, 8> OfflineSound::groupLevels() const {
    std::array<float, 8> levels{};
    if (driver_) {
        const MixerStats stats = driver_->mixerStats();
        for (size_t g = 0; g < levels.size() && g < stats.groupPeak.size(); ++g) {
            levels[g] = std::clamp(stats.groupPeak[g], 0.0f, 1.0f);
        }
    }
    return levels;
}

unsigned long long OfflineSound::underruns() const {
    unsigned long long total = 0;
    if (driver_) {
        for (int layer = 0; layer < kClipAudioLayers; ++layer) {
            total += driver_->status(layer).underruns;
        }
    }
    return total;
}

}
