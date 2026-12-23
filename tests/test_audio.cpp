#include "audio/audio_analyzer.hpp"
#include "audio/audio_system.hpp"
#include "audio/band_power.hpp"
#include "audio/pitch_detect.hpp"
#include "audio/power_spectrum.hpp"
#include "audio/sample_math.hpp"
#include "core/modulation.hpp"
#include "audio/synthetic_source.hpp"
#include "core/composition.hpp"
#include "check.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979;

void runSine(nvj::AudioAnalyzer& analyzer, double frequency, double amplitude, double seconds, int rate) {
    const int chunk = 800;
    double phase = 0.0;
    std::vector<float> block(chunk);
    for (double t = 0.0; t < seconds; t += static_cast<double>(chunk) / rate) {
        for (int i = 0; i < chunk; ++i) {
            block[static_cast<size_t>(i)] = static_cast<float>(amplitude * std::sin(phase));
            phase += 2.0 * kPi * frequency / rate;
        }
        analyzer.push(block.data(), block.size());
        analyzer.advance(static_cast<double>(chunk) / rate);
    }
}

void testBands() {
    {
        nvj::AudioAnalyzer analyzer;
        analyzer.configure(48000);
        runSine(analyzer, 80.0, 0.5, 1.0, 48000);
        const nvj::AudioFeatures& f = analyzer.features();
        CHECK(f.bass > 0.6f);
        CHECK(f.high < 0.35f);
        CHECK(f.level > 0.4f);
    }
    {
        nvj::AudioAnalyzer analyzer;
        analyzer.configure(48000);
        runSine(analyzer, 6000.0, 0.5, 1.0, 48000);
        const nvj::AudioFeatures& f = analyzer.features();
        CHECK(f.high > 0.6f);
        CHECK(f.bass < 0.35f);
    }
    {
        nvj::AudioAnalyzer analyzer;
        analyzer.configure(44100);
        runSine(analyzer, 1000.0, 0.5, 1.0, 44100);
        const nvj::AudioFeatures& f = analyzer.features();
        CHECK(f.mid > 0.6f);
        CHECK(f.bass < 0.35f);
        CHECK(f.high < 0.35f);
    }
    {
        nvj::AudioAnalyzer analyzer;
        analyzer.configure(48000);
        for (int i = 0; i < 120; ++i) {
            analyzer.advance(1.0 / 60.0);
        }
        const nvj::AudioFeatures& f = analyzer.features();
        CHECK(f.bass < 0.05f && f.mid < 0.05f && f.high < 0.05f && f.level < 0.05f);
        CHECK(f.beatCount == 0);
    }
    {
        nvj::AudioAnalyzer analyzer;
        analyzer.configure(48000);
        runSine(analyzer, 80.0, 0.5, 0.6, 48000);
        for (int i = 0; i < 90; ++i) {
            analyzer.advance(1.0 / 60.0);
        }
        CHECK(analyzer.features().bass < 0.1f);
    }
}

void testSpectrumShape() {
    nvj::AudioAnalyzer analyzer;
    analyzer.configure(48000);
    runSine(analyzer, 1000.0, 0.5, 1.0, 48000);
    const nvj::AudioFeatures& f = analyzer.features();
    int peakBin = 0;
    for (int i = 0; i < nvj::kSpectrumBins; ++i) {
        if (f.spectrum[static_cast<size_t>(i)] > f.spectrum[static_cast<size_t>(peakBin)]) {
            peakBin = i;
        }
    }
    const double expected = std::log(1000.0 / 30.0) / std::log(16000.0 / 30.0) * nvj::kSpectrumBins;
    CHECK(std::fabs(static_cast<double>(peakBin) - expected) < 6.0);
    for (float value : f.spectrum) {
        CHECK(value >= 0.0f && value <= 1.0f);
    }
    for (float value : f.wave) {
        CHECK(value >= 0.0f && value <= 1.0f);
    }
}

