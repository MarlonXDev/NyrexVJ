#include "audio/audio_analyzer.hpp"
#include "audio/lanes.hpp"
#include "audio/pitch_detect.hpp"
#include "audio/sample_math.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr float kLowFrequency = 30.0f;
constexpr float kHighFrequency = 16000.0f;
constexpr double kStepsPerSecond = 187.5;
constexpr double kMaxPendingSeconds = 0.4;
constexpr double kLeadWindow = 1.0;
constexpr double kReferenceStep = 1.0 / 60.0;
constexpr double kAutoTarget = 0.0398;
constexpr float kAutoLowest = 0.1f;
constexpr float kAutoHighest = 31.6f;
constexpr double kHeardPower = 1.0e-6;
constexpr std::uint64_t kPitchEvery = 4;
constexpr float kClassicTrust = 0.55f;
constexpr size_t kTrustIntervals = 4;
constexpr double kQuickInterval = 0.33;
constexpr float kKickTop = 200.0f;
constexpr float kShownTop = 10000.0f;
constexpr size_t kLevelWindow = 1024;

float highestIn(const float* first, const float* last) {
    float highest = 0.0f;
    if (last - first >= 8) {
        Lanes4 lanes = Lanes4::load(first);
        for (first += 4; last - first >= 4; first += 4) {
            lanes = higher(lanes, Lanes4::load(first));
        }
        highest = std::max(highest, highestOf(lanes));
    }
    for (; first < last; ++first) {
        highest = std::max(highest, *first);
    }
    return highest;
}

}

float AudioFeatures::band(int index) const {
    switch (index) {
    case 1:
        return bass;
    case 2:
        return mid;
    case 3:
        return high;
    case 4:
        return level;
    case 5:
        return kick;
    default:
        return 0.0f;
    }
}

float AudioInputBands::band(int input, int index) const {
    if (input < 0 || input >= kAudioInputMax || index < 1 || index > kInputBandCount) {
        return 0.0f;
    }
    if (!active[static_cast<size_t>(input)]) {
        return 0.0f;
    }
    return value[static_cast<size_t>(input)][static_cast<size_t>(index - 1)];
}

AudioFeatures virtualAudio(double beat, double time) {
    AudioFeatures f;
    f.active = false;
    const float phase = static_cast<float>(beat - std::floor(beat));
    f.kick = std::exp(-phase * 5.0f);
    f.bass = 0.35f + 0.65f * f.kick;
    f.mid = 0.45f + 0.2f * std::sin(static_cast<float>(time) * 1.7f) + 0.15f * f.kick;
    const float offPhase = std::fabs(phase - 0.5f);
    f.high = 0.3f + 0.35f * std::exp(-offPhase * 10.0f);
    const double whole = std::floor(beat);
    f.snare = whole - 2.0 * std::floor(whole * 0.5) > 0.5 ? std::exp(-phase * 6.0f) : 0.0f;
    f.hat = std::exp(-(phase < 0.5f ? phase + 0.5f : phase - 0.5f) * 10.0f);
    f.level = 0.4f + 0.4f * f.kick;
    f.bpm = 0.0f;
    for (int i = 0; i < kSpectrumBins; ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(kSpectrumBins - 1);
        float base = std::pow(1.0f - x, 0.7f) * 0.55f;
        float wobble = 0.55f + 0.45f * std::sin(static_cast<float>(time) * 2.3f + static_cast<float>(i) * 0.55f);
        float pulse = f.kick * std::exp(-x * 5.0f) * 0.6f;
        f.spectrum[static_cast<size_t>(i)] = std::clamp(base * wobble + pulse, 0.0f, 1.0f);
    }
    for (int i = 0; i < kWaveSamples; ++i) {
        const float x = static_cast<float>(i) / static_cast<float>(kWaveSamples - 1);
        float v = std::sin(x * 6.2831853f * 3.0f + static_cast<float>(time) * 4.0f) * (0.18f + 0.22f * f.kick) + std::sin(x * 6.2831853f * 11.0f - static_cast<float>(time) * 7.0f) * 0.06f * f.mid;
        f.wave[static_cast<size_t>(i)] = std::clamp(0.5f + v, 0.0f, 1.0f);
    }
    return f;
}

