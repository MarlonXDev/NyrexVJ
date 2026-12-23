#include "audio/audio_analyzer.hpp"
#include "audio/audio_clock.hpp"
#include "audio_signal.hpp"
#include "check.hpp"
#include "core/beat_clock.hpp"
#include "core/composition.hpp"
#include "core/launch_quantizer.hpp"
#include "core/modulation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace {

using nvj::AudioAnalyzer;
using nvj::AudioFeatures;
using nvjtest::kPiValue;
using nvjtest::kRate;
using nvjtest::Noise;

struct Song {
    std::vector<float> samples;
    std::vector<double> kicks;
    std::vector<double> snares;
    std::vector<double> hats;
    double bpm = 128.0;

    explicit Song(double seconds, double tempo = 128.0) : samples(static_cast<size_t>(seconds * kRate), 0.0f), bpm(tempo) {}

    double beatTime(double beat) const { return beat * 60.0 / bpm; }

    void kick(double time, float level = 0.8f) {
        nvjtest::addKick(samples, time, level);
        kicks.push_back(time);
    }

    void snare(double time, float level = 0.5f) {
        const size_t first = static_cast<size_t>(time * kRate);
        const size_t length = static_cast<size_t>(0.12 * kRate);
        float smooth = 0.0f;
        for (size_t i = 0; i < length && first + i < samples.size(); ++i) {
            const double t = static_cast<double>(i) / kRate;
            const float raw = noise.next();
            smooth += (raw - smooth) * 0.45f;
            const double body = 0.5 * std::sin(2.0 * kPiValue * 195.0 * t) * std::exp(-t / 0.05);
            samples[first + i] += static_cast<float>(level * (0.9 * smooth * std::exp(-t / 0.035) + body * 0.6));
        }
        snares.push_back(time);
    }

    void hat(double time, float level = 0.4f) {
        nvjtest::addHat(samples, time, level, noise);
        hats.push_back(time);
    }

    void tone(double from, double to, double hertz, float level) {
        const size_t a = static_cast<size_t>(from * kRate);
        const size_t b = std::min(samples.size(), static_cast<size_t>(to * kRate));
        for (size_t i = a; i < b; ++i) {
            const double t = static_cast<double>(i) / kRate;
            const double edge = std::min({1.0, (t - from) / 0.05, (to - t) / 0.05});
            samples[i] += static_cast<float>(level * edge * std::sin(2.0 * kPiValue * hertz * t));
        }
    }

    void pad(double from, double to, float level = 0.12f) {
        tone(from, to, 330.0, level);
        tone(from, to, 440.0, level * 0.8f);
        tone(from, to, 660.0, level * 0.6f);
    }

    void riser(double from, double to, float level = 0.25f) {
        const size_t a = static_cast<size_t>(from * kRate);
        const size_t b = std::min(samples.size(), static_cast<size_t>(to * kRate));
        float last = 0.0f;
        for (size_t i = a; i < b; ++i) {
            const double x = static_cast<double>(i - a) / static_cast<double>(b - a);
            const float raw = noise.next();
            samples[i] += static_cast<float>(level * x * x) * (raw - last) * 0.7f;
            last = raw;
        }
    }

    void full(double fromBeat, double toBeat) {
        for (double beat = fromBeat; beat < toBeat; beat += 1.0) {
            kick(beatTime(beat));
            if (static_cast<long long>(std::llround(beat)) % 2 == 1) {
                snare(beatTime(beat));
            }
            hat(beatTime(beat + 0.5));
        }
        tone(beatTime(fromBeat), beatTime(toBeat), 55.0, 0.12f);
        pad(beatTime(fromBeat), beatTime(toBeat), 0.05f);
    }

    Noise noise;
};

struct Step {
    double time = 0.0;
    AudioFeatures features;
};

