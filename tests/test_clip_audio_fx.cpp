#include "check.hpp"

#include "audio/clip_audio_driver.hpp"
#include "audio/clip_audio_fx.hpp"
#include "audio/clip_audio_mixer.hpp"
#include "audio/clip_audio_source.hpp"
#include "audio/clip_audio_types.hpp"
#include "audio/clip_audio_voice.hpp"
#include "core/composition.hpp"
#include "core/preset.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

using namespace nvj;

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kMostYardsticks = 6.0;

std::vector<float> sineStereo(double hz, double rate, size_t frames, float amplitude) {
    std::vector<float> out(frames * 2);
    for (size_t i = 0; i < frames; ++i) {
        const float v = amplitude * static_cast<float>(std::sin(2.0 * kPi * hz * static_cast<double>(i) / rate));
        out[2 * i] = v;
        out[2 * i + 1] = v;
    }
    return out;
}

std::vector<float> noiseStereo(size_t frames, float amplitude, unsigned seed, bool mono) {
    std::vector<float> out(frames * 2);
    unsigned state = seed;
    const auto next = [&state]() {
        state = state * 1664525u + 1013904223u;
        return static_cast<float>((state >> 8) & 0xffff) / 32768.0f - 1.0f;
    };
    for (size_t i = 0; i < frames; ++i) {
        const float l = amplitude * next();
        const float r = mono ? l : amplitude * next();
        out[2 * i] = l;
        out[2 * i + 1] = r;
    }
    return out;
}

std::uint64_t hashOf(const std::vector<float>& data) {
    std::uint64_t hash = 1469598103934665603ull;
    const unsigned char* bytes = reinterpret_cast<const unsigned char*>(data.data());
    for (size_t i = 0; i < data.size() * sizeof(float); ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ull;
    }
    return hash;
}

