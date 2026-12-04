#include "core/optical_flow.hpp"
#include "core/person_mask.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::size_t kFrameLimit = 108000;

struct Options {
    std::string mode = "flow";
    int width = 320;
    int height = 176;
    double fps = 30.0;
    nvj::flow::Tier tier = nvj::flow::Tier::Balanced;
    std::string tierText = "balanced";
    int sourceWidth = 0;
    int sourceHeight = 0;
    bool selftest = false;
};

struct Frame {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgb;
};

double elapsedMs(Clock::time_point begin) {
    return std::chrono::duration<double, std::milli>(Clock::now() - begin).count();
}

double percentile(std::vector<double> values, double q) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const double position = q * static_cast<double>(values.size() - 1);
    const std::size_t low = static_cast<std::size_t>(std::floor(position));
    const std::size_t high = std::min(low + 1, values.size() - 1);
    const double weight = position - static_cast<double>(low);
    return values[low] * (1.0 - weight) + values[high] * weight;
}

double mean(const std::vector<double>& values, std::size_t from = 0) {
    if (values.size() <= from) {
        return 0.0;
    }
    double sum = 0.0;
    for (std::size_t i = from; i < values.size(); ++i) {
        sum += values[i];
    }
    return sum / static_cast<double>(values.size() - from);
}

double minimum(const std::vector<double>& values) {
    return values.empty() ? 0.0 : *std::min_element(values.begin(), values.end());
}

double maximum(const std::vector<double>& values) {
    return values.empty() ? 0.0 : *std::max_element(values.begin(), values.end());
}

nvj::flow::Luma lumaOf(const Frame& frame) {
    const std::size_t count = static_cast<std::size_t>(frame.width) * static_cast<std::size_t>(frame.height);
    std::vector<std::uint8_t> rgba(count * 4u, 255);
    for (std::size_t i = 0; i < count; ++i) {
        rgba[i * 4u] = frame.rgb[i * 3u];
        rgba[i * 4u + 1u] = frame.rgb[i * 3u + 1u];
        rgba[i * 4u + 2u] = frame.rgb[i * 3u + 2u];
    }
    return nvj::flow::lumaFromRgba(rgba.data(), frame.width, frame.height, frame.width * 4, frame.width, frame.height);
}

bool readFrame(std::FILE* in, int width, int height, Frame& frame) {
    frame.width = width;
    frame.height = height;
    frame.rgb.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3u);
    return std::fread(frame.rgb.data(), 1, frame.rgb.size(), in) == frame.rgb.size();
}

struct FlowReport {
    int pairs = 0;
    int classicCuts = 0;
    int carefulCuts = 0;
    int rescued = 0;
    int fadeEdges = 0;
    int good = 0;
    int degraded = 0;
    int poor = 0;
    int saturatedPairs = 0;
    int failedPairs = 0;
    std::string firstError;
    std::vector<double> scores;
    std::vector<double> unmatched;
    std::vector<double> analysisMs;
    std::vector<double> cutTimes;
    std::vector<double> carefulCutTimes;
};

class FlowMeter {
public:
    explicit FlowMeter(const Options& options)
        : options_(options) {
        careful_.brightnessSafe = true;
    }

    void push(const Frame& frame) {
        using namespace nvj::flow;
        Luma current = lumaOf(frame);
        ++frames_;
        if (!havePrevious_) {
            previous_ = std::move(current);
            havePrevious_ = true;
            return;
        }
        const double time = static_cast<double>(frames_ - 1) / options_.fps;
        Field classic;
        std::string error;
        const auto begin = Clock::now();
        const bool okClassic = estimate(previous_, current, options_.tier, classic, &error);
        const double milliseconds = elapsedMs(begin);
        Field safe;
        const bool okSafe = estimate(previous_, current, options_.tier, careful_, safe, &error);
        if (!okClassic || !okSafe) {
            ++report_.failedPairs;
            if (report_.firstError.empty()) {
                report_.firstError = error;
            }
        } else {
            report_.analysisMs.push_back(milliseconds);
            ++report_.pairs;
            if (classic.sceneCut) {
                ++report_.classicCuts;
                report_.cutTimes.push_back(time);
            }
            if (safe.sceneCut) {
                ++report_.carefulCuts;
                report_.carefulCutTimes.push_back(time);
            }
            if (classic.sceneCut && !safe.sceneCut) {
                ++report_.rescued;
            }
            if (safe.brightness == Brightness::FadeEdge) {
                ++report_.fadeEdges;
            }
            const Quality quality = measureQuality(previous_, current, options_.tier, careful_);
            if (quality.valid) {
                report_.scores.push_back(quality.score);
                report_.unmatched.push_back(quality.unmatchedFraction);
                if (quality.saturatedFraction > kSaturatedLimit) {
                    ++report_.saturatedPairs;
                }
                switch (quality.verdict) {
                case Verdict::Good:
                    ++report_.good;
                    break;
                case Verdict::Degraded:
                    ++report_.degraded;
                    break;
                default:
                    ++report_.poor;
                    break;
                }
            }
        }
        previous_ = std::move(current);
    }