AudioAnalyzer::AudioAnalyzer() {
    ring_.assign(kFftSize, 0.0f);
    configure(48000);
}

void AudioAnalyzer::configure(int sampleRate) {
    const int rate = std::max(8000, sampleRate);
    if (rate != sampleRate_ || hopSamples_.empty()) {
        sampleRate_ = rate;
        hop_ = static_cast<size_t>(std::max(48L, std::lround(static_cast<double>(rate) / kStepsPerSecond)));
        hopSamples_.assign(hop_, 0.0f);
        pending_.clear();
        pendingHead_ = 0;
        powers_.configure(rate);
    }
    const float nyquist = static_cast<float>(sampleRate_) * 0.5f;
    const float top = std::min(kHighFrequency, nyquist * 0.95f);
    const float ratio = top / kLowFrequency;
    const auto mel = [](float f) { return 2595.0f * std::log10(1.0f + f / 700.0f); };
    const float melLow = mel(kLowFrequency);
    const float melTop = mel(top);
    const auto frequencyAt = [&](float t) {
        if (scale_ == 1) {
            return kLowFrequency + (top - kLowFrequency) * t;
        }
        if (scale_ == 2) {
            return 700.0f * (std::pow(10.0f, (melLow + (melTop - melLow) * t) / 2595.0f) - 1.0f);
        }
        return kLowFrequency * std::pow(ratio, t);
    };
    for (int i = 0; i <= kSpectrumBins; ++i) {
        float frequency = frequencyAt(static_cast<float>(i) / static_cast<float>(kSpectrumBins));
        float position = frequency * static_cast<float>(kFftSize) / static_cast<float>(sampleRate_);
        binEdges_[static_cast<size_t>(i)] = std::clamp(static_cast<int>(std::floor(position)), 1, kFftSize / 2 - 1);
    }
    for (int i = 0; i < kSpectrumBins; ++i) {
        binFrequency_[static_cast<size_t>(i)] = frequencyAt((static_cast<float>(i) + 0.5f) / static_cast<float>(kSpectrumBins));
    }
    narrowBins_.clear();
    highestBin_ = 0;
    for (size_t i = 0; i < binFrequency_.size(); ++i) {
        highestBin_ = std::max(highestBin_, static_cast<size_t>(std::max(binEdges_[i], binEdges_[i + 1])));
        if (binEdges_[i + 1] <= binEdges_[i]) {
            const float position = binFrequency_[i] * static_cast<float>(kFftSize) / static_cast<float>(sampleRate_);
            const int lower = std::clamp(static_cast<int>(std::floor(position)), 0, kFftSize / 2 - 1);
            narrowBins_.push_back({static_cast<std::int16_t>(i), static_cast<std::int16_t>(lower), position - static_cast<float>(lower)});
            highestBin_ = std::max(highestBin_, static_cast<size_t>(lower) + 1);
        }
    }
    updateBandBins();
    updatePaces();
}

void AudioAnalyzer::updateBandBins() {
    const auto below = [this](float frequency) { return static_cast<size_t>(std::lower_bound(binFrequency_.begin(), binFrequency_.end(), frequency) - binFrequency_.begin()); };
    lowBins_ = below(crossLow_);
    midBins_ = below(crossHigh_);
    kickBins_ = below(kKickTop);
    shownBins_ = below(kShownTop);
}

