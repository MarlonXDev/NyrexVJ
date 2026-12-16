#include "core/plugin_host.hpp"

#include "core/beat_clock.hpp"
#include "core/crash_handler.hpp"
#include "core/dynlib.hpp"
#include "core/log.hpp"
#include "core/plugin_table.hpp"
#include "core/plugin_worker_process.hpp"

#include "nyrexvj_plugin.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstring>
#include <deque>
#include <limits>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

namespace nvj {

namespace fs = std::filesystem;

using namespace plugintable;

namespace {

std::atomic<int> gThreads{0};

std::mutex& threadMutex() {
    static std::mutex* mutex = new std::mutex();
    return *mutex;
}

std::condition_variable& threadEnded() {
    static std::condition_variable* variable = new std::condition_variable();
    return *variable;
}

void threadStarted() {
    ++gThreads;
}

void threadFinished() {
    {
        std::lock_guard<std::mutex> lock(threadMutex());
        --gThreads;
    }
    threadEnded().notify_all();
}

struct EffectBox {
    std::mutex mutex;
    std::condition_variable arrived;
    std::vector<uint8_t> input;
    int inputWidth = 0;
    int inputHeight = 0;
    double inputAt = 0.0;
    unsigned long long inputSequence = 0;
    bool inputFresh = false;
    std::vector<uint8_t> output;
    int outputWidth = 0;
    int outputHeight = 0;
    unsigned long long outputSequence = 0;
    bool outputFresh = false;
};

struct Runner {
    NvjPlugin api{};
    std::string pluginId;
    std::string key;
    std::string sourceName;
    uint32_t sourceIndex = 0;
    int kind = 0;
    int width = kPluginFrameWidth;
    int height = kPluginFrameHeight;
    int markerSlot = -1;
    HostContext context;
    NvjHost table{};
    std::mutex mutex;
    std::condition_variable wake;
    std::atomic<bool> stop{false};
    std::atomic<bool> failed{false};
    std::atomic<bool> finished{false};
    std::atomic<bool> started{false};
    std::atomic<bool> inCall{false};
    std::atomic<double> callStart{0.0};
    std::atomic<double> budget{kPluginCreateBudget};
    std::atomic<double> lastUse{0.0};
    std::atomic<float> value{0.0f};
    std::atomic<unsigned long long> calls{0};
    std::atomic<unsigned long long> frames{0};
    std::atomic<double> lastCallMs{0.0};
    std::atomic<double> maxCallMs{0.0};
    std::atomic<double> fps{0.0};
    double maxDuty = kPluginMaxDuty;
    std::atomic<double> duty{0.0};
    std::atomic<double> throttledAt{0.0};
    std::atomic<bool> throttleLogged{false};
    std::atomic<int> errorKind{static_cast<int>(PluginErrorKind::None)};
    std::string error;
    LiveFrameBox box;
    bool isolated = false;
    std::string sourceId;
    fs::path workerExecutable;
    fs::path libraryPath;
    unsigned apiMajor = 0;
    unsigned apiMinor = 0;
    unsigned workerMemoryMiB = 0;
    int restartLimit = kPluginWorkerRestarts;
    double restartWindow = kPluginWorkerRestartWindow;
    double restartBackoff = kPluginWorkerBackoff;
    double slack = kPluginIsolatedSlack;
    std::atomic<unsigned> restarts{0};
    std::atomic<double> lastRoundTripMs{0.0};
    std::atomic<double> maxRoundTripMs{0.0};
    std::shared_ptr<TypedParams> typed;
    std::shared_ptr<SyncChannel> sync;
    EffectBox effect;
    std::array<std::atomic<float>, kPluginEffectSlotParams> slotValues;
    std::atomic<bool> slotsSet{false};
    std::vector<int> slotMap;
    std::atomic<double> lastLatencyMs{0.0};
    std::atomic<double> maxLatencyMs{0.0};

    void requestStop() {
        stop.store(true);
        {
            std::lock_guard<std::mutex> lock(mutex);
            wake.notify_all();
        }
        effect.arrived.notify_all();
    }

    std::string errorText() {
        std::lock_guard<std::mutex> lock(mutex);
        return error;
    }
};

void failRunner(Runner& runner, PluginErrorKind kind, const std::string& reason) {
    bool first = false;
    std::string text = reason;
    {
        std::lock_guard<std::mutex> lock(runner.mutex);
        if (!runner.failed.load()) {
            const std::string said = runner.context.takeError();
            if (!said.empty()) {
                text += " (the plugin says: " + said + ")";
            }
            runner.error = text;
            runner.errorKind.store(static_cast<int>(kind));
            runner.failed.store(true);
            first = true;
        }
        runner.wake.notify_all();
    }
    runner.effect.arrived.notify_all();
    if (first) {
        logLine("plugin " + runner.pluginId + " disabled for this session [" + pluginErrorKindName(kind) + "]: " + text);
    }
}

template <typename Fn>
bool guardedCall(Runner& runner, double budget, const char* what, Fn&& fn) {
    runner.budget.store(budget);
    const double begin = steadySeconds();
    runner.callStart.store(begin);
    runner.inCall.store(true);
    crashMarkerEnter(runner.markerSlot);
    bool ok = false;
    bool threw = false;
    try {
        ok = fn();
    } catch (...) {
        threw = true;
    }
    crashMarkerLeave(runner.markerSlot);
    runner.inCall.store(false);
    const double ms = (steadySeconds() - begin) * 1000.0;
    runner.lastCallMs.store(ms);
    if (ms > runner.maxCallMs.load()) {
        runner.maxCallMs.store(ms);
    }
    ++runner.calls;
    if (threw) {
        failRunner(runner, PluginErrorKind::Exception, std::string(what) + " threw an exception");
        return false;
    }
    if (!ok) {
        failRunner(runner, PluginErrorKind::CallFailed, std::string(what) + " returned an error");
        return false;
    }
    if (ms > budget * 1000.0) {
        failRunner(runner, PluginErrorKind::Timeout, std::string(what) + " took " + std::to_string(static_cast<int>(ms)) + " ms, over the time budget of " + std::to_string(static_cast<int>(budget * 1000.0)) + " ms");
        return false;
    }
    return !runner.failed.load();
}

class Cadence {
public:
    Cadence(Runner& runner, int kind) : r_(runner), period_(kind == kPluginSourceKindFrame ? 1.0 / static_cast<double>(kPluginFrameFps) : (kind == kPluginSourceKindSync ? 1.0 / kPluginSyncRate : 1.0 / kModulationRate)) {
        startTime_ = steadySeconds();
        previous_ = startTime_;
        next_ = startTime_;
    }

    bool wait() {
        {
            std::unique_lock<std::mutex> lock(r_.mutex);
            const auto until = std::chrono::steady_clock::now() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(std::max(0.0, next_ - steadySeconds())));
            r_.wake.wait_until(lock, until, [&]() { return r_.stop.load() || r_.failed.load(); });
        }
        if (r_.stop.load() || r_.failed.load()) {
            return false;
        }
        const double now = steadySeconds();
        delta_ = std::max(0.0, now - previous_);
        previous_ = now;
        next_ += period_;
        if (next_ < now) {
            next_ = now + period_;
        }
        time_ = now - startTime_;
        if (lastCallBegin_ > 0.0 && now > lastCallBegin_) {
            const double busyBefore = r_.lastCallMs.load() / 1000.0;
            dutyAverage_ = dutyAverage_ * 0.8 + std::min(1.0, busyBefore / (now - lastCallBegin_)) * 0.2;
            r_.duty.store(dutyAverage_);
        }
        lastCallBegin_ = now;
        return true;
    }

    void settle() {
        const double end = steadySeconds();
        const double busy = r_.lastCallMs.load() / 1000.0;
        const double gap = busy * (1.0 / r_.maxDuty - 1.0);
        if (next_ < end + gap) {
            next_ = end + gap;
            r_.throttledAt.store(end);
            if (!r_.throttleLogged.exchange(true)) {
                logLine("plugin " + r_.pluginId + " is slowed down: its calls use more than " + std::to_string(static_cast<int>(r_.maxDuty * 100.0)) + " percent of the time of one thread");
            }
        }
    }

    double time() const { return time_; }
    double delta() const { return delta_; }

private:
    Runner& r_;
    double period_;
    double startTime_ = 0.0;
    double previous_ = 0.0;
    double next_ = 0.0;
    double time_ = 0.0;
    double delta_ = 0.0;
    double lastCallBegin_ = 0.0;
    double dutyAverage_ = 0.0;
};

class FramePublisher {
public:
    explicit FramePublisher(Runner& runner) : r_(runner) {}

    void publish(const uint8_t* pixels, size_t bytes) {
        LiveFrame frame;
        frame.format = LiveFormat::Rgba;
        frame.width = r_.width;
        frame.height = r_.height;
        frame.stride = r_.width * 4;
        frame.id = ++frameId_;
        const double capturedAt = steadySeconds();
        frame.capturedAt = capturedAt;
        if (spare_.size() == bytes) {
            frame.data = std::move(spare_);
        }
        frame.data.assign(pixels, pixels + bytes);
        r_.box.publish(frame);
        spare_ = std::move(frame.data);
        ++r_.frames;
        if (lastFrameAt_ > 0.0) {
            const double instant = 1.0 / std::max(1.0e-3, capturedAt - lastFrameAt_);
            fpsAverage_ = fpsAverage_ <= 0.0 ? instant : fpsAverage_ * 0.9 + instant * 0.1;
            r_.fps.store(fpsAverage_);
        }
        lastFrameAt_ = capturedAt;
    }

private:
    Runner& r_;
    std::vector<uint8_t> spare_;
    unsigned long long frameId_ = 0;
    double fpsAverage_ = 0.0;
    double lastFrameAt_ = 0.0;
};

struct EffectPace {
    double fpsAverage = 0.0;
    double lastAt = 0.0;
};

bool waitEffectInput(Runner& r, std::vector<uint8_t>& staged, int& width, int& height, unsigned long long& sequence, double& submittedAt) {
    std::unique_lock<std::mutex> lock(r.effect.mutex);
    while (!r.stop.load() && !r.failed.load() && !r.effect.inputFresh) {
        r.effect.arrived.wait_for(lock, std::chrono::milliseconds(25));
    }
    if (r.stop.load() || r.failed.load()) {
        return false;
    }
    staged.swap(r.effect.input);
    width = r.effect.inputWidth;
    height = r.effect.inputHeight;
    sequence = r.effect.inputSequence;
    submittedAt = r.effect.inputAt;
    r.effect.inputFresh = false;
    return true;
}

void publishEffect(Runner& r, EffectPace& pace, std::vector<uint8_t>& result, int width, int height, unsigned long long sequence, double submittedAt) {
    {
        std::lock_guard<std::mutex> lock(r.effect.mutex);
        r.effect.output.swap(result);
        r.effect.outputWidth = width;
        r.effect.outputHeight = height;
        r.effect.outputSequence = sequence;
        r.effect.outputFresh = true;
    }
    ++r.frames;
    const double now = steadySeconds();
    const double latency = std::max(0.0, now - submittedAt) * 1000.0;
    r.lastLatencyMs.store(latency);
    if (latency > r.maxLatencyMs.load()) {
        r.maxLatencyMs.store(latency);
    }
    if (pace.lastAt > 0.0) {
        const double instant = 1.0 / std::max(1.0e-3, now - pace.lastAt);
        pace.fpsAverage = pace.fpsAverage <= 0.0 ? instant : pace.fpsAverage * 0.9 + instant * 0.1;
        r.fps.store(pace.fpsAverage);
    }
    pace.lastAt = now;
}

void throttleEffect(Runner& r) {
    const double busy = r.lastCallMs.load() / 1000.0;
    const double gap = busy * (1.0 / r.maxDuty - 1.0);
    if (gap <= 0.0005) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(r.effect.mutex);
        if (!r.effect.inputFresh) {
            return;
        }
    }
    r.throttledAt.store(steadySeconds());
    if (!r.throttleLogged.exchange(true)) {
        logLine("plugin " + r.pluginId + " is slowed down: its calls use more than " + std::to_string(static_cast<int>(r.maxDuty * 100.0)) + " percent of the time of one thread");
    }
    std::unique_lock<std::mutex> lock(r.mutex);
    r.wake.wait_for(lock, std::chrono::duration<double>(gap), [&]() { return r.stop.load() || r.failed.load(); });
}

