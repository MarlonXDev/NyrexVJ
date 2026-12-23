#pragma once

#include <map>
#include <string>
#include <vector>

namespace nvj {

constexpr double kSignalLostSeconds = 2.0;
constexpr double kSignalStableSeconds = 1.5;
constexpr double kSignalOpeningSeconds = 20.0;

struct GuardedInput {
    std::string name;
    bool picture = false;
    bool hadPicture = false;
    bool shown = true;
};

class SignalGuard {
public:
    void update(const std::vector<GuardedInput>& inputs, double coverAfterSeconds, double dt);
    bool anyCovered() const;
    std::string coveredInput() const;
    const std::vector<std::string>& lost() const { return lost_; }
    const std::vector<std::string>& back() const { return back_; }
    double secondsWithout(const std::string& name) const;

private:
    struct Watch {
        double without = 0.0;
        double with = 0.0;
        double opening = 0.0;
        bool everSeen = false;
        bool reported = false;
        bool covered = false;
        bool used = false;
    };

    std::map<std::string, Watch> watches_;
    std::vector<std::string> lost_;
    std::vector<std::string> back_;
};

enum class AutoCoverStep { None, Cover, Release };

class AutoCover {
public:
    AutoCoverStep update(bool enabled, bool lost, bool covered);
    bool engaged() const { return engaged_; }

private:
    bool engaged_ = false;
    bool dismissed_ = false;
};

}