bool sameBits(const std::vector<float>& a, const std::vector<float>& b) {
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

bool allFinite(const std::vector<float>& data) {
    for (const float v : data) {
        if (!std::isfinite(v)) {
            return false;
        }
    }
    return true;
}

size_t subnormals(const std::vector<float>& data) {
    size_t count = 0;
    for (const float v : data) {
        if (std::fpclassify(v) == FP_SUBNORMAL) {
            ++count;
        }
    }
    return count;
}

double maxStep(const std::vector<float>& data, size_t from, size_t to) {
    double worst = 0.0;
    for (size_t i = std::max<size_t>(from, 1); i < to && 2 * i < data.size(); ++i) {
        worst = std::max(worst, static_cast<double>(std::fabs(data[2 * i] - data[2 * (i - 1)])));
    }
    return worst;
}

double energy(const std::vector<float>& data, size_t from, size_t to) {
    double sum = 0.0;
    for (size_t i = from; i < to && 2 * i < data.size(); ++i) {
        sum += static_cast<double>(data[2 * i]) * static_cast<double>(data[2 * i]);
    }
    return sum;
}

double toDb(double ratio) {
    return 20.0 * std::log10(std::max(ratio, 1.0e-12));
}

class BlockTimes {
public:
    explicit BlockTimes(size_t blocks) : best_(blocks, 1.0e9) {}

    template <typename Work>
    void measure(size_t block, Work&& work) {
        const auto begin = std::chrono::steady_clock::now();
        work();
        best_[block] = std::min(best_[block], std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count());
    }

    double seconds() const {
        return std::accumulate(best_.begin(), best_.end(), 0.0);
    }

private:
    std::vector<double> best_;
};

class Yardstick {
public:
    Yardstick() {
        for (size_t i = 0; i < 16; ++i) {
            lines_.push_back({std::vector<float>(1201 + 100 * i, 0.0f), 0, 0.0f});
        }
    }

    void process(std::vector<float>& stereo) {
        for (size_t n = 0; n + 1 < stereo.size(); n += 2) {
            const float level = std::max(std::fabs(stereo[n]), std::fabs(stereo[n + 1]));
            const float gain = std::exp(0.05f * std::log10(level + 1.0e-6f));
            float sum = 0.0f;
            for (Line& line : lines_) {
                const float out = line.buffer[line.position];
                line.filter = 0.6f * out + 0.4f * line.filter;
                line.buffer[line.position] = 0.3f * stereo[n] + 0.6f * line.filter;
                line.position = line.position + 1 == line.buffer.size() ? 0 : line.position + 1;
                sum += out;
            }
            stereo[n] = gain * sum;
            stereo[n + 1] = -gain * sum;
        }
    }

private:
    struct Line {
        std::vector<float> buffer;
        size_t position;
        float filter;
    };

    std::vector<Line> lines_;
};

void processInBlocks(AudioFxChain& chain, std::vector<float>& data, size_t block) {
    const size_t frames = data.size() / 2;
    for (size_t at = 0; at < frames; at += block) {
        chain.process(data.data() + at * 2, std::min(block, frames - at));
    }
}

struct Change {
    size_t frame;
    AudioFxParam param;
    float value;
};

void processWithChanges(AudioFxChain& chain, std::vector<float>& data, size_t block, const std::vector<Change>& changes) {
    const size_t frames = data.size() / 2;
    size_t at = 0;
    size_t next = 0;
    while (at < frames) {
        while (next < changes.size() && changes[next].frame <= at) {
            chain.setParam(changes[next].param, changes[next].value);
            ++next;
        }
        size_t end = std::min(frames, at + block);
        if (next < changes.size()) {
            end = std::min(end, changes[next].frame);
        }
        chain.process(data.data() + at * 2, end - at);
        at = end;
    }
}

AudioFxChainSettings everythingOn() {
    AudioFxChainSettings s;
    s.compressor.enabled = true;
    s.compressor.thresholdDb = -20.0f;
    s.compressor.ratio = 4.0f;
    s.compressor.mix = 1.0f;
    s.delay.enabled = true;
    s.delay.timeMs = 37.3f;
    s.delay.feedback = 0.4f;
    s.delay.mix = 0.5f;
    s.reverb.enabled = true;
    s.reverb.size = 0.4f;
    s.reverb.mix = 0.4f;
    return s;
}

void testSettings() {
    const AudioFxChainSettings defaults;
    CHECK(defaults.isDefault());
    CHECK(AudioFxSettings{}.isDefault());
    CHECK(!defaults.bypass);
    CHECK(!defaults.compressor.enabled && !defaults.delay.enabled && !defaults.reverb.enabled);
    CHECK(kAudioFxBuses == 25 && kAudioFxMasterBus == 8 && kAudioFxGroupBuses == kClipAudioGroups && kAudioFxLayerBusBase == 9 && kAudioFxLayerBuses == kClipAudioLayers);

    for (int i = 0; i < kAudioFxParamCount; ++i) {
        const AudioFxParam param = static_cast<AudioFxParam>(i);
        const AudioFxParamInfo& info = audioFxParamInfo(param);
        CHECK(info.param == param);
        CHECK(info.key != nullptr && info.key[0] != '\0');
        CHECK(info.low <= info.fallback && info.fallback <= info.high);
        CHECK(audioFxParamValue(defaults, param) == info.fallback);
        AudioFxChainSettings s;
        CHECK(setAudioFxParam(s, param, info.high));
        CHECK(audioFxParamValue(s, param) == info.high);
        CHECK(setAudioFxParam(s, param, info.low));
        CHECK(audioFxParamValue(s, param) == info.low);
        CHECK(setAudioFxParam(s, param, info.high + 1000.0f));
        CHECK(audioFxParamValue(s, param) == info.high);
        CHECK(setAudioFxParam(s, param, info.low - 1000.0f));
        CHECK(audioFxParamValue(s, param) == info.low);
        const AudioFxChainSettings before = s;
        CHECK(!setAudioFxParam(s, param, std::numeric_limits<float>::quiet_NaN()));
        CHECK(!setAudioFxParam(s, param, std::numeric_limits<float>::infinity()));
        CHECK(s == before);
    }
    AudioFxChainSettings scratch;
    CHECK(!setAudioFxParam(scratch, AudioFxParam::Count, 1.0f));

    AudioFxChainSettings toggles;
    CHECK(setAudioFxParam(toggles, AudioFxParam::DelayEnabled, 0.49f));
    CHECK(!toggles.delay.enabled);
    CHECK(setAudioFxParam(toggles, AudioFxParam::DelayEnabled, 0.5f));
    CHECK(toggles.delay.enabled);

    AudioFxChainSettings bad;
    bad.compressor.thresholdDb = std::numeric_limits<float>::quiet_NaN();
    bad.compressor.ratio = 9999.0f;
    bad.delay.timeMs = -5.0f;
    bad.delay.feedback = 3.0f;
    bad.reverb.size = std::numeric_limits<float>::infinity();
    bad.reverb.preDelayMs = 1.0e9f;
    const AudioFxChainSettings clean = sanitisedFxChain(bad);
    CHECK(clean.compressor.thresholdDb == -18.0f);
    CHECK(clean.compressor.ratio == kFxRatioMax);
    CHECK(clean.delay.timeMs == kFxDelayMinMs);
    CHECK(clean.delay.feedback == kFxFeedbackMax);
    CHECK(clean.reverb.size == 0.5f);
    CHECK(clean.reverb.preDelayMs == kFxPreDelayMaxMs);

    AudioFxSettings fx;
    fx.bus(0).delay.enabled = true;
    fx.bus(1).reverb.enabled = true;
    fx.bus(8).compressor.enabled = true;
    CHECK(fx.groups[0].delay.enabled && fx.groups[1].reverb.enabled && fx.master.compressor.enabled);
    CHECK(&fx.bus(8) == &fx.master && &fx.bus(7) == &fx.groups[7]);
    CHECK(&fx.bus(9) == &fx.layers[0] && &fx.bus(24) == &fx.layers[15] && &fx.bus(40) == &fx.layers[15]);
    CHECK(&fx.bus(-3) == &fx.groups[0]);

    ClipAudioMix mix;
    CHECK(mix.isDefault());
    mix.fx.master.reverb.enabled = true;
    CHECK(!mix.isDefault());
    mix.fx.master.delay.feedback = 7.0f;
    CHECK(sanitisedMix(mix).fx.master.delay.feedback == kFxFeedbackMax);
    std::array<float, kClipAudioLayers> faders{};
    faders.fill(1.0f);
    faders[0] = 0.5f;
    const ClipAudioMix faded = withMixFaders(mix, faders, 0.5f);
    CHECK(faded.fx == mix.fx);

    CHECK(std::fabs(reverbDecaySeconds(0.0f) - 0.2f) < 1.0e-5f);
    CHECK(std::fabs(reverbDecaySeconds(1.0f) - 6.0f) < 1.0e-4f);
    CHECK(reverbDecaySeconds(std::numeric_limits<float>::quiet_NaN()) == reverbDecaySeconds(0.5f));

    CHECK(isValidAudioFxEvent(AudioFxEvent{10, 8, AudioFxParam::DelayMix, 0.5f}));
    CHECK(isValidAudioFxEvent(AudioFxEvent{10, 24, AudioFxParam::DelayMix, 0.5f}));
    CHECK(!isValidAudioFxEvent(AudioFxEvent{10, 25, AudioFxParam::DelayMix, 0.5f}));
    CHECK(!isValidAudioFxEvent(AudioFxEvent{10, 0, AudioFxParam::Count, 0.5f}));
    CHECK(!isValidAudioFxEvent(AudioFxEvent{10, 0, AudioFxParam::DelayMix, std::numeric_limits<float>::quiet_NaN()}));
}

void testEventRing() {
    std::unique_ptr<AudioFxEventRing> ring = std::make_unique<AudioFxEventRing>();
    AudioFxEvent event;
    CHECK(!ring->pop(event));
    CHECK(ring->size() == 0);
    for (size_t i = 0; i < kFxEventRingSize; ++i) {
        CHECK(ring->push(AudioFxEvent{i, 0, AudioFxParam::DelayMix, 0.5f}));
    }
    CHECK(ring->size() == kFxEventRingSize);
    CHECK(!ring->push(AudioFxEvent{9999, 0, AudioFxParam::DelayMix, 0.5f}));
    CHECK(!ring->push(AudioFxEvent{9999, 0, AudioFxParam::DelayMix, 0.5f}));
    CHECK(ring->dropped() == 2);
    bool ordered = true;
    for (size_t i = 0; i < kFxEventRingSize; ++i) {
        ordered = ordered && ring->pop(event) && event.frame == i;
    }
    CHECK(ordered);
    CHECK(!ring->pop(event));
    for (size_t round = 0; round < 5; ++round) {
        for (size_t i = 0; i < 700; ++i) {
            ring->push(AudioFxEvent{round * 1000 + i, 1, AudioFxParam::Bypass, 1.0f});
        }
        size_t seen = 0;
        while (ring->pop(event)) {
            ordered = ordered && event.frame == round * 1000 + seen;
            ++seen;
        }
        CHECK(seen == 700);
    }
    CHECK(ordered);
}

void testDelayImpulse() {
    for (const int rate : {44100, 48000, 96000}) {
        AudioFxChain chain;
        chain.prepare(rate);
        CHECK(chain.rate() == rate);
        AudioFxChainSettings s;
        s.delay.enabled = true;
        s.delay.timeMs = 100.0f;
        s.delay.feedback = 0.0f;
        s.delay.mix = 1.0f;
        chain.setSettings(s, true);
        const size_t frames = static_cast<size_t>(rate);
        std::vector<float> data(frames * 2, 0.0f);
        data[0] = 1.0f;
        data[1] = 0.5f;
        processInBlocks(chain, data, 480);
        const size_t expected = static_cast<size_t>(rate) / 10;
        size_t first = 0;
        for (size_t i = 0; i < frames; ++i) {
            if (data[2 * i] != 0.0f || data[2 * i + 1] != 0.0f) {
                first = i;
                break;
            }
        }
        CHECK(first == expected);
        CHECK(data[2 * expected] == 1.0f);
        CHECK(data[2 * expected + 1] == 0.5f);
        double rest = 0.0;
        for (size_t i = 0; i < frames; ++i) {
            if (i != expected) {
                rest += std::fabs(data[2 * i]) + std::fabs(data[2 * i + 1]);
            }
        }
        CHECK(rest == 0.0);
    }

    {
        AudioFxChain chain;
        AudioFxChainSettings s;
        s.delay.enabled = true;
        s.delay.timeMs = 100.5f * 1000.0f / 48000.0f;
        s.delay.feedback = 0.0f;
        s.delay.mix = 1.0f;
        chain.setSettings(s, true);
        std::vector<float> data(2000 * 2, 0.0f);
        data[0] = 1.0f;
        data[1] = 1.0f;
        chain.process(data.data(), 2000);
        CHECK(std::fabs(data[2 * 100] - 0.5f) < 1.0e-5f);
        CHECK(std::fabs(data[2 * 101] - 0.5f) < 1.0e-5f);
    }
    {
        AudioFxChain chain;
        AudioFxChainSettings s;
        s.delay.enabled = true;
        s.delay.timeMs = kFxDelayMinMs;
        s.delay.feedback = 0.0f;
        s.delay.mix = 1.0f;
        chain.setSettings(s, true);
        std::vector<float> data(200 * 2, 0.0f);
        data[0] = 1.0f;
        chain.process(data.data(), 200);
        CHECK(data[2 * 48] == 1.0f);
    }
    {
        AudioFxChain chain;
        AudioFxChainSettings s;
        s.delay.enabled = true;
        s.delay.timeMs = kFxDelayMaxMs;
        s.delay.feedback = 0.0f;
        s.delay.mix = 1.0f;
        chain.setSettings(s, true);
        std::vector<float> data(96100 * 2, 0.0f);
        data[0] = 1.0f;
        processInBlocks(chain, data, 2048);
        CHECK(data[2 * 96000] == 1.0f);
        CHECK(energy(data, 0, 96000) == 0.0);
    }
    {
        AudioFxChain chain;
        AudioFxChainSettings s;
        s.delay.enabled = true;
        s.delay.timeMs = 100.0f;
        s.delay.feedback = 0.5f;
        s.delay.toneHz = kFxToneMaxHz;
        s.delay.mix = 1.0f;
        chain.setSettings(s, true);
        std::vector<float> data(48000 * 2, 0.0f);
        data[0] = 1.0f;
        data[1] = 1.0f;
        chain.process(data.data(), 48000);
        double expected = 1.0;
        bool decays = true;
        for (int echo = 1; echo <= 5; ++echo) {
            double sum = 0.0;
            for (size_t i = 0; i < 60; ++i) {
                sum += data[2 * (static_cast<size_t>(4800 * echo) + i)];
            }
            decays = decays && std::fabs(sum - expected) < 0.002;
            expected *= 0.5;
        }
        CHECK(decays);
    }
    {
        AudioFxChain chain;
        AudioFxChainSettings s;
        s.delay.enabled = true;
        s.delay.timeMs = 100.0f;
        s.delay.feedback = 0.6f;
        s.delay.toneHz = kFxToneMaxHz;
        s.delay.pingPong = true;
        s.delay.mix = 1.0f;
        chain.setSettings(s, true);
        std::vector<float> data(48000 * 2, 0.0f);
        data[0] = 1.0f;
        data[1] = 0.0f;
        chain.process(data.data(), 48000);
        double left1 = 0.0;
        double right1 = 0.0;
        double left2 = 0.0;
        double right2 = 0.0;
        for (size_t i = 0; i < 60; ++i) {
            left1 += data[2 * (4800 + i)];
            right1 += data[2 * (4800 + i) + 1];
            left2 += data[2 * (9600 + i)];
            right2 += data[2 * (9600 + i) + 1];
        }
        CHECK(std::fabs(left1 - 0.5) < 0.002);
        CHECK(std::fabs(right1) < 1.0e-6);
        CHECK(std::fabs(left2) < 1.0e-6);
        CHECK(std::fabs(right2 - 0.3) < 0.002);
    }
    {
        AudioFxChain chain;
        AudioFxChainSettings s;
        s.delay.enabled = true;
        s.delay.timeMs = 100.0f;
        s.delay.feedback = 0.0f;
        s.delay.mix = 0.5f;
        chain.setSettings(s, true);
        std::vector<float> data(6000 * 2, 0.0f);
        data[0] = 1.0f;
        data[1] = 1.0f;
        chain.process(data.data(), 6000);
        const float expected = static_cast<float>(std::sqrt(0.5));
        CHECK(std::fabs(data[0] - expected) < 1.0e-6f);
        CHECK(std::fabs(data[2 * 4800] - expected) < 1.0e-6f);
    }
}

double steadyGainDb(const CompressorSettings& settings, double inputDb) {
    AudioFxChain chain;
    AudioFxChainSettings s;
    s.compressor = settings;
    chain.setSettings(s, true);
    const float amplitude = static_cast<float>(std::pow(10.0, inputDb / 20.0));
    std::vector<float> data(48000 * 2, amplitude);
    chain.process(data.data(), 48000);
    return toDb(data[2 * 47999] / amplitude);
}

double staticGainDb(const CompressorSettings& s, double inputDb) {
    const double over = inputDb - s.thresholdDb;
    double out = inputDb;
    if (s.kneeDb > 0.0f && std::fabs(over) <= s.kneeDb * 0.5) {
        const double t = over + s.kneeDb * 0.5;
        out = inputDb + (1.0 / s.ratio - 1.0) * t * t / (2.0 * s.kneeDb);
    } else if (over > 0.0) {
        out = s.thresholdDb + over / s.ratio;
    }
    return out - inputDb + s.makeupDb;
}

void testCompressor() {
    double worst = 0.0;
    for (const float knee : {0.0f, 6.0f, 12.0f}) {
        for (const float ratio : {1.0f, 2.0f, 4.0f, 10.0f, 20.0f}) {
            CompressorSettings s;
            s.enabled = true;
            s.thresholdDb = -20.0f;
            s.ratio = ratio;
            s.kneeDb = knee;
            s.attackMs = 1.0f;
            s.releaseMs = 20.0f;
            s.mix = 1.0f;
            for (const double inputDb : {-50.0, -30.0, -24.0, -21.0, -20.0, -18.0, -14.0, -8.0, -2.0}) {
                worst = std::max(worst, std::fabs(steadyGainDb(s, inputDb) - staticGainDb(s, inputDb)));
            }
        }
    }
    std::printf("compressor static curve, worst deviation from the formula: %.5f dB\n", worst);
    CHECK(worst < 0.01);

    CompressorSettings makeup;
    makeup.enabled = true;
    makeup.thresholdDb = -20.0f;
    makeup.ratio = 4.0f;
    makeup.kneeDb = 0.0f;
    makeup.makeupDb = 6.0f;
    makeup.attackMs = 1.0f;
    makeup.mix = 1.0f;
    CHECK(std::fabs(steadyGainDb(makeup, -40.0) - 6.0) < 0.01);
    CHECK(std::fabs(steadyGainDb(makeup, -8.0) - (6.0 - 9.0)) < 0.01);

    {
        CompressorSettings s;
        s.enabled = true;
        s.thresholdDb = -30.0f;
        s.ratio = 8.0f;
        s.kneeDb = 0.0f;
        s.attackMs = 10.0f;
        s.releaseMs = 100.0f;
        s.mix = 1.0f;
        AudioFxChain chain;
        AudioFxChainSettings c;
        c.compressor = s;
        chain.setSettings(c, true);
        const float loud = 0.5f;
        const float quiet = 0.001f;
        std::vector<float> data(48000 * 2, loud);
        for (size_t i = 24000; i < 48000; ++i) {
            data[2 * i] = quiet;
            data[2 * i + 1] = quiet;
        }
        chain.process(data.data(), 48000);
        const double finalReduction = -staticGainDb(s, toDb(loud));
        size_t attackAt = 0;
        for (size_t i = 0; i < 24000; ++i) {
            if (-toDb(data[2 * i] / loud) >= 0.632 * finalReduction) {
                attackAt = i;
                break;
            }
        }
        const double attackMs = static_cast<double>(attackAt) / 48.0;
        double startReduction = -toDb(data[2 * 23999] / loud);
        size_t releaseAt = 0;
        for (size_t i = 24000; i < 48000; ++i) {
            if (-toDb(data[2 * i] / quiet) <= (1.0 - 0.632) * startReduction) {
                releaseAt = i - 24000;
                break;
            }
        }
        const double releaseMs = static_cast<double>(releaseAt) / 48.0;
        std::printf("compressor time constants: attack %.2f ms (set 10), release %.2f ms (set 100), reduction %.2f dB (expected %.2f)\n", attackMs, releaseMs, startReduction, finalReduction);
        CHECK(std::fabs(attackMs - 10.0) < 0.5);
        CHECK(std::fabs(releaseMs - 100.0) < 3.0);
        CHECK(std::fabs(startReduction - finalReduction) < 0.05);
    }

    {
        CompressorSettings s;
        s.enabled = true;
        s.thresholdDb = -20.0f;
        s.ratio = 4.0f;
        s.kneeDb = 0.0f;
        s.attackMs = 1.0f;
        s.releaseMs = 50.0f;
        s.mix = 1.0f;
        AudioFxChain chain;
        AudioFxChainSettings c;
        c.compressor = s;
        chain.setSettings(c, true);
        std::vector<float> data = sineStereo(220.0, 48000.0, 48000, 0.5f);
        chain.process(data.data(), 48000);
        double peak = 0.0;
        for (size_t i = 36000; i < 48000; ++i) {
            peak = std::max(peak, static_cast<double>(std::fabs(data[2 * i])));
        }
        const double reduction = toDb(0.5) - toDb(peak);
        const double expected = -staticGainDb(s, toDb(0.5));
        std::printf("compressor on a 220 Hz sine at -6 dBFS: reduction %.2f dB, static curve %.2f dB, reduction reported %.2f dB\n", reduction, expected, chain.reductionDb());
        CHECK(reduction > expected - 2.5 && reduction <= expected + 0.1);
        CHECK(chain.reductionDb() > 5.0f && chain.reductionDb() < expected + 0.5f);
    }

    {
        CompressorSettings s;
        s.enabled = true;
        s.thresholdDb = -30.0f;
        s.ratio = 10.0f;
        s.kneeDb = 0.0f;
        s.attackMs = 1.0f;
        s.mix = 1.0f;
        AudioFxChain chain;
        AudioFxChainSettings c;
        c.compressor = s;
        chain.setSettings(c, true);
        std::vector<float> data(24000 * 2);
        for (size_t i = 0; i < 24000; ++i) {
            data[2 * i] = 0.7f;
            data[2 * i + 1] = 0.007f;
        }
        const std::vector<float> in = data;
        chain.process(data.data(), 24000);
        const double leftGain = data[2 * 23999] / in[2 * 23999];
        const double rightGain = data[2 * 23999 + 1] / in[2 * 23999 + 1];
        CHECK(std::fabs(leftGain - rightGain) < 1.0e-5);
        CHECK(leftGain < 0.2);
    }

    {
        CompressorSettings s;
        s.enabled = true;
        s.thresholdDb = -20.0f;
        s.ratio = 4.0f;
        s.kneeDb = 0.0f;
        s.attackMs = 1.0f;
        s.mix = 0.5f;
        AudioFxChain chain;
        AudioFxChainSettings c;
        c.compressor = s;
        chain.setSettings(c, true);
        std::vector<float> data(24000 * 2, 0.5f);
        chain.process(data.data(), 24000);
        const double wetGain = std::pow(10.0, staticGainDb(s, toDb(0.5)) / 20.0);
        CHECK(std::fabs(data[2 * 23999] - 0.5 * (0.5 + 0.5 * wetGain)) < 1.0e-5);
    }
}

void testReverb() {
    for (const float size : {0.3f, 0.5f, 0.8f}) {
        AudioFxChain chain;
        AudioFxChainSettings s;
        s.reverb.enabled = true;
        s.reverb.size = size;
        s.reverb.damping = 0.0f;
        s.reverb.mix = 1.0f;
        chain.setSettings(s, true);
        const size_t frames = 48000 * 10;
        std::vector<float> data(frames * 2, 0.0f);
        data[0] = 1.0f;
        data[1] = 1.0f;
        processInBlocks(chain, data, 480);
        CHECK(allFinite(data));
        const double rt = static_cast<double>(reverbDecaySeconds(size));
        const auto window = [&](double from) {
            const size_t a = static_cast<size_t>(from * 48000.0);
            return energy(data, a, a + 4800) / 4800.0;
        };
        const double halfToFull = 10.0 * std::log10(window(0.5 * rt) / window(rt));
        const double fullToOneAndHalf = 10.0 * std::log10(window(rt) / window(1.5 * rt));
        std::printf("reverb size %.1f, RT60 %.2f s: energy falls %.1f dB from 0.5 RT60 to RT60 and %.1f dB from RT60 to 1.5 RT60 (60 dB per RT60 means 30)\n", static_cast<double>(size), rt, halfToFull, fullToOneAndHalf);
        CHECK(std::fabs(halfToFull - 30.0) < 3.0);
        CHECK(std::fabs(fullToOneAndHalf - 30.0) < 3.0);
        const double total = energy(data, 0, frames);
        CHECK(std::fabs(total - 1.0) < 0.05);
    }

    {
        AudioFxChain chain;
        AudioFxChainSettings s;
        s.reverb.enabled = true;
        s.reverb.size = 0.4f;
        s.reverb.damping = 0.0f;
        s.reverb.mix = 1.0f;
        chain.setSettings(s, true);
        std::vector<float> data = noiseStereo(48000 * 8, 0.3f, 7, true);
        const std::vector<float> in = data;
        processInBlocks(chain, data, 480);
        const double ratio = 10.0 * std::log10(energy(data, 96000, 48000 * 8) / energy(in, 96000, 48000 * 8));
        std::printf("reverb level on noise, wet against input: %.2f dB\n", ratio);
        CHECK(std::fabs(ratio) < 1.0);
    }

    {
        const auto brightness = [](float damping) {
            AudioFxChain chain;
            AudioFxChainSettings s;
            s.reverb.enabled = true;
            s.reverb.size = 0.5f;
            s.reverb.damping = damping;
            s.reverb.mix = 1.0f;
            chain.setSettings(s, true);
            std::vector<float> data(48000 * 3 * 2, 0.0f);
            data[0] = 1.0f;
            data[1] = 1.0f;
            processInBlocks(chain, data, 480);
            double high = 0.0;
            double lateTotal = 0.0;
            for (size_t i = 48000; i < 48000 * 3; ++i) {
                const double d = static_cast<double>(data[2 * i]) - static_cast<double>(data[2 * (i - 1)]);
                high += d * d;
                lateTotal += static_cast<double>(data[2 * i]) * static_cast<double>(data[2 * i]);
            }
            const double total = energy(data, 0, 48000 * 3);
            return std::pair<double, double>(high / lateTotal, total);
        };
        const auto open = brightness(0.0f);
        const auto dark = brightness(1.0f);
        std::printf("reverb damping: brightness %.3f at 0, %.3f at 1; energy %.3f and %.3f\n", open.first, dark.first, open.second, dark.second);
        CHECK(dark.first < open.first * 0.5);
        CHECK(dark.second < open.second);
    }

    {
        AudioFxChain chain;
        AudioFxChainSettings s;
        s.reverb.enabled = true;
        s.reverb.preDelayMs = 50.0f;
        s.reverb.mix = 1.0f;
        chain.setSettings(s, true);
        std::vector<float> data(24000 * 2, 0.0f);
        data[0] = 1.0f;
        data[1] = 1.0f;
        chain.process(data.data(), 24000);
        size_t first = 0;
        for (size_t i = 0; i < 24000; ++i) {
            if (data[2 * i] != 0.0f) {
                first = i;
                break;
            }
        }
        CHECK(first >= 2400);
        CHECK(first <= 3600);
    }

    {
        AudioFxChain chain;
        AudioFxChainSettings s;
        s.reverb.enabled = true;
        s.reverb.mix = 1.0f;
        chain.setSettings(s, true);
        std::vector<float> data(48000 * 2, 0.0f);
        data[0] = 1.0f;
        data[1] = 0.0f;
        chain.process(data.data(), 48000);
        double left = 0.0;
        double right = 0.0;
        double cross = 0.0;
        for (size_t i = 0; i < 48000; ++i) {
            left += static_cast<double>(data[2 * i]) * static_cast<double>(data[2 * i]);
            right += static_cast<double>(data[2 * i + 1]) * static_cast<double>(data[2 * i + 1]);
            cross += static_cast<double>(data[2 * i]) * static_cast<double>(data[2 * i + 1]);
        }
        CHECK(left > 0.01 && right > 0.01);
        CHECK(std::fabs(cross) < 0.2 * std::sqrt(left * right));
    }
}

void testDryWetAndBypass() {
    const std::vector<float> noise = noiseStereo(20000, 0.5f, 3, false);
    for (int which = 0; which < 4; ++which) {
        AudioFxChainSettings s = everythingOn();
        s.compressor.enabled = which == 0 || which == 3;
        s.delay.enabled = which == 1 || which == 3;
        s.reverb.enabled = which == 2 || which == 3;
        s.compressor.mix = 0.0f;
        s.delay.mix = 0.0f;
        s.reverb.mix = 0.0f;
        for (const size_t block : {1u, 64u, 480u, 4096u}) {
            AudioFxChain chain;
            chain.setSettings(s, true);
            std::vector<float> data = noise;
            processInBlocks(chain, data, block);
            CHECK(sameBits(data, noise));
        }
    }
    {
        AudioFxChain chain;
        chain.setSettings(AudioFxChainSettings{}, true);
        CHECK(!chain.running());
        std::vector<float> data = noise;
        chain.process(data.data(), 20000);
        CHECK(sameBits(data, noise));
    }
    {
        AudioFxChainSettings s = everythingOn();
        s.bypass = true;
        AudioFxChain chain;
        chain.setSettings(s, true);
        CHECK(chain.running());
        std::vector<float> data = noise;
        processInBlocks(chain, data, 480);
        CHECK(sameBits(data, noise));
    }
    {
        AudioFxChainSettings s = everythingOn();
        s.compressor.mix = 1.0f;
        s.delay.mix = 1.0f;
        s.reverb.mix = 1.0f;
        AudioFxChain chain;
        chain.setSettings(s, true);
        std::vector<float> data = noise;
        processInBlocks(chain, data, 480);
        CHECK(!sameBits(data, noise));
        CHECK(allFinite(data));
    }

    const std::vector<float> tone = sineStereo(1000.0, 48000.0, 96000, 0.5f);
    const size_t at = 24007;
    const size_t back = 48013;
    const size_t ramp = static_cast<size_t>(std::ceil(static_cast<double>(kFxBypassRampSeconds) * 48000.0)) + 4;

    for (int which = 0; which < 4; ++which) {
        AudioFxChainSettings s = everythingOn();
        s.compressor.enabled = which == 0 || which == 3;
        s.delay.enabled = which == 1 || which == 3;
        s.reverb.enabled = which == 2 || which == 3;
        if (which == 1) {
            s.delay.mix = 1.0f;
        }
        if (which == 2) {
            s.reverb.mix = 1.0f;
        }
        AudioFxChain chain;
        chain.setSettings(s, true);
        AudioFxChain reference;
        reference.setSettings(s, true);
        std::vector<float> out = tone;
        processWithChanges(chain, out, 480, {{at, AudioFxParam::Bypass, 1.0f}, {back, AudioFxParam::Bypass, 0.0f}});
        std::vector<float> straight = tone;
        processInBlocks(reference, straight, 480);

        const double steady = std::max(maxStep(straight, 12000, at - 100), maxStep(tone, 12000, at - 100));
        const double toBypass = maxStep(out, at - 5, at + 2000);
        const double fromBypass = maxStep(out, back - 5, back + 2000);
        std::vector<float> hard = straight;
        for (size_t i = at; i < back; ++i) {
            hard[2 * i] = tone[2 * i];
            hard[2 * i + 1] = tone[2 * i + 1];
        }
        const double hardCut = maxStep(hard, at - 5, at + 2000);
        std::printf("bypass click, effects %d: steady step %.4f, into bypass %.4f, out of bypass %.4f, hard cut would give %.4f\n", which, steady, toBypass, fromBypass, hardCut);
        CHECK(toBypass <= steady * 1.5 + 0.002);
        CHECK(fromBypass <= steady * 1.5 + 0.002);
        CHECK(hardCut > steady * 1.5);
        CHECK(allFinite(out));

        bool exactDry = true;
        for (size_t i = at + ramp; i < back; ++i) {
            exactDry = exactDry && out[2 * i] == tone[2 * i] && out[2 * i + 1] == tone[2 * i + 1];
        }
        CHECK(exactDry);
        bool exactLive = true;
        for (size_t i = back + ramp; i < out.size() / 2; ++i) {
            exactLive = exactLive && out[2 * i] == straight[2 * i] && out[2 * i + 1] == straight[2 * i + 1];
        }
        CHECK(exactLive);
    }

    {
        AudioFxChainSettings s = everythingOn();
        s.delay.mix = 0.0f;
        AudioFxChain chain;
        chain.setSettings(s, true);
        std::vector<float> out = tone;
        processWithChanges(chain, out, 480, {{at, AudioFxParam::DelayMix, 1.0f}});
        const double steady = maxStep(out, 12000, at - 100);
        const double jump = maxStep(out, at - 5, at + 2000);
        std::printf("mix 0 to 1 in one step: steady step %.4f, around the change %.4f\n", steady, jump);
        CHECK(jump <= steady * 1.25 + 0.002);
    }

    {
        AudioFxChainSettings s = everythingOn();
        s.delay.mix = 1.0f;
        s.compressor.enabled = false;
        s.reverb.enabled = false;
        AudioFxChain chain;
        chain.setSettings(s, true);
        std::vector<float> out = tone;
        processWithChanges(chain, out, 480, {{at, AudioFxParam::DelayEnabled, 0.0f}, {back, AudioFxParam::DelayEnabled, 1.0f}});
        const double steady = maxStep(out, 12000, at - 100);
        const double off = maxStep(out, at - 5, at + 2000);
        const double on = maxStep(out, back - 5, back + 2000);
        std::printf("effect switched off and on: steady step %.4f, off %.4f, on %.4f\n", steady, off, on);
        CHECK(off <= steady * 1.25 + 0.002);
        CHECK(on <= steady * 1.25 + 0.002);
        bool exactDry = true;
        for (size_t i = at + ramp; i < back; ++i) {
            exactDry = exactDry && out[2 * i] == tone[2 * i];
        }
        CHECK(exactDry);
        CHECK(!chain.running() || chain.settings().delay.enabled);
    }

    {
        AudioFxChainSettings s;
        s.delay.enabled = true;
        s.delay.mix = 1.0f;
        s.delay.timeMs = 1000.0f;
        s.delay.feedback = 0.0f;
        AudioFxChain chain;
        chain.setSettings(s, true);
        std::vector<float> data(60000 * 2, 0.0f);
        data[2 * 100] = 1.0f;
        processWithChanges(chain, data, 480, {{4000, AudioFxParam::Bypass, 1.0f}, {20000, AudioFxParam::Bypass, 0.0f}});
        CHECK(data[2 * 48100] == 1.0f);
    }
}

void testRobustness() {
    for (const int rate : {-5, 0, 100, 8000, 32000, 44100, 48000, 88200, 96000, 192000, 384000, 1000000000}) {
        AudioFxChain chain;
        chain.prepare(rate);
        CHECK(chain.rate() >= kFxMinRate && chain.rate() <= kFxMaxRate);
        chain.setSettings(everythingOn(), true);
        std::vector<float> data = noiseStereo(chain.rate() / 4, 0.5f, 5, false);
        processInBlocks(chain, data, 777);
        CHECK(allFinite(data));
        CHECK(chain.memoryBytes() < static_cast<size_t>(chain.rate()) * 20 + 100000);
    }

    {
        AudioFxChainSettings s = everythingOn();
        s.delay.feedback = kFxFeedbackMax;
        const size_t holes[] = {100, 201, 300, 5001};
        std::vector<float> dirty = noiseStereo(20000, 0.5f, 9, false);
        std::vector<float> zeroed = dirty;
        dirty[holes[0]] = std::numeric_limits<float>::quiet_NaN();
        dirty[holes[1]] = std::numeric_limits<float>::infinity();
        dirty[holes[2]] = -std::numeric_limits<float>::infinity();
        dirty[holes[3]] = std::numeric_limits<float>::quiet_NaN();
        for (const size_t hole : holes) {
            zeroed[hole] = 0.0f;
        }
        AudioFxChain chain;
        chain.setSettings(s, true);
        AudioFxChain reference;
        reference.setSettings(s, true);
        processInBlocks(chain, dirty, 480);
        processInBlocks(reference, zeroed, 480);
        CHECK(allFinite(dirty));
        CHECK(chain.nonFiniteBlocks() == 0);
        CHECK(sameBits(dirty, zeroed));
    }

    {
        AudioFxChain chain;
        AudioFxChainSettings s;
        s.delay.enabled = true;
        s.delay.timeMs = 20.0f;
        s.delay.feedback = kFxFeedbackMax;
        s.delay.mix = 0.5f;
        chain.setSettings(s, true);
        std::vector<float> blast(4000 * 2, 3.0e38f);
        processInBlocks(chain, blast, 480);
        CHECK(allFinite(blast));
        CHECK(chain.nonFiniteBlocks() > 0);
        AudioFxChain fresh;
        fresh.setSettings(s, true);
        std::vector<float> a = noiseStereo(9600, 0.25f, 13, false);
        std::vector<float> b = a;
        processInBlocks(chain, a, 480);
        processInBlocks(fresh, b, 480);
        CHECK(allFinite(a));
        CHECK(sameBits(a, b));
    }

    {
        AudioFxChain chain;
        chain.setSettings(everythingOn(), true);
        std::vector<float> data = noiseStereo(9600, 0.5f, 21, false);
        processInBlocks(chain, data, 480);
        chain.reset();
        AudioFxChain fresh;
        fresh.setSettings(everythingOn(), true);
        std::vector<float> a = noiseStereo(9600, 0.5f, 22, false);
        std::vector<float> b = a;
        processInBlocks(chain, a, 480);
        processInBlocks(fresh, b, 480);
        CHECK(sameBits(a, b));
        chain.prepare(96000);
        chain.reset();
        std::vector<float> c = noiseStereo(9600, 0.5f, 23, false);
        processInBlocks(chain, c, 480);
        CHECK(allFinite(c));
    }

    {
        AudioFxChain chain;
        CHECK(!chain.setParam(AudioFxParam::Count, 1.0f));
        CHECK(!chain.setParam(AudioFxParam::DelayMix, std::numeric_limits<float>::quiet_NaN()));
        CHECK(chain.setParam(AudioFxParam::DelayMix, 5.0f));
        CHECK(chain.settings().delay.mix == 1.0f);
        chain.process(nullptr, 0);
    }
}

void testSilenceAndDenormals() {
    {
        AudioFxChain chain;
        chain.setSettings(everythingOn(), true);
        std::vector<float> silence(48000 * 2, 0.0f);
        processInBlocks(chain, silence, 480);
        bool zero = true;
        for (const float v : silence) {
            zero = zero && v == 0.0f && !std::signbit(v);
        }
        CHECK(zero);
    }
    {
        AudioFxChain chain;
        chain.setSettings(everythingOn(), true);
        std::vector<float> dc(48000 * 2, 0.3f);
        processInBlocks(chain, dc, 480);
        CHECK(allFinite(dc));
        double peak = 0.0;
        for (const float v : dc) {
            peak = std::max(peak, static_cast<double>(std::fabs(v)));
        }
        CHECK(peak < 2.0);
    }

    AudioFxChainSettings s;
    s.compressor.enabled = true;
    s.compressor.thresholdDb = -40.0f;
    s.compressor.mix = 1.0f;
    s.delay.enabled = true;
    s.delay.timeMs = 20.0f;
    s.delay.feedback = kFxFeedbackMax;
    s.delay.toneHz = kFxToneMaxHz;
    s.delay.mix = 1.0f;
    s.reverb.enabled = true;
    s.reverb.size = 1.0f;
    s.reverb.damping = 0.0f;
    s.reverb.mix = 1.0f;
    AudioFxChain chain;
    chain.setSettings(s, true);
    const size_t frames = 48000 * 90;
    std::vector<float> data(480 * 2, 0.0f);
    data[0] = 0.8f;
    data[1] = 0.8f;
    size_t denormals = 0;
    size_t lastNonZero = 0;
    for (size_t done = 0; done < frames; done += 480) {
        chain.process(data.data(), 480);
        denormals += subnormals(data);
        for (size_t i = 0; i < 480; ++i) {
            if (data[2 * i] != 0.0f || data[2 * i + 1] != 0.0f) {
                lastNonZero = done + i;
            }
        }
        std::fill(data.begin(), data.end(), 0.0f);
    }
    std::printf("tail of delay and reverb after an impulse: last non-zero sample after %.1f s, %zu subnormal values in 90 s\n", static_cast<double>(lastNonZero) / 48000.0, denormals);
    CHECK(denormals == 0);
    CHECK(lastNonZero < frames - 48000);
    CHECK(lastNonZero > 48000);

    constexpr size_t kBlocks = 500;
    BlockTimes loud(kBlocks);
    BlockTimes quiet(kBlocks);
    const std::vector<float> noise = noiseStereo(480, 0.5f, 31, false);
    const std::vector<float> silence(480 * 2, 0.0f);
    for (int run = 0; run < 8; ++run) {
        AudioFxChain noisy;
        AudioFxChain decaying;
        noisy.setSettings(s, true);
        decaying.setSettings(s, true);
        std::vector<float> block = silence;
        block[0] = 0.8f;
        decaying.process(block.data(), 480);
        for (size_t i = 0; i < kBlocks; ++i) {
            block = noise;
            loud.measure(i, [&] { noisy.process(block.data(), 480); });
            block = silence;
            quiet.measure(i, [&] { decaying.process(block.data(), 480); });
        }
    }
    std::printf("5 s of audio through all three effects: %.1f ms with noise, %.1f ms in the decaying tail (every block the best of 8, both in turn)\n", loud.seconds() * 1000.0, quiet.seconds() * 1000.0);
    CHECK(quiet.seconds() < loud.seconds() * 4.0);
}

void testDeterminism() {
    const std::vector<float> input = noiseStereo(48000 * 2, 0.4f, 17, false);
    AudioFxChainSettings s = everythingOn();
    s.delay.pingPong = true;
    const std::vector<Change> changes = {{9000, AudioFxParam::DelayMix, 0.9f}, {20000, AudioFxParam::ReverbSize, 0.9f}, {20001, AudioFxParam::CompressorThreshold, -40.0f}, {50000, AudioFxParam::Bypass, 1.0f}, {61000, AudioFxParam::Bypass, 0.0f}, {70000, AudioFxParam::DelayTime, 91.0f}};

    std::uint64_t reference = 0;
    for (const size_t block : {1u, 7u, 64u, 480u, 2048u, 5000u, 96000u}) {
        AudioFxChain chain;
        chain.setSettings(s, true);
        std::vector<float> data = input;
        processWithChanges(chain, data, block, changes);
        const std::uint64_t hash = hashOf(data);
        if (reference == 0) {
            reference = hash;
        }
        CHECK(hash == reference);
        CHECK(allFinite(data));
    }
    std::printf("hash of the chain output for 7 block sizes: %016llx\n", static_cast<unsigned long long>(reference));
    for (int run = 0; run < 3; ++run) {
        AudioFxChain chain;
        chain.setSettings(s, true);
        std::vector<float> data = input;
        processWithChanges(chain, data, 480, changes);
        CHECK(hashOf(data) == reference);
    }
    AudioFxChain other;
    AudioFxChainSettings changed = s;
    changed.delay.timeMs = 38.0f;
    other.setSettings(changed, true);
    std::vector<float> data = input;
    processWithChanges(other, data, 480, changes);
    CHECK(hashOf(data) != reference);
}

void testCost() {
    constexpr size_t kBlocks = 200;
    constexpr size_t kChains = static_cast<size_t>(kAudioFxBuses);
    const std::vector<float> noise = noiseStereo(480, 0.4f, 41, false);
    for (const int rate : {48000, 96000}) {
        BlockTimes chainTimes(kBlocks * kChains);
        BlockTimes yardstickTimes(kBlocks * kChains);
        for (int run = 0; run < 5; ++run) {
            std::vector<std::unique_ptr<AudioFxChain>> chains;
            std::vector<Yardstick> yardsticks(kChains);
            for (size_t i = 0; i < kChains; ++i) {
                chains.push_back(std::make_unique<AudioFxChain>());
                chains.back()->prepare(rate);
                chains.back()->setSettings(everythingOn(), true);
            }
            std::vector<float> block = noise;
            std::vector<float> other = noise;
            for (size_t i = 0; i < kBlocks * kChains; ++i) {
                block = noise;
                chainTimes.measure(i, [&] { chains[i % kChains]->process(block.data(), 480); });
                other = noise;
                yardstickTimes.measure(i, [&] { yardsticks[i % kChains].process(other); });
            }
            CHECK(allFinite(block));
            CHECK(allFinite(other));
        }
        const double percent = chainTimes.seconds() / (static_cast<double>(kBlocks) * 480.0 / rate) * 100.0;
        const double ratio = chainTimes.seconds() / yardstickTimes.seconds();
        std::printf("%zu chains with all effects at %d Hz: %.2f %% of real time, one costs %.2f times the yardstick (every block the best of 5, both in turn)\n", kChains, rate, percent, ratio);
        CHECK(ratio < kMostYardsticks);
    }
}

std::vector<float> monoBurst(size_t length, size_t at, float value) {
    std::vector<float> data(length, 0.0f);
    if (at < length) {
        data[at] = value;
    }
    return data;
}

void feedMono(AudioVoice& voice, std::uint32_t generation, const std::vector<float>& mono, double startTimeline = 0.0) {
    voice.setGeneration(generation);
    size_t written = 0;
    while (written < mono.size()) {
        const size_t n = std::min<size_t>(kVoiceChunkFrames, mono.size() - written);
        VoiceChunk* chunk = voice.beginWrite();
        CHECK(chunk != nullptr);
        if (chunk == nullptr) {
            return;
        }
        chunk->generation = generation;
        chunk->frames = static_cast<std::uint32_t>(n);
        chunk->end = false;
        chunk->startTimeline = startTimeline + static_cast<double>(written) / 48000.0;
        for (size_t i = 0; i < n; ++i) {
            chunk->data[2 * i] = mono[written + i];
            chunk->data[2 * i + 1] = mono[written + i];
        }
        voice.commitWrite();
        written += n;
    }
}

MixerControl playing(std::initializer_list<int> layers) {
    MixerControl control;
    for (const int layer : layers) {
        control.voices[static_cast<size_t>(layer)].active = true;
        control.voices[static_cast<size_t>(layer)].rate = 1.0;
    }
    control.mix.limiter = false;
    return control;
}

std::vector<float> renderAll(ClipAudioMixer& mixer, size_t frames, size_t block) {
    std::vector<float> out(frames * 2);
    for (size_t at = 0; at < frames; at += block) {
        mixer.render(out.data() + at * 2, std::min(block, frames - at));
    }
    return out;
}

size_t firstDifference(const std::vector<float>& a, const std::vector<float>& b) {
    for (size_t i = 0; i < a.size() / 2 && i < b.size() / 2; ++i) {
        if (a[2 * i] != b[2 * i] || a[2 * i + 1] != b[2 * i + 1]) {
            return i;
        }
    }
    return a.size() / 2;
}

void testMixerChains() {
    for (const int rate : {44100, 48000, 96000}) {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        mixer->prepare(rate);
        feedMono(mixer->voice(0), 1, monoBurst(30000, 100, 0.5f));
        MixerControl control = playing({0});
        control.mix.fx.master.delay.enabled = true;
        control.mix.fx.master.delay.timeMs = 100.0f;
        control.mix.fx.master.delay.feedback = 0.0f;
        control.mix.fx.master.delay.mix = 1.0f;
        mixer->publish(control);
        const std::vector<float> out = renderAll(*mixer, static_cast<size_t>(rate) / 2, 480);
        const size_t echo = 100 + static_cast<size_t>(rate) / 10;
        CHECK(out[2 * echo] == 0.5f);
        CHECK(out[2 * echo + 1] == 0.5f);
        double rest = 0.0;
        for (size_t i = 0; i < out.size() / 2; ++i) {
            if (i != echo) {
                rest += std::fabs(out[2 * i]);
            }
        }
        CHECK(rest == 0.0);
    }

    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        feedMono(mixer->voice(0), 1, monoBurst(48000, 100, 0.5f));
        feedMono(mixer->voice(1), 1, monoBurst(48000, 300, 0.25f));
        MixerControl control = playing({0, 1});
        control.voices[0].group = 1;
        control.mix.fx.groups[0].delay.enabled = true;
        control.mix.fx.groups[0].delay.timeMs = 50.0f;
        control.mix.fx.groups[0].delay.feedback = 0.0f;
        control.mix.fx.groups[0].delay.mix = 1.0f;
        mixer->publish(control);
        const std::vector<float> out = renderAll(*mixer, 8000, 480);
        CHECK(out[2 * 300] == 0.0f + 0.25f);
        CHECK(out[2 * 100] == 0.0f);
        CHECK(out[2 * (100 + 2400)] == 0.5f);
        CHECK(out[2 * (300 + 2400)] == 0.0f);
    }

    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        feedMono(mixer->voice(0), 1, std::vector<float>(2000, 0.3f));
        MixerControl control = playing({0});
        control.voices[0].group = 2;
        control.mix.fx.groups[1].delay.enabled = true;
        control.mix.fx.groups[1].delay.timeMs = 200.0f;
        control.mix.fx.groups[1].delay.feedback = 0.0f;
        control.mix.fx.groups[1].delay.mix = 1.0f;
        mixer->publish(control);
        std::vector<float> out = renderAll(*mixer, 2000, 480);
        control.voices[0].active = false;
        mixer->publish(control);
        const std::vector<float> tail = renderAll(*mixer, 12000, 480);
        double burst = 0.0;
        for (size_t i = 0; i < 12000; ++i) {
            burst += std::fabs(tail[2 * i]);
        }
        std::unique_ptr<ClipAudioMixer> dryMixer = std::make_unique<ClipAudioMixer>();
        feedMono(dryMixer->voice(0), 1, std::vector<float>(2000, 0.3f));
        MixerControl dryControl = playing({0});
        dryControl.voices[0].group = 2;
        dryMixer->publish(dryControl);
        const std::vector<float> dry = renderAll(*dryMixer, 2000, 480);
        double drySum = 0.0;
        for (size_t i = 0; i < 2000; ++i) {
            drySum += std::fabs(dry[2 * i]);
        }
        std::printf("group tail: the delayed copy sums to %.3f, the same voice without effect sums to %.3f\n", burst, drySum);
        CHECK(drySum > 590.0);
        CHECK(std::fabs(burst - drySum) < 0.01);
        CHECK(std::fabs(tail[2 * 8000] - 0.3f) < 1.0e-6f);
        CHECK(tail[2 * 11000] == 0.0f);
    }

    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        std::vector<float> first = monoBurst(4000, 500, 0.5f);
        feedMono(mixer->voice(0), 1, first);
        MixerControl control = playing({0});
        control.mix.fx.master.delay.enabled = true;
        control.mix.fx.master.delay.timeMs = 40.0f;
        control.mix.fx.master.delay.feedback = 0.0f;
        control.mix.fx.master.delay.mix = 1.0f;
        mixer->publish(control);
        std::vector<float> out = renderAll(*mixer, 600, 480);
        feedMono(mixer->voice(0), 2, std::vector<float>(4000, 0.0f), 30.0);
        const std::vector<float> after = renderAll(*mixer, 3000, 480);
        CHECK(after[2 * (500 + 1920 - 600)] == 0.5f);
        CHECK(allFinite(after));
    }

    {
        const auto build = []() {
            std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
            feedMono(mixer->voice(0), 1, std::vector<float>(20000, 0.2f));
            feedMono(mixer->voice(1), 1, monoBurst(20000, 700, 0.6f));
            MixerControl control = playing({0, 1});
            control.voices[1].group = 1;
            control.mix.fx.master = everythingOn();
            control.mix.fx.groups[0] = everythingOn();
            control.mix.fx.groups[0].delay.timeMs = 11.0f;
            control.mix.layers[0].eqLowDb = 3.0f;
            mixer->publish(control);
            return mixer;
        };
        std::unique_ptr<ClipAudioMixer> a = build();
        std::unique_ptr<ClipAudioMixer> b = build();
        std::unique_ptr<ClipAudioMixer> c = build();
        const std::vector<float> big = renderAll(*a, 9000, 9000);
        const std::vector<float> small = renderAll(*b, 9000, 480);
        const std::vector<float> odd = renderAll(*c, 9000, 777);
        CHECK(sameBits(big, small));
        CHECK(sameBits(big, odd));
        CHECK(allFinite(big));
        std::printf("mixer with effects on the master and a group: render of 9000 frames in one call (above %zu per block), in 480 and in 777 gives the same bits\n", ClipAudioMixer::kMaxBlock);
    }

    {
        const auto render = [](bool disabledButOdd) {
            std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
            feedMono(mixer->voice(0), 1, std::vector<float>(5000, 0.2f));
            MixerControl control = playing({0});
            if (disabledButOdd) {
                control.mix.fx.master.delay.timeMs = 777.0f;
                control.mix.fx.master.reverb.size = 0.9f;
                control.mix.fx.master.compressor.thresholdDb = -50.0f;
                control.mix.fx.groups[1].delay.mix = 1.0f;
            }
            mixer->publish(control);
            return renderAll(*mixer, 5000, 480);
        };
        CHECK(sameBits(render(false), render(true)));
    }

    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        CHECK(mixer->latencyFrames() == Limiter::kLookahead);
        feedMono(mixer->voice(0), 1, monoBurst(4000, 100, 0.5f));
        MixerControl control = playing({0});
        control.mix.limiter = true;
        mixer->publish(control);
        const std::vector<float> out = renderAll(*mixer, 1000, 480);
        CHECK(mixer->latencyFrames() == Limiter::kLookahead);
        CHECK(mixer->stats().latencyFrames == Limiter::kLookahead);
        CHECK(std::fabs(mixer->latencySeconds() - 96.0 / 48000.0) < 1.0e-12);
        CHECK(out[2 * (100 + Limiter::kLookahead)] == 0.5f);
        CHECK(out[2 * 100] == 0.0f);
        control.mix.limiter = false;
        mixer->publish(control);
        renderAll(*mixer, 480, 480);
        CHECK(mixer->latencyFrames() == 0);
        mixer->prepare(96000);
        control.mix.limiter = true;
        mixer->publish(control);
        renderAll(*mixer, 480, 480);
        CHECK(std::fabs(mixer->latencySeconds() - 96.0 / 96000.0) < 1.0e-12);
        CHECK(ClipAudioMixer::latencyFramesFor(control.mix) == Limiter::kLookahead);
        control.mix.limiter = false;
        CHECK(ClipAudioMixer::latencyFramesFor(control.mix) == 0);
    }
}

