#include "check.hpp"
#include "core/wav_writer.hpp"

#include "audio/clip_audio_driver.hpp"
#include "audio/clip_audio_dsp.hpp"
#include "audio/clip_audio_follow.hpp"
#include "audio/clip_audio_mixer.hpp"
#include "audio/clip_audio_output.hpp"
#include "audio/clip_audio_source.hpp"
#include "audio/clip_audio_types.hpp"
#include "audio/clip_audio_voice.hpp"
#include "core/composition.hpp"
#include "core/preset.hpp"

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <random>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <cstdint>
#include <string>
#include <vector>
#include <chrono>
#include <thread>

#ifndef _WIN32
#include <csignal>
#include <sys/resource.h>
#endif

using namespace nvj;

namespace {

constexpr double kPi = 3.14159265358979323846;

std::vector<float> sine(double hz, double rate, size_t frames, float amplitude, size_t offset = 0) {
    std::vector<float> out(frames * 2);
    for (size_t i = 0; i < frames; ++i) {
        const float v = amplitude * static_cast<float>(std::sin(2.0 * kPi * hz * static_cast<double>(i + offset) / rate));
        out[2 * i] = v;
        out[2 * i + 1] = v;
    }
    return out;
}

double rmsOf(const std::vector<float>& stereo, size_t from, size_t to) {
    double sum = 0.0;
    size_t n = 0;
    for (size_t i = from; i < to && 2 * i < stereo.size(); ++i) {
        sum += static_cast<double>(stereo[2 * i]) * static_cast<double>(stereo[2 * i]);
        ++n;
    }
    return n > 0 ? std::sqrt(sum / static_cast<double>(n)) : 0.0;
}

double peakOf(const std::vector<float>& stereo, size_t from = 0) {
    double peak = 0.0;
    for (size_t i = from * 2; i < stereo.size(); ++i) {
        peak = std::max(peak, static_cast<double>(std::fabs(stereo[i])));
    }
    return peak;
}

double toDb(double ratio) {
    return 20.0 * std::log10(std::max(ratio, 1.0e-12));
}

double zeroCrossingHz(const std::vector<float>& stereo, size_t from, size_t to, double rate) {
    int crossings = 0;
    size_t first = 0;
    size_t last = 0;
    for (size_t i = from + 1; i < to && 2 * i < stereo.size(); ++i) {
        if (stereo[2 * (i - 1)] < 0.0f && stereo[2 * i] >= 0.0f) {
            if (crossings == 0) {
                first = i;
            }
            last = i;
            ++crossings;
        }
    }
    if (crossings < 2) {
        return 0.0;
    }
    return static_cast<double>(crossings - 1) * rate / static_cast<double>(last - first);
}

double stripGainDb(const AudioStrip& strip, double hz) {
    StripDsp dsp;
    dsp.prepare(kClipAudioRate);
    std::vector<float> in = sine(hz, kClipAudioRate, 48000, 0.1f);
    std::vector<float> out = in;
    dsp.process(strip, true, out.data(), 48000);
    return toDb(rmsOf(out, 24000, 48000) / rmsOf(in, 24000, 48000));
}

void testTypes() {
    CHECK(dbToGain(0.0f) == 1.0f);
    CHECK(std::fabs(dbToGain(-6.0f) - 0.5012f) < 0.001f);
    CHECK(std::fabs(dbToGain(6.0f) - 1.9953f) < 0.001f);
    CHECK(dbToGain(-60.0f) == 0.0f);
    CHECK(dbToGain(-200.0f) == 0.0f);
    CHECK(finiteAudioOr(std::numeric_limits<float>::quiet_NaN(), 3.0f) == 3.0f);
    CHECK(finiteAudioOr(std::numeric_limits<float>::infinity(), 3.0f) == 3.0f);

    AudioStrip strip;
    CHECK(strip.isDefault());
    CHECK(!strip.hasEq());
    strip.gainDb = 999.0f;
    strip.eqLowDb = -999.0f;
    strip.eqMidDb = std::numeric_limits<float>::quiet_NaN();
    strip.filterHz = 1.0f;
    strip.filter = StripFilter::LowPass;
    const AudioStrip clean = sanitisedStrip(strip);
    CHECK(clean.gainDb == kMaxStripDb);
    CHECK(clean.eqLowDb == -kMaxEqDb);
    CHECK(clean.eqMidDb == 0.0f);
    CHECK(clean.filterHz == kMinFilterHz);
    CHECK(!clean.isDefault());

    ClipAudioMix mix;
    CHECK(mix.isDefault());
    mix.ceilingDb = 5.0f;
    CHECK(sanitisedMix(mix).ceilingDb == kMaxCeilingDb);
    mix.ceilingDb = -99.0f;
    CHECK(sanitisedMix(mix).ceilingDb == kMinCeilingDb);
    mix.ceilingDb = std::numeric_limits<float>::quiet_NaN();
    CHECK(sanitisedMix(mix).ceilingDb == kDefaultCeilingDb);

    CHECK(std::string(stripFilterName(StripFilter::HighPass)) == "highpass");
    CHECK(stripFilterFromName("lowpass") == StripFilter::LowPass);
    CHECK(stripFilterFromName("nonsense") == StripFilter::Off);
}

void testFilters() {
    const BiquadCoefficients lowShelfFilter = lowShelf(48000.0, 120.0, 6.0);
    CHECK(std::fabs(biquadMagnitudeDb(lowShelfFilter, 48000.0, 20.0) - 6.0) < 0.3);
    CHECK(std::fabs(biquadMagnitudeDb(lowShelfFilter, 48000.0, 8000.0)) < 0.2);
    const BiquadCoefficients highShelfFilter = highShelf(48000.0, 8000.0, -6.0);
    CHECK(std::fabs(biquadMagnitudeDb(highShelfFilter, 48000.0, 20000.0) + 6.0) < 0.5);
    CHECK(std::fabs(biquadMagnitudeDb(highShelfFilter, 48000.0, 200.0)) < 0.2);
    const BiquadCoefficients bell = peaking(48000.0, 1000.0, 0.9, 6.0);
    CHECK(std::fabs(biquadMagnitudeDb(bell, 48000.0, 1000.0) - 6.0) < 0.05);
    CHECK(std::fabs(biquadMagnitudeDb(bell, 48000.0, 60.0)) < 0.5);
    const BiquadCoefficients lp = lowPass(48000.0, 1000.0, 0.7071);
    CHECK(std::fabs(biquadMagnitudeDb(lp, 48000.0, 1000.0) + 3.01) < 0.1);
    CHECK(biquadMagnitudeDb(lp, 48000.0, 10000.0) < -35.0);
    const BiquadCoefficients hp = highPass(48000.0, 1000.0, 0.7071);
    CHECK(std::fabs(biquadMagnitudeDb(hp, 48000.0, 1000.0) + 3.01) < 0.1);
    CHECK(biquadMagnitudeDb(hp, 48000.0, 100.0) < -35.0);

    AudioStrip strip;
    strip.eqMidDb = 6.0f;
    CHECK(std::fabs(stripGainDb(strip, 1000.0) - 6.0) < 0.15);
    CHECK(std::fabs(stripGainDb(strip, 100.0)) < 1.0);
    strip = AudioStrip{};
    strip.eqLowDb = -12.0f;
    CHECK(std::fabs(stripGainDb(strip, 40.0) + 12.0) < 1.0);
    CHECK(std::fabs(stripGainDb(strip, 4000.0)) < 0.2);
    strip = AudioStrip{};
    strip.eqHighDb = 9.0f;
    CHECK(std::fabs(stripGainDb(strip, 16000.0) - 9.0) < 1.5);
    strip = AudioStrip{};
    strip.filter = StripFilter::LowPass;
    strip.filterHz = 2000.0f;
    CHECK(std::fabs(stripGainDb(strip, 2000.0) + 3.0) < 0.3);
    CHECK(stripGainDb(strip, 12000.0) < -30.0);
    CHECK(std::fabs(stripGainDb(strip, 200.0)) < 0.2);
    strip.filter = StripFilter::HighPass;
    strip.filterHz = 500.0f;
    CHECK(stripGainDb(strip, 50.0) < -30.0);
    CHECK(std::fabs(stripGainDb(strip, 5000.0)) < 0.2);

    strip = AudioStrip{};
    strip.gainDb = -6.0f;
    CHECK(std::fabs(stripGainDb(strip, 1000.0) + 6.0) < 0.05);
    strip.gainDb = 12.0f;
    CHECK(std::fabs(stripGainDb(strip, 1000.0) - 12.0) < 0.05);

    AudioStrip neutral;
    StripDsp dsp;
    dsp.prepare(kClipAudioRate);
    std::vector<float> in = sine(440.0, kClipAudioRate, 4800, 0.5f);
    std::vector<float> out = in;
    dsp.process(neutral, true, out.data(), 4800);
    CHECK(out == in);
    CHECK(!dsp.eqActive());
    CHECK(!dsp.filterActive());
}

void testGainRamp() {
    StripDsp dsp;
    dsp.prepare(kClipAudioRate);
    AudioStrip strip;
    std::vector<float> ones(480 * 2, 1.0f);
    std::vector<float> block = ones;
    dsp.process(strip, true, block.data(), 480);
    block = ones;
    dsp.process(strip, false, block.data(), 480);
    double biggestStep = 0.0;
    for (size_t i = 1; i < 480; ++i) {
        biggestStep = std::max(biggestStep, static_cast<double>(std::fabs(block[2 * i] - block[2 * (i - 1)])));
    }
    CHECK(biggestStep < 0.01);
    CHECK(block[2 * 479] == 0.0f);
    block = ones;
    dsp.process(strip, false, block.data(), 480);
    CHECK(peakOf(block) == 0.0);
    block = ones;
    dsp.process(strip, true, block.data(), 480);
    CHECK(block[0] > 0.0f && block[0] < 0.01f);
    CHECK(block[2 * 479] == 1.0f);
}

void testLimiter() {
    Limiter limiter;
    limiter.prepare(kClipAudioRate);
    limiter.setCeilingDb(-1.0f);
    const double ceiling = std::pow(10.0, -1.0 / 20.0);
    std::vector<float> loud = sine(220.0, kClipAudioRate, 48000, 4.0f);
    limiter.process(loud.data(), 48000);
    CHECK(peakOf(loud) <= ceiling + 1.0e-6);
    CHECK(limiter.stats().clampedSamples == 0);
    CHECK(limiter.stats().overSamples > 1000);
    CHECK(limiter.stats().maxReductionDb > 10.0f);
    CHECK(limiter.stats().maxReductionDb < 14.0f);
    bool finite = true;
    for (float v : loud) {
        finite = finite && std::isfinite(v);
    }
    CHECK(finite);

    limiter.prepare(kClipAudioRate);
    limiter.setCeilingDb(-1.0f);
    std::vector<float> quiet = sine(440.0, kClipAudioRate, 4800, 0.5f);
    std::vector<float> processed = quiet;
    limiter.process(processed.data(), 4800);
    bool identical = true;
    for (size_t i = Limiter::kLookahead; i < 4800; ++i) {
        if (std::fabs(processed[2 * i] - quiet[2 * (i - static_cast<size_t>(Limiter::kLookahead))]) > 1.0e-6f) {
            identical = false;
        }
    }
    CHECK(identical);
    CHECK(limiter.stats().limitedSamples == 0);
    CHECK(limiter.latencyFrames() == Limiter::kLookahead);

    limiter.prepare(kClipAudioRate);
    limiter.setCeilingDb(-6.0f);
    std::vector<float> burst(2000 * 2, 0.0f);
    for (size_t i = 1000; i < 1010; ++i) {
        burst[2 * i] = 8.0f;
        burst[2 * i + 1] = -8.0f;
    }
    limiter.process(burst.data(), 2000);
    CHECK(peakOf(burst) <= std::pow(10.0, -6.0 / 20.0) + 1.0e-6);
    CHECK(limiter.stats().clampedSamples == 0);

    limiter.prepare(kClipAudioRate);
    limiter.setCeilingDb(-1.0f);
    std::vector<float> bad(512 * 2, 0.25f);
    bad[10] = std::numeric_limits<float>::quiet_NaN();
    bad[21] = std::numeric_limits<float>::infinity();
    bad[300] = -std::numeric_limits<float>::infinity();
    limiter.process(bad.data(), 512);
    bool allFinite = true;
    for (float v : bad) {
        allFinite = allFinite && std::isfinite(v) && std::fabs(v) <= 1.0f;
    }
    CHECK(allFinite);

    limiter.prepare(kClipAudioRate);
    limiter.setCeilingDb(-1.0f);
    std::vector<float> lead(4800 * 2, 3.0f);
    limiter.process(lead.data(), 4800);
    std::vector<float> after(48000 * 2, 0.3f);
    limiter.process(after.data(), 48000);
    CHECK(std::fabs(after[2 * 47999] - 0.3f) < 0.005f);
    CHECK(after[2 * 2000] < 0.3f);
}

std::vector<float> resampleTone(int sourceRate, double hz, double seconds, float amplitude, size_t& producedFrames) {
    ToneReader* raw = new ToneReader(sourceRate, hz, seconds, amplitude);
    AudioFileSource source{std::unique_ptr<NativeAudioReader>(raw)};
    std::vector<float> out;
    std::vector<float> block(1024 * 2);
    for (;;) {
        const size_t got = source.read(block.data(), 1024);
        out.insert(out.end(), block.begin(), block.begin() + static_cast<std::ptrdiff_t>(got * 2));
        if (got < 1024) {
            break;
        }
    }
    producedFrames = out.size() / 2;
    return out;
}

void testResampler() {
    const int rates[] = {8000, 11025, 16000, 22050, 32000, 44100, 48000, 88200, 96000, 176400, 192000};
    for (const int rate : rates) {
        size_t frames = 0;
        const double hz = rate <= 8000 ? 1000.0 : 997.0;
        std::vector<float> out = resampleTone(rate, hz, 2.0, 0.5f, frames);
        const double expected = 2.0 * kClipAudioRate;
        CHECK(std::fabs(static_cast<double>(frames) - expected) < 300.0);
        const double rms = rmsOf(out, 4800, 90000);
        CHECK(std::fabs(rms - 0.5 / std::sqrt(2.0)) < 0.008);
        const double measured = zeroCrossingHz(out, 4800, 90000, kClipAudioRate);
        CHECK(std::fabs(measured - hz) < 1.0);
    }

    size_t frames = 0;
    std::vector<float> out = resampleTone(96000, 30000.0, 1.0, 0.8f, frames);
    const double alias96 = toDb(rmsOf(out, 4800, 40000) / (0.8 / std::sqrt(2.0)));
    std::printf("alias 30 kHz at 96 kHz: %.1f dB\n", alias96);
    CHECK(alias96 < -60.0);
    out = resampleTone(192000, 40000.0, 1.0, 0.8f, frames);
    const double alias192 = toDb(rmsOf(out, 4800, 40000) / (0.8 / std::sqrt(2.0)));
    std::printf("alias 40 kHz at 192 kHz: %.1f dB\n", alias192);
    CHECK(alias192 < -60.0);
    out = resampleTone(44100, 20000.0, 1.0, 0.8f, frames);
    const double nearNyquist = toDb(rmsOf(out, 4800, 40000) / (0.8 / std::sqrt(2.0)));
    std::printf("20 kHz at 44.1 kHz: %.2f dB\n", nearNyquist);
    CHECK(nearNyquist > -1.0);
    out = resampleTone(8000, 3500.0, 1.0, 0.8f, frames);
    CHECK(std::fabs(toDb(rmsOf(out, 4800, 40000) / (0.8 / std::sqrt(2.0)))) < 1.0);
}


void writeChunk(AudioVoice& voice, uint32_t generation, const std::vector<float>& mono, size_t from, size_t count, double startTimeline, bool end) {
    VoiceChunk* chunk = voice.beginWrite();
    CHECK(chunk != nullptr);
    if (chunk == nullptr) {
        return;
    }
    chunk->generation = generation;
    chunk->frames = static_cast<uint32_t>(count);
    chunk->end = end;
    chunk->startTimeline = startTimeline;
    for (size_t i = 0; i < count; ++i) {
        const float v = from + i < mono.size() ? mono[from + i] : 0.0f;
        chunk->data[2 * i] = v;
        chunk->data[2 * i + 1] = -v;
    }
    voice.commitWrite();
}

std::vector<float> rampSignal(size_t frames) {
    std::vector<float> v(frames);
    for (size_t i = 0; i < frames; ++i) {
        v[i] = static_cast<float>(i) * 1.0e-4f;
    }
    return v;
}

void testVoice() {
    std::unique_ptr<AudioVoice> voice = std::make_unique<AudioVoice>();
    voice->setGeneration(1);
    const std::vector<float> ramp = rampSignal(3072);
    for (size_t c = 0; c < 3; ++c) {
        writeChunk(*voice, 1, ramp, c * 1024, 1024, static_cast<double>(c * 1024) / 48000.0, false);
    }
    CHECK(voice->chunksQueued() == 3);
    std::vector<float> out(3000 * 2);
    size_t got = voice->read(out.data(), 3000, 1.0);
    CHECK(got == 3000);
    bool exact = true;
    for (size_t i = 0; i < 3000; ++i) {
        if (out[2 * i] != ramp[i] || out[2 * i + 1] != -ramp[i]) {
            exact = false;
        }
    }
    CHECK(exact);
    CHECK(voice->active());

    voice = std::make_unique<AudioVoice>();
    voice->setGeneration(1);
    for (size_t c = 0; c < 3; ++c) {
        writeChunk(*voice, 1, ramp, c * 1024, 1024, 0.0, false);
    }
    std::vector<float> fast(1000 * 2);
    got = voice->read(fast.data(), 1000, 2.0);
    CHECK(got == 1000);
    CHECK(std::fabs(fast[2 * 10] - ramp[20]) < 1.0e-6f);
    CHECK(std::fabs(fast[2 * 999] - ramp[1998]) < 1.0e-5f);

    voice = std::make_unique<AudioVoice>();
    voice->setGeneration(1);
    writeChunk(*voice, 1, ramp, 0, 1024, 0.0, false);
    std::vector<float> slow(100 * 2);
    got = voice->read(slow.data(), 100, 0.5);
    CHECK(got == 100);
    CHECK(std::fabs(slow[2 * 1] - (ramp[0] + ramp[1]) * 0.5f) < 1.0e-6f);
    CHECK(std::fabs(slow[2 * 3] - (ramp[1] + ramp[2]) * 0.5f) < 1.0e-6f);

    voice = std::make_unique<AudioVoice>();
    voice->setGeneration(1);
    writeChunk(*voice, 1, ramp, 0, 1024, 0.0, false);
    std::vector<float> big(2000 * 2, 9.0f);
    got = voice->read(big.data(), 2000, 1.0);
    CHECK(got < 2000);
    CHECK(voice->underruns() == 1);
    CHECK(voice->underrunFrames() > 900);
    CHECK(big[2 * 1999] == 0.0f);
    got = voice->read(big.data(), 500, 1.0);
    CHECK(voice->underruns() == 1);
    CHECK(voice->underrunFrames() > 1300);
    writeChunk(*voice, 1, ramp, 2048, 1024, 0.5, false);
    got = voice->read(big.data(), 100, 1.0);
    CHECK(got == 100);
    CHECK(voice->underruns() == 1);

    voice = std::make_unique<AudioVoice>();
    voice->setGeneration(1);
    writeChunk(*voice, 1, ramp, 0, 1024, 0.0, false);
    std::vector<float> first(10 * 2);
    voice->read(first.data(), 10, 1.0);
    const unsigned long long flushesBefore = voice->flushes();
    voice->setGeneration(2);
    writeChunk(*voice, 2, ramp, 2000, 1024, 5.0, false);
    voice->read(first.data(), 10, 1.0);
    CHECK(std::fabs(first[0] - ramp[2000]) < 1.0e-6f);
    CHECK(voice->flushes() == flushesBefore + 1);
    CHECK(voice->discardedChunks() >= 1);
    CHECK(voice->timeline() >= 5.0);
    CHECK(voice->timeline() < 5.0 + 20.0 / 48000.0 + 1.0e-9);

    voice = std::make_unique<AudioVoice>();
    voice->setGeneration(1);
    writeChunk(*voice, 1, ramp, 0, 100, 0.0, true);
    std::vector<float> tail(300 * 2);
    got = voice->read(tail.data(), 300, 1.0);
    CHECK(got >= 98 && got <= 100);
    CHECK(voice->ended());
    CHECK(voice->underruns() == 0);
    CHECK(tail[2 * 299] == 0.0f);

    voice = std::make_unique<AudioVoice>();
    voice->setGeneration(1);
    for (size_t c = 0; c < kVoiceChunkCount; ++c) {
        writeChunk(*voice, 1, ramp, 0, 16, 0.0, false);
    }
    CHECK(voice->beginWrite() == nullptr);
    CHECK(voice->chunksQueued() == kVoiceChunkCount);

    voice = std::make_unique<AudioVoice>();
    voice->setGeneration(1);
    writeChunk(*voice, 1, ramp, 0, 1024, 0.0, false);
    std::vector<float> none(64 * 2, 5.0f);
    CHECK(voice->read(none.data(), 64, std::numeric_limits<double>::quiet_NaN()) == 0);
    CHECK(none[0] == 0.0f);
    CHECK(voice->read(none.data(), 64, -1.0) == 0);
    CHECK(voice->read(none.data(), 64, 0.0) == 0);
    CHECK(voice->read(none.data(), 64, 1000.0) <= 64);
}

void feedConstant(ClipAudioMixer& mixer, int layer, float value, size_t frames) {
    AudioVoice& voice = mixer.voice(layer);
    voice.setGeneration(1);
    std::vector<float> data(frames, value);
    size_t written = 0;
    while (written < frames) {
        const size_t n = std::min<size_t>(1024, frames - written);
        writeChunk(voice, 1, data, written, n, 0.0, false);
        written += n;
    }
}

MixerControl activeControl(std::initializer_list<int> layers) {
    MixerControl control;
    for (const int layer : layers) {
        control.voices[static_cast<size_t>(layer)].active = true;
        control.voices[static_cast<size_t>(layer)].rate = 1.0;
    }
    return control;
}

float levelAfter(ClipAudioMixer& mixer, size_t frames) {
    std::vector<float> out(frames * 2);
    mixer.render(out.data(), frames);
    return out[2 * (frames - 1)];
}

void testMixer() {
    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        feedConstant(*mixer, 0, 0.2f, 20000);
        feedConstant(*mixer, 1, 0.1f, 20000);
        MixerControl control = activeControl({0, 1});
        control.mix.limiter = false;
        mixer->publish(control);
        CHECK(std::fabs(levelAfter(*mixer, 2000) - 0.3f) < 1.0e-5f);

        control.mix.layers[0].gainDb = -6.0f;
        mixer->publish(control);
        levelAfter(*mixer, 480);
        CHECK(std::fabs(levelAfter(*mixer, 480) - (0.2f * 0.50119f + 0.1f)) < 1.0e-4f);

        control.mix.layers[1].mute = true;
        mixer->publish(control);
        levelAfter(*mixer, 480);
        CHECK(std::fabs(levelAfter(*mixer, 480) - 0.2f * 0.50119f) < 1.0e-4f);

        control.mix.layers[1].mute = false;
        control.mix.layers[1].solo = true;
        mixer->publish(control);
        levelAfter(*mixer, 480);
        CHECK(std::fabs(levelAfter(*mixer, 480) - 0.1f) < 1.0e-4f);

        control.mix.layers[0].solo = true;
        mixer->publish(control);
        levelAfter(*mixer, 480);
        CHECK(std::fabs(levelAfter(*mixer, 480) - (0.2f * 0.50119f + 0.1f)) < 1.0e-4f);

        control.mix.layers[0].solo = false;
        control.mix.layers[1].solo = false;
        control.mix.layers[0].gainDb = 0.0f;
        control.mix.master.gainDb = -6.0f;
        mixer->publish(control);
        levelAfter(*mixer, 480);
        CHECK(std::fabs(levelAfter(*mixer, 480) - 0.3f * 0.50119f) < 1.0e-4f);

        control.mix.master.mute = true;
        mixer->publish(control);
        levelAfter(*mixer, 480);
        CHECK(levelAfter(*mixer, 480) == 0.0f);
        const MixerStats stats = mixer->stats();
        CHECK(stats.blocks > 5);
        CHECK(stats.frames > 4000);
        CHECK(stats.layerPeak[0] >= 0.0f);
    }
    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        feedConstant(*mixer, 0, 0.2f, 20000);
        feedConstant(*mixer, 1, 0.1f, 20000);
        feedConstant(*mixer, 2, 0.05f, 20000);
        MixerControl control = activeControl({0, 1, 2});
        control.mix.limiter = false;
        control.voices[0].group = 1;
        control.voices[1].group = 1;
        control.voices[2].group = 2;
        control.mix.groups[0].gainDb = -6.0f;
        mixer->publish(control);
        levelAfter(*mixer, 480);
        CHECK(std::fabs(levelAfter(*mixer, 480) - (0.3f * 0.50119f + 0.05f)) < 1.0e-4f);
        control.mix.groups[1].solo = true;
        mixer->publish(control);
        levelAfter(*mixer, 480);
        CHECK(std::fabs(levelAfter(*mixer, 480) - 0.05f) < 1.0e-4f);
        control.mix.groups[1].solo = false;
        control.mix.groups[0].mute = true;
        mixer->publish(control);
        levelAfter(*mixer, 480);
        CHECK(std::fabs(levelAfter(*mixer, 480) - 0.05f) < 1.0e-4f);
        control.mix.groups[0].mute = false;
        control.mix.layers[2].solo = true;
        mixer->publish(control);
        levelAfter(*mixer, 480);
        CHECK(std::fabs(levelAfter(*mixer, 480) - 0.05f) < 1.0e-4f);
    }
    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        feedConstant(*mixer, 0, 0.9f, 20000);
        feedConstant(*mixer, 1, 0.9f, 20000);
        MixerControl control = activeControl({0, 1});
        control.mix.limiter = false;
        mixer->publish(control);
        CHECK(levelAfter(*mixer, 480) == 1.0f);
        CHECK(mixer->stats().clippedSamples > 0);
        control.mix.limiter = true;
        control.mix.ceilingDb = -3.0f;
        mixer->publish(control);
        mixer->clearStats();
        levelAfter(*mixer, 4800);
        const float settled = levelAfter(*mixer, 4800);
        CHECK(settled <= std::pow(10.0f, -3.0f / 20.0f) + 1.0e-5f);
        CHECK(settled > 0.5f);
        CHECK(mixer->stats().limiterReductionDb > 3.0f);
        CHECK(mixer->stats().limitedSamples > 0);
    }
    {
        std::unique_ptr<ClipAudioMixer> a = std::make_unique<ClipAudioMixer>();
        std::unique_ptr<ClipAudioMixer> b = std::make_unique<ClipAudioMixer>();
        for (ClipAudioMixer* m : {a.get(), b.get()}) {
            AudioVoice& voice = m->voice(0);
            voice.setGeneration(1);
            std::vector<float> data = sine(330.0, 48000.0, 9000, 0.9f);
            std::vector<float> mono(9000);
            for (size_t i = 0; i < 9000; ++i) {
                mono[i] = data[2 * i];
            }
            for (size_t c = 0; c < 9; ++c) {
                writeChunk(voice, 1, mono, c * 1000 % 9000, 1000, 0.0, false);
            }
            MixerControl control = activeControl({0});
            control.mix.layers[0].eqLowDb = 6.0f;
            control.mix.layers[0].filter = StripFilter::LowPass;
            control.mix.layers[0].filterHz = 3000.0f;
            m->publish(control);
        }
        std::vector<float> outA(8000 * 2);
        std::vector<float> outB(8000 * 2);
        a->render(outA.data(), 5000);
        a->render(outA.data() + 5000 * 2, 3000);
        b->render(outB.data(), 8000);
        CHECK(outA == outB);
        CHECK(peakOf(outA) > 0.2);
    }
    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        AudioVoice& voice = mixer->voice(0);
        voice.setGeneration(1);
        std::vector<float> mono(2000, 0.3f);
        mono[100] = std::numeric_limits<float>::quiet_NaN();
        mono[200] = std::numeric_limits<float>::infinity();
        writeChunk(voice, 1, mono, 0, 1000, 0.0, false);
        writeChunk(voice, 1, mono, 1000, 1000, 0.0, false);
        MixerControl control = activeControl({0});
        control.mix.layers[0].eqMidDb = 3.0f;
        mixer->publish(control);
        std::vector<float> out(1500 * 2);
        mixer->render(out.data(), 1500);
        bool finite = true;
        for (float v : out) {
            finite = finite && std::isfinite(v) && std::fabs(v) <= 1.0f;
        }
        CHECK(finite);
    }
    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        MixerControl control = activeControl({0, 1, 2, 3});
        control.voices[0].rate = std::numeric_limits<double>::quiet_NaN();
        control.voices[1].group = 99;
        control.mix.layers[0].gainDb = std::numeric_limits<float>::quiet_NaN();
        mixer->publish(control);
        std::vector<float> out(480 * 2, 1.0f);
        mixer->render(out.data(), 480);
        CHECK(peakOf(out) == 0.0);
    }
}