template <typename Setter>
bool applyEffectParameters(Runner& r, std::vector<uint64_t>& applied, std::vector<TypedParams::Change>& changes, std::array<double, kPluginEffectSlotParams>& sent, Setter&& set) {
    if (!r.typed) {
        return true;
    }
    r.typed->collect(applied, changes);
    for (const TypedParams::Change& change : changes) {
        if (std::find(r.slotMap.begin(), r.slotMap.end(), static_cast<int>(change.index)) != r.slotMap.end()) {
            continue;
        }
        if (!set(change.index, r.typed->descs[change.index], change.value)) {
            return false;
        }
    }
    const bool haveSlots = r.slotsSet.load();
    for (size_t i = 0; i < r.slotMap.size() && i < sent.size(); ++i) {
        const int index = r.slotMap[i];
        if (index < 0) {
            continue;
        }
        const PluginParamDesc& desc = r.typed->descs[static_cast<size_t>(index)];
        const PluginValue value = haveSlots ? valueFromEffectSlot(desc, r.slotValues[i].load()) : defaultParamValue(desc);
        if (std::isnan(sent[i]) || value.number != sent[i]) {
            if (!set(static_cast<size_t>(index), desc, value)) {
                return false;
            }
            sent[i] = value.number;
        }
    }
    return true;
}

bool effectFrameIntact(const NvjEffectFrame& frame, int width, int height, const uint8_t* input, const uint8_t* output) {
    return frame.size == sizeof(NvjEffectFrame) && frame.width == static_cast<uint32_t>(width) && frame.height == static_cast<uint32_t>(height) && frame.stride == static_cast<uint32_t>(width) * 4u && frame.pixel_format == NVJ_PIXEL_RGBA8_STRAIGHT && frame.flags == 0u && frame.input == input && frame.output == output;
}

void runnerMainEffect(std::shared_ptr<Runner> runner) {
    Runner& r = *runner;
    void* instance = nullptr;
    const bool created = guardedCall(r, kPluginCreateBudget, "create", [&]() {
        instance = r.api.create(r.sourceIndex, &r.table);
        return instance != nullptr;
    });
    if (created) {
        r.started.store(true);
        std::vector<uint64_t> applied;
        std::vector<TypedParams::Change> changes;
        std::array<double, kPluginEffectSlotParams> sent;
        sent.fill(std::numeric_limits<double>::quiet_NaN());
        std::vector<uint8_t> staged;
        std::vector<uint8_t> picture;
        std::vector<uint8_t> produced;
        std::vector<uint8_t> result;
        EffectPace pace;
        const double start = steadySeconds();
        double previous = start;
        int width = 0;
        int height = 0;
        unsigned long long sequence = 0;
        double submittedAt = 0.0;
        while (waitEffectInput(r, staged, width, height, sequence, submittedAt)) {
            const bool parametersOk = applyEffectParameters(r, applied, changes, sent, [&](size_t index, const PluginParamDesc& desc, const PluginValue& value) {
                NvjValue raw;
                fillValue(desc, value, raw);
                const uint32_t position = static_cast<uint32_t>(index);
                return guardedCall(r, kPluginModulationBudget, "set_parameter", [&]() { return r.api.set_parameter(instance, position, &raw) == NVJ_OK; });
            });
            if (!parametersOk) {
                break;
            }
            const size_t bytes = effectPictureBytes(width, height);
            picture.resize(bytes);
            pictureToPlugin(staged.data(), width, height, picture.data());
            produced.assign(bytes + kGuardBytes, 0);
            std::fill(produced.begin() + static_cast<std::ptrdiff_t>(bytes), produced.end(), kGuardByte);
            NvjEffectFrame frame{};
            frame.size = sizeof(NvjEffectFrame);
            frame.width = static_cast<uint32_t>(width);
            frame.height = static_cast<uint32_t>(height);
            frame.stride = static_cast<uint32_t>(width) * 4u;
            frame.pixel_format = NVJ_PIXEL_RGBA8_STRAIGHT;
            frame.flags = 0;
            const double now = steadySeconds();
            frame.time = now - start;
            frame.delta = std::max(0.0, now - previous);
            previous = now;
            frame.input = picture.data();
            frame.output = produced.data();
            if (!guardedCall(r, kPluginEffectBudget, "process_frame", [&]() { return r.api.process_frame(instance, &frame) == NVJ_OK; })) {
                break;
            }
            if (!effectFrameIntact(frame, width, height, picture.data(), produced.data())) {
                failRunner(r, PluginErrorKind::BadOutput, "process_frame changed the frame description");
                break;
            }
            bool intact = true;
            for (size_t i = 0; i < kGuardBytes; ++i) {
                if (produced[bytes + i] != kGuardByte) {
                    intact = false;
                    break;
                }
            }
            if (!intact) {
                failRunner(r, PluginErrorKind::Guard, "process_frame wrote outside of the output picture");
                break;
            }
            result.resize(bytes);
            pictureFromPlugin(produced.data(), width, height, result.data());
            publishEffect(r, pace, result, width, height, sequence, submittedAt);
            throttleEffect(r);
        }
        if (!r.failed.load() && r.api.destroy != nullptr) {
            guardedCall(r, kPluginCreateBudget, "destroy", [&]() {
                r.api.destroy(instance);
                return true;
            });
        }
    }
    crashMarkerRelease(r.markerSlot);
    r.finished.store(true);
    threadFinished();
}

void runnerMain(std::shared_ptr<Runner> runner) {
    Runner& r = *runner;
    void* instance = nullptr;
    const bool created = guardedCall(r, kPluginCreateBudget, "create", [&]() {
        instance = r.api.create(r.sourceIndex, &r.table);
        return instance != nullptr;
    });
    if (created) {
        r.started.store(true);
        const bool frameKind = r.kind == kPluginSourceKindFrame;
        const bool syncKind = r.kind == kPluginSourceKindSync;
        Cadence cadence(r, r.kind);
        FramePublisher publisher(r);
        const size_t frameBytes = static_cast<size_t>(r.width) * static_cast<size_t>(r.height) * 4u;
        std::vector<uint8_t> work;
        std::vector<uint64_t> applied;
        std::vector<TypedParams::Change> changes;
        while (cadence.wait()) {
            if (r.typed) {
                r.typed->collect(applied, changes);
                bool applyOk = true;
                for (const TypedParams::Change& change : changes) {
                    NvjValue value;
                    fillValue(r.typed->descs[change.index], change.value, value);
                    const uint32_t index = static_cast<uint32_t>(change.index);
                    if (!guardedCall(r, kPluginModulationBudget, "set_parameter", [&]() { return r.api.set_parameter(instance, index, &value) == NVJ_OK; })) {
                        applyOk = false;
                        break;
                    }
                }
                if (!applyOk) {
                    break;
                }
            }
            if (syncKind) {
                PluginHostSnapshot snapshot;
                {
                    std::lock_guard<std::mutex> lock(r.context.snapshot->mutex);
                    snapshot = r.context.snapshot->data;
                }
                NvjSyncRequest raw;
                toRawSyncRequest(r.sync->buildRequest(cadence.time(), cadence.delta(), snapshot.bpm), raw);
                Guarded<NvjSyncState> box;
                box.value.size = sizeof(NvjSyncState);
                if (!guardedCall(r, kPluginSyncBudget, "sync_update", [&]() { return r.api.sync_update(instance, &raw, &box.value) == NVJ_OK; })) {
                    break;
                }
                cadence.settle();
                if (!box.intact()) {
                    failRunner(r, PluginErrorKind::Guard, "sync_update wrote outside of the state");
                    break;
                }
                PluginSyncState state = fromRawSyncState(box.value);
                std::string problem;
                if (!sanitizeSyncState(state, problem)) {
                    failRunner(r, PluginErrorKind::BadOutput, problem);
                    break;
                }
                r.sync->publish(state, steadySeconds());
                continue;
            }
            if (!frameKind) {
                float output = 0.0f;
                if (!guardedCall(r, kPluginModulationBudget, "modulation", [&]() { return r.api.modulation(instance, cadence.time(), cadence.delta(), &output) == NVJ_OK; })) {
                    break;
                }
                cadence.settle();
                if (!std::isfinite(output)) {
                    output = 0.0f;
                }
                r.value.store(std::clamp(output, 0.0f, 1.0f));
                continue;
            }
            work.assign(frameBytes + kGuardBytes, 0);
            std::fill(work.begin() + static_cast<std::ptrdiff_t>(frameBytes), work.end(), kGuardByte);
            NvjImage image{};
            image.size = sizeof(NvjImage);
            image.width = static_cast<uint32_t>(r.width);
            image.height = static_cast<uint32_t>(r.height);
            image.stride = static_cast<uint32_t>(r.width) * 4u;
            image.data = work.data();
            if (!guardedCall(r, kPluginFrameBudget, "frame", [&]() { return r.api.frame(instance, cadence.time(), cadence.delta(), &image) == NVJ_OK; })) {
                break;
            }
            cadence.settle();
            bool intact = image.width == static_cast<uint32_t>(r.width) && image.height == static_cast<uint32_t>(r.height) && image.stride == static_cast<uint32_t>(r.width) * 4u && image.data == work.data();
            if (!intact) {
                failRunner(r, PluginErrorKind::BadOutput, "frame changed the image description");
                break;
            }
            for (size_t i = 0; i < kGuardBytes; ++i) {
                if (work[frameBytes + i] != kGuardByte) {
                    intact = false;
                    break;
                }
            }
            if (!intact) {
                failRunner(r, PluginErrorKind::Guard, "frame wrote outside of the image");
                break;
            }
            publisher.publish(work.data(), frameBytes);
        }
        if (!r.failed.load() && r.api.destroy != nullptr) {
            guardedCall(r, kPluginCreateBudget, "destroy", [&]() {
                r.api.destroy(instance);
                return true;
            });
        }
    }
    crashMarkerRelease(r.markerSlot);
    r.finished.store(true);
    threadFinished();
}

struct Session {
    std::unique_ptr<worker::Process> process;
    uint32_t sequence = 0;
};

struct Failure {
    PluginErrorKind kind = PluginErrorKind::None;
    std::string text;
    bool crashed = false;
};

const char* logLabel(uint32_t level) {
    return level == NVJ_LOG_ERROR ? "error" : (level == NVJ_LOG_WARNING ? "warning" : "info");
}

