#include "audio/clip_audio_fx.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace nvj {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr float kDenormalFloor = 1.0e-20f;
constexpr float kParamSeconds = 0.010f;
constexpr float kDelayTimeSeconds = 0.060f;
constexpr float kReverbSizeSeconds = 0.100f;
constexpr float kNepersPerDb = 0.115129255f;
constexpr int kCombs = 8;
constexpr int kAllpasses = 4;

constexpr AudioFxParamInfo kParams[] = {
    {AudioFxParam::Bypass, "", "bypass", 0.0f, 1.0f, 0.0f, true, "bypass", false},
    {AudioFxParam::CompressorEnabled, "compressor", "enabled", 0.0f, 1.0f, 0.0f, true, "compressor/enable", false},
    {AudioFxParam::CompressorThreshold, "compressor", "thresholdDb", kFxThresholdMinDb, kFxThresholdMaxDb, -18.0f, false, "compressor/threshold", false},
    {AudioFxParam::CompressorRatio, "compressor", "ratio", kFxRatioMin, kFxRatioMax, 4.0f, false, "compressor/ratio", true},
    {AudioFxParam::CompressorAttack, "compressor", "attackMs", kFxAttackMinMs, kFxAttackMaxMs, 10.0f, false, "compressor/attack", true},
    {AudioFxParam::CompressorRelease, "compressor", "releaseMs", kFxReleaseMinMs, kFxReleaseMaxMs, 120.0f, false, "compressor/release", true},
    {AudioFxParam::CompressorKnee, "compressor", "kneeDb", 0.0f, kFxKneeMaxDb, 6.0f, false, "compressor/knee", false},
    {AudioFxParam::CompressorMakeup, "compressor", "makeupDb", 0.0f, kFxMakeupMaxDb, 0.0f, false, "compressor/makeup", false},
    {AudioFxParam::CompressorMix, "compressor", "mix", 0.0f, 1.0f, 1.0f, false, "compressor/mix", false},
    {AudioFxParam::DelayEnabled, "delay", "enabled", 0.0f, 1.0f, 0.0f, true, "delay/enable", false},
    {AudioFxParam::DelayTime, "delay", "timeMs", kFxDelayMinMs, kFxDelayMaxMs, 375.0f, false, "delay/time", true},
    {AudioFxParam::DelayFeedback, "delay", "feedback", 0.0f, kFxFeedbackMax, 0.35f, false, "delay/feedback", false},
    {AudioFxParam::DelayTone, "delay", "toneHz", kFxToneMinHz, kFxToneMaxHz, 8000.0f, false, "delay/tone", true},
    {AudioFxParam::DelayPingPong, "delay", "pingPong", 0.0f, 1.0f, 0.0f, true, "delay/ping-pong", false},
    {AudioFxParam::DelayMix, "delay", "mix", 0.0f, 1.0f, 0.3f, false, "delay/mix", false},
    {AudioFxParam::ReverbEnabled, "reverb", "enabled", 0.0f, 1.0f, 0.0f, true, "reverb/enable", false},
    {AudioFxParam::ReverbSize, "reverb", "size", 0.0f, 1.0f, 0.5f, false, "reverb/size", false},
    {AudioFxParam::ReverbDamping, "reverb", "damping", 0.0f, 1.0f, 0.5f, false, "reverb/damping", false},
    {AudioFxParam::ReverbPreDelay, "reverb", "preDelayMs", 0.0f, kFxPreDelayMaxMs, 0.0f, false, "reverb/pre-delay", false},
    {AudioFxParam::ReverbMix, "reverb", "mix", 0.0f, 1.0f, 0.25f, false, "reverb/mix", false},
};

static_assert(sizeof(kParams) / sizeof(kParams[0]) == static_cast<size_t>(kAudioFxParamCount));

inline float flush(float value) {
    return std::fabs(value) < kDenormalFloor ? 0.0f : value;
}

int clampedRate(int rate) {
    return std::clamp(rate, kFxMinRate, kFxMaxRate);
}

float coefficientFor(float seconds, double rate) {
    return static_cast<float>(1.0 - std::exp(-1.0 / (static_cast<double>(seconds) * rate)));
}

float decayCoefficient(float milliseconds, double rate) {
    return static_cast<float>(std::exp(-1.0 / (static_cast<double>(milliseconds) * 0.001 * rate)));
}

size_t primeAtLeast(size_t value) {
    size_t candidate = std::max<size_t>(value, 2);
    for (;; ++candidate) {
        bool prime = true;
        for (size_t divisor = 2; divisor * divisor <= candidate; ++divisor) {
            if (candidate % divisor == 0) {
                prime = false;
                break;
            }
        }
        if (prime) {
            return candidate;
        }
    }
}