void testTempo(float bpm) {
    nvj::AudioSystem system;
    CHECK(system.select(nvj::AudioSystem::demoId()));
    CHECK(system.active());
    for (int i = 0; i < 60 * 14; ++i) {
        system.update(1.0 / 60.0, bpm);
    }
    const nvj::AudioFeatures& f = system.features();
    CHECK(f.active);
    CHECK(f.beatCount >= static_cast<unsigned>(bpm / 60.0f * 14.0f * 0.7f));
    CHECK(f.bpmConfidence > 0.5f);
    CHECK(std::fabs(f.bpm - bpm) < bpm * 0.04f);
}

void testSystem() {
    nvj::AudioSystem system;
    CHECK(!system.active());
    CHECK(system.select(""));
    CHECK(!system.select("out:does-not-exist"));
    CHECK(!system.error().empty());
    CHECK(system.select(nvj::AudioSystem::demoId()));
    for (int i = 0; i < 180; ++i) {
        system.update(1.0 / 60.0, 120.0f);
    }
    CHECK(system.features().bass > 0.3f);
    CHECK(system.select(""));
    for (int i = 0; i < 240; ++i) {
        system.update(1.0 / 60.0, 120.0f);
    }
    CHECK(!system.features().active);
    CHECK(system.features().bass < 0.05f);
}

void testVirtualAudio() {
    nvj::AudioFeatures a = nvj::virtualAudio(0.0, 0.0);
    nvj::AudioFeatures b = nvj::virtualAudio(0.5, 0.25);
    CHECK(!a.active);
    CHECK(a.kick > 0.95f);
    CHECK(b.kick < a.kick);
    for (int i = 0; i < nvj::kSpectrumBins; ++i) {
        CHECK(a.spectrum[static_cast<size_t>(i)] >= 0.0f && a.spectrum[static_cast<size_t>(i)] <= 1.0f);
    }
    CHECK(a.band(nvj::BandOff) == 0.0f);
    CHECK(a.band(nvj::BandKick) == a.kick);
}

void testNames() {
    for (int i = 0; i < nvj::AudioBandCount; ++i) {
        CHECK(nvj::audioBandFromName(nvj::audioBandName(i)) == i);
    }
    for (int i = 0; i < nvj::ModTargetCount; ++i) {
        CHECK(nvj::modTargetFromName(nvj::modTargetName(i)) == i);
    }
    CHECK(nvj::audioBandFromName("nonsense") == nvj::BandOff);
}

}

void testPitch() {
    for (const float hz : {82.41f, 220.0f, 440.0f, 1000.0f}) {
        std::vector<float> samples(2048);
        for (size_t i = 0; i < samples.size(); ++i) {
            const double t = static_cast<double>(i) / 48000.0;
            samples[i] = static_cast<float>(0.6 * std::sin(6.283185307 * hz * t) + 0.2 * std::sin(6.283185307 * 2.0 * hz * t));
        }
        const nvj::PitchResult found = nvj::detectPitch(samples.data(), samples.size(), 48000);
        CHECK(std::fabs(found.hz - hz) / hz < 0.01f && found.clarity > 0.9f);
    }
    std::vector<float> silence(2048, 0.0f);
    CHECK(nvj::detectPitch(silence.data(), silence.size(), 48000).hz == 0.0f);
    CHECK(nvj::detectPitch(nullptr, 0, 48000).hz == 0.0f);
    CHECK(std::fabs(nvj::pitchPosition(nvj::kPitchLowHz)) < 1e-5f && std::fabs(nvj::pitchPosition(nvj::kPitchHighHz) - 1.0f) < 1e-5f && nvj::pitchPosition(0.0f) == 0.0f);
    CHECK(nvj::noteInOctave(261.63f) == 0.0f && std::fabs(nvj::noteInOctave(440.0f) - 9.0f / 11.0f) < 1e-5f);
    nvj::AudioAnalyzer analyzer;
    analyzer.configure(48000);
    runSine(analyzer, 220.0, 0.5, 1.0, 48000);
    const nvj::AudioFeatures& f = analyzer.features();
    CHECK(std::fabs(f.pitch - nvj::pitchPosition(220.0f)) < 0.03f && std::fabs(f.note - 9.0f / 11.0f) < 1e-5f && f.pitchClarity > 0.9f);
    nvj::Modulators modulators;
    CHECK(std::fabs(nvj::modulationSource(nvj::BandPitch, f, modulators, 0.0, 4) - f.pitch) < 1e-6f);
    CHECK(std::fabs(nvj::modulationSource(nvj::BandNote, f, modulators, 0.0, 4) - f.note) < 1e-6f);
    CHECK(std::string(nvj::audioBandName(nvj::BandPitch)) == "Pitch" && std::string(nvj::audioBandName(nvj::BandNote)) == "Note");
}