void testMixerEvents() {
    const auto build = [](bool withEvents, std::vector<AudioFxEvent> events) {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        feedMono(mixer->voice(0), 1, std::vector<float>(30000, 0.2f));
        MixerControl control = playing({0});
        control.mix.fx.master.delay.enabled = true;
        control.mix.fx.master.delay.timeMs = 1.0f;
        control.mix.fx.master.delay.feedback = 0.0f;
        control.mix.fx.master.delay.mix = 0.0f;
        mixer->publish(control);
        if (withEvents) {
            for (const AudioFxEvent& event : events) {
                CHECK(mixer->scheduleFx(event));
            }
        }
        return mixer;
    };
    const AudioFxEvent at1000{1000, static_cast<std::uint8_t>(kAudioFxMasterBus), AudioFxParam::DelayMix, 1.0f};

    std::unique_ptr<ClipAudioMixer> plain = build(false, {});
    const std::vector<float> reference = renderAll(*plain, 4000, 480);

    for (const size_t block : {1u, 64u, 480u, 777u, 4000u}) {
        std::unique_ptr<ClipAudioMixer> mixer = build(true, {at1000});
        const std::vector<float> out = renderAll(*mixer, 4000, block);
        const size_t first = firstDifference(out, reference);
        CHECK(first == 1000);
        const MixerStats stats = mixer->stats();
        CHECK(stats.fxEventsApplied == 1);
        CHECK(stats.fxEventsLate == 0);
        CHECK(stats.fxEventsDropped == 0);
        CHECK(mixer->audioClockFrames() == 4000);
    }
    {
        std::unique_ptr<ClipAudioMixer> mixer = build(true, {at1000});
        const std::vector<float> out = renderAll(*mixer, 4000, 480);
        std::printf("automation event for sample 1000: first changed output sample is %zu, output of the last sample %.6f\n", firstDifference(out, reference), static_cast<double>(out[2 * 3999]));
    }

    {
        std::vector<AudioFxEvent> events;
        events.push_back(AudioFxEvent{3000, static_cast<std::uint8_t>(kAudioFxMasterBus), AudioFxParam::DelayMix, 0.0f});
        events.push_back(at1000);
        std::unique_ptr<ClipAudioMixer> mixer = build(true, events);
        const std::vector<float> out = renderAll(*mixer, 8000, 480);
        CHECK(firstDifference(out, renderAll(*build(false, {}), 8000, 480)) == 1000);
        CHECK(mixer->stats().fxEventsApplied == 2);
        float bump = 0.0f;
        for (size_t i = 1000; i < 3000; ++i) {
            bump = std::max(bump, std::fabs(out[2 * i] - 0.2f));
        }
        std::printf("two automation events: largest deviation between them %.4f, at 2900 %.5f, at 7900 %.7f\n", static_cast<double>(bump), static_cast<double>(out[2 * 2900] - 0.2f), static_cast<double>(out[2 * 7900] - 0.2f));
        CHECK(bump > 0.02f);
        CHECK(std::fabs(out[2 * 2900] - 0.2f) < 0.01f);
        CHECK(std::fabs(out[2 * 7900] - 0.2f) < 1.0e-4f);
    }

    {
        std::unique_ptr<ClipAudioMixer> mixer = build(false, {});
        renderAll(*mixer, 2000, 480);
        CHECK(mixer->scheduleFx(AudioFxEvent{10, static_cast<std::uint8_t>(kAudioFxMasterBus), AudioFxParam::DelayMix, 1.0f}));
        const std::vector<float> out = renderAll(*mixer, 480, 480);
        const MixerStats stats = mixer->stats();
        CHECK(stats.fxEventsLate == 1);
        CHECK(stats.fxEventsApplied == 1);
        std::unique_ptr<ClipAudioMixer> second = build(false, {});
        renderAll(*second, 2000, 480);
        const std::vector<float> same = renderAll(*second, 480, 480);
        CHECK(firstDifference(out, same) == 0);
    }

    {
        std::unique_ptr<ClipAudioMixer> mixer = build(false, {});
        CHECK(!mixer->scheduleFx(AudioFxEvent{10, 25, AudioFxParam::DelayMix, 1.0f}));
        CHECK(!mixer->scheduleFx(AudioFxEvent{10, 0, AudioFxParam::Count, 1.0f}));
        CHECK(!mixer->scheduleFx(AudioFxEvent{10, 0, AudioFxParam::DelayMix, std::numeric_limits<float>::infinity()}));
        CHECK(mixer->stats().fxEventsDropped == 3);
        size_t accepted = 0;
        for (size_t i = 0; i < kFxEventRingSize + 50; ++i) {
            accepted += mixer->scheduleFx(AudioFxEvent{100000 + i, 0, AudioFxParam::Bypass, 0.0f}) ? 1 : 0;
        }
        CHECK(accepted == kFxEventRingSize);
        CHECK(mixer->stats().fxEventsDropped == 3 + 50);
        const std::vector<float> out = renderAll(*mixer, 4800, 480);
        CHECK(allFinite(out));
    }

    {
        std::vector<AudioFxEvent> events;
        events.push_back(AudioFxEvent{2500, static_cast<std::uint8_t>(kAudioFxMasterBus), AudioFxParam::DelayMix, 0.0f});
        events.push_back(AudioFxEvent{1000, static_cast<std::uint8_t>(kAudioFxMasterBus), AudioFxParam::DelayMix, 1.0f});
        std::unique_ptr<ClipAudioMixer> mixer = build(true, events);
        const std::vector<float> out = renderAll(*mixer, 4000, 480);
        std::vector<AudioFxEvent> sorted;
        sorted.push_back(events[1]);
        sorted.push_back(events[0]);
        std::unique_ptr<ClipAudioMixer> again = build(true, sorted);
        CHECK(sameBits(out, renderAll(*again, 4000, 480)));
        CHECK(firstDifference(out, reference) == 1000);
    }

    {
        const AudioFxEvent half{1000, static_cast<std::uint8_t>(kAudioFxMasterBus), AudioFxParam::DelayMix, 0.5f};
        std::unique_ptr<ClipAudioMixer> mixer = build(true, {half});
        renderAll(*mixer, 2000, 480);
        MixerControl control = playing({0});
        control.mix.fx.master.delay.enabled = true;
        control.mix.fx.master.delay.timeMs = 3.0f;
        control.mix.fx.master.delay.feedback = 0.0f;
        control.mix.fx.master.delay.mix = 0.0f;
        mixer->publish(control);
        const std::vector<float> out = renderAll(*mixer, 4000, 480);
        CHECK(std::fabs(out[2 * 3999] - 0.2f * static_cast<float>(std::sqrt(2.0))) < 1.0e-4f);
        CHECK(mixer->stats().fxEventsApplied == 1);
        MixerControl moved = control;
        moved.mix.fx.master.delay.mix = 0.0f;
        moved.mix.fx.master.delay.timeMs = 5.0f;
        moved.mix.fx.master.delay.feedback = 0.1f;
        mixer->publish(moved);
        const std::vector<float> after = renderAll(*mixer, 4000, 480);
        CHECK(after[2 * 3999] > 0.25f);
    }

    {
        std::unique_ptr<ClipAudioMixer> mixer = build(false, {});
        mixer->publish(playing({0}));
        renderAll(*mixer, 2000, 480);
        MixerControl control = playing({0});
        control.mix.fx.master.reverb.enabled = true;
        control.mix.fx.master.reverb.mix = 1.0f;
        mixer->publish(control);
        const std::vector<float> a = renderAll(*mixer, 1000, 480);
        CHECK(allFinite(a));
        CHECK(mixer->stats().fxReductionDb[kAudioFxMasterBus] == 0.0f);
        MixerControl comp = playing({0});
        comp.mix.fx.master.compressor.enabled = true;
        comp.mix.fx.master.compressor.thresholdDb = -40.0f;
        comp.mix.fx.master.compressor.ratio = 10.0f;
        mixer->publish(comp);
        renderAll(*mixer, 4800, 480);
        CHECK(mixer->stats().fxReductionDb[kAudioFxMasterBus] > 10.0f);
        CHECK(mixer->fxMemoryBytes() > 17000000 && mixer->fxMemoryBytes() < 27000000);
        std::printf("memory of the 25 effect chains at 48 kHz: %zu bytes\n", mixer->fxMemoryBytes());
    }
}

