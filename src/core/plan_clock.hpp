#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace nvj {

enum class PlanMode { Off = 0, Ask, Auto };

const char* planModeName(PlanMode mode);
PlanMode planModeFromName(const std::string& name);

constexpr double kPlanMinWarnSeconds = 0.0;
constexpr double kPlanMaxWarnSeconds = 600.0;
constexpr double kPlanMinGraceSeconds = 5.0;
constexpr double kPlanMaxGraceSeconds = 1800.0;
constexpr double kPlanMemorySeconds = 12.0 * 3600.0;

struct PlanTiming {
    PlanMode mode = PlanMode::Off;
    double warnSeconds = 60.0;
    double graceSeconds = 120.0;
};

struct PlannedStart {
    std::uint64_t key = 0;
    int minutes = 0;
    bool running = false;
};

enum class PlanStep { None, Soon, Asking };

struct PlanNotice {
    PlanStep step = PlanStep::None;
    std::uint64_t key = 0;
    double secondsLeft = 0.0;
};

class PlanClock {
public:
    std::uint64_t update(const std::vector<PlannedStart>& starts, const PlanTiming& timing, double daySeconds, std::int64_t now);
    const PlanNotice& notice() const { return notice_; }
    void accept();
    void skip(std::int64_t now);
    void postpone(double seconds, std::int64_t now);
    void armFromNow(const std::vector<PlannedStart>& starts, double daySeconds, std::int64_t now);
    void forget();
    void renumber(const std::function<std::uint32_t(std::uint32_t)>& moved);

private:
    void forgetOld(std::int64_t now);

    PlanNotice notice_;
    bool accepted_ = false;
    std::map<std::uint64_t, std::int64_t> settled_;
    std::map<std::uint64_t, std::int64_t> postponed_;
};

std::uint64_t planKey(std::uint32_t what, int minutes);

}