struct Smoothed {
    float value = 0.0f;
    float target = 0.0f;

    void snap(float to) {
        value = to;
        target = to;
    }

    void set(float to) {
        target = to;
    }

    float next(float coefficient) {
        if (value != target) {
            value += (target - value) * coefficient;
            if (std::fabs(target - value) <= 1.0e-6f * (1.0f + std::fabs(target))) {
                value = target;
            }
        }
        return value;
    }
};

struct WetLaw {
    bool equalPower = true;
    float p = -1.0f;
    float dry = 1.0f;
    float wet = 0.0f;

    void update(float amount) {
        if (amount == p) {
            return;
        }
        p = amount;
        if (amount <= 0.0f) {
            dry = 1.0f;
            wet = 0.0f;
        } else if (amount >= 1.0f) {
            dry = 0.0f;
            wet = 1.0f;
        } else if (equalPower) {
            const double angle = static_cast<double>(amount) * kPi * 0.5;
            dry = static_cast<float>(std::cos(angle));
            wet = static_cast<float>(std::sin(angle));
        } else {
            dry = 1.0f - amount;
            wet = amount;
        }
    }
};

struct Gate {
    float level = 0.0f;
    float step = 0.0f;

    void prepare(double rate) {
        step = static_cast<float>(1.0 / (static_cast<double>(kFxBypassRampSeconds) * rate));
        level = 0.0f;
    }

    void move(bool open) {
        if (open) {
            level = std::min(1.0f, level + step);
        } else {
            level = std::max(0.0f, level - step);
        }
    }
};

class Compressor {
public:
    Compressor() {
        law_.equalPower = false;
    }

    void prepare(double rate) {
        rate_ = rate;
        gate_.prepare(rate);
        smooth_ = coefficientFor(kParamSeconds, rate);
        resetState();
    }

    void resetState() {
        grDb_ = 0.0f;
        dirty_ = false;
    }

    void configure(const CompressorSettings& settings, bool snap) {
        enabled_ = settings.enabled;
        open_ = settings.enabled;
        knee_ = settings.kneeDb;
        attack_ = decayCoefficient(settings.attackMs, rate_);
        release_ = decayCoefficient(settings.releaseMs, rate_);
        if (snap) {
            threshold_.snap(settings.thresholdDb);
            ratio_.snap(settings.ratio);
            makeup_.snap(settings.makeupDb);
            mix_.snap(settings.mix);
            gate_.level = open_ ? 1.0f : 0.0f;
        } else {
            threshold_.set(settings.thresholdDb);
            ratio_.set(settings.ratio);
            makeup_.set(settings.makeupDb);
            mix_.set(settings.mix);
        }
    }

    bool active() const {
        return enabled_ || gate_.level > 0.0f || dirty_;
    }

    float reductionDb() const {
        return reduction_;
    }

    void process(float* stereo, size_t frames) {
        if (!enabled_ && gate_.level <= 0.0f) {
            if (dirty_) {
                resetState();
            }
            return;
        }
        dirty_ = true;
        float deepest = 0.0f;
        for (size_t n = 0; n < frames; ++n) {
            gate_.move(open_);
            if (!enabled_ && gate_.level <= 0.0f) {
                resetState();
                break;
            }
            const float l = stereo[2 * n];
            const float r = stereo[2 * n + 1];
            const float level = std::max(std::fabs(l), std::fabs(r));
            const float inputDb = level > 1.0e-9f ? 20.0f * std::log10(level) : -180.0f;
            const float threshold = threshold_.next(smooth_);
            const float inverse = 1.0f / ratio_.next(smooth_);
            const float over = inputDb - threshold;
            const float halfKnee = knee_ * 0.5f;
            float outputDb = inputDb;
            if (knee_ > 0.0f && over >= -halfKnee && over <= halfKnee) {
                const float t = over + halfKnee;
                outputDb = inputDb + (inverse - 1.0f) * t * t / (2.0f * knee_);
            } else if (over > halfKnee) {
                outputDb = threshold + over * inverse;
            }
            const float wanted = outputDb - inputDb;
            const float coefficient = wanted < grDb_ ? attack_ : release_;
            grDb_ = flush(coefficient * grDb_ + (1.0f - coefficient) * wanted);
            deepest = std::min(deepest, grDb_);
            const float amount = gate_.level * mix_.next(smooth_);
            if (amount > 0.0f) {
                const float gain = std::exp((grDb_ + makeup_.next(smooth_)) * kNepersPerDb);
                law_.update(amount);
                stereo[2 * n] = l * law_.dry + l * gain * law_.wet;
                stereo[2 * n + 1] = r * law_.dry + r * gain * law_.wet;
            } else {
                makeup_.next(smooth_);
            }
        }
        reduction_ = -deepest;
    }

private:
    double rate_ = 48000.0;
    bool enabled_ = false;
    bool open_ = false;
    bool dirty_ = false;
    float knee_ = 6.0f;
    float attack_ = 0.0f;
    float release_ = 0.0f;
    float smooth_ = 0.0f;
    float grDb_ = 0.0f;
    float reduction_ = 0.0f;
    Smoothed threshold_;
    Smoothed ratio_;
    Smoothed makeup_;
    Smoothed mix_;
    Gate gate_;
    WetLaw law_;
};