void relayLogs(Runner& r, Session& s) {
    if (!s.process) {
        return;
    }
    for (const worker::LogMessage& log : s.process->takeLogs()) {
        if (r.context.logBudget.fetch_sub(1) <= 0) {
            r.context.logBudget.store(-1);
            continue;
        }
        std::string text = log.text;
        for (char& c : text) {
            if (static_cast<unsigned char>(c) < 0x20) {
                c = ' ';
            }
        }
        logLine("plugin " + r.pluginId + " " + logLabel(log.level) + ": " + text);
    }
}

void markGoneProcess(worker::Process& process, Failure& failure, const std::string& what) {
    const std::string exit = process.exitText();
    process.kill();
    failure.kind = PluginErrorKind::Crash;
    failure.crashed = true;
    failure.text = "the plugin process stopped while " + what + ": it " + exit;
}

void markGone(Session& s, Failure& failure, const std::string& what) {
    markGoneProcess(*s.process, failure, what);
}

void failureFromWait(worker::WaitResult result, worker::Process& process, const std::string& detail, const std::string& what, double seconds, Failure& failure) {
    switch (result) {
    case worker::WaitResult::Reply:
        return;
    case worker::WaitResult::Timeout:
        process.kill();
        failure.kind = PluginErrorKind::Timeout;
        failure.crashed = false;
        failure.text = what + " did not answer within " + std::to_string(static_cast<int>(seconds * 1000.0)) + " ms, the plugin process was stopped";
        return;
    case worker::WaitResult::Exited:
        markGoneProcess(process, failure, what);
        return;
    case worker::WaitResult::Incompatible:
        process.kill();
        failure.kind = PluginErrorKind::Incompatible;
        failure.crashed = false;
        failure.text = "the plugin process speaks another protocol (" + detail + ")";
        return;
    case worker::WaitResult::Protocol:
        process.kill();
        failure.kind = PluginErrorKind::Crash;
        failure.crashed = true;
        failure.text = "the plugin process sent data that does not follow the protocol (" + detail + ")";
        return;
    }
}

bool awaitReply(Runner& r, Session& s, worker::MessageType expected, double seconds, const std::string& what, worker::Message& message, Failure& failure) {
    std::string detail;
    const worker::WaitResult result = s.process->wait(expected, s.sequence, seconds, message, detail);
    relayLogs(r, s);
    if (result == worker::WaitResult::Reply) {
        return true;
    }
    failureFromWait(result, *s.process, detail, what, seconds, failure);
    return false;
}

bool fetchSource(worker::Process& process, uint32_t& sequence, uint32_t index, worker::DescribeSourceReply& out, Failure& failure) {
    ++sequence;
    worker::DescribeSourceRequest request;
    request.sourceIndex = index;
    const std::string what = "describing source " + std::to_string(index);
    if (!process.send(worker::MessageType::DescribeSource, sequence, worker::encode(request))) {
        markGoneProcess(process, failure, what);
        return false;
    }
    worker::Message message;
    std::string detail;
    const worker::WaitResult result = process.wait(worker::MessageType::DescribeSourceReply, sequence, kPluginIsolatedLoadBudget, message, detail);
    if (result != worker::WaitResult::Reply) {
        failureFromWait(result, process, detail, what, kPluginIsolatedLoadBudget, failure);
        return false;
    }
    if (!worker::decode(message.payload, out) || !out.ok) {
        process.kill();
        failure.kind = PluginErrorKind::Crash;
        failure.crashed = true;
        failure.text = "the plugin process answered with data that cannot be read";
        return false;
    }
    return true;
}

bool exchange(Runner& r, Session& s, worker::MessageType type, const std::vector<uint8_t>& payload, worker::MessageType expected, double seconds, const std::string& what, worker::Message& message, Failure& failure) {
    ++s.sequence;
    if (!s.process->send(type, s.sequence, payload)) {
        markGone(s, failure, what);
        relayLogs(r, s);
        return false;
    }
    return awaitReply(r, s, expected, seconds, what, message, failure);
}

bool startSession(Runner& r, Session& s, Failure& failure) {
    s.process.reset();
    s.sequence = 0;
    const bool frameKind = r.kind == kPluginSourceKindFrame;
    const bool effectKind = r.kind == kPluginSourceKindEffect;
    const size_t frameBytes = static_cast<size_t>(r.width) * static_cast<size_t>(r.height) * 4u;
    const size_t effectBytes = effectPictureBytes(kPluginEffectMaxWidth, kPluginEffectMaxHeight);
    worker::SpawnOptions options;
    options.executable = r.workerExecutable;
    options.sharedBytes = std::max<size_t>(4096, frameKind ? frameBytes + kGuardBytes : (effectKind ? 2 * (effectBytes + kGuardBytes) : 0));
    options.memoryMiB = r.workerMemoryMiB;
    std::string error;
    s.process = worker::Process::start(options, error);
    if (!s.process) {
        failure.kind = PluginErrorKind::Load;
        failure.crashed = false;
        failure.text = error;
        return false;
    }
    worker::HelloRequest hello;
    hello.apiMajor = r.apiMajor;
    hello.apiMinor = r.apiMinor;
    hello.mode = worker::Mode::Run;
    hello.width = frameKind ? static_cast<uint32_t>(r.width) : (effectKind ? static_cast<uint32_t>(kPluginEffectMaxWidth) : 0u);
    hello.height = frameKind ? static_cast<uint32_t>(r.height) : (effectKind ? static_cast<uint32_t>(kPluginEffectMaxHeight) : 0u);
    hello.inputImage = effectKind ? 1u : 0u;
    hello.maxInstances = static_cast<uint32_t>(r.context.maxInstances);
    hello.pluginId = r.pluginId;
    hello.library = worker::pathToText(r.libraryPath);
    worker::Message message;
    if (!exchange(r, s, worker::MessageType::Hello, worker::encode(hello), worker::MessageType::HelloReply, kPluginIsolatedLoadBudget, "it started", message, failure)) {
        return false;
    }
    worker::HelloReply reply;
    if (!worker::decode(message.payload, reply)) {
        s.process->kill();
        failure.kind = PluginErrorKind::Crash;
        failure.crashed = true;
        failure.text = "the plugin process answered with data that cannot be read";
        return false;
    }
    if (!reply.ok) {
        s.process->kill();
        failure.kind = static_cast<PluginErrorKind>(reply.kind);
        failure.crashed = false;
        failure.text = cleanText(reply.error);
        return false;
    }
    if (r.sourceIndex >= reply.sourceCount) {
        s.process->kill();
        failure.kind = PluginErrorKind::Incompatible;
        failure.crashed = false;
        failure.text = "the plugin changed since it was loaded";
        return false;
    }
    worker::DescribeSourceReply described;
    if (!fetchSource(*s.process, s.sequence, r.sourceIndex, described, failure)) {
        relayLogs(r, s);
        return false;
    }
    relayLogs(r, s);
    if (described.source.id != r.sourceId || described.source.kind != static_cast<uint32_t>(r.kind) || (r.typed && described.source.params.size() != r.typed->descs.size())) {
        s.process->kill();
        failure.kind = PluginErrorKind::Incompatible;
        failure.crashed = false;
        failure.text = "the plugin changed since it was loaded";
        return false;
    }
    worker::CreateRequest create;
    create.sourceIndex = r.sourceIndex;
    if (!exchange(r, s, worker::MessageType::Create, worker::encode(create), worker::MessageType::CreateReply, kPluginCreateBudget + r.slack, "create", message, failure)) {
        return false;
    }
    worker::CreateReply created;
    if (!worker::decode(message.payload, created)) {
        s.process->kill();
        failure.kind = PluginErrorKind::Crash;
        failure.crashed = true;
        failure.text = "the plugin process answered with data that cannot be read";
        return false;
    }
    if (!created.ok) {
        s.process->kill();
        if (!created.pluginError.empty()) {
            r.context.storeError(cleanText(created.pluginError));
        }
        failure.kind = PluginErrorKind::CallFailed;
        failure.crashed = false;
        failure.text = "create returned an error";
        return false;
    }
    return true;
}

bool applyCallStatus(worker::CallStatus status, double ms, double budget, const std::string& what, Failure& failure) {
    failure.crashed = false;
    switch (status) {
    case worker::CallStatus::Ok:
        break;
    case worker::CallStatus::Failed:
        failure.kind = PluginErrorKind::CallFailed;
        failure.text = what + " returned an error";
        return false;
    case worker::CallStatus::Exception:
        failure.kind = PluginErrorKind::Exception;
        failure.text = what + " threw an exception";
        return false;
    case worker::CallStatus::BadImage:
        failure.kind = PluginErrorKind::BadOutput;
        failure.text = what + " changed the image description";
        return false;
    case worker::CallStatus::Guard:
        failure.kind = PluginErrorKind::Guard;
        failure.text = what + " wrote outside of the " + (what.rfind("sync", 0) == 0 ? "state" : "image");
        return false;
    }
    if (ms > budget * 1000.0) {
        failure.kind = PluginErrorKind::Timeout;
        failure.text = what + " took " + std::to_string(static_cast<int>(ms)) + " ms, over the time budget of " + std::to_string(static_cast<int>(budget * 1000.0)) + " ms";
        return false;
    }
    return true;
}

void noteTrip(Runner& r, double begin, uint32_t callMicros, const std::string& pluginError) {
    const double trip = (steadySeconds() - begin) * 1000.0;
    r.lastRoundTripMs.store(trip);
    if (trip > r.maxRoundTripMs.load()) {
        r.maxRoundTripMs.store(trip);
    }
    const double ms = static_cast<double>(callMicros) / 1000.0;
    r.lastCallMs.store(ms);
    if (ms > r.maxCallMs.load()) {
        r.maxCallMs.store(ms);
    }
    ++r.calls;
    if (!pluginError.empty()) {
        r.context.storeError(cleanText(pluginError));
    }
}

bool isolatedCall(Runner& r, Session& s, worker::MessageType type, const worker::CallRequest& request, double budget, const std::string& what, worker::CallReply& out, Failure& failure) {
    const double begin = steadySeconds();
    worker::Message message;
    if (!exchange(r, s, type, worker::encode(request), worker::MessageType::CallReply, budget + r.slack, what, message, failure)) {
        return false;
    }
    if (!worker::decode(message.payload, out)) {
        s.process->kill();
        failure.kind = PluginErrorKind::Crash;
        failure.crashed = true;
        failure.text = "the plugin process answered with data that cannot be read";
        return false;
    }
    noteTrip(r, begin, out.callMicros, out.pluginError);
    return applyCallStatus(out.status, static_cast<double>(out.callMicros) / 1000.0, budget, what, failure);
}

bool isolatedSyncCall(Runner& r, Session& s, const worker::SyncCall& call, worker::SyncReply& out, Failure& failure) {
    const double begin = steadySeconds();
    worker::Message message;
    if (!exchange(r, s, worker::MessageType::CallSync, worker::encode(call), worker::MessageType::SyncReply, kPluginSyncBudget + r.slack, "sync_update", message, failure)) {
        return false;
    }
    if (!worker::decode(message.payload, out)) {
        s.process->kill();
        failure.kind = PluginErrorKind::Crash;
        failure.crashed = true;
        failure.text = "the plugin process answered with data that cannot be read";
        return false;
    }
    noteTrip(r, begin, out.callMicros, out.pluginError);
    return applyCallStatus(out.status, static_cast<double>(out.callMicros) / 1000.0, kPluginSyncBudget, "sync_update", failure);
}