namespace {

std::vector<float> noise(size_t count, float amplitude, unsigned seed) {
    std::vector<float> samples(count);
    for (float& sample : samples) {
        seed = seed * 1664525u + 1013904223u;
        sample = amplitude * static_cast<float>(static_cast<int>(seed)) / 2147483648.0f;
    }
    return samples;
}

void testPowerSpectrum() {
    constexpr size_t kSize = nvj::PowerSpectrum::kSamples;
    const std::vector<float> ring = noise(kSize, 0.9f, 7u);
    for (const size_t oldest : {size_t{0}, size_t{1}, size_t{777}, kSize - 1}) {
        const float gain = 0.75f;
        const float* const power = nvj::PowerSpectrum::measure(ring.data(), oldest, gain, nvj::PowerSpectrum::kBins - 1);
        double worst = 0.0;
        for (size_t bin = 0; bin < nvj::PowerSpectrum::kBins; bin += bin < 8 || bin > nvj::PowerSpectrum::kBins - 9 ? 1 : 97) {
            double re = 0.0;
            double im = 0.0;
            for (size_t i = 0; i < kSize; ++i) {
                const double window = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(kSize - 1));
                const double value = static_cast<double>(ring[(oldest + i) % kSize]) * window * static_cast<double>(gain);
                const double angle = 2.0 * kPi * static_cast<double>(bin * i % kSize) / static_cast<double>(kSize);
                re += value * std::cos(angle);
                im -= value * std::sin(angle);
            }
            worst = std::max(worst, std::fabs(std::sqrt(static_cast<double>(power[bin])) - std::sqrt(re * re + im * im)));
        }
        CHECK(worst < 2e-4);
    }
    const std::vector<float> all(nvj::PowerSpectrum::measure(ring.data(), 5, 1.0f, nvj::PowerSpectrum::kBins - 1), nvj::PowerSpectrum::measure(ring.data(), 5, 1.0f, nvj::PowerSpectrum::kBins - 1) + nvj::PowerSpectrum::kBins);
    for (const size_t highest : {size_t{0}, size_t{3}, size_t{682}, size_t{1022}}) {
        const float* const some = nvj::PowerSpectrum::measure(ring.data(), 5, 1.0f, highest);
        CHECK(std::equal(some, some + highest + 1, all.begin()));
    }
}