class RampReader : public NativeAudioReader {
public:
    RampReader() {
        info_.sampleRate = 48000;
        info_.channels = 2;
        info_.codec = "ramp";
        info_.duration = 90.0;
        total_ = 90ull * 48000ull;
    }

    bool ok() const override { return true; }
    const std::string& error() const override { return error_; }
    const AudioFileInfo& info() const override { return info_; }

    bool seek(double seconds) override {
        cursor_ = static_cast<unsigned long long>(std::llround(std::clamp(seconds, 0.0, info_.duration) * 48000.0));
        return true;
    }

    size_t read(float* stereo, size_t frames) override {
        const unsigned long long left = total_ > cursor_ ? total_ - cursor_ : 0;
        const size_t count = static_cast<size_t>(std::min<unsigned long long>(left, frames));
        for (size_t i = 0; i < count; ++i) {
            const float v = static_cast<float>(static_cast<double>(cursor_ + i) / 48000.0 / 100.0);
            stereo[2 * i] = v;
            stereo[2 * i + 1] = v;
        }
        cursor_ += count;
        return count;
    }

    bool atEnd() const override { return cursor_ >= total_; }

private:
    AudioFileInfo info_;
    std::string error_;
    unsigned long long cursor_ = 0;
    unsigned long long total_ = 0;
};