bool isolatedEffectCall(Runner& r, Session& s, const worker::EffectCall& call, worker::CallReply& out, Failure& failure) {
    const double begin = steadySeconds();
    worker::Message message;
    if (!exchange(r, s, worker::MessageType::CallEffect, worker::encode(call), worker::MessageType::EffectReply, kPluginEffectBudget + r.slack, "process_frame", message, failure)) {
        return false;
    }
    if (!worker::decode(message.payload, out)) {
        s.process->kill();
        failure.kind = PluginErrorKind::Crash;
        failure.crashed = true;
        failure.text = "the plugin process answered with data that cannot be read";
        return false;
    }
    noteTrip(r, begin, out.callMicros, out.pluginError);
    return applyCallStatus(out.status, static_cast<double>(out.callMicros) / 1000.0, kPluginEffectBudget, "process_frame", failure);
}

bool isolatedSetParameter(Runner& r, Session& s, uint32_t index, const PluginParamDesc& desc, const PluginValue& value, Failure& failure) {
    const double begin = steadySeconds();
    worker::SetParameterRequest request;
    request.parameterIndex = index;
    request.type = static_cast<uint32_t>(desc.type);
    request.number = value.number;
    request.text = value.text;
    worker::Message message;
    if (!exchange(r, s, worker::MessageType::SetParameter, worker::encode(request), worker::MessageType::CallReply, kPluginModulationBudget + r.slack, "set_parameter", message, failure)) {
        return false;
    }
    worker::CallReply reply;
    if (!worker::decode(message.payload, reply)) {
        s.process->kill();
        failure.kind = PluginErrorKind::Crash;
        failure.crashed = true;
        failure.text = "the plugin process answered with data that cannot be read";
        return false;
    }
    noteTrip(r, begin, reply.callMicros, reply.pluginError);
    return applyCallStatus(reply.status, static_cast<double>(reply.callMicros) / 1000.0, kPluginModulationBudget, "set_parameter", failure);
}

void runnerMainIsolated(std::shared_ptr<Runner> runner) {
    Runner& r = *runner;
    const bool frameKind = r.kind == kPluginSourceKindFrame;
    const bool syncKind = r.kind == kPluginSourceKindSync;
    const bool effectKind = r.kind == kPluginSourceKindEffect;
    const size_t frameBytes = static_cast<size_t>(r.width) * static_cast<size_t>(r.height) * 4u;
    Session session;
    std::vector<uint64_t> applied;
    std::vector<TypedParams::Change> changes;
    Cadence cadence(r, r.kind);
    FramePublisher publisher(r);
    std::deque<double> crashes;
    std::vector<uint8_t> staged;
    std::vector<uint8_t> result;
    EffectPace pace;
    std::array<double, kPluginEffectSlotParams> sent;
    sent.fill(std::numeric_limits<double>::quiet_NaN());
    int effectWidth = 0;
    int effectHeight = 0;
    unsigned long long effectSequence = 0;
    double effectSubmittedAt = 0.0;
    const double effectStart = steadySeconds();
    double effectPrevious = effectStart;
    while (!r.stop.load() && !r.failed.load()) {
        Failure failure;
        bool alive = startSession(r, session, failure);
        if (alive) {
            r.started.store(true);
            applied.clear();
            sent.fill(std::numeric_limits<double>::quiet_NaN());
            while (effectKind ? waitEffectInput(r, staged, effectWidth, effectHeight, effectSequence, effectSubmittedAt) : cadence.wait()) {
                if (effectKind) {
                    const bool parametersOk = applyEffectParameters(r, applied, changes, sent, [&](size_t index, const PluginParamDesc& desc, const PluginValue& value) {
                        return isolatedSetParameter(r, session, static_cast<uint32_t>(index), desc, value, failure);
                    });
                    if (!parametersOk) {
                        alive = false;
                        break;
                    }
                } else if (r.typed) {
                    r.typed->collect(applied, changes);
                    bool applyOk = true;
                    for (const TypedParams::Change& change : changes) {
                        if (!isolatedSetParameter(r, session, static_cast<uint32_t>(change.index), r.typed->descs[change.index], change.value, failure)) {
                            applyOk = false;
                            break;
                        }
                    }
                    if (!applyOk) {
                        alive = false;
                        break;
                    }
                }
                worker::CallRequest request;
                {
                    std::lock_guard<std::mutex> lock(r.context.snapshot->mutex);
                    request.snapshot = r.context.snapshot->data;
                }
                for (size_t i = 0; i < request.parameters.size(); ++i) {
                    request.parameters[i] = r.context.params->values[i].load();
                }
                request.time = cadence.time();
                request.delta = cadence.delta();
                if (effectKind) {
                    const double now = steadySeconds();
                    request.time = now - effectStart;
                    request.delta = std::max(0.0, now - effectPrevious);
                    effectPrevious = now;
                    worker::EffectCall call;
                    call.call = request;
                    call.width = static_cast<uint32_t>(effectWidth);
                    call.height = static_cast<uint32_t>(effectHeight);
                    const size_t bytes = effectPictureBytes(effectWidth, effectHeight);
                    uint8_t* memory = session.process->shared();
                    pictureToPlugin(staged.data(), effectWidth, effectHeight, memory);
                    worker::CallReply effectReply;
                    if (!isolatedEffectCall(r, session, call, effectReply, failure)) {
                        alive = false;
                        break;
                    }
                    result.resize(bytes);
                    pictureFromPlugin(memory + bytes + kGuardBytes, effectWidth, effectHeight, result.data());
                    publishEffect(r, pace, result, effectWidth, effectHeight, effectSequence, effectSubmittedAt);
                    throttleEffect(r);
                    continue;
                }
                if (syncKind) {
                    worker::SyncCall call;
                    call.call = request;
                    call.request = r.sync->buildRequest(cadence.time(), cadence.delta(), request.snapshot.bpm);
                    worker::SyncReply syncReply;
                    if (!isolatedSyncCall(r, session, call, syncReply, failure)) {
                        r.sync->restoreRequest(call.request);
                        alive = false;
                        break;
                    }
                    cadence.settle();
                    PluginSyncState state = syncReply.state;
                    std::string problem;
                    if (!sanitizeSyncState(state, problem)) {
                        session.process->kill();
                        failure.kind = PluginErrorKind::BadOutput;
                        failure.crashed = false;
                        failure.text = problem;
                        alive = false;
                        break;
                    }
                    r.sync->publish(state, steadySeconds());
                    continue;
                }
                worker::CallReply reply;
                if (!frameKind) {
                    if (!isolatedCall(r, session, worker::MessageType::CallModulation, request, kPluginModulationBudget, "modulation", reply, failure)) {
                        alive = false;
                        break;
                    }
                    cadence.settle();
                    float output = reply.value;
                    if (!std::isfinite(output)) {
                        output = 0.0f;
                    }
                    r.value.store(std::clamp(output, 0.0f, 1.0f));
                    continue;
                }
                if (!isolatedCall(r, session, worker::MessageType::CallFrame, request, kPluginFrameBudget, "frame", reply, failure)) {
                    alive = false;
                    break;
                }
                cadence.settle();
                publisher.publish(session.process->shared(), frameBytes);
            }
        }
        if (alive) {
            break;
        }
        relayLogs(r, session);
        session.process.reset();
        if (!failure.crashed) {
            failRunner(r, failure.kind, failure.text);
            break;
        }
        const double now = steadySeconds();
        crashes.push_back(now);
        while (!crashes.empty() && now - crashes.front() > r.restartWindow) {
            crashes.pop_front();
        }
        const int count = static_cast<int>(crashes.size());
        if (count > r.restartLimit) {
            failRunner(r, PluginErrorKind::Crash, failure.text + " (the process stopped " + std::to_string(count) + " times within " + std::to_string(static_cast<int>(r.restartWindow)) + " seconds)");
            break;
        }
        ++r.restarts;
        logLine("plugin " + r.pluginId + " lost its process and starts it again, " + std::to_string(count) + " of " + std::to_string(r.restartLimit) + ": " + failure.text);
        const double delay = r.restartBackoff * (count <= 1 ? 1.0 : (count == 2 ? 4.0 : 8.0));
        std::unique_lock<std::mutex> lock(r.mutex);
        r.wake.wait_for(lock, std::chrono::duration<double>(delay), [&]() { return r.stop.load() || r.failed.load(); });
    }
    if (session.process && !r.failed.load()) {
        Failure ignored;
        worker::Message message;
        exchange(r, session, worker::MessageType::Destroy, std::vector<uint8_t>(), worker::MessageType::DestroyReply, kPluginCreateBudget, "destroy", message, ignored);
    }
    relayLogs(r, session);
    session.process.reset();
    crashMarkerRelease(r.markerSlot);
    r.finished.store(true);
    threadFinished();
}

class PluginFrameSource : public LiveSource {
public:
    explicit PluginFrameSource(std::shared_ptr<Runner> runner) : runner_(std::move(runner)) {}
    ~PluginFrameSource() override { stop(); }

    void stop() override { runner_->requestStop(); }

    bool running() const override { return !runner_->stop.load() && !runner_->failed.load() && !runner_->finished.load(); }

    bool take(LiveFrame& out) override { return runner_->box.take(out); }

    LiveStatus status() const override {
        LiveStatus status;
        status.source = runner_->sourceName;
        status.width = runner_->width;
        status.height = runner_->height;
        status.frames = runner_->frames.load();
        status.dropped = runner_->box.dropped();
        status.fps = runner_->fps.load();
        if (runner_->failed.load()) {
            status.state = LiveState::SignalLost;
            status.error = runner_->errorText();
        } else if (runner_->frames.load() > 0) {
            status.state = LiveState::Live;
        } else {
            status.state = LiveState::Connecting;
        }
        return status;
    }

private:
    std::shared_ptr<Runner> runner_;
};

class PluginSyncProvider : public SyncProvider {
public:
    explicit PluginSyncProvider(std::shared_ptr<Runner> runner) : runner_(std::move(runner)) {}
    ~PluginSyncProvider() override { stop(); }

    void stop() override { runner_->requestStop(); }
    bool running() const override { return !runner_->stop.load() && !runner_->failed.load() && !runner_->finished.load(); }
    bool failed() const override { return runner_->failed.load(); }
    std::string error() const override { return runner_->errorText(); }

    bool latest(PluginSyncState& state, double& receivedAt, unsigned long long& sequence) const override {
        return runner_->sync->latest(state, receivedAt, sequence);
    }

    void requestTempo(double bpm) override {
        if (!std::isfinite(bpm)) {
            return;
        }
        runner_->sync->tempoValue.store(std::clamp(bpm, kPeerMinBpm, kPeerMaxBpm));
        runner_->sync->tempoPending.store(true);
    }

    void requestPlaying(bool playing) override {
        runner_->sync->transportValue.store(playing);
        runner_->sync->transportPending.store(true);
    }

    void setQuantum(double quantum) override {
        if (std::isfinite(quantum)) {
            runner_->sync->quantum.store(std::clamp(quantum, 1.0, 16.0));
        }
    }

    unsigned long long tempoRequests() const override { return runner_->sync->tempoSent.load(); }
    unsigned long long transportRequests() const override { return runner_->sync->transportSent.load(); }
    unsigned long long updates() const override { return runner_->sync->updates.load(); }
    unsigned restarts() const override { return runner_->restarts.load(); }
    bool isolated() const override { return runner_->isolated; }
    double lastCallMs() const override { return runner_->lastCallMs.load(); }

private:
    std::shared_ptr<Runner> runner_;
};

PluginRunStats statsOf(const Runner& runner, Runner& mutableRunner);

