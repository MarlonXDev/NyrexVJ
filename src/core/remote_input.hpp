#pragma once

#include <nlohmann/json.hpp>

#include <array>
#include <string>

namespace nvj {

constexpr int kRemoteInputs = 8;
constexpr int kMotionDefaultPort = 39539;
constexpr size_t kMaxRemoteText = 128;
constexpr float kMaxRemoteSmooth = 2.0f;

enum class RemoteKind { Off = 0, Osc, Body };
enum class BodyValue { Height = 0, Side, Depth, Speed };
constexpr int kBodyValueCount = 4;

struct RemoteInput {
    RemoteKind kind = RemoteKind::Off;
    std::string address;
    int argument = 0;
    std::string point = "right-hand";
    BodyValue value = BodyValue::Height;
    float low = 0.0f;
    float high = 1.0f;
    float smooth = 0.05f;
    std::string target;

    bool operator==(const RemoteInput&) const = default;
};

struct RemoteInputConfig {
    std::array<RemoteInput, kRemoteInputs> inputs;
    bool motion = false;
    int motionPort = kMotionDefaultPort;
    bool motionRemote = false;

    bool operator==(const RemoteInputConfig&) const = default;
};

float remoteUnit(const RemoteInput& input, float raw);
nlohmann::json remoteInputsToJson(const RemoteInputConfig& config);
void remoteInputsFromJson(const nlohmann::json& doc, RemoteInputConfig& config);

}
