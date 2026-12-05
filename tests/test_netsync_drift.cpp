#include "check.hpp"
#include "core/beat_clock.hpp"
#include "core/failover.hpp"
#include "core/netsync.hpp"
#include "core/netsync_link.hpp"
#include "core/timecode.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace nvj;
using namespace nvj::netsync;

namespace {

constexpr double kMasterBase = 1000.0;
constexpr double kWarmUp = 30.0;
constexpr size_t kState = 40;

std::uint64_t splitmix(std::uint64_t& state) {
    state += 0x9e3779b97f4a7c15ull;
    std::uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

Key testKey() {
    Key key{};
    for (size_t i = 0; i < key.size(); ++i) {
        key[i] = static_cast<std::uint8_t>(31 + i * 7 + 1);
    }
    return key;
}

struct Scenario {
    const char* name = "";
    double masterFps = 60.0;
    double followerFps = 60.0;
    double followerPpm = 0.0;
    double masterPpm = 0.0;
    double followerJitterMs = 1.0;
    double masterJitterMs = 0.5;
    double upMinMs = 0.3;
    double upMaxMs = 1.5;
    double downMinMs = 0.3;
    double downMaxMs = 1.5;
    double loss = 0.0;
    double hitchChance = 0.0;
    double seconds = 600.0;
    double bpm = 128.0;
    std::uint64_t seed = 7;
};

struct Result {
    int samples = 0;
    double meanAbsMs = 0.0;
    double p99Ms = 0.0;
    double worstMs = 0.0;
    double biasMs = 0.0;
    double worstFrames = 0.0;
    double correctionPpm = 0.0;
    double expectedPpm = 0.0;
    double pumpingMs = 0.0;
    int extraJumps = 0;
    double lockedFraction = 0.0;
    double timecodeMeanAbsMs = 0.0;
    double timecodeWorstMs = 0.0;
    double driftEstimatePpm = 0.0;
    std::vector<double> times;
    std::vector<double> errorsMs;
    std::vector<double> timecodeErrorsMs;
};

class Bench {
public:
    explicit Bench(const Scenario& scenario) : s(scenario), rng(scenario.seed), bpm(scenario.bpm) {
        frame.state.assign(kState, 0.0f);
        MasterConfig mc;
        mc.key = testKey();
        mc.name = "Main";
        mc.appVersion = "0.111.0";
        mc.schema = 77;
        mc.stateSize = kState;
        mc.random = [this]() { return splitmix(rng); };
        master = std::make_unique<Master>(mc);
        FollowerConfig fc;
        fc.key = testKey();
        fc.name = "Follower";
        fc.appVersion = "0.111.0";
        fc.schema = 77;
        fc.stateSize = kState;
        fc.random = [this]() { return splitmix(followerRng); };
        followerRng = scenario.seed * 31 + 5;
        follower = std::make_unique<Follower>(fc);
        LinkConfig upConfig;
        upConfig.minDelay = s.upMinMs / 1000.0;
        upConfig.maxDelay = s.upMaxMs / 1000.0;
        upConfig.loss = s.loss;
        upConfig.seed = 11 + scenario.seed;
        LinkConfig downConfig;
        downConfig.minDelay = s.downMinMs / 1000.0;
        downConfig.maxDelay = s.downMaxMs / 1000.0;
        downConfig.loss = s.loss;
        downConfig.seed = 211 + scenario.seed;
        up = LossyLink(upConfig);
        down = LossyLink(downConfig);
        peer = Peer{0x7f000001u, 40001};
        followerPpm = s.followerPpm;
        masterPpm = s.masterPpm;
        beatRef = 8.0;
        masterTimeRef = kMasterBase;
        timecodeRef = 3600.0;
        masterNext = 0.0031;
        followerNext = 0.0047;
        follower->start(localAt(0.0));
        previousLocal = localAt(0.0);
        beatClock.setMode(SyncMode::Auto);
    }

    double noise() {
        return (static_cast<double>(splitmix(noiseRng) >> 11) / 9007199254740992.0 - 0.5) * 2.0;
    }

    double uniform() {
        return static_cast<double>(splitmix(noiseRng) >> 11) / 9007199254740992.0;
    }

    double masterClockAt(double t) const { return kMasterBase + t * (1.0 + masterPpm * 1e-6); }
    double masterBeatAt(double t) const { return beatRef + (masterClockAt(t) - masterTimeRef) * bpm / 60.0; }
    double masterTimecodeAt(double t) const { return timecodeRef + (masterClockAt(t) - masterTimeRef); }
    double localAt(double t) const { return 5.0 + t + 1e-6 * (followerPpm * t + 0.5 * rampPpmPerSecond * t * t); }

    void setTempo(double newBpm) {
        beatRef = masterBeatAt(time);
        timecodeRef = masterTimecodeAt(time);
        masterTimeRef = masterClockAt(time);
        bpm = newBpm;
    }

    void jumpBeat(double beats) {
        beatRef += beats;
        ++frame.clock.jumps;
        ++injectedJumps;
    }

    void masterFrame() {
        for (const Bytes& packet : up.pop(time)) {
            master->receive(peer, packet.data(), packet.size(), masterClockAt(time));
        }
        frame.clock.beat = masterBeatAt(time);
        frame.clock.bpm = bpm;
        frame.clock.running = true;
        frame.clock.timecodeValid = true;
        frame.clock.timecode = masterTimecodeAt(time);
        frame.clock.timecodeRate = 1;
        master->update(masterClockAt(time), frame);
        for (const Datagram& datagram : master->takeOutgoing()) {
            down.push(datagram.data, time);
        }
    }

    void followerFrame() {
        const double local = localAt(time);
        for (const Bytes& packet : down.pop(time)) {
            follower->receive(packet.data(), packet.size(), local);
        }
        follower->update(local);
        for (const Bytes& packet : follower->takeOutgoing()) {
            up.push(packet, time);
        }
        const ClockView view = follower->clock(previousLocal);
        const bool live = view.valid && follower->phase() == FollowerPhase::Live;
        if (live) {
            SyncObservation observation;
            observation.source = SyncSource::Network;
            observation.hasPhase = true;
            observation.beat = view.beat;
            observation.modulus = 0;
            observation.hasTempo = true;
            observation.bpm = view.bpm;
            observation.age = 0.0;
            observation.jump = follower->takeJump();
            beatClock.report(observation);
            if (view.timecodeValid) {
                timecode.report(view.timecode, 0.0, static_cast<FrameRate>(std::clamp(view.timecodeRate, 0, 3)));
            }
        }
        const double dt = local - previousLocal;
        beatClock.advance(dt, true);
        timecode.advance(dt);
        previousLocal = local;
        lastView = view;
    }

    void run(double seconds, const std::function<void(Bench&)>& hook = nullptr) {
        const double end = time + seconds;
        const double masterPeriod = 1.0 / s.masterFps;
        const double followerPeriod = 1.0 / s.followerFps;
        while (true) {
            const bool masterFirst = masterNext <= followerNext;
            const double next = masterFirst ? masterNext : followerNext;
            if (next >= end) {
                break;
            }
            time = next;
            if (masterFirst) {
                masterFrame();
                masterNext += masterPeriod + noise() * s.masterJitterMs / 1000.0;
            } else {
                followerFrame();
                if (hook) {
                    hook(*this);
                }
                if (record && time >= recordFrom) {
                    sample();
                }
                const double hitch = (s.hitchChance > 0.0 && uniform() < s.hitchChance) ? 2.0 : 0.0;
                followerNext += followerPeriod * (1.0 + hitch) + noise() * s.followerJitterMs / 1000.0;
            }
        }
        time = end;
    }

    void sample() {
        const double error = (beatClock.beat() - masterBeatAt(time)) * 60000.0 / bpm;
        errors.push_back(error);
        times.push_back(time);
        beats.push_back(beatClock.beat());
        locals.push_back(previousLocal);
        if (beatClock.state() == LockState::Locked) {
            ++lockedFrames;
        }
        if (timecode.everSeen()) {
            const double tcError = (timecode.position() - masterTimecodeAt(time)) * 1000.0;
            timecodeErrors.push_back(tcError);
        }
    }

    Result finish(double correctionWindow = 300.0) const {
        Result r;
        r.samples = static_cast<int>(errors.size());
        if (errors.empty()) {
            return r;
        }
        std::vector<double> absolute;
        absolute.reserve(errors.size());
        double sum = 0.0;
        double signedSum = 0.0;
        for (const double e : errors) {
            absolute.push_back(std::fabs(e));
            sum += std::fabs(e);
            signedSum += e;
        }
        std::sort(absolute.begin(), absolute.end());
        r.meanAbsMs = sum / static_cast<double>(errors.size());
        r.biasMs = signedSum / static_cast<double>(errors.size());
        r.p99Ms = absolute[static_cast<size_t>(static_cast<double>(absolute.size() - 1) * 0.99)];
        r.worstMs = absolute.back();
        r.worstFrames = r.worstMs / (1000.0 / s.followerFps);
        r.lockedFraction = static_cast<double>(lockedFrames) / static_cast<double>(errors.size());
        r.driftEstimatePpm = lastView.driftPpm;
        if (!timecodeErrors.empty()) {
            double tcSum = 0.0;
            for (const double e : timecodeErrors) {
                tcSum += std::fabs(e);
                r.timecodeWorstMs = std::max(r.timecodeWorstMs, std::fabs(e));
            }
            r.timecodeMeanAbsMs = tcSum / static_cast<double>(timecodeErrors.size());
        }
        const double lastLocal = locals.back();
        size_t first = locals.size() - 1;
        while (first > 0 && lastLocal - locals[first - 1] <= correctionWindow) {
            --first;
        }
        const double span = lastLocal - locals[first];
        if (span > 10.0) {
            const double nominal = bpm / 60.0;
            r.correctionPpm = ((beats.back() - beats[first]) / span / nominal - 1.0) * 1e6;
            r.expectedPpm = (1.0 + masterPpm * 1e-6) / (1.0 + averageFollowerPpm(locals[first], lastLocal) * 1e-6) * 1e6 - 1e6;
        }
        const double lastTime = times.back();
        std::vector<double> blocks;
        size_t cursor = times.size();
        while (cursor > 0 && lastTime - times[cursor - 1] <= 120.0) {
            --cursor;
        }
        double blockStart = times[cursor];
        double blockSum = 0.0;
        int blockCount = 0;
        for (size_t i = cursor; i < times.size(); ++i) {
            if (times[i] - blockStart >= 2.0 && blockCount > 0) {
                blocks.push_back(blockSum / blockCount);
                blockStart = times[i];
                blockSum = 0.0;
                blockCount = 0;
            }
            blockSum += errors[i];
            ++blockCount;
        }
        if (blocks.size() >= 10) {
            double mean = 0.0;
            for (const double b : blocks) {
                mean += b;
            }
            mean /= static_cast<double>(blocks.size());
            double variance = 0.0;
            for (const double b : blocks) {
                variance += (b - mean) * (b - mean);
            }
            r.pumpingMs = std::sqrt(variance / static_cast<double>(blocks.size()));
        }
        r.times = times;
        r.errorsMs = errors;
        r.timecodeErrorsMs = timecodeErrors;
        return r;
    }

    double averageFollowerPpm(double fromLocal, double toLocal) const {
        const double t0 = fromLocal - 5.0;
        const double t1 = toLocal - 5.0;
        return followerPpm + rampPpmPerSecond * (t0 + t1) * 0.5;
    }

    void startRecording(double from) {
        record = true;
        recordFrom = from;
        errors.clear();
        times.clear();
        beats.clear();
        locals.clear();
        timecodeErrors.clear();
        lockedFrames = 0;
        jumpsAtStart = static_cast<int>(beatClock.jumps());
    }

    int extraJumps() const { return static_cast<int>(beatClock.jumps()) - jumpsAtStart; }

    Scenario s;
    std::uint64_t rng;
    std::uint64_t followerRng = 1;
    std::uint64_t noiseRng = 99;
    double time = 0.0;
    double bpm;
    double beatRef = 8.0;
    double masterTimeRef = kMasterBase;
    double timecodeRef = 3600.0;
    double followerPpm = 0.0;
    double masterPpm = 0.0;
    double rampPpmPerSecond = 0.0;
    double masterNext = 0.0;
    double followerNext = 0.0;
    double previousLocal = 0.0;
    int injectedJumps = 0;
    MasterFrame frame;
    std::unique_ptr<Master> master;
    std::unique_ptr<Follower> follower;
    LossyLink up;
    LossyLink down;
    Peer peer;
    BeatClock beatClock;
    TimecodeTracker timecode;
    ClockView lastView;
    bool record = false;
    double recordFrom = 0.0;
    std::vector<double> errors;
    std::vector<double> times;
    std::vector<double> beats;
    std::vector<double> locals;
    std::vector<double> timecodeErrors;
    int lockedFrames = 0;
    int jumpsAtStart = 0;
};

Result runScenario(const Scenario& scenario) {
    Bench bench(scenario);
    bench.run(kWarmUp);
    bench.startRecording(kWarmUp);
    bench.run(scenario.seconds - kWarmUp);
    Result r = bench.finish();
    r.extraJumps = bench.extraJumps();
    return r;
}

void print(const Scenario& s, const Result& r) {
    std::printf("drift bench | %-34s | master %6.2f fps follower %6.2f fps | follower %+6.0f ppm master %+5.0f ppm | error mean %.2f ms p99 %.2f ms worst %.2f ms (%.2f frames) bias %+.2f ms | correction %+.1f ppm (expected %+.1f) pumping %.2f ms | estimate %+.1f ppm | locked %.1f %% extra jumps %d | timecode mean %.2f ms worst %.2f ms\n", s.name, s.masterFps, s.followerFps, s.followerPpm, s.masterPpm, r.meanAbsMs, r.p99Ms, r.worstMs, r.worstFrames, r.biasMs, r.correctionPpm, r.expectedPpm, r.pumpingMs, r.driftEstimatePpm, r.lockedFraction * 100.0, r.extraJumps, r.timecodeMeanAbsMs, r.timecodeWorstMs);
}

struct Row {
    Scenario scenario;
    double maxMeanMs;
    double maxWorstMs;
    double maxBiasMs;
    double correctionTolerancePpm;
    double maxPumpingMs;
    double minLocked;
};

Scenario make(const char* name, double masterFps, double followerFps, double followerPpm, double masterPpm) {
    Scenario s;
    s.name = name;
    s.masterFps = masterFps;
    s.followerFps = followerFps;
    s.followerPpm = followerPpm;
    s.masterPpm = masterPpm;
    return s;
}

Row row(const Scenario& scenario, double mean, double worst, double bias, double correction, double pumping, double locked = 0.97) {
    return {scenario, mean, worst, bias, correction, pumping, locked};
}

void testTable() {
    std::vector<Row> rows;
    rows.push_back(row(make("no drift, 60 and 60", 60, 60, 0, 0), 2.0, 5.0, 1.0, 25.0, 2.0));
    rows.push_back(row(make("follower +50 ppm, 60 and 60", 60, 60, 50, 0), 2.5, 8.0, 2.0, 25.0, 2.5));
    rows.push_back(row(make("follower -50 ppm, 60 and 60", 60, 60, -50, 0), 2.5, 8.0, 2.0, 25.0, 2.5));
    rows.push_back(row(make("follower +100 ppm, 60 and 60", 60, 60, 100, 0), 4.0, 10.0, 3.5, 25.0, 3.0));
    rows.push_back(row(make("follower -100 ppm, 60 and 60", 60, 60, -100, 0), 4.0, 10.0, 3.5, 25.0, 3.0));
    rows.push_back(row(make("follower +200 ppm, 60 and 60", 60, 60, 200, 0), 6.0, 13.0, 6.0, 35.0, 3.5));
    rows.push_back(row(make("follower -200 ppm, 60 and 60", 60, 60, -200, 0), 6.0, 13.0, 6.0, 35.0, 3.5));
    rows.push_back(row(make("master +80, follower -60 ppm", 60, 60, -60, 80), 5.0, 10.0, 4.5, 25.0, 3.0));
    rows.push_back(row(make("follower +80 ppm, 30 fps", 60, 30, 80, 0), 9.0, 20.0, 9.0, 25.0, 3.5));
    rows.push_back(row(make("follower +80 ppm, 120 fps", 60, 120, 80, 0), 3.0, 6.0, 2.5, 25.0, 2.0));
    rows.push_back(row(make("follower +80 ppm, 144 fps", 60, 144, 80, 0), 3.0, 6.0, 2.5, 25.0, 2.5));
    rows.push_back(row(make("59.94 follower against 60 master", 60.0, 59.94, 60, 0), 3.0, 8.5, 2.2, 25.0, 2.2));
    rows.push_back(row(make("60 follower against 59.94 master", 59.94, 60.0, -60, 0), 4.0, 8.0, 3.5, 25.0, 2.2));
    Scenario wlan = make("wireless: 2 to 40 ms, 5 % loss, +80 ppm", 60, 60, 80, 0);
    wlan.upMinMs = wlan.downMinMs = 2.0;
    wlan.upMaxMs = wlan.downMaxMs = 40.0;
    wlan.loss = 0.05;
    rows.push_back(row(wlan, 6.0, 40.0, 5.0, 35.0, 4.0));
    Scenario bad = make("bad network: 5 to 120 ms, 10 % loss, -80 ppm", 60, 60, -80, 0);
    bad.upMinMs = bad.downMinMs = 5.0;
    bad.upMaxMs = bad.downMaxMs = 120.0;
    bad.loss = 0.1;
    rows.push_back(row(bad, 12.0, 70.0, 10.0, 60.0, 6.0));
    Scenario asymmetric = make("asymmetric path: 1 to 3 ms up, 10 to 14 ms down", 60, 60, 0, 0);
    asymmetric.upMinMs = 1.0;
    asymmetric.upMaxMs = 3.0;
    asymmetric.downMinMs = 10.0;
    asymmetric.downMaxMs = 14.0;
    rows.push_back(row(asymmetric, 8.0, 14.0, 8.0, 25.0, 2.5));
    Scenario hitches = make("follower misses 1 frame in 20, +80 ppm", 60, 60, 80, 0);
    hitches.hitchChance = 0.05;
    rows.push_back(row(hitches, 3.0, 10.0, 3.0, 25.0, 3.0));
    for (const Row& r : rows) {
        const Result result = runScenario(r.scenario);
        print(r.scenario, result);
        CHECK(result.samples > 1000);
        CHECK(result.meanAbsMs < r.maxMeanMs);
        CHECK(result.worstMs < r.maxWorstMs);
        CHECK(std::fabs(result.biasMs) < r.maxBiasMs);
        CHECK(std::fabs(result.correctionPpm - result.expectedPpm) < r.correctionTolerancePpm);
        CHECK(result.pumpingMs < r.maxPumpingMs);
        CHECK(result.extraJumps == 0);
        CHECK(result.lockedFraction > r.minLocked);
        CHECK(result.worstFrames < 0.7 || r.scenario.loss > 0.0);
        CHECK(result.timecodeWorstMs < r.maxWorstMs + 40.0);
    }
}

struct EventWindow {
    const char* name;
    double at = -1.0;
    double settleSeconds = 0.0;
    double worstMs = 0.0;
};

double lastExceed(const Result& r, double from, double to, double limitMs) {
    double last = from;
    for (size_t i = 0; i < r.times.size(); ++i) {
        if (r.times[i] >= from && r.times[i] <= to && std::fabs(r.errorsMs[i]) >= limitMs) {
            last = r.times[i];
        }
    }
    return last - from;
}

double worstIn(const Result& r, double from, double to) {
    double worst = 0.0;
    for (size_t i = 0; i < r.times.size(); ++i) {
        if (r.times[i] >= from && r.times[i] <= to) {
            worst = std::max(worst, std::fabs(r.errorsMs[i]));
        }
    }
    return worst;
}

void testLongRun() {
    Scenario s = make("long run: drift ramp, jump, tempo, spike, outage", 60, 60, 30, 0);
    s.upMinMs = s.downMinMs = 0.5;
    s.upMaxMs = s.downMaxMs = 6.0;
    s.loss = 0.01;
    s.hitchChance = 0.005;
    s.seconds = 3600.0 + kWarmUp;
    Bench bench(s);
    bench.rampPpmPerSecond = 100.0 / 3600.0;
    bench.run(kWarmUp);
    bench.startRecording(kWarmUp);
    std::vector<EventWindow> events = {{"master beat jump of 16 beats"}, {"master tempo 128 to 140"}, {"delay spike of 80 to 200 ms for 8 s"}, {"outage of 4 s"}, {"master tempo 140 to 128"}};
    const double plan[5] = {600.0, 1200.0, 1800.0, 2400.0, 3000.0};
    bool spikeOn = false;
    bool outageOn = false;
    bool leftNetwork = false;
    bool backOnNetwork = false;
    int next = 0;
    auto hook = [&](Bench& b) {
        if (next < 5 && b.time >= plan[next] + kWarmUp) {
            events[static_cast<size_t>(next)].at = b.time;
            if (next == 0) {
                b.jumpBeat(16.0);
            } else if (next == 1) {
                b.setTempo(140.0);
            } else if (next == 2) {
                LinkConfig slow;
                slow.minDelay = 0.080;
                slow.maxDelay = 0.200;
                slow.loss = 0.01;
                b.up.configure(slow);
                b.down.configure(slow);
                spikeOn = true;
            } else if (next == 3) {
                b.up.setDown(true);
                b.down.setDown(true);
                outageOn = true;
            } else {
                b.setTempo(128.0);
            }
            ++next;
        }
        if (spikeOn && b.time >= events[2].at + 8.0) {
            LinkConfig normal;
            normal.minDelay = 0.0005;
            normal.maxDelay = 0.006;
            normal.loss = 0.01;
            b.up.configure(normal);
            b.down.configure(normal);
            spikeOn = false;
        }
        if (outageOn && b.time >= events[3].at + 3.5 && b.beatClock.active() != SyncSource::Network) {
            leftNetwork = true;
        }
        if (!outageOn && next > 3 && b.time >= events[3].at + 25.0 && b.beatClock.active() == SyncSource::Network && b.beatClock.state() == LockState::Locked) {
            backOnNetwork = true;
        }
        if (outageOn && b.time >= events[3].at + 4.0) {
            b.up.setDown(false);
            b.down.setDown(false);
            outageOn = false;
        }
    };
    bench.run(3600.0, hook);
    CHECK(next == 5);
    CHECK(leftNetwork);
    CHECK(backOnNetwork);
    const Result r = bench.finish(300.0);
    const int extra = bench.extraJumps();
    std::printf("drift bench | %s | %d samples | whole run: mean %.2f ms p99 %.2f ms | correction %+.1f ppm (expected %+.1f) | pumping %.2f ms | locked %.2f %% | beat clock jumps after warm-up %d (1 injected)\n", s.name, r.samples, r.meanAbsMs, r.p99Ms, r.correctionPpm, r.expectedPpm, r.pumpingMs, r.lockedFraction * 100.0, extra);
    double timecodeSum = 0.0;
    double timecodeWorst = 0.0;
    int timecodeCount = 0;
    double outageTimecodeWorst = 0.0;
    for (size_t i = 0; i < r.times.size() && i < r.timecodeErrorsMs.size(); ++i) {
        if (r.times[i] >= events[3].at && r.times[i] <= events[3].at + 10.0) {
            outageTimecodeWorst = std::max(outageTimecodeWorst, std::fabs(r.timecodeErrorsMs[i]));
        }
        bool inEvent = false;
        for (const EventWindow& e : events) {
            if (r.times[i] >= e.at && r.times[i] <= e.at + 40.0) {
                inEvent = true;
            }
        }
        if (!inEvent) {
            timecodeSum += std::fabs(r.timecodeErrorsMs[i]);
            timecodeWorst = std::max(timecodeWorst, std::fabs(r.timecodeErrorsMs[i]));
            ++timecodeCount;
        }
    }
    std::printf("drift bench | timecode over the network outside the events: mean %.2f ms worst %.2f ms; during the outage it stops at the last fix plus 0.15 s, worst %.0f ms\n", timecodeCount > 0 ? timecodeSum / timecodeCount : 0.0, timecodeWorst, outageTimecodeWorst);
    CHECK(timecodeCount > 100000);
    CHECK(timecodeSum / timecodeCount < 5.0);
    CHECK(timecodeWorst < 25.0);
    CHECK(outageTimecodeWorst > 1000.0);
    for (EventWindow& e : events) {
        e.settleSeconds = lastExceed(r, e.at, e.at + 60.0, 5.0);
        e.worstMs = worstIn(r, e.at, e.at + 60.0);
        std::printf("drift bench | event at %7.1f s: %-40s | worst %9.2f ms | back under 5 ms after %.2f s\n", e.at, e.name, e.worstMs, e.settleSeconds);
    }

    double first = 0.0;
    double last = 0.0;
    double worstWindow = 0.0;
    for (int window = 0; window < 12; ++window) {
        const double from = kWarmUp + window * 300.0;
        double sum = 0.0;
        int count = 0;
        for (size_t i = 0; i < r.times.size(); ++i) {
            if (r.times[i] < from || r.times[i] >= from + 300.0) {
                continue;
            }
            bool skip = false;
            for (const EventWindow& e : events) {
                if (r.times[i] >= e.at && r.times[i] <= e.at + 40.0) {
                    skip = true;
                }
            }
            if (!skip) {
                sum += std::fabs(r.errorsMs[i]);
                ++count;
            }
        }
        const double mean = count > 0 ? sum / count : 0.0;
        std::printf("drift bench | window %2d (%5.0f to %5.0f s): mean error %.2f ms over %d frames\n", window + 1, from - kWarmUp, from - kWarmUp + 300.0, mean, count);
        CHECK(count > 5000);
        if (window == 0) {
            first = mean;
        }
        last = mean;
        worstWindow = std::max(worstWindow, mean);
    }
    CHECK(worstWindow < 6.0);
    CHECK(last < first * 2.5 + 1.0);
    CHECK(std::fabs(r.correctionPpm - r.expectedPpm) < 30.0);
    CHECK(r.pumpingMs < 3.5);
    CHECK(r.lockedFraction > 0.97);
    CHECK(extra >= 1 && extra <= 2);
    CHECK(events[0].settleSeconds < 1.0);
    CHECK(events[1].settleSeconds < 2.0);
    CHECK(events[2].settleSeconds < 2.0);
    CHECK(events[3].settleSeconds < 12.0);
    CHECK(events[4].settleSeconds < 2.0);
}

struct ReadinessProbe {
    failover::Level level = failover::Level::Fail;
    double roundTripMs = 0.0;
    double jitterMs = 0.0;
    bool ready = false;
};

ReadinessProbe readinessAfter(const Scenario& scenario, double seconds) {
    Bench bench(scenario);
    bench.run(seconds);
    ReadinessProbe probe;
    const ClockView view = bench.follower->clock(bench.previousLocal);
    failover::Facts facts;
    facts.linkLive = true;
    facts.compatFull = true;
    facts.clockReady = bench.follower->estimator().ready();
    facts.roundTrip = view.roundTrip;
    facts.jitter = view.jitter;
    facts.hasState = true;
    facts.stateAge = 0.1;
    const failover::Report report = failover::evaluateReadiness(facts, failover::Thresholds());
    const failover::Check* check = report.find("clock");
    if (check != nullptr) {
        probe.level = check->level;
    }
    probe.roundTripMs = view.roundTrip * 1000.0;
    probe.jitterMs = view.jitter * 1000.0;
    probe.ready = facts.clockReady;
    return probe;
}

void testStandbyClockCheck() {
    const char* names[] = {"wired LAN", "wireless, 2 to 40 ms, 5 % loss", "bad network, 5 to 120 ms, 10 % loss", "far away, 30 to 60 ms each way"};
    Scenario lan = make("lan", 60, 60, 100, 0);
    Scenario wireless = make("wireless", 60, 60, 100, 0);
    wireless.upMinMs = wireless.downMinMs = 2.0;
    wireless.upMaxMs = wireless.downMaxMs = 40.0;
    wireless.loss = 0.05;
    Scenario bad = make("bad", 60, 60, 100, 0);
    bad.upMinMs = bad.downMinMs = 5.0;
    bad.upMaxMs = bad.downMaxMs = 120.0;
    bad.loss = 0.1;
    Scenario far = make("far", 60, 60, 100, 0);
    far.upMinMs = far.downMinMs = 30.0;
    far.upMaxMs = far.downMaxMs = 60.0;
    const Scenario list[] = {lan, wireless, bad, far};
    ReadinessProbe results[4];
    for (int i = 0; i < 4; ++i) {
        results[i] = readinessAfter(list[i], 120.0);
        std::printf("drift bench | standby clock check with a real follower, %-36s | best round trip %.1f ms, jitter %.2f ms | check %s\n", names[i], results[i].roundTripMs, results[i].jitterMs, results[i].level == failover::Level::Ok ? "ok" : results[i].level == failover::Level::Warn ? "warn" : "fail");
        CHECK(results[i].ready);
    }
    CHECK(results[0].level == failover::Level::Ok);
    CHECK(results[1].level == failover::Level::Ok);
    CHECK(results[3].level == failover::Level::Warn);
    CHECK(results[3].roundTripMs > 50.0);
    CHECK(results[0].roundTripMs < results[3].roundTripMs);

    const ReadinessProbe early = readinessAfter(lan, 0.3);
    CHECK(!early.ready);
    CHECK(early.level == failover::Level::Fail);
}

}

int main() {
    testTable();
    testLongRun();
    testStandbyClockCheck();
    return testing::finish();
}