class Delay {
public:
    void prepare(double rate) {
        rate_ = rate;
        gate_.prepare(rate);
        smooth_ = coefficientFor(kParamSeconds, rate);
        timeSmooth_ = coefficientFor(kDelayTimeSeconds, rate);
        size_ = static_cast<size_t>(std::ceil(rate * static_cast<double>(kFxDelayMaxMs) * 0.001)) + 8;
        buffer_.assign(size_ * 2, 0.0f);
        resetState();
    }

    void resetState() {
        std::fill(buffer_.begin(), buffer_.end(), 0.0f);
        write_ = 0;
        toneL_ = 0.0f;
        toneR_ = 0.0f;
        dirty_ = false;
    }

    void configure(const DelaySettings& settings, bool snap) {
        enabled_ = settings.enabled;
        open_ = settings.enabled;
        pingPong_ = settings.pingPong;
        tone_ = static_cast<float>(1.0 - std::exp(-2.0 * kPi * static_cast<double>(settings.toneHz) / rate_));
        if (snap) {
            time_.snap(settings.timeMs);
            feedback_.snap(settings.feedback);
            mix_.snap(settings.mix);
            gate_.level = open_ ? 1.0f : 0.0f;
        } else {
            time_.set(settings.timeMs);
            feedback_.set(settings.feedback);
            mix_.set(settings.mix);
        }
    }

    bool active() const {
        return enabled_ || gate_.level > 0.0f || dirty_;
    }

    size_t memoryBytes() const {
        return buffer_.size() * sizeof(float);
    }

    void process(float* stereo, size_t frames) {
        if (!enabled_ && gate_.level <= 0.0f) {
            if (dirty_) {
                resetState();
            }
            return;
        }
        dirty_ = true;
        const double longest = static_cast<double>(size_ - 4);
        for (size_t n = 0; n < frames; ++n) {
            gate_.move(open_);
            if (!enabled_ && gate_.level <= 0.0f) {
                resetState();
                break;
            }
            const float l = stereo[2 * n];
            const float r = stereo[2 * n + 1];
            const double samples = std::clamp(static_cast<double>(time_.next(timeSmooth_)) * rate_ / 1000.0, 1.0, longest);
            const size_t whole = static_cast<size_t>(samples);
            const float fraction = static_cast<float>(samples - static_cast<double>(whole));
            const size_t newer = write_ >= whole ? write_ - whole : write_ + size_ - whole;
            const size_t older = newer == 0 ? size_ - 1 : newer - 1;
            const float delayedL = buffer_[2 * newer] * (1.0f - fraction) + buffer_[2 * older] * fraction;
            const float delayedR = buffer_[2 * newer + 1] * (1.0f - fraction) + buffer_[2 * older + 1] * fraction;
            toneL_ = flush(toneL_ + tone_ * (delayedL - toneL_));
            toneR_ = flush(toneR_ + tone_ * (delayedR - toneR_));
            const float feedback = feedback_.next(smooth_);
            float writeL;
            float writeR;
            const float inL = l * gate_.level;
            const float inR = r * gate_.level;
            if (pingPong_) {
                writeL = 0.5f * (inL + inR) + feedback * toneR_;
                writeR = feedback * toneL_;
            } else {
                writeL = inL + feedback * toneL_;
                writeR = inR + feedback * toneR_;
            }
            buffer_[2 * write_] = flush(writeL);
            buffer_[2 * write_ + 1] = flush(writeR);
            write_ = write_ + 1 == size_ ? 0 : write_ + 1;
            const float amount = gate_.level * mix_.next(smooth_);
            if (amount > 0.0f) {
                law_.update(amount);
                stereo[2 * n] = l * law_.dry + delayedL * law_.wet;
                stereo[2 * n + 1] = r * law_.dry + delayedR * law_.wet;
            }
        }
    }

private:
    double rate_ = 48000.0;
    bool enabled_ = false;
    bool open_ = false;
    bool dirty_ = false;
    bool pingPong_ = false;
    float tone_ = 0.5f;
    float smooth_ = 0.0f;
    float timeSmooth_ = 0.0f;
    size_t size_ = 16;
    size_t write_ = 0;
    float toneL_ = 0.0f;
    float toneR_ = 0.0f;
    std::vector<float> buffer_;
    Smoothed time_;
    Smoothed feedback_;
    Smoothed mix_;
    Gate gate_;
    WetLaw law_;
};