void testSource() {
    {
        AudioFileSource source{std::make_unique<ToneReader>(48000, 440.0, 4.0, 0.5f)};
        CHECK(source.ok());
        CHECK(std::fabs(source.duration() - 4.0) < 1.0e-9);
        CHECK(source.seek(1.5));
        CHECK(std::fabs(source.position() - 1.5) < 1.0e-9);
        std::vector<float> out(1000 * 2);
        CHECK(source.read(out.data(), 1000) == 1000);
        bool exact = true;
        for (size_t i = 0; i < 1000; ++i) {
            const float expected = 0.5f * static_cast<float>(std::sin(2.0 * kPi * 440.0 * static_cast<double>(72000 + i) / 48000.0));
            if (std::fabs(out[2 * i] - expected) > 1.0e-6f) {
                exact = false;
            }
        }
        CHECK(exact);
        CHECK(std::fabs(source.position() - (1.5 + 1000.0 / 48000.0)) < 1.0e-9);
        CHECK(source.seek(3.9));
        std::vector<float> tail(20000 * 2);
        const size_t got = source.read(tail.data(), 20000);
        CHECK(got == 4800);
        CHECK(source.atEnd());
        CHECK(source.read(tail.data(), 100) == 0);
        CHECK(source.seek(0.0));
        CHECK(!source.atEnd());
        CHECK(source.read(tail.data(), 100) == 100);
    }
    {
        AudioFileSource source{std::make_unique<ToneReader>(44100, 1000.0, 3.0, 0.5f)};
        CHECK(source.seek(1.0));
        std::vector<float> out(2000 * 2);
        CHECK(source.read(out.data(), 2000) == 2000);
        double worst = 0.0;
        for (size_t i = 0; i < 2000; ++i) {
            const double t = 1.0 + static_cast<double>(i) / 48000.0;
            const double expected = 0.5 * std::sin(2.0 * kPi * 1000.0 * t);
            worst = std::max(worst, std::fabs(out[2 * i] - expected));
        }
        std::printf("seek error 44.1 kHz, worst sample deviation %.5f\n", worst);
        CHECK(worst < 0.003);
        double drift = 0.0;
        std::vector<float> all;
        CHECK(source.seek(0.0));
        size_t total = 0;
        std::vector<float> block(4096 * 2);
        for (;;) {
            const size_t got = source.read(block.data(), 4096);
            total += got;
            if (got < 4096) {
                break;
            }
        }
        drift = std::fabs(static_cast<double>(total) - 3.0 * 48000.0);
        CHECK(drift <= 1.0);
    }
    {
        AudioFileSource missing{std::unique_ptr<NativeAudioReader>()};
        CHECK(!missing.ok());
        std::string error;
        CHECK(openAudioSource("/nonexistent/clip.wav", error) == nullptr);
        CHECK(!error.empty());
        CHECK(isAudioFileName("a/b/Track.MP3"));
        CHECK(isAudioFileName("x.flac"));
        CHECK(!isAudioFileName("x.mp4"));
        CHECK(!isAudioFileName("noext"));
        CHECK(!isAudioFileName("dir.wav/file"));
    }
}