std::vector<Step> play(AudioAnalyzer& analyzer, const std::vector<float>& samples, double fps, size_t packet = 0) {
    std::vector<Step> steps;
    size_t arrived = 0;
    const size_t frames = static_cast<size_t>(static_cast<double>(samples.size()) / kRate * fps);
    for (size_t f = 1; f <= frames; ++f) {
        const double time = static_cast<double>(f) / fps;
        size_t until = std::min(samples.size(), static_cast<size_t>(std::floor(time * kRate + 1e-6)));
        if (packet > 0) {
            until -= until % packet;
        }
        if (until > arrived) {
            analyzer.push(samples.data() + arrived, until - arrived);
            arrived = until;
        }
        analyzer.advance(1.0 / fps);
        steps.push_back({time, analyzer.features()});
    }
    return steps;
}

std::vector<Step> hear(const Song& song, bool improved = false, double fps = 60.0, const std::function<void(AudioAnalyzer&)>& setup = {}) {
    AudioAnalyzer analyzer;
    analyzer.configure(kRate);
    analyzer.setActive(true);
    analyzer.setImproved(improved);
    if (setup) {
        setup(analyzer);
    }
    return play(analyzer, song.samples, fps);
}

std::vector<double> timesOf(const std::vector<Step>& steps, bool AudioFeatures::*flag) {
    std::vector<double> times;
    for (const Step& step : steps) {
        if (step.features.*flag) {
            times.push_back(step.time);
        }
    }
    return times;
}

struct Match {
    int found = 0;
    int missed = 0;
    int wrong = 0;
};

Match match(const std::vector<double>& wanted, const std::vector<double>& heard, double from, double to) {
    Match result;
    for (double time : wanted) {
        if (time < from || time > to) {
            continue;
        }
        const bool hit = std::any_of(heard.begin(), heard.end(), [&](double h) { return h > time - 0.01 && h < time + 0.06; });
        (hit ? result.found : result.missed) += 1;
    }
    for (double h : heard) {
        if (h < from || h > to) {
            continue;
        }
        if (std::none_of(wanted.begin(), wanted.end(), [&](double time) { return h > time - 0.01 && h < time + 0.06; })) {
            ++result.wrong;
        }
    }
    return result;
}

Song clubSong() {
    Song song(60.0);
    song.full(0, 32);
    song.pad(song.beatTime(32), song.beatTime(64));
    for (int beat = 48; beat < 56; ++beat) {
        song.snare(song.beatTime(beat), 0.35f);
    }
    for (int half = 0; half < 8; ++half) {
        song.snare(song.beatTime(56 + half * 0.5), 0.4f);
    }
    for (int quarter = 0; quarter < 16; ++quarter) {
        song.snare(song.beatTime(60 + quarter * 0.25), 0.45f);
    }
    song.riser(song.beatTime(46), song.beatTime(64));
    song.full(64, 126);
    return song;
}

