#include "check.hpp"
#include "core/frame_pacer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <vector>

namespace {

struct Run {
    std::vector<double> presented;
    std::vector<long long> slots;
    double seconds = 0.0;
};

struct Model {
    int target = 60;
    double displayHz = 60.0;
    bool vsync = true;
    std::function<double(int)> work = [](int) { return 0.004; };

    double nextVerticalBlank(double t) const {
        const double period = 1.0 / displayHz;
        return std::ceil(t / period - 1e-9) * period;
    }

    Run run(double seconds) const {
        Run out;
        out.seconds = seconds;
        nvj::FramePacer pacer;
        pacer.setTargetFps(target);
        double now = 0.0;
        int frame = 0;
        while (now < seconds) {
            now += work(frame++);
            if (vsync) {
                now = nextVerticalBlank(now);
                out.slots.push_back(std::llround(now * displayHz));
            }
            out.presented.push_back(now);
            if (pacer.limited()) {
                const double deadline = pacer.nextDeadline(now);
                if (deadline > now) {
                    now = deadline;
                }
            }
        }
        return out;
    }
};

std::map<long long, int> cadence(const Run& run) {
    std::map<long long, int> histogram;
    for (size_t i = 2; i < run.slots.size(); ++i) {
        ++histogram[run.slots[i] - run.slots[i - 1]];
    }
    return histogram;
}

double meanInterval(const Run& run) {
    return (run.presented.back() - run.presented[1]) / static_cast<double>(run.presented.size() - 2);
}

int total(const std::map<long long, int>& histogram) {
    int sum = 0;
    for (const auto& entry : histogram) {
        sum += entry.second;
    }
    return sum;
}

double share(const std::map<long long, int>& histogram, long long length) {
    const auto it = histogram.find(length);
    return it == histogram.end() ? 0.0 : static_cast<double>(it->second) / static_cast<double>(total(histogram));
}

void print(const char* name, const Model& model, const Run& run) {
    const std::map<long long, int> histogram = cadence(run);
    std::printf("frame pacing | %-46s | target %3d fps, display %6.2f Hz, vsync %s | %.3f presents per second | vertical blanks per picture:", name, model.target, model.displayHz, model.vsync ? "on " : "off", static_cast<double>(run.presented.size()) / run.seconds);
    for (const auto& entry : histogram) {
        std::printf(" %lld x %d", entry.first, entry.second);
    }
    std::printf("\n");
}

void testLockedToTheDisplay() {
    Model model;
    model.target = 60;
    model.displayHz = 60.0;
    Run run = model.run(600.0);
    print("60 fps on a 60 Hz display", model, run);
    std::map<long long, int> histogram = cadence(run);
    CHECK(histogram.size() == 1 && histogram.count(1) == 1);
    CHECK(std::fabs(static_cast<double>(run.presented.size()) - 600.0 * 60.0) <= 2.0);

    model.displayHz = 59.94;
    run = model.run(600.0);
    print("60 fps limit on a 59.94 Hz display", model, run);
    histogram = cadence(run);
    CHECK(histogram.size() == 1 && histogram.count(1) == 1);
    CHECK(std::fabs(meanInterval(run) - 1.0 / 59.94) < 1e-7);
    CHECK(std::fabs(static_cast<double>(run.presented.size()) / 600.0 - 59.94) < 0.02);

    model.target = 59;
    model.displayHz = 60.0;
    run = model.run(600.0);
    print("limit 59 is clamped to 60 on a 60 Hz display", model, run);
    CHECK(nvj::clampFpsLimit(59) == 60);
    CHECK(cadence(run).count(1) == 1);

    model.target = 144;
    model.displayHz = 60.0;
    run = model.run(600.0);
    print("144 fps limit on a 60 Hz display", model, run);
    histogram = cadence(run);
    CHECK(histogram.size() == 1 && histogram.count(1) == 1);

    model.target = 90;
    run = model.run(600.0);
    print("90 fps limit on a 60 Hz display", model, run);
    CHECK(cadence(run).size() == 1);

    model.target = 0;
    run = model.run(600.0);
    print("no limit on a 60 Hz display", model, run);
    CHECK(cadence(run).size() == 1);
}

void testUnevenCadence() {
    Model model;
    model.target = 60;
    model.displayHz = 144.0;
    Run run = model.run(600.0);
    print("60 fps limit on a 144 Hz display", model, run);
    std::map<long long, int> histogram = cadence(run);
    CHECK(histogram.size() == 2 && histogram.count(2) == 1 && histogram.count(3) == 1);
    CHECK(std::fabs(share(histogram, 3) - 0.4) < 0.01);
    CHECK(std::fabs(meanInterval(run) - 1.0 / 60.0) < 1e-6);

    model.target = 120;
    run = model.run(600.0);
    print("120 fps limit on a 144 Hz display", model, run);
    histogram = cadence(run);
    const double rate = static_cast<double>(run.presented.size()) / 600.0;
    CHECK(histogram.size() == 2 && histogram.count(1) == 1 && histogram.count(2) == 1);
    CHECK(rate <= 120.0 + 0.01 && rate >= 100.0);

    model.target = 30;
    model.displayHz = 60.0;
    run = model.run(600.0);
    print("30 fps limit on a 60 Hz display", model, run);
    histogram = cadence(run);
    CHECK(histogram.size() == 1 && histogram.count(2) == 1);

    model.target = 144;
    model.displayHz = 144.0;
    run = model.run(600.0);
    print("144 fps limit on a 144 Hz display", model, run);
    CHECK(cadence(run).size() == 1 && cadence(run).count(1) == 1);

    model.target = 30;
    model.displayHz = 144.0;
    run = model.run(600.0);
    print("30 fps limit on a 144 Hz display", model, run);
    histogram = cadence(run);
    CHECK(histogram.size() == 2 && histogram.count(4) == 1 && histogram.count(5) == 1);
    CHECK(std::fabs(share(histogram, 5) - 0.8) < 0.01);

    model.target = 60;
    model.displayHz = 75.0;
    run = model.run(600.0);
    print("60 fps limit on a 75 Hz display", model, run);
    histogram = cadence(run);
    CHECK(histogram.size() == 2 && histogram.count(1) == 1 && histogram.count(2) == 1);
    CHECK(std::fabs(share(histogram, 2) - 0.25) < 0.01);
}

void testMissedFramesWithVsync() {
    Model model;
    model.target = 60;
    model.displayHz = 60.0;
    model.work = [](int frame) { return frame % 50 == 49 ? 0.025 : 0.005; };
    const Run run = model.run(600.0);
    print("one frame in 50 takes 25 ms, 60 Hz, vsync on", model, run);
    const std::map<long long, int> histogram = cadence(run);
    const int spikes = static_cast<int>(run.presented.size()) / 50;
    CHECK(histogram.size() == 2 && histogram.count(1) == 1 && histogram.count(2) == 1);
    CHECK(std::abs(histogram.at(2) - spikes) <= 1);
    CHECK(histogram.count(0) == 0 && histogram.count(3) == 0);
    const double slots = 600.0 * 60.0;
    CHECK(std::fabs(static_cast<double>(run.presented.size()) - (slots - histogram.at(2))) <= 2.0);

    model.work = [](int frame) { return frame % 100 >= 90 ? 0.040 : 0.004; };
    const Run longRun = model.run(600.0);
    print("ten slow frames of 40 ms in every 100, 60 Hz, vsync on", model, longRun);
    const std::map<long long, int> longHistogram = cadence(longRun);
    CHECK(longHistogram.count(0) == 0);
    for (const auto& entry : longHistogram) {
        CHECK(entry.first >= 1 && entry.first <= 3);
    }
    CHECK(static_cast<double>(longRun.presented.size()) < 600.0 * 60.0);
}

void testMissedFramesWithoutVsync() {
    Model model;
    model.target = 60;
    model.vsync = false;
    model.work = [](int frame) { return frame % 100 == 99 ? 0.040 : 0.005; };
    const Run run = model.run(600.0);
    print("one frame in 100 takes 40 ms, vsync off", model, run);
    const double period = 1.0 / 60.0;
    int shortRuns = 0;
    int longestShortRun = 0;
    int current = 0;
    int spikeIntervals = 0;
    for (size_t i = 1; i < run.presented.size(); ++i) {
        const double interval = run.presented[i] - run.presented[i - 1];
        if (interval < 0.9 * period) {
            ++current;
            longestShortRun = std::max(longestShortRun, current);
        } else {
            if (current > 0) {
                ++shortRuns;
            }
            current = 0;
        }
        if (interval > 1.5 * period) {
            ++spikeIntervals;
        }
    }
    const int spikes = static_cast<int>(run.presented.size()) / 100;
    CHECK(longestShortRun == 1);
    CHECK(std::abs(shortRuns - spikes) <= 2);
    CHECK(std::abs(spikeIntervals - spikes) <= 2);
    CHECK(static_cast<double>(run.presented.size()) <= 600.0 / period);
    CHECK(static_cast<double>(run.presented.size()) >= 600.0 / period - 3.0 * spikes);
}

void testPresentSpacingFollowsTheWork() {
    Model model;
    model.target = 60;
    model.vsync = false;
    unsigned seed = 5;
    std::vector<double> work;
    for (int i = 0; i < 4000; ++i) {
        seed = seed * 1664525u + 1013904223u;
        work.push_back(0.002 + 0.006 * static_cast<double>(seed >> 8) / 16777216.0);
    }
    model.work = [&work](int frame) { return work[static_cast<size_t>(frame) % work.size()]; };
    const Run run = model.run(60.0);
    const double period = 1.0 / 60.0;
    double worstDeviation = 0.0;
    double spread = 0.0;
    for (size_t i = 2; i < run.presented.size() && i < work.size(); ++i) {
        const double interval = run.presented[i] - run.presented[i - 1];
        worstDeviation = std::max(worstDeviation, std::fabs(interval - (period + work[i] - work[i - 1])));
        spread = std::max(spread, std::fabs(interval - period));
    }
    std::printf("frame pacing | vsync off, work 2 to 8 ms: the present interval is the period plus the change of the work time (largest deviation from that %.2e s, largest deviation from the period %.2f ms), mean %.6f s\n", worstDeviation, spread * 1000.0, meanInterval(run));
    CHECK(worstDeviation < 1e-9);
    CHECK(std::fabs(meanInterval(run) - period) < 5e-5);
    CHECK(spread > 0.004);
}

void testRateChangeWhileRunning() {
    nvj::FramePacer pacer;
    pacer.setTargetFps(144);
    double now = 0.0;
    std::vector<double> ends;
    for (int i = 0; i < 300; ++i) {
        now += 0.002;
        const double deadline = pacer.nextDeadline(now);
        if (deadline > now) {
            now = deadline;
        }
        ends.push_back(now);
        if (i == 150) {
            pacer.setTargetFps(30);
        }
    }
    double shortest = 1e9;
    for (size_t i = 152; i < ends.size(); ++i) {
        shortest = std::min(shortest, ends[i] - ends[i - 1]);
    }
    CHECK(shortest > 1.0 / 30.0 - 0.0021);
    CHECK(std::fabs((ends.back() - ends[160]) / static_cast<double>(ends.size() - 161) - 1.0 / 30.0) < 1e-6);
}

}

int main() {
    testLockedToTheDisplay();
    testUnevenCadence();
    testMissedFramesWithVsync();
    testMissedFramesWithoutVsync();
    testPresentSpacingFollowsTheWork();
    testRateChangeWhileRunning();
    return testing::finish();
}