SourceFactory toneFactory() {
    return [](const std::string& path, std::string& error) -> std::unique_ptr<AudioFileSource> {
        if (path.rfind("tone:", 0) != 0) {
            error = "boom";
            return nullptr;
        }
        int rate = 48000;
        double hz = 440.0;
        double seconds = 1.0;
        std::sscanf(path.c_str(), "tone:%d:%lf:%lf", &rate, &hz, &seconds);
        return std::make_unique<AudioFileSource>(std::make_unique<ToneReader>(rate, hz, seconds, 0.5f));
    };
}

void testFeeder() {
    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        ClipAudioFeeder feeder(*mixer);
        feeder.setSourceFactory(toneFactory());
        FeedCommand command;
        command.serial = 1;
        command.path = "tone:44100:440:3";
        command.startSeconds = 0.5;
        feeder.command(0, command);
        feeder.pump();
        const FeedStatus status = feeder.status(0);
        CHECK(status.open);
        CHECK(!status.failed);
        CHECK(std::fabs(status.duration - 3.0) < 1.0e-9);
        CHECK(status.sampleRate == 44100);
        CHECK(status.codec == "tone");
        CHECK(mixer->voice(0).chunksQueued() == ClipAudioFeeder::kTargetChunks);
        MixerControl control = activeControl({0});
        control.mix.limiter = false;
        mixer->publish(control);
        std::vector<float> out;
        std::vector<float> block(480 * 2);
        for (int i = 0; i < 20; ++i) {
            mixer->render(block.data(), 480);
            out.insert(out.end(), block.begin(), block.end());
            feeder.pump();
        }
        const double hz = zeroCrossingHz(out, 200, 9000, 48000.0);
        std::printf("feeder tone measured %.2f Hz\n", hz);
        CHECK(std::fabs(hz - 440.0) < 1.5);
        CHECK(mixer->voice(0).timeline() > 0.5 + 0.15);
        CHECK(mixer->voice(0).timeline() < 0.5 + 0.25);
        CHECK(mixer->voice(0).underruns() == 0);

        command.serial = 2;
        command.path = "tone:48000:880:3";
        command.startSeconds = 1.0;
        feeder.command(0, command);
        feeder.pump();
        out.clear();
        for (int i = 0; i < 20; ++i) {
            mixer->render(block.data(), 480);
            out.insert(out.end(), block.begin(), block.end());
            feeder.pump();
        }
        const double hz2 = zeroCrossingHz(out, 100, 9000, 48000.0);
        CHECK(std::fabs(hz2 - 880.0) < 3.0);
        CHECK(mixer->voice(0).flushes() >= 1);
        CHECK(std::fabs(mixer->voice(0).timeline() - 1.0) < 0.25);
        CHECK(feeder.status(0).seeks == 2);

        command.serial = 3;
        command.path = "nope";
        feeder.command(0, command);
        feeder.pump();
        const FeedStatus failed = feeder.status(0);
        CHECK(failed.failed);
        CHECK(failed.error == "boom");
        CHECK(!failed.open);
        mixer->render(block.data(), 480);
        mixer->render(block.data(), 480);
        CHECK(peakOf(std::vector<float>(block)) == 0.0);

        command.serial = 4;
        command.path.clear();
        feeder.command(0, command);
        feeder.pump();
        CHECK(!feeder.status(0).failed);
        CHECK(!feeder.status(0).open);
        feeder.command(-1, command);
        feeder.command(9, command);
        CHECK(feeder.status(7).error.empty());
    }
    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        ClipAudioFeeder feeder(*mixer);
        feeder.setSourceFactory(toneFactory());
        FeedCommand command;
        command.serial = 1;
        command.path = "tone:48000:300:4";
        command.startSeconds = 0.5;
        command.loop = true;
        command.loopIn = 0.5;
        command.loopOut = 1.0;
        feeder.command(0, command);
        feeder.pump();
        MixerControl control = activeControl({0});
        control.mix.limiter = false;
        mixer->publish(control);
        double lowest = 10.0;
        double highest = 0.0;
        std::vector<float> block(480 * 2);
        for (int i = 0; i < 400; ++i) {
            mixer->render(block.data(), 480);
            feeder.pump();
            const double t = mixer->voice(0).timeline();
            lowest = std::min(lowest, t);
            highest = std::max(highest, t);
        }
        CHECK(feeder.status(0).loops >= 6);
        CHECK(lowest >= 0.49);
        CHECK(highest <= 1.02);
        CHECK(mixer->voice(0).underruns() == 0);
        CHECK(!feeder.status(0).ended);
    }
    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        ClipAudioFeeder feeder(*mixer);
        feeder.setSourceFactory(toneFactory());
        FeedCommand command;
        command.serial = 1;
        command.path = "tone:48000:300:4";
        command.startSeconds = 1.0;
        command.endAt = 1.5;
        feeder.command(0, command);
        feeder.pump();
        MixerControl control = activeControl({0});
        control.mix.limiter = false;
        mixer->publish(control);
        std::vector<float> out;
        std::vector<float> block(480 * 2);
        for (int i = 0; i < 100; ++i) {
            mixer->render(block.data(), 480);
            out.insert(out.end(), block.begin(), block.end());
            feeder.pump();
        }
        size_t lastLoud = 0;
        for (size_t i = 0; i < out.size() / 2; ++i) {
            if (std::fabs(out[2 * i]) > 0.01f) {
                lastLoud = i;
            }
        }
        std::printf("end at frame %zu (expected 24000)\n", lastLoud);
        CHECK(lastLoud > 23900 && lastLoud <= 24001);
        CHECK(feeder.status(0).ended);
        CHECK(mixer->voice(0).ended());
        CHECK(mixer->voice(0).underruns() == 0);
    }
    {
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        ClipAudioFeeder feeder(*mixer);
        feeder.setSourceFactory(toneFactory());
        feeder.start();
        FeedCommand command;
        command.serial = 1;
        command.path = "tone:48000:300:4";
        feeder.command(2, command);
        for (int i = 0; i < 200 && mixer->voice(2).chunksQueued() < ClipAudioFeeder::kTargetChunks; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(mixer->voice(2).chunksQueued() == ClipAudioFeeder::kTargetChunks);
        feeder.stop();
        feeder.stop();
        CHECK(!feeder.threaded());
    }
}