void AudioAnalyzer::updatePaces() {
    const double dt = hopSeconds();
    const float seconds = static_cast<float>(dt);
    paces_.loudStart = 1.0 - std::exp(-dt / 0.4);
    paces_.loudUp = 1.0 - std::exp(-dt / 1.5);
    paces_.loudDown = 1.0 - std::exp(-dt / 30.0);
    paces_.gain = static_cast<float>(1.0 - std::exp(-dt / 0.4));
    paces_.snare = static_cast<float>(std::exp(-dt * 6.0));
    paces_.hat = static_cast<float>(std::exp(-dt * 10.0));
    paces_.kick = std::exp(-seconds * 5.0f);
    paces_.agcUp = 1.0f - std::exp(-8.0f * seconds);
    paces_.agcDown = 1.0f - std::exp(-0.15f * seconds);
    paces_.attack = 1.0f - std::exp(-seconds / 0.012f);
    paces_.release = 1.0f - std::exp(-seconds / (0.04f + std::clamp(smoothing_, 0.0f, 1.0f) * 0.3f));
    paces_.flux = 1.0f - std::exp(-seconds / 0.8f);
    paces_.onsetPeak = std::exp(-seconds / 4.0f);
    paces_.onsetStrength = std::exp(-seconds * 8.0f);
    paces_.pitch = 1.0f - std::exp(-static_cast<float>(dt * static_cast<double>(kPitchEvery)) / 0.05f);
    paces_.forgetTempo = static_cast<float>(std::exp(-dt * 1.2));
}

void AudioAnalyzer::setSmoothing(float smoothing) {
    if (smoothing != smoothing_) {
        smoothing_ = smoothing;
        updatePaces();
    }
}

void AudioAnalyzer::setScale(int scale) {
    const int clean = std::clamp(scale, 0, 2);
    if (clean == scale_) {
        return;
    }
    scale_ = clean;
    configure(sampleRate_);
}

void AudioAnalyzer::reset() {
    std::fill(ring_.begin(), ring_.end(), 0.0f);
    writeIndex_ = 0;
    pending_.clear();
    pendingHead_ = 0;
    arrived_ = 0;
    silentRun_ = 0;
    stepCount_ = 0;
    wall_ = 0.0;
    leadNow_ = 0.0;
    leadBefore_ = 0.0;
    leadFor_ = 0.0;
    leadKnown_ = false;
    gaps_.reset();
    autoGain_ = 1.0f;
    loudness_ = 0.0;
    heardFor_ = 0.0;
    powers_.reset();
    drums_.reset();
    sections_.reset();
    agcPeak_ = 0.5f;
    lowPast_.fill(0.0f);
    fluxMean_ = 0.0f;
    fluxDeviation_ = 0.0f;
    clock_ = 0.0;
    lastBeatTime_ = -10.0;
    intervals_.clear();
    bpmSmoothed_ = 0.0f;
    tracker_.reset();
    rawPast_ = {};
    rawAt_ = 0;
    onsetOlder_ = 0.0f;
    onsetPrevious_ = 0.0f;
    onsetThresholdPrevious_ = 0.0f;
    previousTime_ = 0.0;
    humpStart_ = 0.0;
    inHump_ = false;
    onsetMean_ = 0.0f;
    onsetDeviation_ = 0.0f;
    onsetPeak_ = 0.0f;
    lastOnsetTime_ = -10.0;
    lastOnsetAt_ = 0.0;
    bool active = features_.active;
    features_ = AudioFeatures{};
    features_.active = active;
}

void AudioAnalyzer::push(const float* mono, size_t count) {
    if (mono == nullptr || count == 0) {
        return;
    }
    pending_.insert(pending_.end(), mono, mono + count);
    arrived_ += count;
}

void AudioAnalyzer::setEventSensitivity(float sensitivity) {
    drums_.setSensitivity(sensitivity);
    sections_.setSensitivity(sensitivity);
}

void AudioAnalyzer::setTempoRange(TempoRange range) {
    if (range == range_) {
        return;
    }
    range_ = range;
    intervals_.clear();
    bpmSmoothed_ = 0.0f;
    tracker_.setRange(range);
}

void AudioAnalyzer::setBeatFold(BeatFold fold) {
    fold_ = fold;
    tracker_.setFold(fold);
}

