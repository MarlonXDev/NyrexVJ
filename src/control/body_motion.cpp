#include "control/body_motion.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

struct Bone {
    const char* name;
    int parent;
};

constexpr Bone kSkeleton[] = {
    {"Hips", -1},
    {"Spine", 0},
    {"Chest", 1},
    {"UpperChest", 2},
    {"Neck", 3},
    {"Head", 4},
    {"LeftShoulder", 3},
    {"LeftUpperArm", 6},
    {"LeftLowerArm", 7},
    {"LeftHand", 8},
    {"RightShoulder", 3},
    {"RightUpperArm", 10},
    {"RightLowerArm", 11},
    {"RightHand", 12},
    {"LeftUpperLeg", 0},
    {"LeftLowerLeg", 14},
    {"LeftFoot", 15},
    {"RightUpperLeg", 0},
    {"RightLowerLeg", 17},
    {"RightFoot", 18},
    {"LeftToes", 16},
};

constexpr int kPointBones[] = {5, 2, 0, 9, 13, 16, 19};
constexpr double kSpeedMemory = 0.08;
constexpr double kStillAfter = 0.25;
constexpr float kMaxMetres = 1000.0f;

std::array<float, 3> rotated(const std::array<float, 4>& q, const std::array<float, 3>& v) {
    const std::array<float, 3> t{2.0f * (q[1] * v[2] - q[2] * v[1]), 2.0f * (q[2] * v[0] - q[0] * v[2]), 2.0f * (q[0] * v[1] - q[1] * v[0])};
    return {v[0] + q[3] * t[0] + q[1] * t[2] - q[2] * t[1], v[1] + q[3] * t[1] + q[2] * t[0] - q[0] * t[2], v[2] + q[3] * t[2] + q[0] * t[1] - q[1] * t[0]};
}

std::array<float, 4> combined(const std::array<float, 4>& a, const std::array<float, 4>& b) {
    return {a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2]};
}

bool readPose(const OscMessage& message, std::array<float, 3>& position, std::array<float, 4>& rotation) {
    if (message.arguments.size() < 8 || message.arguments[0].type != OscArgument::Type::Text) {
        return false;
    }
    std::array<float, 7> numbers{};
    for (size_t i = 0; i < numbers.size(); ++i) {
        const OscArgument& argument = message.arguments[i + 1];
        if ((argument.type != OscArgument::Type::Float && argument.type != OscArgument::Type::Int) || !std::isfinite(argument.number)) {
            return false;
        }
        numbers[i] = argument.number;
    }
    for (size_t i = 0; i < 3; ++i) {
        position[i] = std::clamp(numbers[i], -kMaxMetres, kMaxMetres);
    }
    const float length = std::sqrt(numbers[3] * numbers[3] + numbers[4] * numbers[4] + numbers[5] * numbers[5] + numbers[6] * numbers[6]);
    if (length < 1e-4f) {
        rotation = {0.0f, 0.0f, 0.0f, 1.0f};
        return true;
    }
    for (size_t i = 0; i < 4; ++i) {
        rotation[i] = numbers[i + 3] / length;
    }
    return true;
}

}

const std::vector<std::string>& BodyMotion::bodyPoints() {
    static const std::vector<std::string> names = {"head", "chest", "hips", "left-hand", "right-hand", "left-foot", "right-foot"};
    return names;
}