void testClubSong() {
    const Song song = clubSong();
    const std::vector<Step> steps = hear(song);
    const double breakStart = song.beatTime(32);
    const double buildStart = song.beatTime(47);
    const double dropTime = song.beatTime(64);
    const std::vector<double> breakdowns = timesOf(steps, &AudioFeatures::breakdownNow);
    const std::vector<double> builds = timesOf(steps, &AudioFeatures::buildUpNow);
    const std::vector<double> drops = timesOf(steps, &AudioFeatures::dropNow);
    float calm = 0.0f;
    float beforeDrop = 0.0f;
    float quietPart = 0.0f;
    for (const Step& step : steps) {
        if (step.time > breakStart + 3.0 && step.time < buildStart - 0.5) {
            calm = std::max(calm, step.features.buildUp);
        }
        if (step.time > dropTime - 0.3 && step.time < dropTime - 0.02) {
            beforeDrop = std::max(beforeDrop, step.features.buildUp);
        }
        if (step.time > 5.0 && step.time < breakStart) {
            quietPart = std::max(quietPart, step.features.buildUp);
        }
    }
    std::printf("club song: breakdown at %.2f (starts %.2f), build-up at %.2f (starts %.2f), drop at %.2f (is at %.2f), build-up value %.2f in the calm part and %.2f before the drop\n", breakdowns.empty() ? -1.0 : breakdowns[0], breakStart, builds.empty() ? -1.0 : builds[0], buildStart, drops.empty() ? -1.0 : drops[0], dropTime, static_cast<double>(calm), static_cast<double>(beforeDrop));
    CHECK(breakdowns.size() == 1 && breakdowns[0] > breakStart && breakdowns[0] < breakStart + 3.5);
    CHECK(builds.size() == 1 && builds[0] > buildStart && builds[0] < dropTime);
    CHECK(drops.size() == 1 && drops[0] >= dropTime && drops[0] < dropTime + 0.08);
    CHECK(calm < 0.3f && beforeDrop > 0.7f && quietPart < 0.05f);
    const auto at = [&](double time) { return steps[std::min(steps.size() - 1, static_cast<size_t>(time * 60.0))].features; };
    CHECK(at(breakStart - 0.5).breakdown < 0.05f && at(dropTime - 0.5).breakdown > 0.95f && at(dropTime + 1.0).breakdown < 0.05f);
    CHECK(at(dropTime + 0.1).drop > 0.8f && at(dropTime + 4.0).drop < 0.05f && at(dropTime + 1.5).buildUp < 0.05f);

    const Match snares = match(song.snares, timesOf(steps, &AudioFeatures::snareNow), 2.0, breakStart - 0.2);
    const Match hats = match(song.hats, timesOf(steps, &AudioFeatures::hatNow), 2.0, breakStart - 0.2);
    std::printf("club song: snares found %d, missed %d, wrong %d; hi-hats found %d, missed %d, wrong %d\n", snares.found, snares.missed, snares.wrong, hats.found, hats.missed, hats.wrong);
    CHECK(snares.found >= 12 && snares.missed <= 1 && snares.wrong <= 1);
    CHECK(hats.found >= 25 && hats.missed <= 2 && hats.wrong <= 2);
}

void testNoFalseEvents() {
    {
        Song song(40.0);
        song.full(0, 84);
        for (float& sample : song.samples) {
            sample *= 1.0f;
        }
        const size_t from = static_cast<size_t>(song.beatTime(31) * kRate);
        const size_t to = static_cast<size_t>(song.beatTime(33) * kRate);
        std::fill(song.samples.begin() + static_cast<std::ptrdiff_t>(from), song.samples.begin() + static_cast<std::ptrdiff_t>(to), 0.0f);
        for (size_t i = static_cast<size_t>(24.0 * kRate); i < song.samples.size(); ++i) {
            song.samples[i] *= 0.5f;
        }
        const std::vector<Step> steps = hear(song);
        CHECK(timesOf(steps, &AudioFeatures::breakdownNow).empty());
        CHECK(timesOf(steps, &AudioFeatures::dropNow).empty());
        CHECK(timesOf(steps, &AudioFeatures::buildUpNow).empty());
    }
    {
        Song song(44.0);
        song.full(0, 32);
        song.pad(song.beatTime(32), 44.0);
        song.kick(26.0, 0.9f);
        const std::vector<Step> steps = hear(song);
        CHECK(timesOf(steps, &AudioFeatures::breakdownNow).size() == 1);
        CHECK(timesOf(steps, &AudioFeatures::dropNow).empty());
    }
    {
        Song song(40.0);
        song.full(0, 32);
        song.full(48, 84);
        const std::vector<Step> steps = hear(song);
        CHECK(timesOf(steps, &AudioFeatures::dropNow).empty());
    }
    {
        const Song song(10.0);
        const std::vector<Step> steps = hear(song);
        CHECK(timesOf(steps, &AudioFeatures::snareNow).empty() && timesOf(steps, &AudioFeatures::hatNow).empty() && timesOf(steps, &AudioFeatures::beatNow).empty());
    }
    {
        Song song(20.0);
        for (int beat = 0; beat < 40; ++beat) {
            song.kick(song.beatTime(beat));
        }
        const std::vector<Step> steps = hear(song);
        const size_t wrong = timesOf(steps, &AudioFeatures::snareNow).size() + timesOf(steps, &AudioFeatures::hatNow).size();
        std::printf("kicks alone: %zu wrong snares and hi-hats in 40 beats\n", wrong);
        CHECK(wrong <= 2);
    }
}