class PluginEffectInstance : public PluginEffect {
public:
    explicit PluginEffectInstance(std::shared_ptr<Runner> runner) : runner_(std::move(runner)) {}
    ~PluginEffectInstance() override { stop(); }

    void stop() override { runner_->requestStop(); }
    bool running() const override { return !runner_->stop.load() && !runner_->failed.load() && !runner_->finished.load(); }
    bool failed() const override { return runner_->failed.load(); }
    std::string error() const override { return runner_->errorText(); }
    PluginErrorKind errorKind() const override { return static_cast<PluginErrorKind>(runner_->errorKind.load()); }

    bool wantsInput() const override {
        if (!running()) {
            return false;
        }
        std::lock_guard<std::mutex> lock(runner_->effect.mutex);
        return !runner_->effect.inputFresh;
    }

    bool submit(const uint8_t* pixels, int width, int height) override {
        if (pixels == nullptr || !effectPictureSizeValid(width, height) || !running()) {
            return false;
        }
        const size_t bytes = effectPictureBytes(width, height);
        {
            std::lock_guard<std::mutex> lock(runner_->effect.mutex);
            runner_->effect.input.resize(bytes);
            std::memcpy(runner_->effect.input.data(), pixels, bytes);
            runner_->effect.inputWidth = width;
            runner_->effect.inputHeight = height;
            runner_->effect.inputAt = steadySeconds();
            ++runner_->effect.inputSequence;
            runner_->effect.inputFresh = true;
        }
        runner_->effect.arrived.notify_one();
        return true;
    }

    bool take(PluginEffectResult& out) override {
        std::lock_guard<std::mutex> lock(runner_->effect.mutex);
        if (!runner_->effect.outputFresh) {
            return false;
        }
        out.pixels.swap(runner_->effect.output);
        out.width = runner_->effect.outputWidth;
        out.height = runner_->effect.outputHeight;
        out.sequence = runner_->effect.outputSequence;
        runner_->effect.outputFresh = false;
        return true;
    }

    void setParameters(const std::array<float, kPluginParameters>& values) override {
        for (size_t i = 0; i < values.size() && i < runner_->slotValues.size(); ++i) {
            runner_->slotValues[i].store(std::isfinite(values[i]) ? std::clamp(values[i], 0.0f, 1.0f) : 0.5f);
        }
        runner_->slotsSet.store(true);
    }

    PluginRunStats stats() const override { return statsOf(*runner_, *runner_); }

private:
    std::shared_ptr<Runner> runner_;
};

struct LoadJob {
    std::string id;
    fs::path path;
    PluginManifest manifest;
    HostContext context;
    NvjHost table{};
    DynamicLibrary library;
    Guarded<NvjPlugin> raw;
    NvjPlugin api{};
    std::vector<PluginSourceDesc> sources;
    std::string error;
    PluginErrorKind kind = PluginErrorKind::None;
    std::atomic<bool> done{false};
    bool ok = false;
    bool isolated = false;
    fs::path workerExecutable;
    unsigned workerMemoryMiB = 0;
};

void loadMain(std::shared_ptr<LoadJob> job) {
    const int slot = crashMarkerAcquire(job->id);
    crashMarkerEnter(slot);
    std::string error;
    PluginErrorKind kind = PluginErrorKind::Load;
    bool ok = false;
    try {
        if (openPlugin(job->path, job->table, job->library, job->raw, error, kind)) {
            job->api = job->raw.value;
            RawDescription description;
            ok = readPluginTable(job->api, description, error, kind, &job->manifest) && checkDescription(description, job->manifest, job->sources, error, kind);
        }
    } catch (...) {
        ok = false;
        error = "the plugin threw an exception while loading";
        kind = PluginErrorKind::Exception;
    }
    crashMarkerLeave(slot);
    crashMarkerRelease(slot);
    if (!ok) {
        const std::string said = job->context.takeError();
        if (!said.empty()) {
            error += " (the plugin says: " + said + ")";
        }
    }
    job->ok = ok;
    job->error = error;
    job->kind = ok ? PluginErrorKind::None : kind;
    job->done.store(true);
    threadFinished();
}

void loadMainIsolated(std::shared_ptr<LoadJob> job) {
    std::string error;
    PluginErrorKind kind = PluginErrorKind::Load;
    bool ok = false;
    try {
        worker::SpawnOptions options;
        options.executable = job->workerExecutable;
        options.sharedBytes = 4096;
        options.memoryMiB = job->workerMemoryMiB;
        std::unique_ptr<worker::Process> process = worker::Process::start(options, error);
        if (process) {
            worker::HelloRequest hello;
            hello.apiMajor = job->manifest.apiMajor;
            hello.apiMinor = job->manifest.apiMinor;
            hello.mode = worker::Mode::Describe;
            hello.maxInstances = static_cast<uint32_t>(job->context.maxInstances);
            hello.pluginId = job->id;
            hello.library = worker::pathToText(job->path);
            worker::Message message;
            std::string detail;
            if (!process->send(worker::MessageType::Hello, 1, worker::encode(hello))) {
                error = "the plugin process could not be reached: it " + process->exitText();
                kind = PluginErrorKind::Crash;
            } else {
                switch (process->wait(worker::MessageType::HelloReply, 1, kPluginIsolatedLoadBudget, message, detail)) {
                case worker::WaitResult::Reply: {
                    worker::HelloReply reply;
                    if (!worker::decode(message.payload, reply)) {
                        error = "the plugin process answered with data that cannot be read";
                        kind = PluginErrorKind::Crash;
                    } else if (!reply.ok) {
                        error = cleanText(reply.error);
                        kind = static_cast<PluginErrorKind>(reply.kind);
                    } else {
                        uint32_t sequence = 1;
                        Failure failure;
                        bool fetched = true;
                        for (uint32_t i = 0; i < reply.sourceCount && fetched; ++i) {
                            worker::DescribeSourceReply described;
                            fetched = fetchSource(*process, sequence, i, described, failure);
                            if (fetched) {
                                reply.description.sources.push_back(std::move(described.source));
                            }
                        }
                        if (!fetched) {
                            error = failure.text;
                            kind = failure.kind;
                        } else {
                            ok = checkDescription(reply.description, job->manifest, job->sources, error, kind);
                            for (PluginSourceDesc& source : job->sources) {
                                if (source.kind == kPluginSourceKindEffect && reply.description.apiMinor >= 4) {
                                    source.gpuPasses.clear();
                                    source.gpuNote = "the plugin runs in a process of its own, graphics card passes are only used for plugins in the program; the effect runs on the processor";
                                }
                            }
                        }
                    }
                    break;
                }
                case worker::WaitResult::Timeout:
                    error = "loading did not finish within " + std::to_string(static_cast<int>(kPluginIsolatedLoadBudget * 1000.0)) + " ms, the plugin process was stopped";
                    kind = PluginErrorKind::Timeout;
                    break;
                case worker::WaitResult::Exited:
                    error = "the plugin process stopped while loading: it " + process->exitText();
                    kind = PluginErrorKind::Crash;
                    break;
                case worker::WaitResult::Incompatible:
                    error = "the plugin process speaks another protocol (" + detail + ")";
                    kind = PluginErrorKind::Incompatible;
                    break;
                case worker::WaitResult::Protocol:
                    error = "the plugin process sent data that does not follow the protocol (" + detail + ")";
                    kind = PluginErrorKind::Crash;
                    break;
                }
            }
            for (const worker::LogMessage& log : process->takeLogs()) {
                if (job->context.logBudget.fetch_sub(1) > 0) {
                    std::string text = log.text;
                    for (char& c : text) {
                        if (static_cast<unsigned char>(c) < 0x20) {
                            c = ' ';
                        }
                    }
                    logLine("plugin " + job->id + " " + logLabel(log.level) + ": " + text);
                }
            }
        }
    } catch (...) {
        ok = false;
        error = "loading in the plugin process failed unexpectedly";
        kind = PluginErrorKind::Load;
    }
    job->ok = ok;
    job->error = error;
    job->kind = ok ? PluginErrorKind::None : kind;
    job->done.store(true);
    threadFinished();
}

template <typename T>
bool launchThread(void (*entry)(std::shared_ptr<T>), const std::shared_ptr<T>& argument) {
    threadStarted();
    try {
        std::thread(entry, argument).detach();
        return true;
    } catch (...) {
        threadFinished();
        return false;
    }
}

struct Tracked {
    std::shared_ptr<Runner> runner;
    bool handled = false;
};

}

struct PluginHost::Impl {
    struct ModSlot {
        std::string key;
        std::shared_ptr<Runner> runner;
        std::string refused;
    };

    fs::path dataDir;
    bool allowLoading = true;
    PluginLimits limits;
    PluginConfig config;
    std::vector<PluginSafeEntry> safeList;
    std::vector<PluginInfo> plugins;
    std::map<std::string, NvjPlugin> apis;
    std::map<std::string, fs::path> apiPaths;
    std::map<std::string, bool> loadedIsolated;
    std::map<std::string, std::vector<PluginSourceDesc>> sourceCache;
    std::set<std::string> pending;
    std::set<std::string> refusalLogged;
    std::map<std::string, std::shared_ptr<LoadJob>> jobs;
    std::map<std::string, double> jobStart;
    std::shared_ptr<SnapshotBox> snapshot = std::make_shared<SnapshotBox>();
    std::map<std::string, std::shared_ptr<ParamBlock>> params;
    std::map<std::string, std::shared_ptr<TypedParams>> typedBlocks;
    std::vector<Tracked> runners;
    std::array<ModSlot, kPluginModulationSlots> modSlots;
    int abandoned = 0;
    double logRefresh = 0.0;

    PluginInfo* record(const std::string& id) {
        for (PluginInfo& info : plugins) {
            if (info.entry.manifest.id == id) {
                return &info;
            }
        }
        return nullptr;
    }

    std::shared_ptr<ParamBlock> paramBlock(const std::string& key) {
        std::shared_ptr<ParamBlock>& block = params[key];
        if (!block) {
            block = std::make_shared<ParamBlock>();
            const std::array<float, kPluginParameters> values = config.parametersFor(key);
            for (size_t i = 0; i < values.size(); ++i) {
                block->values[i].store(values[i]);
            }
        }
        return block;
    }

    const PluginSourceDesc* sourceDesc(const std::string& key) const {
        std::string pluginId;
        std::string sourceId;
        if (!splitPluginSourceKey(key, pluginId, sourceId)) {
            return nullptr;
        }
        for (const PluginInfo& info : plugins) {
            if (info.entry.manifest.id != pluginId) {
                continue;
            }
            for (const PluginSourceDesc& source : info.sources) {
                if (source.id == sourceId) {
                    return &source;
                }
            }
        }
        return nullptr;
    }

    std::shared_ptr<TypedParams> typedBlock(const std::string& key) {
        const PluginSourceDesc* desc = sourceDesc(key);
        if (desc == nullptr || !desc->typed) {
            return nullptr;
        }
        std::shared_ptr<TypedParams>& block = typedBlocks[key];
        if (!block) {
            block = std::make_shared<TypedParams>();
            block->init(desc->params, config, key);
        }
        return block;
    }

    void dropTypedBlocksOf(const std::string& id) {
        const std::string prefix = id + "/";
        for (auto it = typedBlocks.begin(); it != typedBlocks.end();) {
            if (it->first.compare(0, prefix.size(), prefix) == 0) {
                it = typedBlocks.erase(it);
            } else {
                ++it;
            }
        }
    }