bool AudioAnalyzer::settled() const {
    return !features_.active && silentRun_ >= static_cast<size_t>(sampleRate_) * 3;
}

void AudioAnalyzer::fillGaps(double dt) {
    size_t silent = 0;
    if (features_.active) {
        silent = gaps_.advance(dt, arrived_, sampleRate_);
    } else if (arrived_ == 0) {
        silent = static_cast<size_t>(dt * static_cast<double>(sampleRate_));
    }
    arrived_ = 0;
    if (silent > 0) {
        pending_.insert(pending_.end(), silent, 0.0f);
    }
    const size_t limit = static_cast<size_t>(kMaxPendingSeconds * static_cast<double>(sampleRate_));
    const size_t waiting = pending_.size() - pendingHead_;
    if (waiting > limit) {
        pendingHead_ += waiting - limit;
        clock_ += static_cast<double>(waiting - limit) / static_cast<double>(sampleRate_);
    }
}

void AudioAnalyzer::takeHop() {
    cleanSamples(pending_.data() + pendingHead_, hopSamples_.data(), hop_);
    size_t silent = 0;
    while (silent < hop_ && hopSamples_[hop_ - 1 - silent] == 0.0f) {
        ++silent;
    }
    silentRun_ = silent == hop_ ? silentRun_ + hop_ : silent;
    for (size_t done = 0; done < hop_;) {
        const size_t part = std::min(hop_ - done, ring_.size() - writeIndex_);
        std::copy_n(hopSamples_.data() + done, part, ring_.data() + writeIndex_);
        writeIndex_ = (writeIndex_ + part) % ring_.size();
        done += part;
    }
    pendingHead_ += hop_;
}

void AudioAnalyzer::trackLoudness(double power, double dt) {
    if (power > kHeardPower) {
        heardFor_ += dt;
        loudness_ += (power - loudness_) * (heardFor_ < 2.0 ? paces_.loudStart : (power > loudness_ ? paces_.loudUp : paces_.loudDown));
    }
    if (heardFor_ > 0.2 && loudness_ > kHeardPower) {
        const float wanted = std::clamp(static_cast<float>(std::sqrt(kAutoTarget / loudness_)), kAutoLowest, kAutoHighest);
        autoGain_ += (wanted - autoGain_) * paces_.gain;
    }
    totalGain_ = gain_ * autoGain();
}

void AudioAnalyzer::trackSections(const BandPower& power, double dt) {
    const DrumHits hits = drums_.step(power, dt);
    const SectionState& section = sections_.step(power, hits.accent, dt);
    features_.snare *= paces_.snare;
    features_.hat *= paces_.hat;
    if (hits.snare > 0.0f) {
        features_.snare = std::max(features_.snare, hits.snare);
        features_.snareNow = true;
    }
    if (hits.hat > 0.0f) {
        features_.hat = std::max(features_.hat, hits.hat);
        features_.hatNow = true;
    }
    features_.buildUp = section.buildUp;
    features_.breakdown = section.breakdown;
    features_.drop = section.drop;
    features_.dropNow = features_.dropNow || section.dropNow;
    features_.breakdownNow = features_.breakdownNow || section.breakdownNow;
    features_.buildUpNow = features_.buildUpNow || section.buildUpNow;
}

void AudioAnalyzer::computeSpectrum() {
    if (silentRun_ >= static_cast<size_t>(kFftSize)) {
        rawSpectrum_.fill(0.0f);
        return;
    }
    const float* const power = PowerSpectrum::measure(ring_.data(), writeIndex_, totalGain_, highestBin_);
    constexpr float kScale = 4.0f / static_cast<float>(kFftSize);
    std::array<float, kSpectrumBins> peaks;
    for (size_t i = 0; i < peaks.size(); ++i) {
        peaks[i] = highestIn(power + binEdges_[i], power + binEdges_[i + 1] + 1);
    }
    const Lanes4 scale = Lanes4::all(kScale);
    for (size_t i = 0; i < peaks.size(); i += 4) {
        (root(Lanes4::load(peaks.data() + i)) * scale).store(peaks.data() + i);
    }
    for (const BinPart& part : narrowBins_) {
        const float below = std::sqrt(power[part.lower]) * kScale;
        const float above = std::sqrt(power[part.lower + 1]) * kScale;
        peaks[static_cast<size_t>(part.bin)] = below * (1.0f - part.share) + above * part.share;
    }
    loudnessLevels(peaks.data(), rawSpectrum_.data(), peaks.size());
}