SourceFactory rampFactory() {
    return [](const std::string&, std::string&) -> std::unique_ptr<AudioFileSource> {
        return std::make_unique<AudioFileSource>(std::make_unique<RampReader>());
    };
}

struct StartMeasure {
    size_t firstFrame = 0;
    double errorMs = 0.0;
    int reportedFrames = 0;
};

StartMeasure measureStart(bool limiter, double extraOffset, bool withEffects) {
    std::unique_ptr<ClipAudioDriver> driver = std::make_unique<ClipAudioDriver>();
    driver->feeder().setSourceFactory(rampFactory());
    driver->setLatencySeconds(0.04);
    driver->setOffsetSeconds(extraOffset);
    driver->startOutputManual(0.04);
    ClipAudioMix mix;
    mix.limiter = limiter;
    if (withEffects) {
        mix.fx.master.compressor.enabled = true;
        mix.fx.master.compressor.thresholdDb = -60.0f;
        mix.fx.master.compressor.mix = 0.0f;
        mix.fx.master.delay.enabled = true;
        mix.fx.master.delay.mix = 0.0f;
        mix.fx.master.reverb.enabled = true;
        mix.fx.master.reverb.mix = 0.0f;
        mix.fx.groups[0] = mix.fx.master;
    }
    driver->setMix(mix);
    std::array<LayerAudioRequest, kClipAudioLayers> layers;
    layers[0].wanted = true;
    layers[0].path = "ramp";
    layers[0].position = 10.0;
    layers[0].rangeIn = 0.0;
    layers[0].rangeOut = 90.0;
    layers[0].nominalSpeed = 1.0;
    driver->update(1.0, layers);
    driver->feeder().pump();
    std::vector<float> out(480 * 2);
    driver->mixer().render(out.data(), 480);
    StartMeasure result;
    for (size_t i = 0; i < 480; ++i) {
        if (out[2 * i] != 0.0f) {
            result.firstFrame = i;
            const double content = static_cast<double>(out[2 * i]) * 100.0;
            const double ideal = 10.0 + static_cast<double>(i) / 48000.0 + 0.04;
            result.errorMs = (content - ideal) * 1000.0;
            break;
        }
    }
    result.reportedFrames = driver->mixer().latencyFrames();
    return result;
}