bool sameFeatures(const AudioFeatures& a, const AudioFeatures& b) {
    return a.bass == b.bass && a.mid == b.mid && a.high == b.high && a.level == b.level && a.kick == b.kick && a.bpm == b.bpm && a.bpmConfidence == b.bpmConfidence && a.beatCount == b.beatCount && a.spectrum == b.spectrum && a.wave == b.wave && a.snare == b.snare && a.hat == b.hat && a.buildUp == b.buildUp && a.pitch == b.pitch;
}

void testFrameRateDoesNotMatter() {
    const Song song = clubSong();
    for (const bool improved : {false, true}) {
        const std::vector<Step> reference = hear(song, improved, 60.0);
        for (const double fps : {24.0, 144.0, 240.0, 1000.0}) {
            const std::vector<Step> other = hear(song, improved, fps);
            int same = 0;
            for (int second = 1; second <= 59; ++second) {
                same += sameFeatures(reference[static_cast<size_t>(second * 60 - 1)].features, other[static_cast<size_t>(std::lround(second * fps)) - 1].features) ? 1 : 0;
            }
            if (same != 59) {
                std::printf("%s at %.0f fps: %d of 59 seconds are the same as at 60 fps\n", improved ? "improved" : "classic", fps, same);
            }
            CHECK(same == 59);
            CHECK(timesOf(other, &AudioFeatures::dropNow).size() == 1 && timesOf(other, &AudioFeatures::snareNow).size() == timesOf(reference, &AudioFeatures::snareNow).size());
        }
    }
}

void testPacketsAtHighFrameRates() {
    std::vector<float> tone(static_cast<size_t>(4 * kRate));
    for (size_t i = 0; i < tone.size(); ++i) {
        tone[i] = static_cast<float>(0.5 * std::sin(2.0 * kPiValue * 1000.0 * static_cast<double>(i) / kRate));
    }
    for (const size_t packet : {480u, 1024u, 4096u}) {
        AudioAnalyzer analyzer;
        analyzer.configure(kRate);
        analyzer.setActive(true);
        const std::vector<Step> steps = play(analyzer, tone, 240.0, packet);
        float lowest = 1.0f;
        float strayBass = 0.0f;
        for (const Step& step : steps) {
            if (step.time > 1.0) {
                lowest = std::min(lowest, step.features.level);
                strayBass = std::max(strayBass, step.features.bass);
            }
        }
        CHECK(lowest > 0.85f && strayBass < 0.35f);
    }
    AudioAnalyzer stopped;
    stopped.configure(kRate);
    stopped.setActive(true);
    play(stopped, tone, 240.0, 480);
    for (int i = 0; i < 240; ++i) {
        stopped.advance(1.0 / 240.0);
    }
    CHECK(stopped.features().level < 0.1f && stopped.features().mid < 0.1f);
}