    const FlowReport& report() const { return report_; }
    std::size_t frames() const { return frames_; }

private:
    Options options_;
    nvj::flow::CutOptions careful_;
    nvj::flow::Luma previous_;
    bool havePrevious_ = false;
    std::size_t frames_ = 0;
    FlowReport report_;
};

void printList(const char* name, const std::vector<double>& values, int digits) {
    std::printf("    \"%s\": [", name);
    for (std::size_t i = 0; i < values.size(); ++i) {
        std::printf("%s%.*f", i == 0 ? "" : ", ", digits, values[i]);
    }
    std::printf("]");
}

void printFlow(const FlowMeter& meter, const Options& options) {
    const FlowReport& report = meter.report();
    std::printf("{\n  \"mode\": \"flow\",\n  \"tier\": \"%s\",\n  \"width\": %d,\n  \"height\": %d,\n  \"fps\": %.3f,\n  \"frames\": %zu,\n  \"pairs\": %d,\n  \"failedPairs\": %d,\n", nvj::flow::tierName(options.tier), options.width, options.height, options.fps, meter.frames(), report.pairs, report.failedPairs);
    std::printf("  \"sceneCuts\": {\"classic\": %d, \"brightnessSafe\": %d, \"rescued\": %d, \"fadeEdges\": %d},\n", report.classicCuts, report.carefulCuts, report.rescued, report.fadeEdges);
    std::printf("  \"quality\": {\"good\": %d, \"degraded\": %d, \"poor\": %d, \"saturatedPairs\": %d, \"scoreMean\": %.4f, \"scoreP5\": %.4f, \"scoreMin\": %.4f, \"unmatchedMean\": %.4f, \"unmatchedP95\": %.4f},\n", report.good, report.degraded, report.poor, report.saturatedPairs, mean(report.scores), percentile(report.scores, 0.05), minimum(report.scores), mean(report.unmatched), percentile(report.unmatched, 0.95));
    std::printf("  \"limits\": {\"good\": %.2f, \"poor\": %.2f, \"saturated\": %.2f, \"maxShiftPixels\": %.1f},\n", static_cast<double>(nvj::flow::kQualityGood), static_cast<double>(nvj::flow::kQualityPoor), static_cast<double>(nvj::flow::kSaturatedLimit), static_cast<double>(nvj::flow::maxSearchShift(options.tier)));
    std::printf("  \"analysisMs\": {\"p50\": %.3f, \"p95\": %.3f, \"p99\": %.3f, \"max\": %.3f},\n", percentile(report.analysisMs, 0.50), percentile(report.analysisMs, 0.95), percentile(report.analysisMs, 0.99), maximum(report.analysisMs));
    std::printf("  \"times\": {\n");
    printList("classicCuts", report.cutTimes, 3);
    std::printf(",\n");
    printList("brightnessSafeCuts", report.carefulCutTimes, 3);
    std::printf("\n  }\n}\n");
}

struct PersonReport {
    int frames = 0;
    int learning = 0;
    int withPerson = 0;
    int maxPersons = 0;
    std::vector<double> foreground;
    std::vector<double> flicker;
    std::vector<double> milliseconds;
};