    bool wantsIsolation(const std::string& id) const {
        return config.isIsolated(id);
    }

    bool isolationPossible() const {
        return worker::workerSupported() && !limits.workerExecutable.empty();
    }

    void startLoad(PluginInfo& info) {
        std::shared_ptr<LoadJob> job = std::make_shared<LoadJob>();
        job->id = info.entry.manifest.id;
        job->isolated = wantsIsolation(job->id);
        job->workerExecutable = limits.workerExecutable;
        job->workerMemoryMiB = limits.workerMemoryMiB;
        job->path = info.entry.libraryPath;
        job->manifest = info.entry.manifest;
        job->context.pluginId = job->id;
        job->context.maxInstances = limits.instancesPerPlugin;
        job->context.snapshot = snapshot;
        job->table = makeHostTable(&job->context);
        jobs[job->id] = job;
        jobStart[job->id] = steadySeconds();
        info.state = PluginState::Loading;
        info.message.clear();
        const bool launched = job->isolated ? launchThread(loadMainIsolated, job) : launchThread(loadMain, job);
        if (!launched) {
            jobs.erase(job->id);
            jobStart.erase(job->id);
            refuse(info, PluginErrorKind::Limit, "could not start a thread for loading");
        }
    }

    int liveRunnersOf(const std::string& id) const {
        int count = 0;
        for (const Tracked& tracked : runners) {
            if (tracked.runner->pluginId == id && !tracked.runner->finished.load()) {
                ++count;
            }
        }
        return count;
    }

    int liveRunnersTotal() const {
        int count = 0;
        for (const Tracked& tracked : runners) {
            if (!tracked.runner->finished.load()) {
                ++count;
            }
        }
        return count;
    }

    void refuse(PluginInfo& info, PluginErrorKind kind, const std::string& reason) {
        info.state = PluginState::Failed;
        info.errorKind = kind;
        info.message = reason;
        logLine("plugin " + info.entry.manifest.id + " " + reason);
    }

    void activate(PluginInfo& info) {
        const std::string id = info.entry.manifest.id;
        info.message.clear();
        info.errorKind = PluginErrorKind::None;
        if (jobs.count(id) != 0) {
            info.state = PluginState::Loading;
            return;
        }
        if (abandoned >= limits.abandoned) {
            refuse(info, PluginErrorKind::Limit, "was not loaded: " + std::to_string(abandoned) + " plugin calls are stuck in this session (the limit is " + std::to_string(limits.abandoned) + "). Restart NyrexVJ.");
            return;
        }
        if (wantsIsolation(id) && !isolationPossible()) {
            refuse(info, PluginErrorKind::Limit, "was not loaded: it is set to run in its own process, but plugin processes are not available here. Switch the setting off to load it in the program itself.");
            return;
        }
        const auto api = apis.find(id);
        const auto path = apiPaths.find(id);
        const auto mode = loadedIsolated.find(id);
        if (api != apis.end() && path != apiPaths.end() && path->second == info.entry.libraryPath && mode != loadedIsolated.end() && mode->second == wantsIsolation(id)) {
            info.sources = sourceCache[id];
            if (liveRunnersOf(id) > 0) {
                info.state = PluginState::Loading;
                pending.insert(id);
            } else {
                info.state = PluginState::Loaded;
            }
            return;
        }
        startLoad(info);
    }

    void settlePending() {
        const std::vector<std::string> ids(pending.begin(), pending.end());
        for (const std::string& id : ids) {
            PluginInfo* info = record(id);
            if (info == nullptr || info->state != PluginState::Loading || !config.isEnabled(id)) {
                if (info != nullptr && info->state == PluginState::Loading) {
                    info->state = PluginState::NotEnabled;
                }
                pending.erase(id);
            } else if (liveRunnersOf(id) == 0) {
                info->state = PluginState::Loaded;
                pending.erase(id);
            }
        }
    }

    static void dropSlot(ModSlot& slot) {
        if (slot.runner) {
            slot.runner->requestStop();
            slot.runner.reset();
        }
    }

    void stopRunnersOf(const std::string& id) {
        for (Tracked& tracked : runners) {
            if (tracked.runner->pluginId == id) {
                tracked.runner->requestStop();
            }
        }
        for (ModSlot& slot : modSlots) {
            if (slot.runner && slot.runner->pluginId == id) {
                dropSlot(slot);
            }
        }
    }

    void failPlugin(const std::string& id, PluginErrorKind kind, const std::string& reason) {
        PluginInfo* info = record(id);
        if (info != nullptr && info->state != PluginState::Failed) {
            info->state = PluginState::Failed;
            info->errorKind = kind;
            info->message = reason;
        }
        pending.erase(id);
        stopRunnersOf(id);
    }

    void harvestLoads(double now) {
        std::vector<std::string> finished;
        std::vector<std::string> mismatched;
        for (auto& item : jobs) {
            const std::string& id = item.first;
            LoadJob& job = *item.second;
            PluginInfo* info = record(id);
            if (info == nullptr) {
                finished.push_back(id);
                continue;
            }
            if (job.done.load() && job.isolated != wantsIsolation(id)) {
                mismatched.push_back(id);
                finished.push_back(id);
            } else if (job.done.load()) {
                if (job.ok) {
                    apis[id] = job.api;
                    apiPaths[id] = job.path;
                    loadedIsolated[id] = job.isolated;
                    sourceCache[id] = job.sources;
                    dropTypedBlocksOf(id);
                    if (info->state == PluginState::Loading) {
                        info->sources = job.sources;
                        info->state = PluginState::Loaded;
                        info->message.clear();
                        info->errorKind = PluginErrorKind::None;
                        logLine("plugin " + id + " loaded with " + std::to_string(job.sources.size()) + " sources");
                    } else {
                        logLine("plugin " + id + " finished loading after it was switched off, it stays off");
                    }
                } else {
                    info->state = PluginState::Failed;
                    info->message = job.error;
                    info->errorKind = job.kind;
                    logLine("plugin " + id + " could not be loaded [" + pluginErrorKindName(job.kind) + "]: " + job.error);
                }
                finished.push_back(id);
            } else if (now - jobStart[id] > (job.isolated ? kPluginIsolatedLoadBudget + 2.0 : kPluginLoadBudget)) {
                info->state = PluginState::Failed;
                info->errorKind = PluginErrorKind::Timeout;
                info->message = "loading did not finish within " + std::to_string(static_cast<int>(kPluginLoadBudget * 1000.0)) + " ms";
                logLine("plugin " + id + " " + info->message);
                ++abandoned;
                finished.push_back(id);
            }
        }
        for (const std::string& id : finished) {
            jobs.erase(id);
            jobStart.erase(id);
            pending.erase(id);
        }
        for (const std::string& id : mismatched) {
            PluginInfo* info = record(id);
            if (info != nullptr && info->state == PluginState::Loading) {
                info->state = PluginState::NotEnabled;
                if (config.isEnabled(id)) {
                    activate(*info);
                }
            }
        }
    }

    void noteRefusal(const std::string& pluginId, const std::string& text) {
        if (refusalLogged.insert(pluginId + text).second) {
            logLine("plugin " + pluginId + " " + text);
        }
    }

    std::shared_ptr<Runner> startRunner(const std::string& key, int kind, std::string& error) {
        std::string pluginId;
        std::string sourceId;
        if (!splitPluginSourceKey(key, pluginId, sourceId)) {
            error = "no source is assigned";
            return nullptr;
        }
        PluginInfo* info = record(pluginId);
        if (info == nullptr || info->state != PluginState::Loaded || apis.find(pluginId) == apis.end()) {
            error = info != nullptr && info->state == PluginState::Failed ? info->message : "the plugin is not loaded";
            return nullptr;
        }
        uint32_t index = 0;
        const PluginSourceDesc* desc = nullptr;
        for (size_t i = 0; i < info->sources.size(); ++i) {
            if (info->sources[i].id == sourceId) {
                desc = &info->sources[i];
                index = static_cast<uint32_t>(i);
                break;
            }
        }
        if (desc == nullptr) {
            error = "the plugin has no source called " + sourceId;
            return nullptr;
        }
        if (desc->kind != kind) {
            const auto kindLabel = [](int value) {
                return value == kPluginSourceKindSync ? "a sync source" : (value == kPluginSourceKindEffect ? "a video effect" : (value == kPluginSourceKindFrame ? "an image source" : "a modulation source"));
            };
            error = "the source " + sourceId + " is " + kindLabel(desc->kind) + ", but " + kindLabel(kind) + " is needed here";
            return nullptr;
        }
        if (abandoned >= limits.abandoned) {
            error = "limit: " + std::to_string(abandoned) + " plugin calls are stuck, no new instance is started";
            noteRefusal(pluginId, error);
            return nullptr;
        }
        if (liveRunnersOf(pluginId) >= limits.instancesPerPlugin) {
            error = "limit: this plugin already has " + std::to_string(limits.instancesPerPlugin) + " running instances";
            noteRefusal(pluginId, error);
            return nullptr;
        }
        if (liveRunnersTotal() >= limits.instancesTotal) {
            error = "limit: " + std::to_string(limits.instancesTotal) + " plugin instances are running in total";
            noteRefusal(pluginId, error);
            return nullptr;
        }
        std::shared_ptr<Runner> runner = std::make_shared<Runner>();
        const auto loadedMode = loadedIsolated.find(pluginId);
        runner->isolated = loadedMode != loadedIsolated.end() && loadedMode->second;
        runner->api = apis[pluginId];
        runner->sourceId = sourceId;
        runner->libraryPath = info->entry.libraryPath;
        runner->apiMajor = info->entry.manifest.apiMajor;
        runner->apiMinor = info->entry.manifest.apiMinor;
        runner->workerExecutable = limits.workerExecutable;
        runner->workerMemoryMiB = limits.workerMemoryMiB;
        runner->restartLimit = limits.workerRestarts;
        runner->restartWindow = limits.workerRestartWindow;
        runner->restartBackoff = limits.workerBackoff;
        runner->slack = limits.workerSlack;
        runner->pluginId = pluginId;
        runner->key = key;
        runner->sourceName = info->entry.manifest.name + ": " + desc->name;
        runner->sourceIndex = index;
        runner->kind = kind;
        runner->context.pluginId = pluginId;
        runner->context.snapshot = snapshot;
        runner->context.params = paramBlock(key);
        runner->typed = desc->typed ? typedBlock(key) : nullptr;
        if (kind == kPluginSourceKindSync) {
            runner->sync = std::make_shared<SyncChannel>();
        }
        if (kind == kPluginSourceKindEffect) {
            runner->slotMap = effectSlotParams(desc->params);
            for (std::atomic<float>& value : runner->slotValues) {
                value.store(0.5f);
            }
        }
        runner->table = makeHostTable(&runner->context);
        runner->maxDuty = std::clamp(limits.maxDuty, 0.05, 1.0);
        runner->context.maxInstances = limits.instancesPerPlugin;
        runner->lastUse.store(steadySeconds());
        runner->markerSlot = runner->isolated ? -1 : crashMarkerAcquire(pluginId);
        if (!runner->isolated && runner->markerSlot < 0) {
            error = "too many plugin instances";
            return nullptr;
        }
        Tracked tracked;
        tracked.runner = runner;
        runners.push_back(tracked);
        const bool started = runner->isolated ? launchThread(runnerMainIsolated, runner) : (kind == kPluginSourceKindEffect ? launchThread(runnerMainEffect, runner) : launchThread(runnerMain, runner));
        if (!started) {
            runners.pop_back();
            crashMarkerRelease(runner->markerSlot);
            error = "limit: the system could not start another thread";
            noteRefusal(pluginId, error);
            return nullptr;
        }
        return runner;
    }

