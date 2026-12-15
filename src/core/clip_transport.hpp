#pragma once

#include "core/launch_quantizer.hpp"

#include <cstdint>
#include <string>

namespace nvj {

enum class TriggerMode { Normal = 0, Toggle, Piano };
enum class StartMode { Restart = 0, Continue, PickUp, Relative };
enum class FollowKind { Inherit = 0, Hold, Next, Previous, Random, First, Last, Target, Bag };
enum class FollowTime { End = 0, Beats, Frames };

constexpr int kTriggerModeCount = 3;
constexpr int kStartModeCount = 4;
constexpr int kClipInherit = -1;
constexpr float kClipSecondsInherit = -1.0f;
constexpr int kFollowKindCount = 9;
constexpr int kFollowTimeCount = 3;
constexpr int kTransportGridInherit = -1;
constexpr int kMaxFollowAmount = 512;
constexpr int kMaxFollowRepeats = 64;
constexpr double kDefaultFramePeriod = 1.0 / 30.0;

struct FollowAction {
    FollowKind kind = FollowKind::Inherit;
    FollowTime time = FollowTime::Beats;
    int amount = 8;
    int repeats = 1;
    int target = 0;

    bool operator==(const FollowAction&) const = default;
    bool active() const { return kind != FollowKind::Inherit && kind != FollowKind::Hold; }
};

enum class ClipTarget { Own = 0, Selected, FirstFree };
constexpr int kClipTargetCount = 3;

struct ClipTransport {
    TriggerMode mode = TriggerMode::Normal;
    StartMode start = StartMode::Restart;
    int quantize = kTransportGridInherit;
    bool ignoreColumn = false;
    FollowAction follow;
    int blend = kClipInherit;
    int transition = kClipInherit;
    float transitionSeconds = kClipSecondsInherit;
    bool muteAudio = false;
    bool hideVideo = false;
    bool skipLayerFx = false;
    bool redOff = false;
    bool greenOff = false;
    bool blueOff = false;
    bool alphaOff = false;
    bool straightAlpha = false;
    ClipTarget target = ClipTarget::Own;
    bool persistent = false;
    bool routeFollow = false;

    bool operator==(const ClipTransport&) const = default;
    bool isDefault() const { return *this == ClipTransport{}; }
};

const char* triggerModeName(TriggerMode mode);
TriggerMode triggerModeFromName(const std::string& name);
const char* startModeName(StartMode mode);
StartMode startModeFromName(const std::string& name);

const char* clipTargetName(ClipTarget target);
ClipTarget clipTargetFromName(const std::string& name);
int clipTargetLayer(ClipTarget target, int own, int selected, const bool* playing, int layers);
int guestColumn(const int* cells, int columns, int wanted);

const char* followKindName(FollowKind kind);
FollowKind followKindFromName(const std::string& name);
const char* followTimeName(FollowTime time);
FollowTime followTimeFromName(const std::string& name);

FollowAction clampedFollow(const FollowAction& follow, int columns);
ClipTransport clampedTransport(const ClipTransport& transport, int columns);

std::uint64_t followRandom(std::uint32_t seed, int layer, long long step);

int chooseFollowTarget(const int* cells, int columns, int from, const FollowAction& action, std::uint64_t random, std::uint32_t* bag = nullptr);
int stepClipTarget(const int* cells, int columns, int active, int direction);

}