void testAutomaticGain() {
    const Song song = clubSong();
    std::vector<float> quiet = song.samples;
    for (float& sample : quiet) {
        sample *= 0.03f;
    }
    const auto average = [&](const std::vector<float>& samples, bool automatic, float gain) {
        AudioAnalyzer analyzer;
        analyzer.configure(kRate);
        analyzer.setActive(true);
        analyzer.setAutoGain(automatic);
        analyzer.setGain(gain);
        double level = 0.0;
        double wave = 0.0;
        int count = 0;
        for (const Step& step : play(analyzer, samples, 60.0)) {
            if (step.time > 6.0 && step.time < 14.0) {
                level += step.features.level;
                wave += std::fabs(step.features.wave[10] - 0.5f);
                ++count;
            }
        }
        return std::pair<double, double>(level / count, wave / count);
    };
    const auto loudOff = average(song.samples, false, 1.0f);
    const auto quietOff = average(quiet, false, 1.0f);
    const auto loudOn = average(song.samples, true, 1.0f);
    const auto quietOn = average(quiet, true, 1.0f);
    const auto quietBoosted = average(quiet, true, 1.6f);
    std::printf("level without automatic gain %.2f and %.2f, with it %.2f and %.2f\n", loudOff.first, quietOff.first, loudOn.first, quietOn.first);
    CHECK(quietOff.first < loudOff.first - 0.3);
    CHECK(std::fabs(quietOn.first - loudOn.first) < 0.03);
    CHECK(std::fabs(quietOn.second - loudOn.second) < loudOn.second * 0.1);
    CHECK(quietBoosted.first > quietOn.first + 0.04);
}