class PersonMeter {
public:
    PersonMeter(const Options& options, bool robust)
        : analyzer_(nvj::person::makeBackend(nvj::person::Mode::Difference)) {
        nvj::person::Settings settings;
        settings.mode = nvj::person::Mode::Difference;
        settings.tier = nvj::person::tierFromName(options.tierText, nvj::person::Tier::Balanced);
        settings.rate = nvj::person::clampRate(static_cast<int>(std::lround(options.fps)));
        settings.robustBackground = robust;
        analyzer_.configure(settings);
        fps_ = options.fps;
    }

    void push(const Frame& frame) {
        using namespace nvj::person;
        Picture picture;
        picture.width = frame.width;
        picture.height = frame.height;
        picture.id = ++count_;
        picture.time = static_cast<double>(count_ - 1) / fps_;
        picture.rgb = frame.rgb;
        const auto begin = Clock::now();
        const bool ok = analyzer_.process(picture, result_);
        report_.milliseconds.push_back(elapsedMs(begin));
        if (!ok) {
            return;
        }
        ++report_.frames;
        if (result_.state == State::Learning) {
            ++report_.learning;
        }
        if (result_.signals.count > 0) {
            ++report_.withPerson;
        }
        report_.maxPersons = std::max(report_.maxPersons, result_.signals.count);
        report_.foreground.push_back(static_cast<double>(result_.foregroundPercent));
        std::vector<std::uint8_t> now(result_.mask.coverage.size());
        for (std::size_t k = 0; k < now.size(); ++k) {
            now[k] = result_.mask.coverage[k] >= 128 ? 1 : 0;
        }
        if (previous_.size() == now.size() && !now.empty()) {
            std::size_t changed = 0;
            std::size_t active = 0;
            for (std::size_t k = 0; k < now.size(); ++k) {
                changed += now[k] != previous_[k] ? 1u : 0u;
                active += (now[k] != 0 || previous_[k] != 0) ? 1u : 0u;
            }
            report_.flicker.push_back(active == 0 ? 0.0 : static_cast<double>(changed) / static_cast<double>(active));
        }
        previous_ = std::move(now);
    }

    const PersonReport& report() const { return report_; }

private:
    nvj::person::Analyzer analyzer_;
    nvj::person::Result result_;
    std::vector<std::uint8_t> previous_;
    PersonReport report_;
    unsigned long long count_ = 0;
    double fps_ = 30.0;
};

void printPerson(const char* name, const PersonReport& report, bool last) {
    const std::size_t quarter = report.foreground.size() - report.foreground.size() / 4;
    std::printf("  \"%s\": {\"frames\": %d, \"learningFrames\": %d, \"framesWithPerson\": %d, \"maxPersons\": %d, \"foregroundPercentMean\": %.3f, \"foregroundPercentP95\": %.3f, \"foregroundPercentLastQuarter\": %.3f, \"maskFlickerMean\": %.4f, \"maskFlickerP95\": %.4f, \"analysisMs\": {\"p50\": %.4f, \"p95\": %.4f, \"p99\": %.4f}}%s\n", name, report.frames, report.learning, report.withPerson, report.maxPersons, mean(report.foreground), percentile(report.foreground, 0.95), mean(report.foreground, quarter), mean(report.flicker), percentile(report.flicker, 0.95), percentile(report.milliseconds, 0.50), percentile(report.milliseconds, 0.95), percentile(report.milliseconds, 0.99), last ? "" : ",");
}

Frame syntheticFrame(int width, int height, int index, int variant) {
    Frame frame;
    frame.width = width;
    frame.height = height;
    frame.rgb.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3u);
    const double shift = index * 1.5;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            for (int c = 0; c < 3; ++c) {
                const double u = static_cast<double>(x) - shift;
                const double v = static_cast<double>(y);
                const double value = variant == 0
                    ? 0.5 + 0.2 * std::sin(0.21 * u + 0.13 * v + c) + 0.15 * std::sin(0.07 * u - 0.19 * v) + 0.1 * std::sin(0.33 * u + 0.4 * v)
                    : 0.5 + 0.22 * std::sin(0.16 * u + 0.24 * v + 2.0 * c + 1.0) + 0.17 * std::sin(0.09 * u - 0.11 * v + 0.5) + 0.12 * std::sin(0.29 * u - 0.02 * v);
                frame.rgb[(static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * 3u + static_cast<std::size_t>(c)] = static_cast<std::uint8_t>(std::clamp(std::lround(value * 255.0), 0l, 255l));
            }
        }
    }
    return frame;
}