struct Gate {
    std::mutex mutex;
    std::condition_variable wake;
    bool open = false;
    int waiting = 0;
    int opened = 0;
    int closed = 0;

    template <typename Ready>
    bool reaches(Ready ready) {
        std::unique_lock<std::mutex> lock(mutex);
        return wake.wait_for(lock, std::chrono::seconds(20), ready);
    }
    void pass() {
        std::unique_lock<std::mutex> lock(mutex);
        ++waiting;
        wake.notify_all();
        wake.wait(lock, [this]() { return open; });
        --waiting;
    }
    bool blocks() {
        return reaches([this]() { return waiting > 0; });
    }
    void count(int& counter) {
        const std::lock_guard<std::mutex> lock(mutex);
        ++counter;
        wake.notify_all();
    }
    void release() {
        const std::lock_guard<std::mutex> lock(mutex);
        open = true;
        wake.notify_all();
    }
    bool everyFileClosed() {
        return reaches([this]() { return waiting == 0 && closed == opened; });
    }
};

struct SlowReader : ToneReader {
    std::shared_ptr<Gate> gate;
    std::string where;
    int reads = 0;
    int seeks = 0;

    SlowReader(std::shared_ptr<Gate> blocking, std::string step) : ToneReader(48000, 660.0, 60.0), gate(std::move(blocking)), where(std::move(step)) { gate->count(gate->opened); }
    ~SlowReader() override { gate->count(gate->closed); }
    bool seek(double seconds) override {
        if (where == "seek" && ++seeks > 1) {
            gate->pass();
        }
        return ToneReader::seek(seconds);
    }
    size_t read(float* stereo, size_t frames) override {
        if (where == "read" && ++reads > 3) {
            gate->pass();
        }
        return ToneReader::read(stereo, frames);
    }
};