double lateTempo(const std::vector<Step>& steps) {
    std::vector<double> values;
    for (const Step& step : steps) {
        if (step.time > steps.back().time * 0.6) {
            values.push_back(step.features.bpm);
        }
    }
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

Song breakbeat(double bpm) {
    Song song(30.0, bpm);
    for (double beat = 0; song.beatTime(beat + 4) < 30.0; beat += 4) {
        song.kick(song.beatTime(beat));
        song.snare(song.beatTime(beat + 1), 0.75f);
        song.kick(song.beatTime(beat + 2.5), 0.7f);
        song.snare(song.beatTime(beat + 3), 0.75f);
        for (int eighth = 0; eighth < 8; ++eighth) {
            song.hat(song.beatTime(beat + eighth * 0.5), 0.2f);
        }
    }
    return song;
}

Song hardcore(double bpm) {
    Song song(30.0, bpm);
    for (double beat = 0; song.beatTime(beat + 1) < 30.0; beat += 1) {
        song.kick(song.beatTime(beat), 0.9f);
        song.hat(song.beatTime(beat + 0.5), 0.2f);
    }
    return song;
}

Song slowGroove(double bpm) {
    Song song(30.0, bpm);
    for (double beat = 0; song.beatTime(beat + 4) < 30.0; beat += 4) {
        song.kick(song.beatTime(beat));
        song.snare(song.beatTime(beat + 1), 0.6f);
        song.kick(song.beatTime(beat + 2));
        song.snare(song.beatTime(beat + 3), 0.6f);
        for (int eighth = 0; eighth < 8; ++eighth) {
            song.hat(song.beatTime(beat + eighth * 0.5), 0.15f);
        }
    }
    return song;
}

void testFastMusic() {
    const auto range = [](nvj::TempoRange value) { return [value](AudioAnalyzer& analyzer) { analyzer.setTempoRange(value); }; };
    for (const double bpm : {174.0, 178.0}) {
        const double automatic = lateTempo(hear(breakbeat(bpm), true));
        const double fast = lateTempo(hear(breakbeat(bpm), true, 60.0, range(nvj::TempoRange::Fast)));
        std::printf("breakbeat at %.0f: automatic %.1f, 100-200 %.1f\n", bpm, automatic, fast);
        CHECK(std::fabs(fast - bpm) < bpm * 0.015);
    }
    for (const double bpm : {185.0, 200.0}) {
        const double automatic = lateTempo(hear(hardcore(bpm), true));
        const double fast = lateTempo(hear(hardcore(bpm), true, 60.0, range(nvj::TempoRange::Fast)));
        const double classic = lateTempo(hear(hardcore(bpm), false));
        std::printf("hardcore at %.0f: automatic %.1f, 100-200 %.1f, classic %.1f\n", bpm, automatic, fast, classic);
        CHECK(std::fabs(automatic - bpm) < bpm * 0.015 && std::fabs(fast - bpm) < bpm * 0.015 && std::fabs(classic - bpm) < bpm * 0.03);
    }
    const double groove = lateTempo(hear(slowGroove(92.0), true));
    const double slow = lateTempo(hear(slowGroove(92.0), true, 60.0, range(nvj::TempoRange::Slow)));
    std::printf("groove at 92: automatic %.1f, 60-120 %.1f\n", groove, slow);
    CHECK(std::fabs(groove - 92.0) < 1.5 && std::fabs(slow - 92.0) < 1.5);

    const auto fold = [](nvj::BeatFold value) { return [value](AudioAnalyzer& analyzer) { analyzer.setBeatFold(value); }; };
    const Song song = hardcore(140.0);
    const std::vector<Step> normal = hear(song, true);
    const std::vector<Step> half = hear(song, true, 60.0, fold(nvj::BeatFold::Half));
    const std::vector<Step> twice = hear(song, true, 60.0, fold(nvj::BeatFold::Double));
    CHECK(std::fabs(lateTempo(half) - 70.0) < 1.0 && std::fabs(lateTempo(twice) - 280.0) < 4.0);
    const auto beatsIn = [](const std::vector<Step>& steps) { return std::count_if(steps.begin(), steps.end(), [](const Step& step) { return step.time > 15.0 && step.time < 27.0 && step.features.beatNow; }); };
    const auto one = beatsIn(normal);
    std::printf("beats in 12 s at 140 BPM: %ld normal, %ld half, %ld double\n", static_cast<long>(one), static_cast<long>(beatsIn(half)), static_cast<long>(beatsIn(twice)));
    CHECK(std::abs(static_cast<long>(one) - 28) <= 1 && std::abs(static_cast<long>(beatsIn(half)) - 14) <= 1 && std::abs(static_cast<long>(beatsIn(twice)) - 56) <= 2);
}

double phaseOff(double beat, double truth) {
    const double difference = beat - truth;
    return difference - std::floor(difference + 0.5);
}

void testClockThroughBreakdown() {
    Song song(56.0);
    song.full(0, 40);
    song.pad(song.beatTime(40), song.beatTime(76), 0.08f);
    for (int note = 0; note < 24; ++note) {
        const double from = song.beatTime(40.37 + note * 1.43 + (note % 3) * 0.21);
        song.tone(from, from + 0.18, 300.0, 0.35f);
        song.hat(from, 0.2f);
    }
    song.full(76, 118);
    for (const bool improved : {false, true}) {
        AudioAnalyzer analyzer;
        analyzer.configure(kRate);
        analyzer.setActive(true);
        analyzer.setImproved(improved);
        nvj::BeatClock clock;
        clock.setMode(nvj::SyncMode::Audio);
        clock.setTempo(120.0);
        nvj::AudioClockOptions options;
        options.follow = true;
        double beforeBreak = 0.0;
        double worstInBreak = 0.0;
        double tempoInBreak = 0.0;
        double breakBeat = 0.0;
        double breakTime = 0.0;
        double worstAfter = 0.0;
        double largestStep = 0.0;
        bool alwaysReady = true;
        size_t arrived = 0;
        for (int frame = 1; frame <= 56 * 60; ++frame) {
            const double time = frame / 60.0;
            const size_t until = static_cast<size_t>(frame) * 800;
            analyzer.push(song.samples.data() + arrived, until - arrived);
            arrived = until;
            analyzer.advance(1.0 / 60.0);
            const double before = clock.beat();
            clock.advance(1.0 / 60.0, true);
            largestStep = std::max(largestStep, clock.beat() - before);
            nvj::driveClockFromAudio(clock, analyzer.features(), options);
            const double off = phaseOff(clock.beat(), time * song.bpm / 60.0);
            alwaysReady = alwaysReady && clock.launchReady();
            if (time > song.beatTime(34) && time < song.beatTime(40)) {
                beforeBreak = std::max(beforeBreak, std::fabs(off));
            }
            if (time > song.beatTime(42) && time < song.beatTime(76)) {
                if (breakTime == 0.0) {
                    breakTime = time;
                    breakBeat = clock.beat();
                    tempoInBreak = clock.bpm();
                }
                const double expected = breakBeat + (time - breakTime) * tempoInBreak / 60.0;
                worstInBreak = std::max(worstInBreak, std::fabs(clock.beat() - expected));
            }
            if (time > song.beatTime(92)) {
                worstAfter = std::max(worstAfter, std::fabs(off));
            }
        }
        std::printf("%s: off the beat by %.3f beats before the breakdown, pulled by %.3f beats in it, %.3f after it, tempo kept %.2f\n", improved ? "improved" : "classic", beforeBreak, worstInBreak, worstAfter, tempoInBreak);
        CHECK(beforeBreak < 0.12);
        CHECK(worstInBreak < 0.03);
        CHECK(std::fabs(tempoInBreak - 128.0) < 1.5);
        CHECK(worstAfter < 0.12);
        CHECK(alwaysReady);
        CHECK(largestStep < 128.0 * 1.3 / 60.0 / 60.0 * 1.12);
    }
}

void testLostSoundDoesNotShiftTheBeat() {
    Song song(60.0);
    song.full(0, 126);
    for (const bool stall : {false, true}) {
        for (const bool improved : {false, true}) {
            AudioAnalyzer analyzer;
            analyzer.configure(kRate);
            analyzer.setActive(true);
            analyzer.setImproved(improved);
            nvj::BeatClock clock;
            clock.setMode(nvj::SyncMode::Audio);
            clock.setTempo(120.0);
            nvj::AudioClockOptions options;
            options.follow = true;
            double before = 0.0;
            double after = 0.0;
            size_t arrived = 0;
            size_t until = 0;
            const auto pass = [&](double dt) {
                arrived = until;
                analyzer.advance(dt);
                clock.advance(dt, true);
                nvj::driveClockFromAudio(clock, analyzer.features(), options);
                const double time = static_cast<double>(until) / kRate;
                const double off = std::fabs(phaseOff(clock.beat(), time * song.bpm / 60.0));
                if (time > 14.0 && time < 19.9) {
                    before = std::max(before, off);
                }
                if (time > 27.0 && time < 50.0) {
                    after = std::max(after, off);
                }
            };
            while (until + 12000 < song.samples.size()) {
                const bool now = until == static_cast<size_t>(20.0 * kRate);
                if (now && stall) {
                    until += 12000;
                    analyzer.push(song.samples.data() + until - 8192, 8192);
                    pass(0.25);
                    continue;
                }
                if (now) {
                    for (int i = 0; i < 6; ++i) {
                        until += 800;
                        pass(1.0 / 60.0);
                    }
                }
                until += 800;
                analyzer.push(song.samples.data() + arrived, until - arrived);
                pass(1.0 / 60.0);
            }
            std::printf("%s, %s: off the beat by %.3f beats before and %.3f beats 7 to 30 s after\n", stall ? "stall of 250 ms" : "100 ms of sound lost", improved ? "improved" : "classic", before, after);
            CHECK(before < 0.12 && after < 0.12);
        }
    }
}

void testQuantisedStartWaits() {
    const Song song = clubSong();
    AudioAnalyzer analyzer;
    analyzer.configure(kRate);
    analyzer.setActive(true);
    nvj::BeatClock clock;
    clock.setMode(nvj::SyncMode::Auto);
    clock.setTempo(128.0);
    nvj::AudioClockOptions options;
    options.follow = true;
    for (int frame = 0; frame < 8 * 60; ++frame) {
        analyzer.push(song.samples.data() + static_cast<size_t>(frame) * 800, 800);
        analyzer.advance(1.0 / 60.0);
        clock.advance(1.0 / 60.0, true);
        nvj::driveClockFromAudio(clock, analyzer.features(), options);
    }
    CHECK(clock.active() == nvj::SyncSource::Audio);
    CHECK(clock.locked() && clock.launchReady());
    while (std::fabs(phaseOff(clock.beat(), 0.4)) > 0.05) {
        clock.advance(1.0 / 60.0, true);
    }
    nvj::LaunchQuantizer quantizer;
    quantizer.setGrid(nvj::QuantizeGrid::Bar);
    nvj::QuantizeClock view;
    view.beat = clock.beat();
    view.bpm = clock.bpm();
    view.beatsPerBar = 4;
    view.usable = clock.launchReady();
    std::vector<nvj::LaunchRequest> immediate;
    CHECK(quantizer.request({nvj::LaunchKind::Clip, 0, 1}, view, 0.0, immediate));
    CHECK(immediate.empty() && quantizer.pending() == 1);

    nvj::BeatClock silent;
    silent.setMode(nvj::SyncMode::Audio);
    CHECK(silent.launchReady());
    nvj::BeatClock link;
    link.setMode(nvj::SyncMode::DjLink);
    CHECK(!link.launchReady());
    nvj::BeatClock manual;
    manual.setMode(nvj::SyncMode::Manual);
    AudioFeatures beat;
    beat.active = true;
    beat.beatNow = true;
    beat.beatTrust = 1.0f;
    beat.bpm = 140.0f;
    for (int i = 0; i < 20; ++i) {
        nvj::driveClockFromAudio(manual, beat, options);
    }
    CHECK(manual.active() == nvj::SyncSource::Manual && std::fabs(manual.bpm() - 140.0) < 0.5);
    beat.beatTrust = 0.0f;
    beat.bpm = 90.0f;
    nvj::driveClockFromAudio(manual, beat, options);
    CHECK(std::fabs(manual.bpm() - 140.0) < 0.5);
}

void testSources() {
    AudioFeatures features;
    features.snare = 0.1f;
    features.hat = 0.2f;
    features.buildUp = 0.3f;
    features.breakdown = 0.4f;
    features.drop = 0.5f;
    nvj::Modulators modulators;
    const int sources[] = {nvj::BandSnare, nvj::BandHat, nvj::BandBuildUp, nvj::BandBreakdown, nvj::BandDrop};
    const char* const names[] = {"Snare", "Hi-hat", "Build-up", "Breakdown", "Drop"};
    for (int i = 0; i < 5; ++i) {
        CHECK(std::fabs(nvj::modulationSource(sources[i], features, modulators, 0.0, 4) - 0.1f * static_cast<float>(i + 1)) < 1e-6f);
        CHECK(std::string(nvj::audioBandName(sources[i])) == names[i] && nvj::audioBandFromName(names[i]) == sources[i]);
        CHECK(nvj::isAudioSource(sources[i]) && !nvj::isAudioInputSource(sources[i]));
    }
    const AudioFeatures backbeat = nvj::virtualAudio(1.0, 0.5);
    const AudioFeatures downbeat = nvj::virtualAudio(2.0, 1.0);
    CHECK(backbeat.snare > 0.95f && downbeat.snare == 0.0f && nvj::virtualAudio(0.5, 0.25).hat > 0.95f);
    CHECK(!backbeat.snareNow && backbeat.drop == 0.0f);
}

}

int main() {
    testClubSong();
    testNoFalseEvents();
    testFrameRateDoesNotMatter();
    testPacketsAtHighFrameRates();
    testAutomaticGain();
    testFastMusic();
    testClockThroughBreakdown();
    testLostSoundDoesNotShiftTheBeat();
    testQuantisedStartWaits();
    testSources();
    return testing::finish();
}