void testFollowerLatency() {
    const StartMeasure limited = measureStart(true, 0.0, false);
    const StartMeasure free = measureStart(false, 0.0, false);
    const StartMeasure withChains = measureStart(true, 0.0, true);
    const StartMeasure uncompensated = measureStart(true, -96.0 / 48000.0, false);
    std::printf("A/V start alignment through the real driver (ideal = picture position when the sound is heard): limiter on %.4f ms off by (first sound at frame %zu), limiter off %.4f ms (frame %zu), limiter and three idle effect chains %.4f ms, the old behaviour (no compensation) %.4f ms\n", limited.errorMs, limited.firstFrame, free.errorMs, free.firstFrame, withChains.errorMs, uncompensated.errorMs);
    CHECK(limited.firstFrame == static_cast<size_t>(Limiter::kLookahead));
    CHECK(free.firstFrame == 0);
    CHECK(std::fabs(limited.errorMs) < 0.05);
    CHECK(std::fabs(free.errorMs) < 0.05);
    CHECK(std::fabs(withChains.errorMs) < 0.05);
    CHECK(std::fabs(uncompensated.errorMs + 2.0) < 0.05);
    CHECK(limited.reportedFrames == Limiter::kLookahead);
    CHECK(free.reportedFrames == 0);
    AudioFxChain chain;
    CHECK(chain.latencyFrames() == 0);
}