int BodyMotion::boneIndex(const std::string& name) {
    for (size_t i = 0; i < kBones; ++i) {
        if (name == kSkeleton[i].name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool BodyMotion::take(const OscMessage& message, double now) {
    if (message.address.compare(0, 9, "/VMC/Ext/") != 0) {
        return false;
    }
    std::array<float, 3> position{};
    std::array<float, 4> rotation{};
    if (message.address == "/VMC/Ext/Bone/Pos") {
        const int bone = !message.arguments.empty() ? boneIndex(message.arguments[0].text) : -1;
        if (bone >= 0 && readPose(message, position, rotation)) {
            bones_[static_cast<size_t>(bone)] = {position, rotation, true};
            bonesFresh_ = true;
            bodyAt_ = now;
        }
        return true;
    }
    if (message.address == "/VMC/Ext/Root/Pos") {
        if (readPose(message, position, rotation)) {
            root_ = {position, rotation, true};
        }
        return true;
    }
    if (message.address == "/VMC/Ext/Tra/Pos" || message.address == "/VMC/Ext/Hmd/Pos" || message.address == "/VMC/Ext/Con/Pos") {
        if (!readPose(message, position, rotation)) {
            return true;
        }
        const std::string& name = message.arguments[0].text;
        auto found = std::find_if(trackers_.begin(), trackers_.end(), [&name](const Tracker& tracker) { return tracker.name == name; });
        if (found == trackers_.end()) {
            if (trackers_.size() >= kMaxMotionTrackers || name.empty() || name.size() > 64) {
                return true;
            }
            trackers_.push_back({name, {}, false, {}});
            found = trackers_.end() - 1;
        }
        found->target = position;
        found->fresh = true;
    }
    return true;
}

BodyMotion::Pose BodyMotion::globalPose(int bone) const {
    std::array<int, kBones> chain{};
    size_t length = 0;
    for (int at = bone; at >= 0; at = kSkeleton[at].parent) {
        if (bones_[static_cast<size_t>(at)].known) {
            chain[length++] = at;
        }
    }
    Pose pose = root_;
    for (size_t i = length; i > 0; --i) {
        const Pose& local = bones_[static_cast<size_t>(chain[i - 1])];
        const std::array<float, 3> offset = rotated(pose.rotation, local.position);
        for (size_t axis = 0; axis < 3; ++axis) {
            pose.position[axis] += offset[axis];
        }
        pose.rotation = combined(pose.rotation, local.rotation);
    }
    pose.known = bone >= 0 && bones_[static_cast<size_t>(bone)].known;
    return pose;
}

void BodyMotion::move(MotionPoint& point, const std::array<float, 3>& position, double now) {
    const double passed = now - point.seen;
    if (point.seen >= 0.0 && passed > 1e-4 && passed < 1.0) {
        float distance = 0.0f;
        for (size_t axis = 0; axis < 3; ++axis) {
            const float step = position[axis] - point.position[axis];
            distance += step * step;
        }
        const float speed = std::sqrt(distance) / static_cast<float>(passed);
        point.speed += (speed - point.speed) * static_cast<float>(1.0 - std::exp(-passed / kSpeedMemory));
    } else if (passed >= 1.0) {
        point.speed = 0.0f;
    }
    point.position = position;
    point.seen = now;
}

void BodyMotion::update(double now) {
    if (bonesFresh_) {
        bonesFresh_ = false;
        for (size_t i = 0; i < points_.size(); ++i) {
            const Pose pose = globalPose(kPointBones[i]);
            if (pose.known) {
                move(points_[i], pose.position, now);
            }
        }
    }
    for (Tracker& tracker : trackers_) {
        if (tracker.fresh) {
            tracker.fresh = false;
            move(tracker.point, tracker.target, now);
        } else if (now - tracker.point.seen > kStillAfter) {
            tracker.point.speed = 0.0f;
        }
    }
    for (MotionPoint& point : points_) {
        if (now - point.seen > kStillAfter) {
            point.speed = 0.0f;
        }
    }
}

void BodyMotion::clear() {
    *this = BodyMotion{};
}

bool BodyMotion::value(const std::string& name, BodyValue what, float& out) const {
    const MotionPoint* point = nullptr;
    const std::string prefix = kTrackerPrefix;
    if (name.compare(0, prefix.size(), prefix) == 0) {
        for (const Tracker& tracker : trackers_) {
            if (tracker.name == name.substr(prefix.size())) {
                point = &tracker.point;
            }
        }
    } else {
        const std::vector<std::string>& names = bodyPoints();
        const auto found = std::find(names.begin(), names.end(), name);
        if (found != names.end()) {
            point = &points_[static_cast<size_t>(found - names.begin())];
        }
    }
    if (point == nullptr || point->seen < 0.0) {
        return false;
    }
    switch (what) {
    case BodyValue::Height:
        out = point->position[1];
        break;
    case BodyValue::Side:
        out = point->position[0];
        break;
    case BodyValue::Depth:
        out = point->position[2];
        break;
    case BodyValue::Speed:
        out = point->speed;
        break;
    }
    return true;
}

std::vector<std::string> BodyMotion::trackers() const {
    std::vector<std::string> names;
    for (const Tracker& tracker : trackers_) {
        names.push_back(tracker.name);
    }
    return names;
}

bool BodyMotion::bodySeen(double now) const {
    return bodyAt_ >= 0.0 && now - bodyAt_ < 2.0;
}

}
