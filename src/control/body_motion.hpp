#pragma once

#include "control/osc.hpp"
#include "core/remote_input.hpp"

#include <array>
#include <string>
#include <vector>

namespace nvj {

constexpr size_t kMaxMotionTrackers = 32;
constexpr const char* kTrackerPrefix = "tracker:";

struct MotionPoint {
    std::array<float, 3> position{};
    float speed = 0.0f;
    double seen = -1.0;
};

class BodyMotion {
public:
    bool take(const OscMessage& message, double now);
    void update(double now);
    void clear();
    bool value(const std::string& point, BodyValue what, float& out) const;
    std::vector<std::string> trackers() const;
    bool bodySeen(double now) const;
    static const std::vector<std::string>& bodyPoints();

private:
    static constexpr size_t kBones = 21;

    struct Pose {
        std::array<float, 3> position{};
        std::array<float, 4> rotation{0.0f, 0.0f, 0.0f, 1.0f};
        bool known = false;
    };
    struct Tracker {
        std::string name;
        std::array<float, 3> target{};
        bool fresh = false;
        MotionPoint point;
    };

    static int boneIndex(const std::string& name);
    Pose globalPose(int bone) const;
    static void move(MotionPoint& point, const std::array<float, 3>& position, double now);

    std::array<Pose, kBones> bones_{};
    Pose root_;
    bool bonesFresh_ = false;
    double bodyAt_ = -1.0;
    std::array<MotionPoint, 7> points_{};
    std::vector<Tracker> trackers_;
};

}
