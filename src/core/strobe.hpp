#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace nvj::strobe {

constexpr float kDefaultPerSecond = 3.0f;
constexpr float kMaxPerSecond = 25.0f;
constexpr int kMaxBurst = 8;

struct Settings {
    float perBeat = 2.0f;
    bool triplets = false;
    float hold = 0.2f;
    float fade = 0.0f;
    float random = 0.0f;
    int burst = 0;
    bool onKick = false;
    bool onSnare = false;
    float limitPerSecond = kDefaultPerSecond;
};

struct Input {
    double seconds = 0.0;
    double beat = 0.0;
    float bpm = 120.0f;
    float kick = 0.0f;
    float snare = 0.0f;
};

struct State {
    bool ready = false;
    long long slot = 0;
    bool waiting = false;
    double waitUntil = 0.0;
    bool lit = false;
    double flashAt = 0.0;
    double slotSeconds = 0.5;
    int left = 0;
    float kick = 0.0f;
    float snare = 0.0f;
    std::array<double, static_cast<size_t>(kMaxPerSecond)> starts{};
    std::uint64_t flashes = 0;
    std::uint64_t held = 0;
};

float ratePerBeat(const Settings& settings, float bpm);
float step(State& state, const Settings& settings, const Input& input);

}