void testSampleMath() {
    for (const size_t count : {size_t{0}, size_t{1}, size_t{3}, size_t{4}, size_t{7}, size_t{16}, size_t{37}}) {
        std::vector<float> raw = noise(count, 20.0f, 3u + static_cast<unsigned>(count));
        if (count > 6) {
            raw[0] = std::numeric_limits<float>::quiet_NaN();
            raw[2] = std::numeric_limits<float>::infinity();
            raw[count - 1] = -std::numeric_limits<float>::infinity();
        }
        std::vector<float> clean(count, 99.0f);
        const float peak = nvj::cleanSamples(raw.data(), clean.data(), count);
        float expectedPeak = 0.0f;
        double expectedSum = 0.0;
        std::vector<float> scaled(count);
        std::vector<float> added(count, 0.5f);
        nvj::scaleSamples(clean.data(), scaled.data(), count, 1.5f);
        nvj::addSamples(clean.data(), added.data(), count, 0.25f);
        for (size_t i = 0; i < count; ++i) {
            const float expected = std::isfinite(raw[i]) ? std::clamp(raw[i], -8.0f, 8.0f) : 0.0f;
            CHECK(clean[i] == expected && scaled[i] == expected * 1.5f && added[i] == 0.5f + expected * 0.25f);
            expectedPeak = std::max(expectedPeak, std::fabs(expected));
            expectedSum += static_cast<double>(expected) * static_cast<double>(expected);
        }
        CHECK(peak == expectedPeak);
        CHECK(std::fabs(static_cast<double>(nvj::squareSum(clean.data(), count)) - expectedSum) <= expectedSum * 1e-6);
    }
    std::vector<float> amplitudes = {0.0f, 1e-9f, 1e-7f, 1e-4f, 9.9e-5f, 0.01f, 0.316227766f, 0.3162f, 0.5f, 0.70710678f, 0.99999f, 1.0f, 4.0f, 100.0f};
    for (float value = 1e-5f; value < 0.5f; value *= 1.0037f) {
        amplitudes.push_back(value);
    }
    std::vector<float> levels(amplitudes.size());
    nvj::loudnessLevels(amplitudes.data(), levels.data(), amplitudes.size());
    float worst = 0.0f;
    for (size_t i = 0; i < amplitudes.size(); ++i) {
        const float expected = std::clamp((20.0f * std::log10(amplitudes[i] + 1e-7f) + 80.0f) / 70.0f, 0.0f, 1.0f);
        worst = std::max(worst, std::fabs(levels[i] - expected));
    }
    CHECK(worst < 1e-6f);
}

void testBandPower() {
    const std::vector<float> track = noise(4096, 0.5f, 21u);
    for (const size_t block : {size_t{1}, size_t{3}, size_t{4}, size_t{5}, size_t{235}, size_t{256}}) {
        nvj::BandPowerMeter whole;
        nvj::BandPowerMeter single;
        whole.configure(48000);
        single.configure(48000);
        for (size_t at = 0; at + block <= track.size(); at += block) {
            const nvj::BandPower power = whole.measure(track.data() + at, block);
            nvj::BandPower expected;
            for (size_t i = 0; i < block; ++i) {
                const nvj::BandPower one = single.measure(track.data() + at + i, 1);
                expected.low += one.low;
                expected.mid += one.mid;
                expected.high += one.high;
                expected.full += one.full;
            }
            const double scale = 1.0 / static_cast<double>(block);
            const auto near = [scale](double a, double sum) { return std::fabs(a - sum * scale) <= 1e-12 + sum * scale * 1e-9; };
            CHECK(near(power.low, expected.low) && near(power.mid, expected.mid) && near(power.high, expected.high) && near(power.full, expected.full));
        }
    }
}

void testPitchOnlyWhenWanted() {
    nvj::AudioAnalyzer analyzer;
    analyzer.configure(48000);
    analyzer.setPitchWanted(false);
    runSine(analyzer, 440.0, 0.5, 0.5, 48000);
    CHECK(analyzer.features().level > 0.3f && analyzer.features().pitchClarity == 0.0f && analyzer.features().pitch == 0.0f);
    analyzer.setPitchWanted(true);
    runSine(analyzer, 440.0, 0.5, 0.5, 48000);
    CHECK(analyzer.features().pitchClarity > 0.9f && std::fabs(analyzer.features().pitch - nvj::pitchPosition(440.0f)) < 0.02f);
}

}

int main() {
    testPowerSpectrum();
    testSampleMath();
    testBandPower();
    testPitchOnlyWhenWanted();
    testPitch();
    testBands();
    testSpectrumShape();
    testTempo(128.0f);
    testTempo(100.0f);
    testTempo(150.0f);
    testSystem();
    testVirtualAudio();
    testNames();
    return testing::finish();
}