    void watchdog(double now) {
        for (Tracked& tracked : runners) {
            Runner& r = *tracked.runner;
            if (r.finished.load()) {
                continue;
            }
            if (!r.isolated && r.inCall.load() && !r.failed.load()) {
                const double elapsed = now - r.callStart.load();
                const double budget = r.budget.load();
                if (elapsed > budget) {
                    failRunner(r, PluginErrorKind::Timeout, "a call took longer than the time budget of " + std::to_string(static_cast<int>(budget * 1000.0)) + " ms");
                }
            }
            if (r.failed.load() && !tracked.handled) {
                tracked.handled = true;
                if (r.inCall.load()) {
                    ++abandoned;
                }
                failPlugin(r.pluginId, static_cast<PluginErrorKind>(r.errorKind.load()), r.errorText());
            }
            if (r.kind == kPluginSourceKindModulation && !r.stop.load() && now - r.lastUse.load() > kPluginIdleSeconds) {
                r.requestStop();
            }
        }
        runners.erase(std::remove_if(runners.begin(), runners.end(), [](const Tracked& tracked) { return tracked.runner->finished.load() && tracked.handled == tracked.runner->failed.load(); }), runners.end());
        for (Tracked& tracked : runners) {
            if (tracked.runner->finished.load() && !tracked.handled && tracked.runner->failed.load()) {
                tracked.handled = true;
                failPlugin(tracked.runner->pluginId, static_cast<PluginErrorKind>(tracked.runner->errorKind.load()), tracked.runner->errorText());
            }
        }
        if (now - logRefresh >= 1.0) {
            logRefresh = now;
            for (Tracked& tracked : runners) {
                tracked.runner->context.logBudget.store(kPluginLogsPerSecond);
            }
        }
        for (ModSlot& slot : modSlots) {
            if (slot.runner && (slot.runner->stop.load() || slot.runner->finished.load())) {
                slot.runner.reset();
            }
        }
    }
};

PluginHost::PluginHost(fs::path dataDir, bool allowLoading, PluginLimits limits) : impl_(std::make_unique<Impl>()) {
    impl_->dataDir = std::move(dataDir);
    impl_->allowLoading = allowLoading;
    impl_->limits = limits;
    if (impl_->limits.workerExecutable.empty()) {
        impl_->limits.workerExecutable = worker::currentExecutablePath();
    }
    impl_->config = readPluginConfig(impl_->dataDir);
    rescan();
}

PluginHost::~PluginHost() {
    stopAll();
}

void PluginHost::rescan() {
    Impl& s = *impl_;
    s.safeList = readPluginSafeList(s.dataDir);
    std::vector<PluginInfo> previous = std::move(s.plugins);
    s.plugins.clear();
    const std::vector<PluginEntry> entries = scanPlugins(pluginsFolder(s.dataDir));
    for (const PluginEntry& entry : entries) {
        PluginInfo info;
        info.entry = entry;
        if (!entry.usable()) {
            info.state = PluginState::Incompatible;
            info.errorKind = PluginErrorKind::Incompatible;
            info.message = pluginProblemName(entry.problem);
            if (!entry.detail.empty()) {
                info.message += " (" + entry.detail + ")";
            }
            s.plugins.push_back(std::move(info));
            continue;
        }
        const std::string& id = entry.manifest.id;
        const auto before = std::find_if(previous.begin(), previous.end(), [&](const PluginInfo& other) { return other.entry.manifest.id == id; });
        if (before != previous.end() && (before->state == PluginState::Loaded || before->state == PluginState::Failed || before->state == PluginState::Loading)) {
            info.state = before->state;
            info.errorKind = before->errorKind;
            info.message = before->message;
            info.sources = before->sources;
            s.plugins.push_back(std::move(info));
            continue;
        }
        const auto safe = std::find_if(s.safeList.begin(), s.safeList.end(), [&](const PluginSafeEntry& item) { return item.id == id; });
        if (safe != s.safeList.end()) {
            info.state = PluginState::SafeMode;
            info.safeReason = safe->reason;
            s.plugins.push_back(std::move(info));
            continue;
        }
        s.plugins.push_back(std::move(info));
        if (s.allowLoading && s.config.isEnabled(id)) {
            s.activate(s.plugins.back());
        }
    }
}

void PluginHost::markCrashed(const std::vector<std::string>& ids, long long time) {
    addToPluginSafeList(impl_->dataDir, ids, "crashed in the last session", time);
    for (const std::string& id : ids) {
        PluginInfo* info = impl_->record(id);
        if (info != nullptr && info->state != PluginState::Incompatible) {
            impl_->stopRunnersOf(id);
            info->state = PluginState::SafeMode;
            info->safeReason = "crashed in the last session";
        }
    }
    impl_->safeList = readPluginSafeList(impl_->dataDir);
}

void PluginHost::setEnabled(const std::string& id, bool on) {
    Impl& s = *impl_;
    PluginInfo* info = s.record(id);
    if (info == nullptr) {
        return;
    }
    if (on && (info->state == PluginState::SafeMode || info->state == PluginState::Incompatible)) {
        return;
    }
    s.config.setEnabled(id, on);
    saveConfig();
    if (!on) {
        s.pending.erase(id);
        s.stopRunnersOf(id);
        if (info->state == PluginState::Loaded || info->state == PluginState::Loading) {
            info->state = PluginState::NotEnabled;
            info->message.clear();
            info->errorKind = PluginErrorKind::None;
        }
        return;
    }
    if (!s.allowLoading) {
        return;
    }
    if (info->state == PluginState::NotEnabled) {
        s.activate(*info);
    }
}

void PluginHost::clearSafeMode(const std::string& id) {
    Impl& s = *impl_;
    removeFromPluginSafeList(s.dataDir, id);
    s.safeList = readPluginSafeList(s.dataDir);
    PluginInfo* info = s.record(id);
    if (info != nullptr && info->state == PluginState::SafeMode) {
        info->state = PluginState::NotEnabled;
        info->safeReason.clear();
        s.config.setEnabled(id, false);
        saveConfig();
    }
}

void PluginHost::setIsolated(const std::string& id, bool on) {
    Impl& s = *impl_;
    PluginInfo* info = s.record(id);
    if (info == nullptr || s.config.isIsolated(id) == on) {
        return;
    }
    s.config.setIsolated(id, on);
    saveConfig();
    s.pending.erase(id);
    s.stopRunnersOf(id);
    const bool reset = info->state == PluginState::Loaded || info->state == PluginState::Loading || (on && info->state == PluginState::Failed);
    if (reset) {
        info->state = PluginState::NotEnabled;
        info->message.clear();
        info->errorKind = PluginErrorKind::None;
        if (s.allowLoading && s.config.isEnabled(id)) {
            s.activate(*info);
        }
    }
}

bool PluginHost::isolated(const std::string& id) const {
    return impl_->config.isIsolated(id);
}

bool PluginHost::isolationAvailable() const {
    return impl_->isolationPossible();
}

const std::vector<PluginInfo>& PluginHost::plugins() const {
    return impl_->plugins;
}

const PluginInfo* PluginHost::find(const std::string& id) const {
    for (const PluginInfo& info : impl_->plugins) {
        if (info.entry.manifest.id == id) {
            return &info;
        }
    }
    return nullptr;
}

const PluginSourceDesc* PluginHost::findSource(const std::string& key) const {
    std::string pluginId;
    std::string sourceId;
    if (!splitPluginSourceKey(key, pluginId, sourceId)) {
        return nullptr;
    }
    const PluginInfo* info = find(pluginId);
    if (info == nullptr) {
        return nullptr;
    }
    for (const PluginSourceDesc& source : info->sources) {
        if (source.id == sourceId) {
            return &source;
        }
    }
    return nullptr;
}

bool PluginHost::allowLoading() const {
    return impl_->allowLoading;
}

const PluginLimits& PluginHost::limits() const {
    return impl_->limits;
}

bool PluginHost::loading() const {
    return !impl_->jobs.empty();
}

PluginConfig& PluginHost::config() {
    return impl_->config;
}

const PluginConfig& PluginHost::config() const {
    return impl_->config;
}

bool PluginHost::saveConfig() {
    return writePluginConfig(impl_->dataDir, impl_->config);
}

void PluginHost::assignModulation(int slot, const std::string& key) {
    if (slot < 0 || slot >= kPluginModulationSlots) {
        return;
    }
    impl_->config.modulation[static_cast<size_t>(slot)] = key;
    Impl::dropSlot(impl_->modSlots[static_cast<size_t>(slot)]);
    impl_->modSlots[static_cast<size_t>(slot)].key.clear();
    saveConfig();
}

void PluginHost::assignFrame(int slot, const std::string& key) {
    if (slot < 0 || slot >= kPluginFrameSlots) {
        return;
    }
    impl_->config.frames[static_cast<size_t>(slot)] = key;
    saveConfig();
}

void PluginHost::setParameter(const std::string& key, int index, float value) {
    if (index < 0 || index >= kPluginParameters || !std::isfinite(value)) {
        return;
    }
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    std::array<float, kPluginParameters> values = impl_->config.parametersFor(key);
    values[static_cast<size_t>(index)] = clamped;
    impl_->config.parameters[key] = values;
    impl_->paramBlock(key)->values[static_cast<size_t>(index)].store(clamped);
}

bool PluginHost::setTypedParameter(const std::string& key, const std::string& paramId, const PluginValue& value) {
    const PluginSourceDesc* desc = impl_->sourceDesc(key);
    if (desc == nullptr || !desc->typed) {
        return false;
    }
    for (const PluginParamDesc& param : desc->params) {
        if (param.id != paramId) {
            continue;
        }
        const PluginValue normal = normalizeParamValue(param, value);
        impl_->config.setValue(key, paramId, normal);
        std::shared_ptr<TypedParams> block = impl_->typedBlock(key);
        if (block) {
            block->set(paramId, normal);
        }
        return true;
    }
    return false;
}

bool PluginHost::typedParameter(const std::string& key, const std::string& paramId, PluginValue& out) const {
    const PluginSourceDesc* desc = impl_->sourceDesc(key);
    if (desc == nullptr) {
        return false;
    }
    for (const PluginParamDesc& param : desc->params) {
        if (param.id != paramId) {
            continue;
        }
        if (desc->typed) {
            const auto found = impl_->typedBlocks.find(key);
            if (found != impl_->typedBlocks.end() && found->second->get(paramId, out)) {
                return true;
            }
            out = impl_->config.valueFor(key, param);
            return true;
        }
        return false;
    }
    return false;
}

bool PluginHost::setSyncChoice(const PluginSyncConfig& choice) {
    PluginSyncConfig next = choice;
    next.quantum = std::clamp(next.quantum, kPluginSyncQuantumMin, kPluginSyncQuantumMax);
    if (!next.source.empty()) {
        std::string pluginId;
        std::string sourceId;
        if (!splitPluginSourceKey(next.source, pluginId, sourceId)) {
            return false;
        }
    }
    if (next == impl_->config.sync) {
        return false;
    }
    impl_->config.sync = next;
    return true;
}

std::shared_ptr<SyncProvider> PluginHost::openSyncProvider(const std::string& key, std::string& error) {
    std::shared_ptr<Runner> runner = impl_->startRunner(key, kPluginSourceKindSync, error);
    if (!runner) {
        return nullptr;
    }
    return std::make_shared<PluginSyncProvider>(runner);
}