void AudioAnalyzer::setImproved(bool improved) {
    if (improved_ == improved) {
        return;
    }
    improved_ = improved;
    tracker_.reset();
    onsetOlder_ = 0.0f;
    onsetPrevious_ = 0.0f;
    onsetThresholdPrevious_ = 0.0f;
    onsetMean_ = 0.0f;
    onsetDeviation_ = 0.0f;
    onsetPeak_ = 0.0f;
    lastOnsetTime_ = -10.0;
    features_.beatConfidence = 0.0f;
    features_.beatPhase = -1.0f;
    features_.onsetStrength = 0.0f;
    features_.tracking = false;
}

void AudioAnalyzer::setCrossovers(float low, float high) {
    crossLow_ = std::clamp(low, 60.0f, 400.0f);
    crossHigh_ = std::clamp(high, crossLow_ + 200.0f, 6000.0f);
    updateBandBins();
}

void AudioAnalyzer::setLatency(double seconds) {
    tracker_.setLatency(std::clamp(seconds, -0.5, 0.5));
}

void AudioAnalyzer::detectBeat(float lowEnergy, bool emit) {
    float& past = lowPast_[stepCount_ % kLag];
    const float flux = std::max(0.0f, lowEnergy - past);
    past = lowEnergy;
    const float deviation = std::fabs(flux - fluxMean_);
    fluxMean_ += (flux - fluxMean_) * paces_.flux;
    fluxDeviation_ += (deviation - fluxDeviation_) * paces_.flux;

    const float factor = 1.0f + (1.0f - std::clamp(sensitivity_, 0.0f, 1.0f)) * 3.0f;
    const float threshold = fluxMean_ + fluxDeviation_ * factor + 0.015f;
    if (flux > threshold && lowEnergy > 0.04f && clock_ - lastBeatTime_ > 0.27) {
        if (lastBeatTime_ > 0.0) {
            double interval = clock_ - lastBeatTime_;
            if (interval < 1.6) {
                intervals_.push_back(interval);
                while (intervals_.size() > 24) {
                    intervals_.pop_front();
                }
            } else {
                intervals_.clear();
            }
        }
        lastBeatTime_ = clock_;
        if (emit) {
            features_.beatNow = true;
            features_.kick = 1.0f;
            features_.beatCount += 1;
            lastBeatAt_ = clock_;
        }
        estimateTempo();
    }
}