SourceFactory slowFactory(const std::shared_ptr<Gate>& gate, const std::string& where) {
    return [gate, where, tones = toneFactory()](const std::string& path, std::string& error) -> std::unique_ptr<AudioFileSource> {
        if (path != "slow") {
            return tones(path, error);
        }
        if (where == "open") {
            gate->pass();
        }
        return std::make_unique<AudioFileSource>(std::make_unique<SlowReader>(gate, where));
    };
}

bool becomes(const std::function<bool()>& ready) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (!ready()) {
        if (std::chrono::steady_clock::now() > until) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

FeedCommand feedOf(unsigned serial, const std::string& path, double start = 0.0) {
    FeedCommand command;
    command.serial = serial;
    command.path = path;
    command.startSeconds = start;
    return command;
}

void testSlowFilesLeaveTheOthersAlone() {
    for (const char* where : {"open", "read", "seek"}) {
        const std::shared_ptr<Gate> gate = std::make_shared<Gate>();
        std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
        ClipAudioFeeder feeder(*mixer);
        feeder.setSourceFactory(slowFactory(gate, where));
        feeder.start();
        const auto full = [&mixer](int layer) { return mixer->voice(layer).chunksQueued() + 1 >= ClipAudioFeeder::kTargetChunks; };
        feeder.command(0, feedOf(1, "tone:48000:440:3600"));
        CHECK(becomes([&]() { return full(0); }));
        feeder.command(1, feedOf(2, "slow"));
        if (std::string(where) == "seek") {
            CHECK(becomes([&]() { return full(1); }));
            feeder.command(1, feedOf(3, "slow", 30.0));
        }
        CHECK(gate->blocks());
        MixerControl control = activeControl({0});
        control.mix.limiter = false;
        mixer->publish(control);
        std::vector<float> block(kVoiceChunkFrames * 2);
        std::vector<float> out;
        int refilled = 0;
        while (refilled < 60) {
            mixer->render(block.data(), kVoiceChunkFrames);
            out.insert(out.end(), block.begin(), block.end());
            const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
            while (!full(0) && std::chrono::steady_clock::now() < until) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            if (!full(0)) {
                break;
            }
            ++refilled;
        }
        std::printf("a file that hangs in %s: the other sound was refilled %d of 60 times, %llu gaps\n", where, refilled, mixer->voice(0).underruns());
        CHECK(refilled == 60);
        CHECK(mixer->voice(0).underruns() == 0);
        CHECK(std::fabs(zeroCrossingHz(out, 200, out.size() / 2, 48000.0) - 440.0) < 1.0);

        const auto began = std::chrono::steady_clock::now();
        std::thread patience([gate]() {
            std::this_thread::sleep_for(std::chrono::seconds(4));
            gate->release();
        });
        feeder.stop();
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        CHECK(seconds < 3.0);
        feeder.command(0, feedOf(4, "tone:48000:880:3600"));
        feeder.command(1, feedOf(5, "tone:48000:220:3600"));
        feeder.start();
        CHECK(becomes([&]() { return feeder.status(0).open && feeder.status(1).open; }));
        patience.join();
        CHECK(gate->everyFileClosed());
        CHECK(feeder.status(1).open && feeder.status(1).duration == 3600.0);
        feeder.stop();
    }
}

void testStateBelongsToTheNewestFile() {
    const std::shared_ptr<Gate> gate = std::make_shared<Gate>();
    std::unique_ptr<ClipAudioMixer> mixer = std::make_unique<ClipAudioMixer>();
    ClipAudioFeeder feeder(*mixer);
    feeder.setSourceFactory(slowFactory(gate, "open"));
    feeder.start();
    feeder.command(0, feedOf(1, "tone:48000:440:3"));
    CHECK(becomes([&]() { return feeder.status(0).open; }));
    CHECK(feeder.status(0).duration == 3.0);
    feeder.command(0, feedOf(2, "slow"));
    CHECK(gate->blocks());
    CHECK(!feeder.status(0).open && feeder.status(0).duration == 0.0);
    feeder.command(0, feedOf(3, "slow", 20.0));
    feeder.command(0, feedOf(4, "slow", 30.0));
    gate->release();
    CHECK(becomes([&]() { return feeder.status(0).open && mixer->voice(0).chunksQueued() >= ClipAudioFeeder::kTargetChunks; }));
    MixerControl control = activeControl({0});
    mixer->publish(control);
    std::vector<float> block(480 * 2);
    mixer->render(block.data(), 480);
    CHECK(std::fabs(mixer->voice(0).timeline() - 30.01) < 0.001);
    CHECK(feeder.status(0).duration == 60.0);
    CHECK(gate->opened == 1);
    feeder.command(0, feedOf(5, std::string()));
    CHECK(gate->everyFileClosed());
    feeder.stop();
}

void testFilesThatDoNotOpen() {
    ClipAudioDriver driver;
    int tries = 0;
    bool there = false;
    driver.feeder().setSourceFactory([&, tones = toneFactory()](const std::string&, std::string& error) -> std::unique_ptr<AudioFileSource> {
        ++tries;
        if (there) {
            return tones("tone:48000:440:3600", error);
        }
        error = "the file contains no sound";
        return nullptr;
    });
    std::array<LayerAudioRequest, kClipAudioLayers> layers;
    layers[0].wanted = true;
    layers[0].path = "loop.mp4";
    layers[0].rangeOut = 10.0;
    layers[0].loops = true;
    double wall = 0.0;
    std::vector<float> block(800 * 2);
    const auto run = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 60.0); ++i) {
            wall += 1.0 / 60.0;
            layers[0].passes = static_cast<long long>(wall / 10.0);
            layers[0].position = wall - 10.0 * static_cast<double>(layers[0].passes);
            driver.update(wall, layers);
            driver.feeder().pump();
            driver.mixer().render(block.data(), 800);
        }
    };
    run(60.0);
    std::printf("a video without sound was opened %d times in 60 s\n", tries);
    CHECK(tries >= 2 && tries <= 7);
    CHECK(driver.status(0).feed.failed && driver.status(0).feed.error == "the file contains no sound");
    there = true;
    run(12.0);
    CHECK(driver.status(0).feed.open && driver.status(0).primed);

    layers[0].wanted = false;
    layers[0].path = "song.wav";
    there = false;
    tries = 0;
    run(25.0);
    CHECK(tries >= 2 && tries <= 4);
    there = true;
    run(12.0);
    CHECK(driver.status(0).feed.open);
}

struct Sim {
    std::unique_ptr<ClipAudioDriver> driver = std::make_unique<ClipAudioDriver>();
    LayerAudioRequest request;
    double wall = 0.0;
    double skew = 0.0;
    double carry = 0.0;
    double speed = 1.0;
    double latency = 0.04;
    double maxDrift = 0.0;
    double sumDrift = 0.0;
    long long samples = 0;
    std::vector<float> block = std::vector<float>(480 * 2);
    std::vector<float> captured;
    bool capture = false;

    Sim(const std::string& path, double skewValue, double speedValue = 1.0) : skew(skewValue), speed(speedValue) {
        driver->feeder().setSourceFactory(toneFactory());
        driver->setLatencySeconds(latency);
        request.wanted = true;
        request.path = path;
        request.nominalSpeed = speed;
        request.rangeIn = 0.0;
        request.rangeOut = 3600.0;
    }

    void step(double dt, double measureAfter = 3.0) {
        wall += dt;
        if (!request.paused && !request.reverse && !request.finished) {
            request.position += speed * dt;
            if (request.loops && request.position >= request.rangeOut) {
                request.position = request.rangeIn + (request.position - request.rangeOut);
                ++request.passes;
            }
        }
        std::array<LayerAudioRequest, kClipAudioLayers> layers;
        layers[0] = request;
        driver->update(wall, layers);
        carry += dt * (1.0 + skew) * static_cast<double>(kClipAudioRate);
        size_t frames = static_cast<size_t>(carry);
        carry -= static_cast<double>(frames);
        while (frames > 0) {
            const size_t n = std::min<size_t>(frames, 480);
            driver->feeder().pump();
            driver->mixer().render(block.data(), n);
            if (capture) {
                captured.insert(captured.end(), block.begin(), block.begin() + static_cast<std::ptrdiff_t>(n * 2));
            }
            frames -= n;
        }
        driver->feeder().pump();
        const LayerAudioStatus status = driver->status(0);
        if (wall > measureAfter && status.audible && status.primed) {
            double drift = status.timeline - (request.position + (latency + driver->mixer().latencySeconds()) * speed);
            const double length = request.rangeOut - request.rangeIn;
            if (request.loops && length > 0.0) {
                drift = std::fmod(drift, length);
                if (drift > length * 0.5) {
                    drift -= length;
                } else if (drift < -length * 0.5) {
                    drift += length;
                }
            }
            maxDrift = std::max(maxDrift, std::fabs(drift));
            sumDrift += std::fabs(drift);
            ++samples;
        }
    }

    void run(double seconds, double dt = 1.0 / 60.0, double measureAfter = 3.0) {
        const double end = wall + seconds;
        while (wall < end) {
            step(dt, measureAfter);
        }
    }
};

