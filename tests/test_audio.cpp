#include "audio/audio_analyzer.hpp"
#include "audio/audio_system.hpp"
#include "audio/pitch_detect.hpp"
#include "core/modulation.hpp"
#include "audio/synthetic_source.hpp"
#include "core/composition.hpp"
#include "check.hpp"

#include <cmath>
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

int main() {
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