void AudioAnalyzer::detectOnsets(double dt, bool active) {
    std::array<float, kSpectrumBins>& past = rawPast_[rawAt_];
    rawAt_ = (rawAt_ + 1) % kLag;
    const size_t ends[4] = {0, lowBins_, midBins_, past.size()};
    const float weights[3] = {1.0f, 0.6f, 0.4f};
    float onset = 0.0f;
    for (size_t band = 0; band < 3; ++band) {
        float flux = 0.0f;
        for (size_t i = ends[band]; i < ends[band + 1]; ++i) {
            flux += std::max(0.0f, rawSpectrum_[i] - past[i]);
        }
        if (ends[band + 1] > ends[band]) {
            onset += weights[band] * flux / static_cast<float>(ends[band + 1] - ends[band]);
        }
    }
    past = rawSpectrum_;
    onset *= static_cast<float>(kReferenceStep / (dt * static_cast<double>(kLag)));
    const float deviation = std::fabs(onset - onsetMean_);
    onsetMean_ += (onset - onsetMean_) * paces_.flux;
    onsetDeviation_ += (deviation - onsetDeviation_) * paces_.flux;
    onsetPeak_ = std::max(onset, onsetPeak_ * paces_.onsetPeak);
    const float factor = 1.0f + (1.0f - std::clamp(sensitivity_, 0.0f, 1.0f)) * 3.0f;
    const float threshold = onsetMean_ + onsetDeviation_ * factor + 0.01f;

    features_.onsetStrength *= paces_.onsetStrength;
    const double now = clock_;
    if (onset > threshold) {
        if (!inHump_) {
            inHump_ = true;
            const float rise = onset - onsetPrevious_;
            const double fraction = rise > 1e-9f ? std::clamp(static_cast<double>((threshold - onsetPrevious_) / rise), 0.0, 1.0) : 1.0;
            humpStart_ = previousTime_ + fraction * (now - previousTime_);
        }
    } else {
        inHump_ = false;
    }
    const bool peak = onsetPrevious_ > onsetThresholdPrevious_ && onsetPrevious_ >= onsetOlder_ && onsetPrevious_ > onset;
    if (active && peak && previousTime_ - lastOnsetTime_ > 0.1) {
        const float strength = std::clamp(onsetPrevious_ / std::max(onsetPeak_, 0.02f), 0.0f, 1.0f);
        if (strength >= 0.15f) {
            lastOnsetTime_ = previousTime_;
            lastOnsetAt_ = humpStart_;
            features_.onsetStrength = std::max(features_.onsetStrength, strength);
            tracker_.addOnset(humpStart_, strength);
        }
    }
    onsetOlder_ = onsetPrevious_;
    onsetPrevious_ = onset;
    onsetThresholdPrevious_ = threshold;
    previousTime_ = now;
}

void AudioAnalyzer::estimateTempo() {
    if (intervals_.size() < 6) {
        return;
    }
    const TempoLimits limits = tempoLimits(range_);
    double shortest = 60.0 / limits.high * 0.985;
    if (range_ == TempoRange::Auto) {
        const auto quick = std::count_if(intervals_.begin(), intervals_.end(), [](double interval) { return interval < kQuickInterval; });
        if (static_cast<double>(quick) < static_cast<double>(intervals_.size()) * 0.9) {
            shortest = kQuickInterval;
        }
    }
    const double longest = 60.0 / limits.low;
    std::vector<double> folded;
    folded.reserve(intervals_.size());
    for (double interval : intervals_) {
        double value = interval;
        while (value < shortest) {
            value *= 2.0;
        }
        while (value > longest) {
            value *= 0.5;
        }
        folded.push_back(value);
    }
    std::vector<double> sorted = folded;
    std::sort(sorted.begin(), sorted.end());
    const double median = sorted[sorted.size() / 2];
    size_t agree = 0;
    for (double value : folded) {
        if (std::fabs(value - median) < median * 0.07) {
            ++agree;
        }
    }
    const float confidence = static_cast<float>(agree) / static_cast<float>(folded.size());
    const float bpm = static_cast<float>(60.0 / median);
    features_.bpmConfidence = confidence;
    if (confidence < 0.5f) {
        return;
    }
    if (bpmSmoothed_ <= 0.0f || std::fabs(bpm - bpmSmoothed_) > bpmSmoothed_ * 0.08f) {
        bpmSmoothed_ = bpm;
    } else {
        bpmSmoothed_ += (bpm - bpmSmoothed_) * 0.25f;
    }
    features_.bpm = bpmSmoothed_ * static_cast<float>(beatFoldFactor(fold_));
}