void testFollowSimulation() {
    {
        Sim sim("tone:44100:440:3600", 0.0);
        sim.run(60.0);
        const LayerAudioStatus s = sim.driver->status(0);
        std::printf("sync skew 0: max drift %.1f ms, mean %.1f ms, restarts %llu, corrections %llu, underruns %llu\n", sim.maxDrift * 1000.0, sim.sumDrift / static_cast<double>(sim.samples) * 1000.0, s.restarts, s.corrections, s.underruns);
        CHECK(sim.maxDrift < 0.025);
        CHECK(s.restarts == 1);
        CHECK(s.underruns == 0);
        CHECK(s.audible);
    }
    {
        Sim sim("tone:44100:440:3600", 0.0005);
        sim.run(180.0);
        const LayerAudioStatus s = sim.driver->status(0);
        std::printf("sync skew +0.05%%: max drift %.1f ms, mean %.1f ms, restarts %llu, corrections %llu\n", sim.maxDrift * 1000.0, sim.sumDrift / static_cast<double>(sim.samples) * 1000.0, s.restarts, s.corrections);
        CHECK(sim.maxDrift < 0.04);
        CHECK(s.restarts == 1);
        CHECK(s.underruns == 0);
    }
    {
        Sim sim("tone:44100:440:3600", -0.001);
        sim.run(180.0);
        const LayerAudioStatus s = sim.driver->status(0);
        std::printf("sync skew -0.1%%: max drift %.1f ms, mean %.1f ms, restarts %llu\n", sim.maxDrift * 1000.0, sim.sumDrift / static_cast<double>(sim.samples) * 1000.0, s.restarts);
        CHECK(sim.maxDrift < 0.05);
        CHECK(s.restarts == 1);
    }
    {
        Sim sim("tone:44100:440:3600", 0.01);
        sim.run(120.0);
        const LayerAudioStatus s = sim.driver->status(0);
        std::printf("sync skew +1%%: max drift %.1f ms, restarts %llu\n", sim.maxDrift * 1000.0, s.restarts);
        CHECK(sim.maxDrift < 0.1);
        CHECK(s.restarts == 1);
    }
    {
        Sim sim("tone:44100:440:3600", 0.05);
        sim.run(60.0);
        const LayerAudioStatus s = sim.driver->status(0);
        std::printf("sync skew +5%% (beyond the correction range): max drift %.1f ms, restarts %llu\n", sim.maxDrift * 1000.0, s.restarts);
        CHECK(sim.maxDrift < 0.35);
        CHECK(s.restarts > 1);
        CHECK(s.restarts < 60);
    }
    {
        Sim sim("tone:44100:440:3600", 0.0005);
        std::mt19937 rng(12345);
        std::uniform_real_distribution<double> jitter(0.008, 0.040);
        while (sim.wall < 120.0) {
            sim.step(jitter(rng));
        }
        const LayerAudioStatus s = sim.driver->status(0);
        std::printf("sync with frame times 8-40 ms: max drift %.1f ms, restarts %llu\n", sim.maxDrift * 1000.0, s.restarts);
        CHECK(sim.maxDrift < 0.08);
        CHECK(s.restarts <= 2);
    }
    {
        Sim sim("tone:44100:440:3600", 0.0003, 2.0);
        sim.run(60.0);
        const LayerAudioStatus s = sim.driver->status(0);
        std::printf("sync at speed 2: max drift %.1f ms, restarts %llu, rate %.4f\n", sim.maxDrift * 1000.0, s.restarts, s.rate);
        CHECK(sim.maxDrift < 0.08);
        CHECK(std::fabs(s.rate - 2.0) < 0.1);
        CHECK(s.restarts <= 2);
    }
    {
        Sim sim("tone:44100:440:3600", 0.0003, 0.5);
        sim.run(60.0);
        const LayerAudioStatus s = sim.driver->status(0);
        std::printf("sync at speed 0.5: max drift %.1f ms, restarts %llu, rate %.4f\n", sim.maxDrift * 1000.0, s.restarts, s.rate);
        CHECK(sim.maxDrift < 0.05);
        CHECK(std::fabs(s.rate - 0.5) < 0.05);
    }
    {
        Sim sim("tone:44100:440:3600", 0.0);
        sim.run(10.0);
        const unsigned long long before = sim.driver->status(0).restarts;
        sim.request.position += 30.0;
        sim.step(1.0 / 60.0, 1.0e9);
        const LayerAudioStatus jumped = sim.driver->status(0);
        CHECK(jumped.restarts == before + 1);
        CHECK(jumped.lastReason == FollowJump);
        sim.run(1.0, 1.0 / 60.0, 1.0e9);
        sim.maxDrift = 0.0;
        sim.run(5.0, 1.0 / 60.0, 0.0);
        std::printf("after a scrub of 30 s: max drift %.1f ms\n", sim.maxDrift * 1000.0);
        CHECK(sim.maxDrift < 0.03);
    }
    {
        Sim sim("tone:44100:440:3600", 0.0);
        sim.run(5.0);
        sim.request.paused = true;
        sim.run(0.5, 1.0 / 60.0, 1.0e9);
        CHECK(!sim.driver->status(0).audible);
        const unsigned long long before = sim.driver->status(0).restarts;
        sim.request.paused = false;
        sim.run(2.0, 1.0 / 60.0, 1.0e9);
        CHECK(sim.driver->status(0).audible);
        CHECK(sim.driver->status(0).restarts == before + 1);
        sim.request.reverse = true;
        sim.run(0.5, 1.0 / 60.0, 1.0e9);
        CHECK(!sim.driver->status(0).audible);
        sim.request.reverse = false;
        sim.run(2.0, 1.0 / 60.0, 1.0e9);
        CHECK(sim.driver->status(0).audible);
        sim.request.finished = true;
        sim.run(0.5, 1.0 / 60.0, 1.0e9);
        CHECK(!sim.driver->status(0).audible);
        sim.request.finished = false;
        sim.run(2.0, 1.0 / 60.0, 1.0e9);
        CHECK(sim.driver->status(0).audible);
        sim.request.wanted = false;
        sim.run(0.5, 1.0 / 60.0, 1.0e9);
        CHECK(!sim.driver->status(0).wanted);
        CHECK(!sim.driver->status(0).audible);
        CHECK(sim.driver->feeder().status(0).open);
        sim.request.path.clear();
        sim.run(0.5, 1.0 / 60.0, 1.0e9);
        CHECK(sim.driver->feeder().status(0).open == false);
    }
    {
        Sim sim("tone:44100:440:3600", 0.0);
        sim.run(4.0);
        const double frozen = sim.request.position;
        sim.speed = 0.0;
        sim.run(1.0, 1.0 / 60.0, 1.0e9);
        CHECK(sim.request.position == frozen);
        CHECK(!sim.driver->status(0).audible);
        sim.speed = 1.0;
        sim.run(2.0, 1.0 / 60.0, 1.0e9);
        CHECK(sim.driver->status(0).audible);
    }
    {
        Sim sim("tone:44100:440:3600", 0.0002);
        sim.request.loops = true;
        sim.request.rangeIn = 10.0;
        sim.request.rangeOut = 12.0;
        sim.request.position = 10.0;
        sim.run(60.0);
        const LayerAudioStatus s = sim.driver->status(0);
        std::printf("sync with a 2 s loop over 60 s (%lld wraps): max drift %.1f ms, restarts %llu, loops fed %llu\n", sim.request.passes, sim.maxDrift * 1000.0, s.restarts, s.feed.loops);
        CHECK(sim.request.passes >= 28);
        CHECK(sim.maxDrift < 0.06);
        CHECK(s.restarts <= 2);
        CHECK(s.feed.loops >= 25);
        CHECK(s.timeline >= 9.9 && s.timeline <= 12.1);
    }
    {
        Sim sim("tone:44100:440:3600", 0.0);
        sim.run(8.0);
        sim.request.path = "tone:48000:660:3600";
        sim.run(2.0, 1.0 / 60.0, 1.0e9);
        sim.capture = true;
        sim.run(1.0, 1.0 / 60.0, 1.0e9);
        const double hz = zeroCrossingHz(sim.captured, 4800, 40000, 48000.0);
        CHECK(std::fabs(hz - 660.0) < 3.0);
        CHECK(sim.driver->status(0).restarts == 2);
    }
}
}

void testTransitionLane() {
    std::unique_ptr<ClipAudioDriver> driver = std::make_unique<ClipAudioDriver>();
    driver->feeder().setSourceFactory(toneFactory());
    ClipAudioMix mix;
    mix.limiter = false;
    mix.layers[3].solo = true;
    driver->setMix(mix);
    driver->setLatencySeconds(0.0);
    const std::array<LayerAudioRequest, kClipAudioLayers> none;
    std::vector<float> block(480 * 2);
    std::vector<float> out;
    LayerAudioRequest sound;
    sound.path = "tone:48000:440:0.5";
    sound.rangeOut = 0.5;
    const auto play = [&](int from, int to, bool running) {
        for (int i = from; i < to; ++i) {
            const double now = 0.01 * i;
            sound.wanted = running;
            sound.position = running ? std::min(now - 0.1, 0.5) : 0.0;
            sound.finished = running && sound.position >= 0.5;
            driver->setTransition(sound, -6.0206f);
            driver->update(now, none);
            driver->feeder().pump();
            driver->mixer().render(block.data(), 480);
            out.insert(out.end(), block.begin(), block.end());
        }
    };
    play(0, 10, false);
    CHECK(driver->status(kTransitionLane).feed.open && driver->mixer().voice(kTransitionLane).chunksQueued() > 0);
    CHECK(peakOf(out) == 0.0);
    out.clear();
    play(10, 70, true);
    const double hz = zeroCrossingHz(out, 960, 20000, 48000.0);
    CHECK(std::fabs(hz - 440.0) < 6.0);
    CHECK(std::fabs(peakOf(out) - 0.25) < 0.02);
    CHECK(rmsOf(out, 26000, 28000) == 0.0);
    CHECK(driver->mixerStats().layerPeak[0] == 0.0f);

    out.clear();
    sound = LayerAudioRequest{};
    play(70, 80, false);
    CHECK(!driver->status(kTransitionLane).feed.open && peakOf(out) == 0.0);
}