struct CombLine {
    std::vector<float> buffer;
    size_t position = 0;
    float filter = 0.0f;
    float feedback = 0.0f;
    float input = 1.0f;
    float seconds = 0.0f;
};

struct AllpassLine {
    std::vector<float> buffer;
    size_t position = 0;
};

class Reverb {
public:
    void prepare(double rate) {
        rate_ = rate;
        gate_.prepare(rate);
        smooth_ = coefficientFor(kParamSeconds, rate);
        sizeSmooth_ = coefficientFor(kReverbSizeSeconds, rate);
        static constexpr double kCombMs[kCombs] = {23.1, 27.9, 31.7, 36.3, 40.9, 44.3, 49.7, 53.3};
        static constexpr double kAllpassMs[kAllpasses] = {5.1, 1.7, 12.6, 8.1};
        const double spreadMs[2] = {0.0, 0.6};
        const double allpassSpreadMs[2] = {0.0, 0.4};
        for (int ch = 0; ch < 2; ++ch) {
            for (int i = 0; i < kCombs; ++i) {
                const size_t length = primeAtLeast(static_cast<size_t>(std::llround((kCombMs[i] + spreadMs[ch]) * rate / 1000.0)));
                combs_[ch][i].buffer.assign(length, 0.0f);
                combs_[ch][i].seconds = static_cast<float>(static_cast<double>(length) / rate);
            }
            for (int i = 0; i < kAllpasses; ++i) {
                const size_t length = primeAtLeast(static_cast<size_t>(std::llround((kAllpassMs[i] + allpassSpreadMs[ch]) * rate / 1000.0)));
                allpasses_[ch][i].buffer.assign(length, 0.0f);
            }
        }
        preSize_ = static_cast<size_t>(std::ceil(rate * static_cast<double>(kFxPreDelayMaxMs) * 0.001)) + 4;
        pre_.assign(preSize_, 0.0f);
        resetState();
    }

    void resetState() {
        for (int ch = 0; ch < 2; ++ch) {
            for (CombLine& comb : combs_[ch]) {
                std::fill(comb.buffer.begin(), comb.buffer.end(), 0.0f);
                comb.position = 0;
                comb.filter = 0.0f;
            }
            for (AllpassLine& line : allpasses_[ch]) {
                std::fill(line.buffer.begin(), line.buffer.end(), 0.0f);
                line.position = 0;
            }
        }
        std::fill(pre_.begin(), pre_.end(), 0.0f);
        preWrite_ = 0;
        dirty_ = false;
    }

    void configure(const ReverbSettings& settings, bool snap) {
        enabled_ = settings.enabled;
        open_ = settings.enabled;
        preSamples_ = std::min(preSize_ - 2, static_cast<size_t>(std::llround(static_cast<double>(settings.preDelayMs) * rate_ / 1000.0)));
        if (snap) {
            size_.snap(settings.size);
            damping_.snap(settings.damping);
            mix_.snap(settings.mix);
            gate_.level = open_ ? 1.0f : 0.0f;
            applySize(settings.size);
        } else {
            size_.set(settings.size);
            damping_.set(settings.damping);
            mix_.set(settings.mix);
        }
    }

    bool active() const {
        return enabled_ || gate_.level > 0.0f || dirty_;
    }

    size_t memoryBytes() const {
        size_t bytes = pre_.size() * sizeof(float);
        for (int ch = 0; ch < 2; ++ch) {
            for (const CombLine& comb : combs_[ch]) {
                bytes += comb.buffer.size() * sizeof(float);
            }
            for (const AllpassLine& line : allpasses_[ch]) {
                bytes += line.buffer.size() * sizeof(float);
            }
        }
        return bytes;
    }