void AudioAnalyzer::trackPitch(float levelValue) {
    const size_t pitchWindow = std::min(ring_.size(), static_cast<size_t>(std::max(1, sampleRate_ / 12000)) * 600u);
    pitchScratch_.resize(pitchWindow);
    const size_t source = (writeIndex_ + ring_.size() - pitchWindow) % ring_.size();
    const size_t beforeEnd = std::min(pitchWindow, ring_.size() - source);
    scaleSamples(ring_.data() + source, pitchScratch_.data(), beforeEnd, totalGain_);
    scaleSamples(ring_.data(), pitchScratch_.data() + beforeEnd, pitchWindow - beforeEnd, totalGain_);
    const PitchResult found = levelValue > 0.15f ? detectPitch(pitchScratch_.data(), pitchScratch_.size(), sampleRate_) : PitchResult{};
    if (found.hz > 0.0f && found.clarity >= 0.75f) {
        features_.pitch += (pitchPosition(found.hz) - features_.pitch) * paces_.pitch;
        features_.note = noteInOctave(found.hz);
    }
    features_.pitchClarity = found.clarity;
}

void AudioAnalyzer::updateTrust() {
    if (sections_.state().lowsMissing || sections_.state().inBreakdown) {
        features_.beatTrust = 0.0f;
        return;
    }
    if (improved_ && features_.tracking) {
        features_.beatTrust = features_.beatConfidence >= 0.3f ? features_.beatConfidence : 0.0f;
        return;
    }
    if (features_.bpmConfidence < kClassicTrust || bpmSmoothed_ <= 0.0f || intervals_.size() < kTrustIntervals) {
        features_.beatTrust = 0.0f;
        return;
    }
    const double period = 60.0 / static_cast<double>(bpmSmoothed_);
    int fitting = 0;
    for (size_t i = intervals_.size() - kTrustIntervals; i < intervals_.size(); ++i) {
        const double beats = std::max(1.0, std::round(intervals_[i] / period));
        fitting += std::fabs(intervals_[i] - beats * period) < period * 0.1 ? 1 : 0;
    }
    features_.beatTrust = fitting == static_cast<int>(kTrustIntervals) ? features_.bpmConfidence : 0.0f;
}

void AudioAnalyzer::advance(double dt) {
    dt = std::clamp(dt, 0.0001, 0.25);
    features_.beatNow = false;
    features_.snareNow = false;
    features_.hatNow = false;
    features_.dropNow = false;
    features_.breakdownNow = false;
    features_.buildUpNow = false;
    wall_ += dt;
    fillGaps(dt);
    for (size_t steps = 0; steps < kMaxSteps && pending_.size() - pendingHead_ >= hop_; ++steps) {
        takeHop();
        step();
    }
    if (pendingHead_ > 0) {
        showWave();
        pending_.erase(pending_.begin(), pending_.begin() + static_cast<std::ptrdiff_t>(std::min(pendingHead_, pending_.size())));
        pendingHead_ = 0;
    }
    const double lead = clock_ - wall_;
    leadFor_ += dt;
    if (!leadKnown_ || leadFor_ >= kLeadWindow) {
        leadBefore_ = leadKnown_ ? leadNow_ : lead;
        leadNow_ = lead;
        leadFor_ = 0.0;
        leadKnown_ = true;
    }
    leadNow_ = std::max(leadNow_, lead);
    if (features_.beatNow) {
        features_.beatAge = std::max(0.0, clock_ - lastBeatAt_) + std::clamp(std::max(leadNow_, leadBefore_) - lead, 0.0, 0.5);
    }
}

void AudioAnalyzer::showWave() {
    for (size_t i = 0; i < features_.wave.size(); ++i) {
        const size_t source = (writeIndex_ + ring_.size() - (features_.wave.size() - i) * 4) % ring_.size();
        features_.wave[i] = std::clamp(ring_[source] * totalGain_ * 0.5f + 0.5f, 0.0f, 1.0f);
    }
}

float AudioAnalyzer::recentRms() const {
    const size_t first = (writeIndex_ + ring_.size() - kLevelWindow) % ring_.size();
    const size_t beforeEnd = std::min(kLevelWindow, ring_.size() - first);
    const float sum = squareSum(ring_.data() + first, beforeEnd) + squareSum(ring_.data(), kLevelWindow - beforeEnd);
    return std::sqrt(sum / static_cast<float>(kLevelWindow));
}