void testFeedback() {
    CHECK(!outputFeedsInput("simulated", "sink.monitor", true));
    CHECK(!outputFeedsInput("sink", "sink.monitor", false));
    CHECK(!outputFeedsInput("sink", "", true));
    CHECK(outputFeedsInput("sink", "sink.monitor", true));
    CHECK(!outputFeedsInput("sink", "other.monitor", true));
    CHECK(outputFeedsInput("{0.0.0.00000000}.{abc}", "out:{0.0.0.00000000}.{abc}", true));
    CHECK(!outputFeedsInput("{0.0.0.00000000}.{abc}", "in:{0.0.0.00000000}.{abc}", true));
    CHECK(outputFeedsInput("", "x.monitor", true));
    CHECK(outputFeedsInput("@DEFAULT_SINK@", "out:any", true));
    CHECK(!outputFeedsInput("", "microphone", false));
}

void testPreset() {
    std::unique_ptr<Composition> plain = std::make_unique<Composition>();
    const std::string plainText = compositionToJson(*plain);
    CHECK(plainText.find("\"audio\"") == std::string::npos);
    std::unique_ptr<Composition> filled = std::make_unique<Composition>();
    filled->audioMix.layers[0].gainDb = -6.5f;
    filled->audioMix.layers[0].mute = true;
    filled->audioMix.layers[1].solo = true;
    filled->audioMix.layers[2].eqLowDb = 4.0f;
    filled->audioMix.layers[2].eqMidDb = -3.0f;
    filled->audioMix.layers[2].eqHighDb = 2.5f;
    filled->audioMix.layers[3].filter = StripFilter::HighPass;
    filled->audioMix.layers[3].filterHz = 240.0f;
    filled->audioMix.groups[1].gainDb = -12.0f;
    filled->audioMix.groups[0].solo = true;
    filled->audioMix.master.gainDb = 3.0f;
    filled->audioMix.master.filter = StripFilter::LowPass;
    filled->audioMix.master.filterHz = 12000.0f;
    filled->audioMix.limiter = false;
    filled->audioMix.ceilingDb = -3.0f;
    const std::string text = compositionToJson(*filled);
    CHECK(text.find("\"audio\"") != std::string::npos);
    std::unique_ptr<Composition> loaded = std::make_unique<Composition>();
    std::string error;
    CHECK(compositionFromJson(text, *loaded, error));
    CHECK(loaded->audioMix.layers[0] == filled->audioMix.layers[0]);
    CHECK(loaded->audioMix.layers[1] == filled->audioMix.layers[1]);
    CHECK(loaded->audioMix.layers[2] == filled->audioMix.layers[2]);
    CHECK(loaded->audioMix.layers[3] == filled->audioMix.layers[3]);
    CHECK(loaded->audioMix.groups[0] == filled->audioMix.groups[0]);
    CHECK(loaded->audioMix.groups[1] == filled->audioMix.groups[1]);
    CHECK(loaded->audioMix.master == filled->audioMix.master);
    CHECK(!loaded->audioMix.limiter && loaded->audioMix.ceilingDb == -3.0f);
    CHECK(compositionToJson(*loaded) == text);
    std::unique_ptr<Composition> again = std::make_unique<Composition>();
    again->audioMix.master.gainDb = 9.0f;
    CHECK(compositionFromJson(plainText, *again, error));
    CHECK(again->audioMix.isDefault());
    std::string damaged = text;
    const size_t at = damaged.find("\"gainDb\"");
    CHECK(at != std::string::npos);
    if (at != std::string::npos) {
        const size_t colon = damaged.find(':', at);
        const size_t end = damaged.find_first_of(",}\n", colon);
        damaged.replace(colon + 1, end - colon - 1, " 400.0");
    }
    std::unique_ptr<Composition> clamped = std::make_unique<Composition>();
    CHECK(compositionFromJson(damaged, *clamped, error));
    bool inRange = true;
    for (const AudioStrip& strip : clamped->audioMix.layers) {
        inRange = inRange && strip.gainDb >= kMinStripDb && strip.gainDb <= kMaxStripDb;
    }
    CHECK(inRange);
    CHECK(clamped->audioMix.ceilingDb >= kMinCeilingDb && clamped->audioMix.ceilingDb <= kMaxCeilingDb);
}

struct FileCase {
    const char* name;
    int rate;
    int channels;
    double seconds;
    bool lossless;
};

bool decodingRequired() {
    const char* value = std::getenv("NYREXVJ_REQUIRE_VIDEO");
    return value != nullptr && *value != '\0';
}

std::vector<float> decodeAll(AudioFileSource& source) {
    std::vector<float> all;
    std::vector<float> block(4096 * 2);
    for (;;) {
        const size_t got = source.read(block.data(), 4096);
        all.insert(all.end(), block.begin(), block.begin() + static_cast<std::ptrdiff_t>(got * 2));
        if (got < 4096) {
            break;
        }
    }
    return all;
}

double crossingsPerSecond(const std::vector<float>& stereo, size_t from, size_t to) {
    int crossings = 0;
    for (size_t i = from + 1; i < to; ++i) {
        if (stereo[2 * (i - 1)] < 0.0f && stereo[2 * i] >= 0.0f) {
            ++crossings;
        }
    }
    return static_cast<double>(crossings) / (static_cast<double>(to - from) / 48000.0);
}

void testFiles() {
    if (!audioDecodingAvailable()) {
        CHECK(!decodingRequired());
        std::printf("audio file decoding skipped: the FFmpeg libraries are not available\n");
        return;
    }
    const FileCase cases[] = {
        {"tone_44100_stereo.flac", 44100, 2, 0.5, true},
        {"tone_8000_mono.flac", 8000, 1, 0.5, true},
        {"tone_8000_float.wav", 8000, 1, 0.5, true},
        {"tone_96000_mono.flac", 96000, 1, 0.5, true},
        {"tone_192000_mono.flac", 192000, 1, 0.5, true},
        {"tone_48000_24bit.flac", 48000, 1, 0.5, true},
        {"tone_22050_mono.mp3", 22050, 1, 0.5, false},
        {"tone_48000_stereo.ogg", 48000, 2, 0.5, false},
        {"tone_48000_stereo.opus", 48000, 2, 0.5, false},
        {"tone_44100_stereo.m4a", 44100, 2, 0.5, false},
    };
    const std::string folder = std::string(NYREXVJ_TEST_DATA) + "/audio/";
    for (const FileCase& item : cases) {
        std::string error;
        std::unique_ptr<AudioFileSource> source = openAudioSource(folder + item.name, error);
        CHECK(source != nullptr);
        if (!source) {
            std::printf("cannot open %s: %s\n", item.name, error.c_str());
            continue;
        }
        const AudioFileInfo info = source->info();
        CHECK(info.sampleRate == item.rate);
        CHECK(info.channels == item.channels);
        CHECK(std::fabs(source->duration() - item.seconds) < (item.lossless ? 0.002 : 0.12));
        const std::vector<float> all = decodeAll(*source);
        const size_t frames = all.size() / 2;
        const double length = static_cast<double>(frames) / 48000.0;
        CHECK(std::fabs(length - item.seconds) < (item.lossless ? 0.001 : 0.12));
        const size_t from = static_cast<size_t>(0.1 * 48000.0);
        const size_t to = std::min(frames, static_cast<size_t>(0.4 * 48000.0));
        float peak = 0.0f;
        for (size_t i = from; i < to; ++i) {
            peak = std::max(peak, std::fabs(all[2 * i]));
        }
        const double hz = crossingsPerSecond(all, from, to);
        CHECK(peak > 0.45f && peak < 0.56f);
        CHECK(std::fabs(hz - 440.0) < 8.0);
        double unequal = 0.0;
        for (size_t i = from; i < to; ++i) {
            unequal = std::max(unequal, static_cast<double>(std::fabs(all[2 * i] - all[2 * i + 1])));
        }
        CHECK(unequal < 0.002);
        double worst = 0.0;
        if (item.lossless) {
            for (size_t i = from; i < to; ++i) {
                const double expected = 0.5 * std::sin(2.0 * kPi * 440.0 * static_cast<double>(i) / 48000.0);
                worst = std::max(worst, std::fabs(static_cast<double>(all[2 * i]) - expected));
            }
            CHECK(worst < 0.01);
            CHECK(source->seek(0.25));
            std::vector<float> after(600 * 2);
            CHECK(source->read(after.data(), 600) == 600);
            double seekWorst = 0.0;
            for (size_t i = 0; i < 600; ++i) {
                const double expected = 0.5 * std::sin(2.0 * kPi * 440.0 * (0.25 + static_cast<double>(i) / 48000.0));
                seekWorst = std::max(seekWorst, std::fabs(static_cast<double>(after[2 * i]) - expected));
            }
            CHECK(seekWorst < 0.01);
            std::printf("%s: %d Hz %d ch, peak %.3f, %.1f Hz, worst deviation %.4f, after a seek %.4f\n", item.name, item.rate, item.channels, static_cast<double>(peak), hz, worst, seekWorst);
        } else {
            std::printf("%s: %d Hz %d ch, peak %.3f, %.1f Hz, length %.3f s\n", item.name, item.rate, item.channels, static_cast<double>(peak), hz, length);
        }
    }
    {
        std::string error;
        std::unique_ptr<AudioFileSource> source = openAudioSource(folder + "tone_32000_surround.flac", error);
        CHECK(source != nullptr);
        if (source) {
            CHECK(source->info().channels == 6);
            const std::vector<float> all = decodeAll(*source);
            float peak = 0.0f;
            for (const float v : all) {
                peak = std::max(peak, std::fabs(v));
            }
            const size_t frames = all.size() / 2;
            const double hz = crossingsPerSecond(all, static_cast<size_t>(0.05 * 48000.0), std::min(frames, static_cast<size_t>(0.2 * 48000.0)));
            CHECK(peak > 0.1f && peak <= 1.0f);
            CHECK(std::fabs(hz - 440.0) < 12.0);
            std::printf("tone_32000_surround.flac: 5.1 down to stereo, peak %.3f, %.1f Hz\n", static_cast<double>(peak), hz);
        }
    }
    {
        std::string error;
        AudioFileInfo info;
        CHECK(probeAudioFile(folder + "tone_44100_stereo.flac", info, error));
        CHECK(info.sampleRate == 44100 && info.channels == 2 && !info.codec.empty());
        CHECK(!probeAudioFile(folder + "nothing.flac", info, error));
        CHECK(openAudioSource(folder + "nothing.flac", error) == nullptr);
    }
}