    void process(float* stereo, size_t frames) {
        if (!enabled_ && gate_.level <= 0.0f) {
            if (dirty_) {
                resetState();
            }
            return;
        }
        dirty_ = true;
        constexpr float kAllpassGain = 0.5f;
        const float combScale = 1.0f / std::sqrt(static_cast<float>(kCombs));
        for (size_t n = 0; n < frames; ++n) {
            gate_.move(open_);
            if (!enabled_ && gate_.level <= 0.0f) {
                resetState();
                break;
            }
            const float l = stereo[2 * n];
            const float r = stereo[2 * n + 1];
            pre_[preWrite_] = 0.5f * (l + r) * gate_.level;
            const size_t readAt = preWrite_ >= preSamples_ ? preWrite_ - preSamples_ : preWrite_ + preSize_ - preSamples_;
            const float input = pre_[readAt];
            preWrite_ = preWrite_ + 1 == preSize_ ? 0 : preWrite_ + 1;
            if (size_.value != size_.target) {
                applySize(size_.next(sizeSmooth_));
            }
            const float damp = damping_.next(smooth_) * 0.85f;
            float wet[2];
            for (int ch = 0; ch < 2; ++ch) {
                float sum = 0.0f;
                for (CombLine& comb : combs_[ch]) {
                    const float out = comb.buffer[comb.position];
                    comb.filter = flush(out * (1.0f - damp) + comb.filter * damp);
                    comb.buffer[comb.position] = flush(input * comb.input + comb.filter * comb.feedback);
                    comb.position = comb.position + 1 == comb.buffer.size() ? 0 : comb.position + 1;
                    sum += out;
                }
                float y = sum * combScale;
                for (AllpassLine& line : allpasses_[ch]) {
                    const float delayed = line.buffer[line.position];
                    const float w = flush(y + kAllpassGain * delayed);
                    line.buffer[line.position] = w;
                    y = delayed - kAllpassGain * w;
                    line.position = line.position + 1 == line.buffer.size() ? 0 : line.position + 1;
                }
                wet[ch] = y;
            }
            const float amount = gate_.level * mix_.next(smooth_);
            if (amount > 0.0f) {
                law_.update(amount);
                stereo[2 * n] = l * law_.dry + wet[0] * law_.wet;
                stereo[2 * n + 1] = r * law_.dry + wet[1] * law_.wet;
            }
        }
    }

private:
    void applySize(float size) {
        const float decay = reverbDecaySeconds(size);
        for (int ch = 0; ch < 2; ++ch) {
            for (CombLine& comb : combs_[ch]) {
                const float g = std::exp(-6.907755f * comb.seconds / decay);
                comb.feedback = g;
                comb.input = std::sqrt(std::max(0.0f, 1.0f - g * g));
            }
        }
    }

    double rate_ = 48000.0;
    bool enabled_ = false;
    bool open_ = false;
    bool dirty_ = false;
    float smooth_ = 0.0f;
    float sizeSmooth_ = 0.0f;
    size_t preSize_ = 8;
    size_t preSamples_ = 0;
    size_t preWrite_ = 0;
    std::vector<float> pre_;
    CombLine combs_[2][kCombs];
    AllpassLine allpasses_[2][kAllpasses];
    Smoothed size_;
    Smoothed damping_;
    Smoothed mix_;
    Gate gate_;
    WetLaw law_;
};

}

const AudioFxParamInfo& audioFxParamInfo(AudioFxParam param) {
    const size_t index = static_cast<size_t>(param);
    return kParams[index < static_cast<size_t>(kAudioFxParamCount) ? index : 0];
}

float audioFxParamFromUnit(AudioFxParam param, float unit) {
    const AudioFxParamInfo& info = audioFxParamInfo(param);
    const float t = std::clamp(std::isfinite(unit) ? unit : 0.0f, 0.0f, 1.0f);
    if (info.toggle) {
        return t >= 0.5f ? 1.0f : 0.0f;
    }
    if (t <= 0.0f) {
        return info.low;
    }
    if (t >= 1.0f) {
        return info.high;
    }
    if (info.logarithmic) {
        return std::clamp(static_cast<float>(static_cast<double>(info.low) * std::pow(static_cast<double>(info.high) / static_cast<double>(info.low), static_cast<double>(t))), info.low, info.high);
    }
    return std::clamp(info.low + (info.high - info.low) * t, info.low, info.high);
}

float audioFxParamToUnit(AudioFxParam param, float value) {
    const AudioFxParamInfo& info = audioFxParamInfo(param);
    if (info.toggle) {
        return value >= 0.5f ? 1.0f : 0.0f;
    }
    const float clean = std::clamp(std::isfinite(value) ? value : info.fallback, info.low, info.high);
    if (info.logarithmic) {
        return std::clamp(static_cast<float>(std::log(static_cast<double>(clean) / static_cast<double>(info.low)) / std::log(static_cast<double>(info.high) / static_cast<double>(info.low))), 0.0f, 1.0f);
    }
    return std::clamp((clean - info.low) / (info.high - info.low), 0.0f, 1.0f);
}