void AudioAnalyzer::step() {
    const double dt = hopSeconds();
    clock_ += dt;
    ++stepCount_;
    const BandPower power = powers_.measure(hopSamples_.data(), hop_);
    trackLoudness(power.full, dt);
    computeSpectrum();

    const float peak = highestIn(rawSpectrum_.data(), rawSpectrum_.data() + rawSpectrum_.size());
    agcPeak_ += (peak - agcPeak_) * (peak > agcPeak_ ? paces_.agcUp : paces_.agcDown);
    const float agc = 1.0f / std::max(0.45f, agcPeak_);

    const auto follow = [this](float& shown, float value) { shown += (value - shown) * (value > shown ? paces_.attack : paces_.release); };
    std::array<float, kSpectrumBins> values;
    const Lanes4 loud = Lanes4::all(agc);
    const Lanes4 none = Lanes4::all(0.0f);
    const Lanes4 full = Lanes4::all(1.0f);
    const Lanes4 attack = Lanes4::all(paces_.attack);
    const Lanes4 release = Lanes4::all(paces_.release);
    for (size_t i = 0; i < values.size(); i += 4) {
        const Lanes4 value = lower(higher(Lanes4::load(rawSpectrum_.data() + i) * loud, none), full);
        const Lanes4 shown = Lanes4::load(features_.spectrum.data() + i);
        (shown + (value - shown) * whereAbove(value, shown, attack, release)).store(features_.spectrum.data() + i);
        value.store(values.data() + i);
    }
    const float* const lowEnd = values.data() + std::min(lowBins_, shownBins_);
    const float* const midEnd = values.data() + std::min(midBins_, shownBins_);
    follow(features_.bass, highestIn(values.data(), lowEnd));
    follow(features_.mid, highestIn(lowEnd, midEnd));
    follow(features_.high, highestIn(midEnd, values.data() + shownBins_));

    const float rawRms = recentRms();
    const float levelValue = std::clamp((20.0f * std::log10(rawRms * totalGain_ + 1e-7f) + 60.0f) / 55.0f, 0.0f, 1.0f);
    follow(features_.level, levelValue);

    if (pitchWanted_ && stepCount_ % kPitchEvery == 0) {
        trackPitch(levelValue);
    }

    float lowEnergy = 0.0f;
    for (size_t i = 0; i < kickBins_; ++i) {
        lowEnergy += rawSpectrum_[i];
    }
    lowEnergy = kickBins_ > 0 ? lowEnergy / static_cast<float>(kickBins_) : 0.0f;
    features_.kick *= paces_.kick;
    trackSections(power, dt);
    if (!improved_) {
        detectBeat(lowEnergy, true);
        if (clock_ - lastBeatTime_ > 4.0) {
            features_.bpmConfidence *= paces_.forgetTempo;
        }
        updateTrust();
        return;
    }
    const bool heard = rawRms * gain_ > 0.0015f;
    tracker_.setHold(sections_.state().lowsMissing || sections_.state().inBreakdown, clock_);
    detectOnsets(dt, heard);
    const int grid = tracker_.advance(clock_, heard);
    const TrackerState& tracked = tracker_.state();
    detectBeat(lowEnergy, !tracked.locked);
    if (tracked.locked && grid > 0) {
        features_.beatNow = true;
        features_.kick = 1.0f;
        features_.beatCount += 1;
        lastBeatAt_ = tracker_.lastBeatTime();
    }
    features_.tracking = tracked.locked;
    features_.beatPhase = tracked.phase;
    features_.beatConfidence = tracked.beatConfidence;
    if (tracked.hasTempo) {
        features_.bpm = tracked.bpm;
        features_.bpmConfidence = tracked.tempoConfidence;
    } else {
        features_.bpm = 0.0f;
        features_.bpmConfidence = 0.0f;
    }
    updateTrust();
}

}
