#pragma once

#include <functional>
#include <string>
#include <vector>

namespace nvj {

enum class GpuResetStatus {
    None,
    Guilty,
    Innocent,
    Unknown,
    Unavailable,
};

enum class GpuResetStrategy {
    None,
    LoseContext,
    Unavailable,
};

const char* gpuResetStatusName(GpuResetStatus status);
GpuResetStatus gpuResetStatusFromGl(unsigned value);
GpuResetStrategy gpuResetStrategyFromGl(unsigned value);

void setSharedContextRobustness(bool on);
bool sharedContextRobustness();
void applySharedContextHints();
void relaxSharedContextHints();

using GpuStatusReader = std::function<GpuResetStatus()>;
using GpuStrategyReader = std::function<GpuResetStrategy()>;

GpuStatusReader glStatusReader();
GpuStrategyReader glStrategyReader();

struct GpuResetReport {
    GpuResetStatus status = GpuResetStatus::None;
    std::string renderer;
    long long frame = 0;
};

class GpuHealth {
public:
    GpuHealth();
    GpuHealth(GpuStatusReader status, GpuStrategyReader strategy);
    void start(bool wanted, const std::string& renderer);
    bool active() const { return active_; }
    bool triggered() const { return triggered_; }
    bool poll(long long frame, GpuResetReport& report);

private:
    GpuStatusReader status_;
    GpuStrategyReader strategy_;
    std::string renderer_;
    bool active_ = false;
    bool triggered_ = false;
};

struct GpuResetActions {
    std::function<bool()> saveSession;
    std::function<bool()> writeAutosave;
    std::function<void()> requestRestart;
};

struct GpuResetOutcome {
    bool sessionSaved = false;
    bool autosaveWritten = false;
    bool restartRequested = false;
    std::vector<std::string> steps;
};

GpuResetOutcome recoverFromGpuReset(const GpuResetReport& report, const GpuResetActions& actions);

}