void testPan() {
    StripDsp dsp;
    dsp.prepare(kClipAudioRate);
    AudioStrip strip;
    strip.pan = -1.0f;
    std::vector<float> block(480 * 2, 1.0f);
    dsp.process(strip, true, block.data(), 480);
    CHECK(block[0] == 1.0f && block[1] == 0.0f);
    CHECK(block[2 * 479] == 1.0f && block[2 * 479 + 1] == 0.0f);
    strip.pan = 0.5f;
    std::fill(block.begin(), block.end(), 1.0f);
    dsp.process(strip, true, block.data(), 480);
    CHECK(std::fabs(block[2 * 479] - 0.5f) < 1e-6f && block[2 * 479 + 1] == 1.0f);
    double biggestStep = 0.0;
    for (size_t i = 1; i < 480; ++i) {
        biggestStep = std::max(biggestStep, static_cast<double>(std::fabs(block[2 * i + 1] - block[2 * (i - 1) + 1])));
    }
    CHECK(biggestStep < 0.01);
    AudioStrip wild;
    wild.pan = 7.0f;
    CHECK(sanitisedStrip(wild).pan == 1.0f);
    wild.pan = std::numeric_limits<float>::quiet_NaN();
    CHECK(sanitisedStrip(wild).pan == 0.0f);
}

void testWavWriter() {
    namespace fs = std::filesystem;
    const fs::path file = fs::temp_directory_path() / "nvj_sound_test.wav";
    WavWriter writer;
    std::string error;
    CHECK(writer.start(file.string(), error));
    std::vector<float> samples(4800);
    for (size_t i = 0; i < samples.size(); ++i) {
        samples[i] = std::sin(static_cast<float>(i) * 0.05f) * 0.5f;
    }
    samples[10] = std::nanf("");
    samples[11] = 9.0f;
    std::vector<float> stereo(samples.size() * 2);
    for (size_t i = 0; i < samples.size(); ++i) {
        stereo[2 * i] = samples[i];
        stereo[2 * i + 1] = -0.25f;
    }
    writer.pushStereo(stereo.data(), samples.size(), 48000);
    writer.pushStereo(stereo.data(), samples.size(), 48000);
    CHECK(std::fabs(writer.seconds() - 0.2) < 1e-6);
    writer.stop();
    CHECK(!writer.recording());
    std::ifstream in(file, std::ios::binary);
    std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(bytes.size() == 44 + 9600 * 4);
    if (bytes.size() >= 44) {
        CHECK(std::string(bytes.begin(), bytes.begin() + 4) == "RIFF" && std::string(bytes.begin() + 8, bytes.begin() + 12) == "WAVE");
        const unsigned rate = bytes[24] | (bytes[25] << 8) | (bytes[26] << 16) | (static_cast<unsigned>(bytes[27]) << 24);
        const unsigned data = bytes[40] | (bytes[41] << 8) | (bytes[42] << 16) | (static_cast<unsigned>(bytes[43]) << 24);
        CHECK(rate == 48000 && data == 9600 * 4 && bytes[22] == 2 && bytes[32] == 4);
        const auto sampleAt = [&](size_t frame, size_t channel) {
            const size_t at = 44 + frame * 4 + channel * 2;
            return static_cast<int>(static_cast<std::int16_t>(bytes[at] | (bytes[at + 1] << 8)));
        };
        CHECK(sampleAt(11, 0) == 32767 && sampleAt(10, 0) == 0);
        CHECK(sampleAt(11, 1) == sampleAt(5000, 1) && std::abs(sampleAt(11, 1) + 8192) <= 1);
    }
    std::error_code ec;
    fs::remove(file, ec);
    WavWriter bad;
    CHECK(!bad.start((fs::temp_directory_path() / "no-such-folder-nvj" / "x.wav").string(), error));
}

struct SoundFile {
    bool valid = false;
    std::uint32_t rate = 0;
    std::uint32_t data = 0;
    std::uint64_t bytes = 0;
    std::vector<std::int16_t> samples;
};

SoundFile readSoundFile(const std::filesystem::path& path) {
    SoundFile found;
    std::ifstream in(path, std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    found.bytes = bytes.size();
    if (bytes.size() < 44 || std::string(bytes.data(), 4) != "RIFF" || std::string(bytes.data() + 36, 4) != "data") {
        return found;
    }
    std::memcpy(&found.rate, bytes.data() + 24, 4);
    std::memcpy(&found.data, bytes.data() + 40, 4);
    std::uint32_t whole = 0;
    std::memcpy(&whole, bytes.data() + 4, 4);
    found.valid = whole == found.data + 36 && 44 + static_cast<std::uint64_t>(found.data) <= found.bytes;
    if (found.valid) {
        found.samples.resize(found.data / 2);
        std::memcpy(found.samples.data(), bytes.data() + 44, found.samples.size() * 2);
    }
    return found;
}

void testSoundFileSurvivesACrash() {
    namespace fs = std::filesystem;
    const fs::path file = fs::temp_directory_path() / "nvj_sound_open.wav";
    WavWriter writer;
    std::string error;
    CHECK(writer.start(file.string(), error));
    const std::vector<float> piece(800 * 2, 0.25f);
    for (int i = 0; i < 60 * 20; ++i) {
        writer.pushStereo(piece.data(), 800, 48000);
    }
    const SoundFile open = readSoundFile(file);
    std::printf("a sound file that is still open has %.1f of 20 s\n", open.data / 192000.0);
    CHECK(open.valid && open.data >= 14u * 192000u);
    CHECK(!open.samples.empty() && std::all_of(open.samples.begin(), open.samples.end(), [](std::int16_t sample) { return sample == 8192; }));
    writer.stop();
    const SoundFile closed = readSoundFile(file);
    CHECK(closed.valid && closed.data == 20u * 192000u && closed.bytes == 44u + closed.data);
    std::error_code ec;
    fs::remove(file, ec);
}

void testLongSoundGoesOnInASecondFile() {
    namespace fs = std::filesystem;
    const fs::path file = fs::temp_directory_path() / "nvj_sound_long.wav";
    const fs::path next = fs::temp_directory_path() / "nvj_sound_long (2).wav";
    WavWriter writer;
    std::string error;
    CHECK(writer.start(file.string(), error, 500000));
    std::vector<float> piece(800 * 2);
    int count = 0;
    for (int i = 0; i < 180; ++i) {
        for (float& sample : piece) {
            sample = static_cast<float>(count++ % 1000) / 1000.0f;
        }
        writer.pushStereo(piece.data(), 800, 48000);
    }
    CHECK(writer.recording() && std::fabs(writer.seconds() - 3.0) < 1e-6);
    writer.stop();
    CHECK(std::fabs(writer.seconds() - 3.0) < 1e-6 && !writer.takeFailure() && writer.path() == file.string());
    const SoundFile first = readSoundFile(file);
    const SoundFile second = readSoundFile(next);
    CHECK(first.valid && second.valid && first.data <= 500000 && first.data > 490000 && first.data + second.data == 576000);
    std::vector<std::int16_t> whole = first.samples;
    whole.insert(whole.end(), second.samples.begin(), second.samples.end());
    bool steady = whole.size() == 288000;
    for (size_t i = 0; i < whole.size(); ++i) {
        steady = steady && std::abs(whole[i] - static_cast<int>(static_cast<double>(i % 1000) * 32.767)) <= 1;
    }
    CHECK(steady);
    std::error_code ec;
    fs::remove(file, ec);
    fs::remove(next, ec);
}

void testSoundFileOnAFullDisk() {
#ifndef _WIN32
    namespace fs = std::filesystem;
    const fs::path file = fs::temp_directory_path() / "nvj_sound_full.wav";
    WavWriter writer;
    std::string error;
    CHECK(writer.start(file.string(), error));
    const std::vector<float> piece(4800 * 2, 0.25f);
    rlimit before{};
    CHECK(getrlimit(RLIMIT_FSIZE, &before) == 0);
    const auto handler = std::signal(SIGXFSZ, SIG_IGN);
    rlimit full = before;
    full.rlim_cur = 1000000;
    CHECK(setrlimit(RLIMIT_FSIZE, &full) == 0);
    for (int i = 0; i < 100; ++i) {
        writer.pushStereo(piece.data(), 4800, 48000);
    }
    CHECK(!writer.recording() && writer.takeFailure() && !writer.takeFailure());
    writer.stop();
    CHECK(setrlimit(RLIMIT_FSIZE, &before) == 0);
    std::signal(SIGXFSZ, handler);
    const SoundFile found = readSoundFile(file);
    std::printf("a sound file on a full disk keeps %.1f of 5.2 s\n", found.data / 192000.0);
    CHECK(found.valid && found.data > 900000);
    std::error_code ec;
    fs::remove(file, ec);
#endif
}

int main() {
    testWavWriter();
    testSoundFileSurvivesACrash();
    testLongSoundGoesOnInASecondFile();
    testSoundFileOnAFullDisk();
    testTypes();
    testFilters();
    testGainRamp();
    testPan();
    testLimiter();
    testResampler();
    testVoice();
    testMixer();
    testSource();
    testFeeder();
    testSlowFilesLeaveTheOthersAlone();
    testStateBelongsToTheNewestFile();
    testFilesThatDoNotOpen();
    testTransitionLane();
    testFollowSimulation();
    testFeedback();
    testPreset();
    testFiles();
    return testing::finish();
}