float audioFxParamValue(const AudioFxChainSettings& chain, AudioFxParam param) {
    switch (param) {
    case AudioFxParam::Bypass: return chain.bypass ? 1.0f : 0.0f;
    case AudioFxParam::CompressorEnabled: return chain.compressor.enabled ? 1.0f : 0.0f;
    case AudioFxParam::CompressorThreshold: return chain.compressor.thresholdDb;
    case AudioFxParam::CompressorRatio: return chain.compressor.ratio;
    case AudioFxParam::CompressorAttack: return chain.compressor.attackMs;
    case AudioFxParam::CompressorRelease: return chain.compressor.releaseMs;
    case AudioFxParam::CompressorKnee: return chain.compressor.kneeDb;
    case AudioFxParam::CompressorMakeup: return chain.compressor.makeupDb;
    case AudioFxParam::CompressorMix: return chain.compressor.mix;
    case AudioFxParam::DelayEnabled: return chain.delay.enabled ? 1.0f : 0.0f;
    case AudioFxParam::DelayTime: return chain.delay.timeMs;
    case AudioFxParam::DelayFeedback: return chain.delay.feedback;
    case AudioFxParam::DelayTone: return chain.delay.toneHz;
    case AudioFxParam::DelayPingPong: return chain.delay.pingPong ? 1.0f : 0.0f;
    case AudioFxParam::DelayMix: return chain.delay.mix;
    case AudioFxParam::ReverbEnabled: return chain.reverb.enabled ? 1.0f : 0.0f;
    case AudioFxParam::ReverbSize: return chain.reverb.size;
    case AudioFxParam::ReverbDamping: return chain.reverb.damping;
    case AudioFxParam::ReverbPreDelay: return chain.reverb.preDelayMs;
    case AudioFxParam::ReverbMix: return chain.reverb.mix;
    default: return 0.0f;
    }
}

bool setAudioFxParam(AudioFxChainSettings& chain, AudioFxParam param, float value) {
    if (static_cast<int>(param) >= kAudioFxParamCount || !std::isfinite(value)) {
        return false;
    }
    const AudioFxParamInfo& info = audioFxParamInfo(param);
    const float clean = info.toggle ? (value >= 0.5f ? 1.0f : 0.0f) : std::clamp(value, info.low, info.high);
    switch (param) {
    case AudioFxParam::Bypass: chain.bypass = clean > 0.5f; break;
    case AudioFxParam::CompressorEnabled: chain.compressor.enabled = clean > 0.5f; break;
    case AudioFxParam::CompressorThreshold: chain.compressor.thresholdDb = clean; break;
    case AudioFxParam::CompressorRatio: chain.compressor.ratio = clean; break;
    case AudioFxParam::CompressorAttack: chain.compressor.attackMs = clean; break;
    case AudioFxParam::CompressorRelease: chain.compressor.releaseMs = clean; break;
    case AudioFxParam::CompressorKnee: chain.compressor.kneeDb = clean; break;
    case AudioFxParam::CompressorMakeup: chain.compressor.makeupDb = clean; break;
    case AudioFxParam::CompressorMix: chain.compressor.mix = clean; break;
    case AudioFxParam::DelayEnabled: chain.delay.enabled = clean > 0.5f; break;
    case AudioFxParam::DelayTime: chain.delay.timeMs = clean; break;
    case AudioFxParam::DelayFeedback: chain.delay.feedback = clean; break;
    case AudioFxParam::DelayTone: chain.delay.toneHz = clean; break;
    case AudioFxParam::DelayPingPong: chain.delay.pingPong = clean > 0.5f; break;
    case AudioFxParam::DelayMix: chain.delay.mix = clean; break;
    case AudioFxParam::ReverbEnabled: chain.reverb.enabled = clean > 0.5f; break;
    case AudioFxParam::ReverbSize: chain.reverb.size = clean; break;
    case AudioFxParam::ReverbDamping: chain.reverb.damping = clean; break;
    case AudioFxParam::ReverbPreDelay: chain.reverb.preDelayMs = clean; break;
    case AudioFxParam::ReverbMix: chain.reverb.mix = clean; break;
    default: return false;
    }
    return true;
}

const char* audioFxOrderName(int order) {
    static const char* const names[kAudioFxOrderCount] = {"compressor-delay-reverb", "compressor-reverb-delay", "delay-compressor-reverb", "delay-reverb-compressor", "reverb-compressor-delay", "reverb-delay-compressor"};
    return order >= 0 && order < kAudioFxOrderCount ? names[order] : names[0];
}