void dim(Frame& frame, double gain) {
    for (std::uint8_t& v : frame.rgb) {
        v = static_cast<std::uint8_t>(std::clamp(std::lround(static_cast<double>(v) * gain), 0l, 255l));
    }
}

int selfTest() {
    const int width = 160;
    const int height = 96;
    std::vector<Frame> frames;
    for (int i = 0; i < 6; ++i) {
        frames.push_back(syntheticFrame(width, height, i, 0));
    }
    for (int i = 0; i < 6; ++i) {
        frames.push_back(syntheticFrame(width, height, i, 1));
    }
    for (int i = 0; i < 4; ++i) {
        Frame frame = syntheticFrame(width, height, 6 + i, 1);
        dim(frame, 1.0 - static_cast<double>(i + 1) / 4.0);
        frames.push_back(std::move(frame));
    }
    Options options;
    options.width = width;
    options.height = height;
    options.fps = 30.0;
    options.tier = nvj::flow::Tier::Balanced;
    FlowMeter flow(options);
    for (const Frame& frame : frames) {
        flow.push(frame);
    }
    const FlowReport& flowReport = flow.report();
    int failed = 0;
    const auto expect = [&](bool condition, const char* text) {
        if (!condition) {
            std::fprintf(stderr, "FAILED: %s\n", text);
            ++failed;
        }
    };
    std::printf("selftest flow: pairs %d, classic cuts %d, brightness safe cuts %d, rescued %d, fade edges %d\n", flowReport.pairs, flowReport.classicCuts, flowReport.carefulCuts, flowReport.rescued, flowReport.fadeEdges);
    std::printf("selftest cut times classic:");
    for (double t : flowReport.cutTimes) {
        std::printf(" %.3f", t);
    }
    std::printf(" safe:");
    for (double t : flowReport.carefulCutTimes) {
        std::printf(" %.3f", t);
    }
    std::printf("\n");
    expect(flowReport.pairs == static_cast<int>(frames.size()) - 1, "every pair was measured");
    expect(flowReport.classicCuts >= 2, "the classic metric finds the cut and the fade");
    expect(flowReport.carefulCuts == 1, "the brightness safe metric keeps only the real cut");
    expect(flowReport.rescued >= 1, "the fade is rescued");
    expect(flowReport.analysisMs.size() == static_cast<std::size_t>(flowReport.pairs), "a time per pair");
    expect(flowReport.good + flowReport.degraded + flowReport.poor == flowReport.pairs, "every pair has a verdict");
    PersonMeter plain(options, false);
    PersonMeter robust(options, true);
    for (int i = 0; i < 40; ++i) {
        Frame frame = syntheticFrame(width, height, 0, 0);
        const unsigned noise = static_cast<unsigned>(i) * 2654435761u;
        for (std::size_t k = 0; k < frame.rgb.size(); k += 7) {
            frame.rgb[k] = static_cast<std::uint8_t>(std::clamp(static_cast<int>(frame.rgb[k]) + static_cast<int>((noise >> (k % 13)) % 5) - 2, 0, 255));
        }
        plain.push(frame);
        robust.push(frame);
    }
    expect(plain.report().frames == 40 && robust.report().frames == 40, "every frame was analysed");
    expect(plain.report().learning > 0 && plain.report().learning < 40, "the learning phase is counted");
    expect(mean(plain.report().foreground) < 1.0 && mean(robust.report().foreground) < 1.0, "an empty still scene has no foreground");
    expect(plain.report().withPerson == 0 && robust.report().withPerson == 0, "an empty still scene has nobody");
    expect(percentile({1.0, 2.0, 3.0, 4.0, 5.0}, 0.5) == 3.0 && percentile({}, 0.5) == 0.0 && percentile({7.0}, 0.99) == 7.0, "percentiles");
    expect(mean({1.0, 2.0, 3.0, 4.0}, 2) == 3.5 && mean({1.0}, 4) == 0.0, "mean from an index");
    std::printf("%s: %d failed\n", failed == 0 ? "video measure self test passed" : "video measure self test FAILED", failed);
    return failed == 0 ? 0 : 1;
}