void testDriverPath() {
    const auto level = [](bool effects) {
        std::unique_ptr<ClipAudioDriver> driver = std::make_unique<ClipAudioDriver>();
        driver->feeder().setSourceFactory([](const std::string&, std::string&) -> std::unique_ptr<AudioFileSource> {
            return std::make_unique<AudioFileSource>(std::make_unique<ToneReader>(48000, 440.0, 20.0, 0.5f));
        });
        driver->setLatencySeconds(0.04);
        driver->startOutputManual(0.04);
        ClipAudioMix mix;
        if (effects) {
            mix.fx.master.delay.enabled = true;
            mix.fx.master.delay.timeMs = 1000.0f / (2.0f * 440.0f);
            mix.fx.master.delay.feedback = 0.0f;
            mix.fx.master.delay.toneHz = kFxToneMaxHz;
            mix.fx.master.delay.mix = 0.5f;
        }
        driver->setMix(mix);
        std::array<LayerAudioRequest, kClipAudioLayers> layers;
        layers[0].wanted = true;
        layers[0].path = "tone";
        layers[0].rangeOut = 20.0;
        layers[0].nominalSpeed = 1.0;
        double wall = 0.0;
        double peak = 0.0;
        std::vector<float> block(480 * 2);
        for (int step = 0; step < 240; ++step) {
            wall += 1.0 / 60.0;
            layers[0].position = wall;
            driver->update(wall, layers);
            driver->feeder().pump();
            const size_t frames = 800;
            for (size_t at = 0; at < frames; at += 480) {
                const size_t n = std::min<size_t>(480, frames - at);
                driver->mixer().render(block.data(), n);
                if (step > 120) {
                    for (size_t i = 0; i < n; ++i) {
                        peak = std::max(peak, static_cast<double>(std::fabs(block[2 * i])));
                    }
                }
            }
        }
        return peak;
    };
    const double dry = level(false);
    const double filtered = level(true);
    std::printf("440 Hz tone through the driver: peak %.3f without effects, %.3f with a delay of half a period at half dry/wet (a comb null)\n", dry, filtered);
    CHECK(dry > 0.3);
    CHECK(filtered < dry * 0.15);
}

std::string readFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

std::string withoutCarriageReturns(std::string text) {
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

std::filesystem::path compatFile(const char* name) {
    return std::filesystem::path(NYREXVJ_TEST_DATA) / "compat" / name;
}

std::unique_ptr<Composition> fixtureComposition() {
    std::unique_ptr<Composition> comp = std::make_unique<Composition>();
    comp->audioMix.master.gainDb = -3.0f;
    AudioFxChainSettings& master = comp->audioMix.fx.master;
    master.compressor.enabled = true;
    master.compressor.thresholdDb = -24.0f;
    master.compressor.ratio = 3.0f;
    master.compressor.attackMs = 5.0f;
    master.compressor.releaseMs = 200.0f;
    master.compressor.kneeDb = 3.0f;
    master.compressor.makeupDb = 4.0f;
    master.compressor.mix = 0.75f;
    master.delay.enabled = true;
    master.delay.timeMs = 250.0f;
    master.delay.feedback = 0.5f;
    master.delay.toneHz = 5000.0f;
    master.delay.pingPong = true;
    master.delay.mix = 0.5f;
    master.reverb.enabled = true;
    master.reverb.size = 0.75f;
    master.reverb.damping = 0.25f;
    master.reverb.preDelayMs = 20.0f;
    master.reverb.mix = 0.125f;
    comp->audioMix.fx.groups[0].bypass = true;
    comp->audioMix.fx.groups[0].delay.enabled = true;
    comp->audioMix.fx.groups[0].delay.timeMs = 100.0f;
    return comp;
}

const char* kNewerFx = R"({
  "format": 2,
  "app": "NyrexVJ",
  "name": "Newer audio effects",
  "bpm": 128.0,
  "beatsPerBar": 4,
  "resolution": [1920, 1080],
  "layers": [],
  "audio": {
    "master": {"gainDb": -2.0},
    "fx": {
      "version": 99,
      "master": {"delay": {"enabled": true, "timeMs": 500.0, "mix": 0.9}, "plugins": [{"id": "something-new"}]},
      "routing": "parallel"
    }
  }
})";

bool loads(const std::string& text, Composition& comp, std::vector<std::string>& warnings) {
    std::string error;
    warnings.clear();
    return compositionFromJson(text, comp, error, &warnings);
}

