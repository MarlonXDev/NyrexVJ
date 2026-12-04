#include "check.hpp"

#include "render/gpu_health.hpp"

#include <algorithm>
#include <string>
#include <vector>

#define CHECK(expr) testing::check((expr), #expr, __LINE__)

namespace {

struct Script {
    std::vector<nvj::GpuResetStatus> statuses;
    size_t next = 0;
    int reads = 0;
    nvj::GpuResetStrategy strategy = nvj::GpuResetStrategy::LoseContext;

    nvj::GpuHealth make() {
        return nvj::GpuHealth(
            [this]() {
                ++reads;
                if (statuses.empty()) {
                    return nvj::GpuResetStatus::None;
                }
                const nvj::GpuResetStatus value = statuses[std::min(next, statuses.size() - 1)];
                ++next;
                return value;
            },
            [this]() { return strategy; });
    }
};

void testGlMapping() {
    CHECK(nvj::gpuResetStatusFromGl(0) == nvj::GpuResetStatus::None);
    CHECK(nvj::gpuResetStatusFromGl(0x8253) == nvj::GpuResetStatus::Guilty);
    CHECK(nvj::gpuResetStatusFromGl(0x8254) == nvj::GpuResetStatus::Innocent);
    CHECK(nvj::gpuResetStatusFromGl(0x8255) == nvj::GpuResetStatus::Unknown);
    CHECK(nvj::gpuResetStatusFromGl(0x0507) == nvj::GpuResetStatus::Unknown);
    CHECK(nvj::gpuResetStatusFromGl(0xffffffffu) == nvj::GpuResetStatus::Unknown);
    CHECK(nvj::gpuResetStrategyFromGl(0x8252) == nvj::GpuResetStrategy::LoseContext);
    CHECK(nvj::gpuResetStrategyFromGl(0x8261) == nvj::GpuResetStrategy::None);
    CHECK(nvj::gpuResetStrategyFromGl(0) == nvj::GpuResetStrategy::None);
    CHECK(std::string(nvj::gpuResetStatusName(nvj::GpuResetStatus::Guilty)) == "guilty");
    CHECK(std::string(nvj::gpuResetStatusName(nvj::GpuResetStatus::Innocent)) == "innocent");
    CHECK(std::string(nvj::gpuResetStatusName(nvj::GpuResetStatus::Unknown)) == "unknown");
    CHECK(std::string(nvj::gpuResetStatusName(nvj::GpuResetStatus::None)) == "none");
    CHECK(std::string(nvj::gpuResetStatusName(nvj::GpuResetStatus::Unavailable)) == "unavailable");
}

void testOffByDefault() {
    Script script;
    script.statuses = {nvj::GpuResetStatus::Guilty};
    nvj::GpuHealth health = script.make();
    nvj::GpuResetReport report;
    CHECK(!health.active());
    CHECK(!health.poll(1, report));
    health.start(false, "Test renderer");
    CHECK(!health.active());
    CHECK(!health.poll(2, report));
    CHECK(script.reads == 0);
}

void testStartRefusals() {
    Script script;
    script.statuses = {nvj::GpuResetStatus::None};
    script.strategy = nvj::GpuResetStrategy::None;
    nvj::GpuHealth health = script.make();
    health.start(true, "Test renderer");
    nvj::GpuResetReport report;
    CHECK(!health.active() && !health.poll(1, report));

    script.strategy = nvj::GpuResetStrategy::Unavailable;
    health.start(true, "Test renderer");
    CHECK(!health.active() && !health.poll(1, report));

    script.strategy = nvj::GpuResetStrategy::LoseContext;
    script.statuses = {nvj::GpuResetStatus::Unavailable};
    script.next = 0;
    health.start(true, "Test renderer");
    CHECK(!health.active() && !health.poll(1, report));

    nvj::GpuHealth empty(nvj::GpuStatusReader{}, nvj::GpuStrategyReader{});
    empty.start(true, "Test renderer");
    CHECK(!empty.active() && !empty.poll(1, report));
}

void testDetectsOnce() {
    Script script;
    script.statuses = {nvj::GpuResetStatus::None, nvj::GpuResetStatus::None, nvj::GpuResetStatus::None, nvj::GpuResetStatus::Guilty, nvj::GpuResetStatus::Guilty};
    nvj::GpuHealth health = script.make();
    health.start(true, "Test renderer");
    CHECK(health.active() && !health.triggered());
    nvj::GpuResetReport report;
    CHECK(!health.poll(10, report));
    CHECK(!health.poll(11, report));
    CHECK(health.poll(12, report));
    CHECK(report.status == nvj::GpuResetStatus::Guilty && report.frame == 12 && report.renderer == "Test renderer");
    CHECK(health.triggered());
    const int reads = script.reads;
    nvj::GpuResetReport again;
    CHECK(!health.poll(13, again));
    CHECK(again.status == nvj::GpuResetStatus::None && script.reads == reads);

    health.start(true, "Other renderer");
    CHECK(health.active() && !health.triggered());
}

void testEveryResetKindCounts() {
    for (const nvj::GpuResetStatus kind : {nvj::GpuResetStatus::Guilty, nvj::GpuResetStatus::Innocent, nvj::GpuResetStatus::Unknown}) {
        Script script;
        script.statuses = {nvj::GpuResetStatus::None, kind};
        nvj::GpuHealth health = script.make();
        health.start(true, "");
        nvj::GpuResetReport report;
        CHECK(health.poll(5, report) && report.status == kind && report.renderer.empty());
    }
    Script script;
    script.statuses = {nvj::GpuResetStatus::None, nvj::GpuResetStatus::Unavailable, nvj::GpuResetStatus::None};
    nvj::GpuHealth health = script.make();
    health.start(true, "x");
    nvj::GpuResetReport report;
    CHECK(!health.poll(1, report) && !health.poll(2, report) && health.active());
}

void testRecovery() {
    std::vector<std::string> trace;
    bool sessionOk = true;
    bool autosaveOk = true;
    nvj::GpuResetActions actions;
    actions.saveSession = [&]() {
        trace.push_back("session");
        return sessionOk;
    };
    actions.writeAutosave = [&]() {
        trace.push_back("autosave");
        return autosaveOk;
    };
    actions.requestRestart = [&]() { trace.push_back("restart"); };
    nvj::GpuResetReport report;
    report.status = nvj::GpuResetStatus::Innocent;
    report.renderer = "Test renderer";
    report.frame = 99;

    nvj::GpuResetOutcome outcome = nvj::recoverFromGpuReset(report, actions);
    CHECK(trace == std::vector<std::string>({"session", "autosave", "restart"}));
    CHECK(outcome.sessionSaved && outcome.autosaveWritten && outcome.restartRequested);
    CHECK(outcome.steps == std::vector<std::string>({"log", "session", "autosave", "restart"}));

    trace.clear();
    sessionOk = false;
    autosaveOk = false;
    outcome = nvj::recoverFromGpuReset(report, actions);
    CHECK(trace == std::vector<std::string>({"session", "autosave", "restart"}));
    CHECK(!outcome.sessionSaved && !outcome.autosaveWritten && outcome.restartRequested);

    trace.clear();
    sessionOk = false;
    autosaveOk = true;
    outcome = nvj::recoverFromGpuReset(report, actions);
    CHECK(!outcome.sessionSaved && outcome.autosaveWritten && outcome.restartRequested);

    outcome = nvj::recoverFromGpuReset(report, nvj::GpuResetActions{});
    CHECK(!outcome.sessionSaved && !outcome.autosaveWritten && !outcome.restartRequested);
}

void testRobustnessFlag() {
    CHECK(!nvj::sharedContextRobustness());
    nvj::setSharedContextRobustness(true);
    CHECK(nvj::sharedContextRobustness());
    nvj::setSharedContextRobustness(false);
    CHECK(!nvj::sharedContextRobustness());
}

}

int main() {
    testGlMapping();
    testOffByDefault();
    testStartRefusals();
    testDetectsOnce();
    testEveryResetKindCounts();
    testRecovery();
    testRobustnessFlag();
    return testing::finish();
}