const char* audioFxOrderLabel(int order) {
    static const char* const labels[kAudioFxOrderCount] = {"Compressor, Delay, Reverb", "Compressor, Reverb, Delay", "Delay, Compressor, Reverb", "Delay, Reverb, Compressor", "Reverb, Compressor, Delay", "Reverb, Delay, Compressor"};
    return order >= 0 && order < kAudioFxOrderCount ? labels[order] : labels[0];
}

int audioFxOrderFromName(const std::string& name) {
    for (int i = 0; i < kAudioFxOrderCount; ++i) {
        if (name == audioFxOrderName(i)) {
            return i;
        }
    }
    return -1;
}

std::array<int, 3> audioFxOrderSteps(int order) {
    static const std::array<std::array<int, 3>, kAudioFxOrderCount> steps = {{{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}}};
    return order >= 0 && order < kAudioFxOrderCount ? steps[static_cast<size_t>(order)] : steps[0];
}

AudioFxChainSettings sanitisedFxChain(const AudioFxChainSettings& chain) {
    AudioFxChainSettings result;
    result.order = chain.order < kAudioFxOrderCount ? chain.order : 0;
    for (int i = 0; i < kAudioFxParamCount; ++i) {
        const AudioFxParam param = static_cast<AudioFxParam>(i);
        const float value = audioFxParamValue(chain, param);
        if (!setAudioFxParam(result, param, std::isfinite(value) ? value : audioFxParamInfo(param).fallback)) {
            setAudioFxParam(result, param, audioFxParamInfo(param).fallback);
        }
    }
    return result;
}

AudioFxSettings sanitisedFx(const AudioFxSettings& fx) {
    AudioFxSettings result;
    for (size_t i = 0; i < fx.groups.size(); ++i) {
        result.groups[i] = sanitisedFxChain(fx.groups[i]);
    }
    result.master = sanitisedFxChain(fx.master);
    for (size_t i = 0; i < fx.layers.size(); ++i) {
        result.layers[i] = sanitisedFxChain(fx.layers[i]);
    }
    return result;
}

float reverbDecaySeconds(float size) {
    const float clean = std::clamp(std::isfinite(size) ? size : 0.5f, 0.0f, 1.0f);
    return 0.2f * std::pow(30.0f, clean);
}

bool isValidAudioFxEvent(const AudioFxEvent& event) {
    return event.bus < kAudioFxBuses && static_cast<int>(event.param) < kAudioFxParamCount && std::isfinite(event.value);
}

bool audioFxEventFromUnit(int bus, AudioFxParam param, float unit, std::uint64_t frame, AudioFxEvent& out) {
    if (bus < 0 || bus >= kAudioFxBuses || static_cast<int>(param) < 0 || static_cast<int>(param) >= kAudioFxParamCount || !std::isfinite(unit)) {
        return false;
    }
    out.frame = frame;
    out.bus = static_cast<std::uint8_t>(bus);
    out.param = param;
    out.value = audioFxParamFromUnit(param, unit);
    return true;
}

bool AudioFxEventRing::push(const AudioFxEvent& event) {
    const std::uint64_t tail = tail_.load(std::memory_order_relaxed);
    const std::uint64_t head = head_.load(std::memory_order_acquire);
    if (tail - head >= kFxEventRingSize) {
        dropped_.fetch_add(1, std::memory_order_relaxed);
        return false;
    }
    slots_[static_cast<size_t>(tail % kFxEventRingSize)] = event;
    tail_.store(tail + 1, std::memory_order_release);
    return true;
}

bool AudioFxEventRing::pop(AudioFxEvent& event) {
    const std::uint64_t head = head_.load(std::memory_order_relaxed);
    const std::uint64_t tail = tail_.load(std::memory_order_acquire);
    if (head == tail) {
        return false;
    }
    event = slots_[static_cast<size_t>(head % kFxEventRingSize)];
    head_.store(head + 1, std::memory_order_release);
    return true;
}

size_t AudioFxEventRing::size() const {
    return static_cast<size_t>(tail_.load(std::memory_order_acquire) - head_.load(std::memory_order_acquire));
}

struct AudioFxChain::Impl {
    static constexpr size_t kScratchFrames = 2048;

    int rate = 48000;
    AudioFxChainSettings settings;
    Compressor compressor;
    Delay delay;
    Reverb reverb;
    unsigned long long nonFinite = 0;
    std::vector<float> dry;
    float bypassLevel = 1.0f;
    float bypassStep = 0.0f;
    std::uint8_t activeOrder = 0;

    float bypassTarget() const {
        return settings.bypass || settings.order != activeOrder ? 0.0f : 1.0f;
    }