bool parseSize(const char* text, int& out, long highest = 4096) {
    char* end = nullptr;
    const long value = std::strtol(text, &end, 10);
    if (end == text || *end != '\0' || value < 8 || value > highest) {
        return false;
    }
    out = static_cast<int>(value);
    return true;
}

}

int main(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        const bool hasValue = i + 1 < argc;
        if (arg == "--selftest") {
            options.selftest = true;
        } else if (arg == "--mode" && hasValue) {
            options.mode = argv[++i];
        } else if (arg == "--width" && hasValue) {
            if (!parseSize(argv[++i], options.width)) {
                std::fprintf(stderr, "the width must be a whole number from 8 to 4096\n");
                return 2;
            }
        } else if (arg == "--height" && hasValue) {
            if (!parseSize(argv[++i], options.height)) {
                std::fprintf(stderr, "the height must be a whole number from 8 to 4096\n");
                return 2;
            }
        } else if (arg == "--fps" && hasValue) {
            options.fps = std::atof(argv[++i]);
            if (!(options.fps > 0.0 && options.fps <= 1000.0)) {
                std::fprintf(stderr, "the frame rate must be above 0 and at most 1000\n");
                return 2;
            }
        } else if (arg == "--tier" && hasValue) {
            const std::string name = argv[++i];
            if (name != "fast" && name != "balanced" && name != "fine") {
                std::fprintf(stderr, "the tier must be fast, balanced or fine\n");
                return 2;
            }
            options.tier = nvj::flow::tierFromName(name, nvj::flow::Tier::Balanced);
            options.tierText = name;
        } else if (arg == "--size" && i + 2 < argc) {
            if (!parseSize(argv[i + 1], options.sourceWidth, 65536) || !parseSize(argv[i + 2], options.sourceHeight, 65536)) {
                std::fprintf(stderr, "the size of the picture must be two whole numbers from 8 to 65536\n");
                return 2;
            }
            i += 2;
        } else {
            std::fprintf(stderr, "usage: nvj_video_measure --selftest | [--mode flow|person] [--tier fast|balanced|fine] --size SOURCE_WIDTH SOURCE_HEIGHT | --mode flow|person --width W --height H [--fps F] [--tier fast|balanced|fine] < raw RGB24 frames\n");
            return 2;
        }
    }
    if (options.selftest) {
        return selfTest();
    }
    if (options.mode != "flow" && options.mode != "person") {
        std::fprintf(stderr, "the mode must be flow or person\n");
        return 2;
    }
    if (options.sourceWidth > 0) {
        int width = 0;
        int height = 0;
        if (options.mode == "flow") {
            nvj::flow::analysisSize(options.sourceWidth, options.sourceHeight, options.tier, width, height);
        } else {
            nvj::person::analysisSize(options.sourceWidth, options.sourceHeight, nvj::person::tierFromName(options.tierText, nvj::person::Tier::Balanced), width, height);
        }
        std::printf("%d %d\n", width, height);
        return 0;
    }
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
#endif
    FlowMeter flow(options);
    PersonMeter plain(options, false);
    PersonMeter robust(options, true);
    const bool flowMode = options.mode == "flow";
    Frame frame;
    std::size_t count = 0;
    while (readFrame(stdin, options.width, options.height, frame)) {
        if (flowMode) {
            flow.push(frame);
        } else {
            plain.push(frame);
            robust.push(frame);
        }
        if (++count >= kFrameLimit) {
            std::fprintf(stderr, "stopped after %zu frames\n", kFrameLimit);
            break;
        }
    }
    if (count < 2) {
        std::fprintf(stderr, "fewer than two frames were read\n");
        return 3;
    }
    if (flowMode) {
        if (flow.report().pairs == 0) {
            std::fprintf(stderr, "no pair could be measured: %s\n", flow.report().firstError.c_str());
            return 4;
        }
        printFlow(flow, options);
        return 0;
    }
    std::printf("{\n  \"mode\": \"person\",\n  \"width\": %d,\n  \"height\": %d,\n  \"fps\": %.3f,\n  \"frames\": %zu,\n", options.width, options.height, options.fps, count);
    printPerson("default", plain.report(), false);
    printPerson("ghostRemoval", robust.report(), true);
    std::printf("}\n");
    return 0;
}