bool mentions(const std::vector<std::string>& warnings, const char* needle) {
    for (const std::string& warning : warnings) {
        if (warning.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool hasAudioFxKey(const std::string& text) {
    const nlohmann::json doc = nlohmann::json::parse(text);
    return doc.contains("audio") && doc["audio"].is_object() && doc["audio"].contains("fx");
}

void testPreset() {
    std::unique_ptr<Composition> plain = std::make_unique<Composition>();
    const std::string plainText = compositionToJson(*plain);
    CHECK(plainText.find("\"audio\"") == std::string::npos);
    CHECK(!hasAudioFxKey(plainText));

    std::unique_ptr<Composition> gainOnly = std::make_unique<Composition>();
    gainOnly->audioMix.master.gainDb = -4.0f;
    const std::string gainText = compositionToJson(*gainOnly);
    CHECK(gainText.find("\"audio\"") != std::string::npos);
    CHECK(!hasAudioFxKey(gainText));

    std::unique_ptr<Composition> filled = fixtureComposition();
    const std::string text = compositionToJson(*filled);
    CHECK(hasAudioFxKey(text));
    CHECK(text.find("\"version\": 1") != std::string::npos);
    CHECK(text.find("\"ratio\"") != std::string::npos);
    CHECK(text.find("\"toneHz\"") != std::string::npos);
    CHECK(text.find("\"attackMs\"") != std::string::npos);
    std::unique_ptr<Composition> loaded = std::make_unique<Composition>();
    std::vector<std::string> warnings;
    CHECK(loads(text, *loaded, warnings));
    CHECK(warnings.empty());
    CHECK(loaded->audioMix.fx == filled->audioMix.fx);
    CHECK(loaded->audioMix.master.gainDb == -3.0f);
    CHECK(compositionToJson(*loaded) == text);

    std::unique_ptr<Composition> onlyDelay = std::make_unique<Composition>();
    onlyDelay->audioMix.fx.master.delay.enabled = true;
    const std::string delayText = compositionToJson(*onlyDelay);
    CHECK(delayText.find("\"delay\"") != std::string::npos);
    CHECK(delayText.find("\"compressor\"") == std::string::npos);
    CHECK(delayText.find("\"reverb\"") == std::string::npos);
    CHECK(delayText.find("\"timeMs\"") == std::string::npos);
    std::unique_ptr<Composition> back = std::make_unique<Composition>();
    CHECK(loads(delayText, *back, warnings));
    CHECK(back->audioMix.fx == onlyDelay->audioMix.fx);

    std::unique_ptr<Composition> again = std::make_unique<Composition>();
    again->audioMix.fx.master.reverb.enabled = true;
    CHECK(loads(plainText, *again, warnings));
    CHECK(again->audioMix.fx.isDefault());
    CHECK(warnings.empty());

    std::unique_ptr<Composition> older = std::make_unique<Composition>();
    CHECK(loads(readFile(compatFile("composition_v0.50.0.json")), *older, warnings));
    CHECK(older->audioMix.isDefault() && older->audioMix.fx.isDefault());
    CHECK(warnings.empty());

    const std::string frozen = withoutCarriageReturns(readFile(compatFile("composition_audio_fx_v1.json")));
    CHECK(!frozen.empty());
    std::unique_ptr<Composition> fromFrozen = std::make_unique<Composition>();
    CHECK(loads(frozen, *fromFrozen, warnings));
    CHECK(warnings.empty());
    CHECK(fromFrozen->audioMix.fx == fixtureComposition()->audioMix.fx);
    CHECK(compositionToJson(*fixtureComposition()) == frozen);

    const std::string newer = withoutCarriageReturns(readFile(compatFile("composition_audio_fx_newer.json")));
    CHECK(!newer.empty());
    CHECK(newer == std::string(kNewerFx) + "\n" || newer == kNewerFx);
    std::unique_ptr<Composition> fromNewer = std::make_unique<Composition>();
    fromNewer->audioMix.fx.master.reverb.enabled = true;
    CHECK(loads(newer, *fromNewer, warnings));
    CHECK(fromNewer->audioMix.fx.isDefault());
    CHECK(fromNewer->audioMix.master.gainDb == -2.0f);
    CHECK(warnings.size() == 1);
    CHECK(mentions(warnings, "version 99"));

    const auto withFx = [&](const std::string& fx) {
        nlohmann::json doc = nlohmann::json::parse(text);
        doc["audio"]["fx"] = nlohmann::json::parse(fx);
        return doc.dump();
    };
    struct Garbage {
        const char* fx;
        const char* needle;
    };
    const Garbage cases[] = {
        {"5", "damaged"},
        {"\"text\"", "damaged"},
        {"[1,2,3]", "damaged"},
        {"null", "damaged"},
        {"{}", "no version"},
        {"{\"version\": \"1\"}", "no version"},
        {"{\"version\": 1.5}", "no version"},
        {"{\"version\": 0, \"master\": {\"delay\": {\"enabled\": true}}}", "version 0"},
        {"{\"version\": -1}", "version -1"},
        {"{\"version\": 2}", "version 2"},
        {"{\"version\": 1, \"master\": 5}", "damaged entries"},
        {"{\"version\": 1, \"groups\": {\"a\": 1}}", "damaged entries"},
        {"{\"version\": 1, \"groups\": [5, {}]}", "damaged entries"},
    };
    for (const Garbage& item : cases) {
        std::unique_ptr<Composition> comp = std::make_unique<Composition>();
        CHECK(loads(withFx(item.fx), *comp, warnings));
        CHECK(mentions(warnings, item.needle));
        CHECK(comp->audioMix.fx.master == AudioFxChainSettings{} || std::string(item.needle) == "damaged entries");
        CHECK(comp->audioMix.master.gainDb == -3.0f);
        CHECK(sanitisedFx(comp->audioMix.fx) == comp->audioMix.fx);
    }

    {
        std::unique_ptr<Composition> comp = std::make_unique<Composition>();
        CHECK(loads(withFx("{\"version\": 1, \"master\": {\"compressor\": {\"enabled\": true, \"thresholdDb\": -500, \"ratio\": 1e9, \"attackMs\": -3, \"releaseMs\": 99999}, \"delay\": {\"timeMs\": 1e12, \"feedback\": 7, \"toneHz\": 1, \"mix\": -2}, \"reverb\": {\"size\": 9, \"damping\": -9, \"preDelayMs\": 1e9, \"mix\": 5}, \"bypass\": \"yes\"}, \"groups\": [{}, {}, {\"delay\": {\"enabled\": true}}], \"extra\": 1}"), *comp, warnings));
        const AudioFxChainSettings& m = comp->audioMix.fx.master;
        CHECK(m.compressor.enabled);
        CHECK(m.compressor.thresholdDb == kFxThresholdMinDb);
        CHECK(m.compressor.ratio == kFxRatioMax);
        CHECK(m.compressor.attackMs == kFxAttackMinMs);
        CHECK(m.compressor.releaseMs == kFxReleaseMaxMs);
        CHECK(m.delay.timeMs == kFxDelayMaxMs);
        CHECK(m.delay.feedback == kFxFeedbackMax);
        CHECK(m.delay.toneHz == kFxToneMinHz);
        CHECK(m.delay.mix == 0.0f);
        CHECK(m.reverb.size == 1.0f && m.reverb.damping == 0.0f && m.reverb.mix == 1.0f);
        CHECK(m.reverb.preDelayMs == kFxPreDelayMaxMs);
        CHECK(!m.bypass);
        CHECK(!comp->audioMix.fx.groups[0].delay.enabled && !comp->audioMix.fx.groups[1].delay.enabled);
        CHECK(warnings.empty());
    }

    {
        std::unique_ptr<Composition> comp = std::make_unique<Composition>();
        comp->audioMix.fx.master.delay.enabled = true;
        std::string json = compositionToJson(*comp);
        std::unique_ptr<Composition> copy = std::make_unique<Composition>();
        CHECK(loads(json, *copy, warnings));
        CHECK(copy->audioMix.fx.master.delay.enabled);
        nlohmann::json doc = nlohmann::json::parse(json);
        doc["audio"]["fx"]["version"] = kAudioFxVersion + 1;
        std::unique_ptr<Composition> future = std::make_unique<Composition>();
        CHECK(loads(doc.dump(), *future, warnings));
        CHECK(future->audioMix.fx.isDefault());
        CHECK(!warnings.empty());
    }
}

}

void testOrder() {
    CHECK(kAudioFxOrderCount == 6);
    for (int i = 0; i < kAudioFxOrderCount; ++i) {
        CHECK(audioFxOrderFromName(audioFxOrderName(i)) == i);
        std::array<int, 3> steps = audioFxOrderSteps(i);
        std::sort(steps.begin(), steps.end());
        CHECK(steps == (std::array<int, 3>{0, 1, 2}));
    }
    CHECK(audioFxOrderFromName("nonsense") == -1);
    AudioFxChainSettings wild;
    wild.order = 200;
    CHECK(sanitisedFxChain(wild).order == 0);
    const std::vector<float> tone = sineStereo(330.0, 48000.0, 48000, 0.5f);
    AudioFxChainSettings s;
    s.compressor.enabled = true;
    s.compressor.thresholdDb = -30.0f;
    s.compressor.ratio = 8.0f;
    s.delay.enabled = true;
    s.delay.mix = 0.6f;
    s.reverb.enabled = true;
    s.reverb.mix = 0.6f;
    AudioFxChain first;
    first.setSettings(s, true);
    std::vector<float> a = tone;
    processInBlocks(first, a, 480);
    s.order = 5;
    AudioFxChain last;
    last.setSettings(s, true);
    std::vector<float> b = tone;
    processInBlocks(last, b, 480);
    double difference = 0.0;
    for (size_t i = 0; i < a.size(); ++i) {
        difference = std::max(difference, static_cast<double>(std::fabs(a[i] - b[i])));
    }
    CHECK(difference > 0.01);
    s.order = 0;
    AudioFxChain switching;
    switching.setSettings(s, true);
    AudioFxChain steadyChain;
    steadyChain.setSettings(s, true);
    std::vector<float> out = tone;
    std::vector<float> steady = tone;
    const size_t at = 24000;
    size_t done = 0;
    while (done < tone.size() / 2) {
        if (done == at) {
            AudioFxChainSettings other = s;
            other.order = 3;
            switching.setSettings(other, false);
        }
        const size_t n = std::min<size_t>(480, tone.size() / 2 - done);
        switching.process(out.data() + done * 2, n);
        steadyChain.process(steady.data() + done * 2, n);
        done += n;
    }
    const double calm = std::max(maxStep(steady, 12000, at - 100), maxStep(tone, 12000, at - 100));
    const double swap = maxStep(out, at - 5, at + 4000);
    std::printf("order change: steady step %.4f, around the change %.4f\n", calm, swap);
    CHECK(swap <= calm * 1.5 + 0.002);
    CHECK(allFinite(out));
    CHECK(switching.settings().order == 3);
    std::unique_ptr<Composition> ordered = std::make_unique<Composition>();
    ordered->audioMix.fx.groups[1].order = 4;
    ordered->audioMix.fx.groups[1].reverb.enabled = true;
    const std::string text = compositionToJson(*ordered);
    CHECK(text.find("reverb-compressor-delay") != std::string::npos);
    std::unique_ptr<Composition> back = std::make_unique<Composition>();
    std::vector<std::string> warnings;
    CHECK(loads(text, *back, warnings) && warnings.empty());
    CHECK(back->audioMix.fx.groups[1].order == 4 && back->audioMix.fx.groups[0].order == 0 && back->audioMix.fx.master.order == 0);
    std::unique_ptr<Composition> plain = std::make_unique<Composition>();
    plain->audioMix.fx.master.reverb.enabled = true;
    CHECK(compositionToJson(*plain).find("\"order\"") == std::string::npos);
}

int main(int argc, char** argv) {
    if (argc >= 3 && std::string(argv[1]) == "--write-fixtures") {
        const std::filesystem::path folder = argv[2];
        std::ofstream(folder / "composition_audio_fx_v1.json", std::ios::binary) << compositionToJson(*fixtureComposition());
        std::ofstream(folder / "composition_audio_fx_newer.json", std::ios::binary) << kNewerFx;
        return 0;
    }
    testSettings();
    testEventRing();
    testDelayImpulse();
    testCompressor();
    testReverb();
    testDryWetAndBypass();
    testRobustness();
    testSilenceAndDenormals();
    testDeterminism();
    testCost();
    testMixerChains();
    testMixerEvents();
    testFollowerLatency();
    testDriverPath();
    testPreset();
    testOrder();
    return testing::finish();
}