    void configure(bool snap) {
        compressor.configure(settings.compressor, snap);
        delay.configure(settings.delay, snap);
        reverb.configure(settings.reverb, snap);
        if (snap) {
            activeOrder = settings.order;
            bypassLevel = bypassTarget();
        }
    }

    bool active() const {
        return compressor.active() || delay.active() || reverb.active();
    }

    void resetStates() {
        compressor.resetState();
        delay.resetState();
        reverb.resetState();
    }

    void processBlock(float* stereo, size_t frames) {
        for (size_t i = 0; i < frames * 2; ++i) {
            if (!std::isfinite(stereo[i])) {
                stereo[i] = 0.0f;
            }
        }
        std::memcpy(dry.data(), stereo, frames * 2 * sizeof(float));
        if (settings.order != activeOrder && bypassLevel <= 0.0f) {
            activeOrder = settings.order;
        }
        for (const int step : audioFxOrderSteps(activeOrder)) {
            if (step == 0) {
                compressor.process(stereo, frames);
            } else if (step == 1) {
                delay.process(stereo, frames);
            } else {
                reverb.process(stereo, frames);
            }
        }
        bool damaged = false;
        for (size_t i = 0; i < frames * 2; ++i) {
            if (!std::isfinite(stereo[i])) {
                stereo[i] = 0.0f;
                damaged = true;
            }
        }
        if (damaged) {
            ++nonFinite;
            resetStates();
        }
        const float target = bypassTarget();
        if (bypassLevel == target && target >= 1.0f) {
            return;
        }
        for (size_t n = 0; n < frames; ++n) {
            if (bypassLevel < target) {
                bypassLevel = std::min(target, bypassLevel + bypassStep);
            } else if (bypassLevel > target) {
                bypassLevel = std::max(target, bypassLevel - bypassStep);
            }
            if (bypassLevel >= 1.0f) {
                continue;
            }
            if (bypassLevel <= 0.0f) {
                stereo[2 * n] = dry[2 * n];
                stereo[2 * n + 1] = dry[2 * n + 1];
                continue;
            }
            const double angle = static_cast<double>(bypassLevel) * kPi * 0.5;
            const float keep = static_cast<float>(std::cos(angle));
            const float wet = static_cast<float>(std::sin(angle));
            stereo[2 * n] = dry[2 * n] * keep + stereo[2 * n] * wet;
            stereo[2 * n + 1] = dry[2 * n + 1] * keep + stereo[2 * n + 1] * wet;
        }
    }
};

AudioFxChain::AudioFxChain() : impl_(std::make_unique<Impl>()) {
    prepare(48000);
}

AudioFxChain::~AudioFxChain() = default;

void AudioFxChain::prepare(int rate) {
    Impl& s = *impl_;
    s.rate = clampedRate(rate);
    const double r = static_cast<double>(s.rate);
    s.compressor.prepare(r);
    s.delay.prepare(r);
    s.reverb.prepare(r);
    s.dry.assign(Impl::kScratchFrames * 2, 0.0f);
    s.bypassStep = static_cast<float>(1.0 / (static_cast<double>(kFxBypassRampSeconds) * r));
    s.configure(true);
}

void AudioFxChain::reset() {
    impl_->resetStates();
    impl_->configure(true);
}

void AudioFxChain::setSettings(const AudioFxChainSettings& settings, bool snap) {
    impl_->settings = sanitisedFxChain(settings);
    impl_->configure(snap);
}

bool AudioFxChain::setParam(AudioFxParam param, float value) {
    if (!setAudioFxParam(impl_->settings, param, value)) {
        return false;
    }
    impl_->configure(false);
    return true;
}

const AudioFxChainSettings& AudioFxChain::settings() const {
    return impl_->settings;
}

bool AudioFxChain::running() const {
    return impl_->active();
}

float AudioFxChain::reductionDb() const {
    return impl_->compressor.reductionDb();
}

unsigned long long AudioFxChain::nonFiniteBlocks() const {
    return impl_->nonFinite;
}

size_t AudioFxChain::memoryBytes() const {
    return impl_->delay.memoryBytes() + impl_->reverb.memoryBytes();
}

int AudioFxChain::rate() const {
    return impl_->rate;
}

void AudioFxChain::process(float* stereo, size_t frames) {
    Impl& s = *impl_;
    if (frames == 0) {
        return;
    }
    if (!s.active()) {
        s.activeOrder = s.settings.order;
        s.bypassLevel = s.bypassTarget();
        return;
    }
    while (frames > 0) {
        const size_t n = std::min(frames, Impl::kScratchFrames);
        s.processBlock(stereo, n);
        stereo += n * 2;
        frames -= n;
    }
}

}