void PluginHost::publish(const PluginHostSnapshot& snapshot) {
    std::lock_guard<std::mutex> lock(impl_->snapshot->mutex);
    impl_->snapshot->data = snapshot;
}

void PluginHost::update() {
    const double now = steadySeconds();
    impl_->harvestLoads(now);
    impl_->watchdog(now);
    impl_->settlePending();
}

float PluginHost::modulation(int slot) {
    if (slot < 0 || slot >= kPluginModulationSlots) {
        return 0.0f;
    }
    Impl& s = *impl_;
    Impl::ModSlot& entry = s.modSlots[static_cast<size_t>(slot)];
    const std::string& key = s.config.modulation[static_cast<size_t>(slot)];
    if (key.empty()) {
        return 0.0f;
    }
    if (entry.key != key) {
        Impl::dropSlot(entry);
        entry.key = key;
    }
    if (!entry.runner) {
        std::string pluginId;
        std::string sourceId;
        const PluginSourceDesc* desc = findSource(key);
        PluginInfo* info = splitPluginSourceKey(key, pluginId, sourceId) ? s.record(pluginId) : nullptr;
        if (desc == nullptr || info == nullptr || info->state != PluginState::Loaded || desc->kind != kPluginSourceKindModulation) {
            return 0.0f;
        }
        std::string error;
        entry.runner = s.startRunner(key, kPluginSourceKindModulation, error);
        entry.refused = entry.runner ? std::string() : error;
        if (!entry.runner) {
            return 0.0f;
        }
    }
    entry.runner->lastUse.store(steadySeconds());
    if (entry.runner->failed.load()) {
        return 0.0f;
    }
    return entry.runner->value.load();
}

namespace {

PluginRunStats statsOf(const Runner& runner, Runner& mutableRunner) {
    PluginRunStats stats;
    stats.running = !runner.stop.load() && !runner.finished.load() && !runner.failed.load();
    stats.isolated = runner.isolated;
    stats.restarts = runner.restarts.load();
    stats.lastRoundTripMs = runner.lastRoundTripMs.load();
    stats.maxRoundTripMs = runner.maxRoundTripMs.load();
    stats.failed = runner.failed.load();
    stats.errorKind = static_cast<PluginErrorKind>(runner.errorKind.load());
    stats.error = mutableRunner.errorText();
    stats.calls = runner.calls.load();
    stats.frames = runner.frames.load();
    stats.lastCallMs = runner.lastCallMs.load();
    stats.maxCallMs = runner.maxCallMs.load();
    stats.fps = runner.fps.load();
    stats.value = runner.value.load();
    stats.lastLatencyMs = runner.lastLatencyMs.load();
    stats.maxLatencyMs = runner.maxLatencyMs.load();
    stats.duty = runner.duty.load();
    const double slowedAt = runner.throttledAt.load();
    stats.throttled = slowedAt > 0.0 && steadySeconds() - slowedAt < 2.0;
    return stats;
}

}

PluginRunStats PluginHost::modulationStats(int slot) const {
    PluginRunStats stats;
    if (slot < 0 || slot >= kPluginModulationSlots) {
        return stats;
    }
    const Impl::ModSlot& entry = impl_->modSlots[static_cast<size_t>(slot)];
    if (!entry.runner) {
        if (!entry.refused.empty()) {
            stats.error = entry.refused;
            stats.errorKind = PluginErrorKind::Limit;
        }
        return stats;
    }
    return statsOf(*entry.runner, *entry.runner);
}

PluginRunStats PluginHost::runnerStats(const std::string& key) const {
    PluginRunStats stats;
    for (auto it = impl_->runners.rbegin(); it != impl_->runners.rend(); ++it) {
        if (it->runner->key == key) {
            return statsOf(*it->runner, *it->runner);
        }
    }
    return stats;
}

int PluginHost::liveInstancesOf(const std::string& id) const {
    return impl_->liveRunnersOf(id);
}

std::unique_ptr<PluginEffect> PluginHost::openEffect(const std::string& key, std::string& error) {
    std::shared_ptr<Runner> runner = impl_->startRunner(key, kPluginSourceKindEffect, error);
    if (!runner) {
        return nullptr;
    }
    return std::make_unique<PluginEffectInstance>(runner);
}

std::unique_ptr<LiveSource> PluginHost::openFrameSource(const std::string& key, std::string& error) {
    std::shared_ptr<Runner> runner = impl_->startRunner(key, kPluginSourceKindFrame, error);
    if (!runner) {
        return nullptr;
    }
    return std::make_unique<PluginFrameSource>(runner);
}

int PluginHost::runningInstances() const {
    int count = 0;
    for (const Tracked& tracked : impl_->runners) {
        if (!tracked.runner->finished.load() && !tracked.runner->failed.load() && !tracked.runner->stop.load()) {
            ++count;
        }
    }
    return count;
}

int PluginHost::abandonedInstances() const {
    return impl_->abandoned;
}

int PluginHost::waitForThreads(double seconds) {
    std::unique_lock<std::mutex> lock(threadMutex());
    threadEnded().wait_for(lock, std::chrono::duration<double>(seconds), []() { return gThreads.load() == 0; });
    return gThreads.load();
}

void PluginHost::stopAll() {
    Impl& s = *impl_;
    for (Tracked& tracked : s.runners) {
        tracked.runner->requestStop();
    }
    for (Impl::ModSlot& slot : s.modSlots) {
        slot.runner.reset();
    }
}

const char* pluginErrorKindName(PluginErrorKind kind) {
    switch (kind) {
    case PluginErrorKind::None:
        return "none";
    case PluginErrorKind::Load:
        return "load error";
    case PluginErrorKind::Incompatible:
        return "not compatible";
    case PluginErrorKind::CallFailed:
        return "call failed";
    case PluginErrorKind::Exception:
        return "exception";
    case PluginErrorKind::Timeout:
        return "time budget";
    case PluginErrorKind::BadOutput:
        return "invalid result";
    case PluginErrorKind::Guard:
        return "memory guard";
    case PluginErrorKind::Limit:
        return "limit";
    case PluginErrorKind::Crash:
        return "crash";
    }
    return "none";
}

std::string pluginEffectiveCategory(const PluginInfo& info) {
    if (!info.entry.manifest.category.empty()) {
        return info.entry.manifest.category;
    }
    bool frame = false;
    bool modulation = false;
    bool effect = false;
    for (const PluginSourceDesc& source : info.sources) {
        frame = frame || source.kind == kPluginSourceKindFrame;
        modulation = modulation || source.kind == kPluginSourceKindModulation;
        effect = effect || source.kind == kPluginSourceKindEffect;
    }
    if (effect) {
        return "effect.video";
    }
    if (frame && modulation) {
        return "source.video, control.input";
    }
    return frame ? "source.video" : (modulation ? "control.input" : std::string());
}

std::vector<std::string> pluginUsedCapabilities(const PluginInfo& info) {
    bool modulation = false;
    bool frame = false;
    bool sync = false;
    bool effect = false;
    bool gpu = false;
    bool typed = false;
    bool large = info.sources.size() > static_cast<size_t>(NYREXVJ_PLUGIN_MAX_SOURCES);
    for (const PluginSourceDesc& source : info.sources) {
        modulation = modulation || source.kind == kPluginSourceKindModulation;
        frame = frame || source.kind == kPluginSourceKindFrame;
        sync = sync || source.kind == kPluginSourceKindSync;
        effect = effect || source.kind == kPluginSourceKindEffect;
        gpu = gpu || !source.gpuPasses.empty();
        typed = typed || source.typed;
        large = large || (source.typed && source.params.size() > static_cast<size_t>(NYREXVJ_PLUGIN_MAX_PARAMETERS));
    }
    std::vector<std::string> used;
    if (modulation) {
        used.push_back(NYREXVJ_CAP_SOURCE_MODULATION);
    }
    if (frame) {
        used.push_back(NYREXVJ_CAP_SOURCE_FRAME);
        used.push_back(NYREXVJ_CAP_FRAME_RGBA8);
    }
    if (sync) {
        used.push_back(NYREXVJ_CAP_SOURCE_SYNC);
    }
    if (typed) {
        used.push_back(NYREXVJ_CAP_PARAMETERS_TYPED);
    }
    if (large) {
        used.push_back(NYREXVJ_CAP_SOURCES_DYNAMIC);
    }
    if (effect) {
        used.push_back(NYREXVJ_CAP_EFFECT_VIDEO);
        used.push_back(NYREXVJ_CAP_FRAME_PROCESS);
    }
    if (gpu) {
        used.push_back(NYREXVJ_CAP_EFFECT_GPU_PASSES);
    }
    return used;
}

bool validateGpuPasses(const std::vector<PluginGpuPass>& passes, std::string& problem) {
    if (passes.empty() || passes.size() > NYREXVJ_PLUGIN_MAX_GPU_PASSES) {
        problem = "a graphics card effect needs 1 to " + std::to_string(NYREXVJ_PLUGIN_MAX_GPU_PASSES) + " passes";
        return false;
    }
    for (size_t p = 0; p < passes.size(); ++p) {
        const PluginGpuPass& pass = passes[p];
        const std::string name = "pass " + std::to_string(p + 1);
        if (pass.fragment.empty() || pass.fragment.size() > NYREXVJ_PLUGIN_MAX_GPU_SOURCE) {
            problem = name + " has no shader text or more than " + std::to_string(NYREXVJ_PLUGIN_MAX_GPU_SOURCE) + " bytes";
            return false;
        }
        for (unsigned char c : pass.fragment) {
            if (c != '\n' && c != '\r' && c != '\t' && (c < 0x20 || c > 0x7e)) {
                problem = name + " has a character outside of printable ASCII";
                return false;
            }
        }
        if (pass.fragment.find("pass(") == std::string::npos) {
            problem = name + " has no function vec4 pass(vec2 uv)";
            return false;
        }
        if (pass.fragment.find("#version") != std::string::npos || pass.fragment.find("#extension") != std::string::npos) {
            problem = name + " has a #version or #extension line, the program writes these";
            return false;
        }
        if (!(pass.scale >= 0.125f && pass.scale <= 1.0f)) {
            problem = name + " has a scale outside of 0.125 to 1";
            return false;
        }
    }
    return true;
}

const char* pluginSyncStatusName(uint32_t status) {
    switch (status) {
    case NVJ_SYNC_OFFLINE:
        return "offline";
    case NVJ_SYNC_CONNECTING:
        return "connecting";
    case NVJ_SYNC_ALONE:
        return "alone";
    case NVJ_SYNC_ACTIVE:
        return "active";
    }
    return "unknown";
}

int pluginThreadsAlive() {
    return gThreads.load();
}

PluginLeakCounts pluginLeakCounts() {
    PluginLeakCounts counts;
    counts.runnerThreads = gThreads.load();
    counts.workerProcesses = worker::processesAlive();
    counts.workerReaders = worker::readerThreadsAlive();
    return counts;
}

std::vector<std::string> recordPluginCrashes(const fs::path& dataDir, const std::string& report, long long time) {
    const std::vector<std::string> ids = pluginsInCrashReport(report);
    if (!ids.empty()) {
        addToPluginSafeList(dataDir, ids, "crashed in the last session", time);
        for (const std::string& id : ids) {
            logLine("plugin " + id + " was running when the last session crashed and is now in safe mode");
        }
    }
    return ids;
}

}
