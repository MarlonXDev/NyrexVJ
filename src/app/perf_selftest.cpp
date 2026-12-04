#include "app/perf_selftest.hpp"

#include "app/bench.hpp"
#include "audio/audio_features.hpp"
#include "core/composition.hpp"
#include "core/feedback_fade.hpp"
#include "core/log.hpp"
#include "core/render_policy.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/shader_source.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

constexpr std::uint64_t kGoldenPlasmaTrails = 0xa831b9399c18e3bcull;
constexpr int kGoldenSceneFrames = 120;
const char* const kGoldenRenderer = "llvmpipe (LLVM 20.1.2, 256 bits)";

struct Pixel {
    int r = 0;
    int g = 0;
    int b = 0;
    int a = 0;
};

void setDataDirectory(const std::string& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.c_str(), 1);
#endif
}

void clearDataDirectory() {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", "");
#else
    unsetenv("NYREXVJ_DATA_DIR");
#endif
}

void writeText(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

std::string readText(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

std::uint64_t fnv64(const std::vector<unsigned char>& bytes) {
    std::uint64_t hash = 0xcbf29ce484222325ull;
    for (const unsigned char c : bytes) {
        hash ^= c;
        hash *= 0x100000001b3ull;
    }
    return hash;
}

std::string hex64(std::uint64_t value) {
    static const char digits[] = "0123456789abcdef";
    std::string text(16, '0');
    for (int i = 15; i >= 0; --i) {
        text[static_cast<size_t>(i)] = digits[value & 0xfu];
        value >>= 4;
    }
    return "0x" + text;
}

std::string fixed(double value, int decimals) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.*f", decimals, value);
    return buffer;
}

const char* kGrey = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.8, 0.8, 0.8, 1.0); }\n";
const char* kBlack = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 0.0, 0.0, 1.0); }\n";
const char* kBar = "void mainImage(out vec4 c, in vec2 p) { float x = p.x / iResolution.x; c = vec4(vec3(step(abs(x - 0.5), 0.05) * 0.8), 1.0); }\n";
const char* kRed = "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0, 0.0, 0.0, 1.0); }\n";
const char* kGreen = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 1.0, 0.0, 1.0); }\n";

class Probe {
public:
    explicit Probe(Engine& engine) : engine_(engine) {}

    void prepare() {
        root_ = fs::temp_directory_path() / "nyrexvj_perf_selftest";
        std::error_code ec;
        fs::remove_all(root_, ec);
        fs::create_directories(root_ / "shaders", ec);
        fs::create_directories(root_ / "media", ec);
        setDataDirectory(root_.string());
        engine_.comp = Composition{};
        engine_.blackout = false;
        engine_.paused = false;
        engine_.setResolutionIndex(0);
    }

    void finish() {
        engine_.setFeedbackRateIndependent(false);
        clearDataDirectory();
        std::error_code ec;
        fs::remove_all(root_, ec);
    }

    int add(const std::string& stem, const std::string& text) {
        writeText(root_ / "shaders" / (stem + ".glsl"), text);
        rescanLibrary();
        engine_.syncLibrary();
        return clipIndexByName(shaderClipName(stem));
    }

    void reset() {
        engine_.comp = Composition{};
        engine_.setResolutionIndex(0);
        for (int l = 0; l < kLayerCount; ++l) {
            engine_.clearLayer(l);
        }
        engine_.setFeedbackFrozen(false);
        engine_.setFeedbackReuse(true);
        engine_.setFeedbackRateIndependent(false);
        engine_.setFeedbackBudget(kDefaultFeedbackBudgetBytes);
        engine_.setQuality(QualityFull, 16.0);
        engine_.paused = false;
        engine_.resetFeedback();
    }

    void place(int layer, int clip, int column = 0) {
        engine_.comp.layers[static_cast<size_t>(layer)].setCell(static_cast<size_t>(column), clip);
        engine_.trigger(layer, column);
    }

    void effect(int layer, const char* name, float a, float b, float c, float d) {
        EffectSlot& slot = engine_.comp.layers[static_cast<size_t>(layer)].fx[0];
        setEffect(slot, effectIndexByName(name));
        slot.params = {a, b, c, d};
    }

    void step(double dt) {
        engine_.setAudio(AudioFeatures{});
        engine_.update(dt);
        engine_.render();
        glFinish();
    }

    void steps(int count, double dt) {
        for (int i = 0; i < count; ++i) {
            step(dt);
        }
    }

    void run(const FadeSchedule& schedule) {
        for (const double dt : schedule.frameSeconds) {
            step(dt);
        }
    }

    std::vector<unsigned char> bytes(int& width, int& height) {
        std::vector<unsigned char> pixels;
        width = 0;
        height = 0;
        engine_.readOutput(pixels, width, height);
        return pixels;
    }

    Pixel centre() {
        int width = 0;
        int height = 0;
        const std::vector<unsigned char> pixels = bytes(width, height);
        Pixel pixel;
        if (width > 0 && height > 0) {
            const size_t index = (static_cast<size_t>(height / 2) * static_cast<size_t>(width) + static_cast<size_t>(width / 2)) * 4u;
            pixel = Pixel{pixels[index], pixels[index + 1], pixels[index + 2], pixels[index + 3]};
        }
        return pixel;
    }

    double blockMean(int half, double* spread = nullptr) {
        int width = 0;
        int height = 0;
        const std::vector<unsigned char> pixels = bytes(width, height);
        if (width <= 0 || height <= 0) {
            return 0.0;
        }
        double sum = 0.0;
        double squares = 0.0;
        int count = 0;
        for (int y = std::max(0, height / 2 - half); y <= std::min(height - 1, height / 2 + half); ++y) {
            for (int x = std::max(0, width / 2 - half); x <= std::min(width - 1, width / 2 + half); ++x) {
                const double value = static_cast<double>(pixels[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u]);
                sum += value;
                squares += value * value;
                ++count;
            }
        }
        const double mean = count > 0 ? sum / static_cast<double>(count) : 0.0;
        if (spread != nullptr) {
            *spread = count > 0 ? std::sqrt(std::max(0.0, squares / static_cast<double>(count) - mean * mean)) : 0.0;
        }
        return mean;
    }

    void record(const std::string& name, bool passed, const std::string& detail) {
        json item;
        item["name"] = name;
        item["passed"] = passed;
        item["detail"] = detail;
        items_.push_back(std::move(item));
        failed_ += passed ? 0 : 1;
        logLine("Performance self test " + name + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    }

    void skip(const std::string& name, const std::string& reason) {
        json item;
        item["name"] = name;
        item["skipped"] = true;
        item["detail"] = reason;
        items_.push_back(std::move(item));
        ++skipped_;
        logLine("Performance self test " + name + ": not run (" + reason + ")");
    }

    int failed() const { return failed_; }
    int skipped() const { return skipped_; }
    json& items() { return items_; }
    Engine& engine() { return engine_; }
    const fs::path& root() const { return root_; }

private:
    Engine& engine_;
    fs::path root_;
    json items_ = json::array();
    int failed_ = 0;
    int skipped_ = 0;
};

struct Clips {
    int grey = -1;
    int black = -1;
    int bar = -1;
    int red = -1;
    int green = -1;
};

struct FadeEffect {
    const char* name;
    double base;
    const char* key;
};

const FadeEffect kFadeEffects[] = {{"Trails", 0.985, "trails"}, {"Hue Feedback", 0.982, "hue_feedback"}};

double afterCut(Probe& probe, const Clips& clips, const FadeEffect& effect, bool byTime, const FadeSchedule& schedule, double* levelBefore, double* spread = nullptr) {
    probe.reset();
    probe.engine().setFeedbackRateIndependent(byTime);
    probe.effect(0, effect.name, 1.0f, 0.5f, 0.5f, 0.5f);
    probe.place(0, clips.grey);
    probe.steps(20, 1.0 / 60.0);
    if (levelBefore != nullptr) {
        *levelBefore = probe.blockMean(20);
    }
    probe.place(0, clips.black);
    probe.run(schedule);
    const double mean = probe.blockMean(20, spread);
    probe.engine().setFeedbackRateIndependent(false);
    return mean;
}

void testLegacyMatchesModel(Probe& probe, const Clips& clips) {
    for (const FadeEffect& effect : kFadeEffects) {
        double worst = 0.0;
        std::string detail;
        for (const int fps : {30, 60, 120, 144}) {
            double before = 0.0;
            const FadeSchedule schedule = makeFadeSchedule(FadePacing::Steady, fps, 1.0);
            const double measured = afterCut(probe, clips, effect, false, schedule, &before);
            const double model = fadeByFrame(before, effect.base, schedule.frames(), true);
            worst = std::max(worst, std::fabs(measured - model));
            detail += (detail.empty() ? "" : ", ") + std::to_string(fps) + " fps: " + fixed(measured, 1) + " (model " + fixed(model, 1) + ")";
        }
        probe.record(std::string("fade_") + effect.key + "_frame_based_matches_the_model", worst <= 1.0, std::string(effect.name) + " after one second of black, switch off, picture against the per frame model with 8 bit rounding, largest difference " + fixed(worst, 2) + " levels: " + detail);
    }
}

struct PacingCase {
    FadePacing pacing;
    int fps;
};

const PacingCase kPacingCases[] = {
    {FadePacing::Steady, 30}, {FadePacing::Steady, 60}, {FadePacing::Steady, 120}, {FadePacing::Steady, 144},
    {FadePacing::Jitter, 60}, {FadePacing::Jitter, 144}, {FadePacing::Burst, 120}, {FadePacing::Drops, 144},
    {FadePacing::Stutter, 60}, {FadePacing::Stutter, 144},
};

void testTimeBasedPacing(Probe& probe, const Clips& clips) {
    for (const FadeEffect& effect : kFadeEffects) {
        double worstModel = 0.0;
        double worstIdeal = 0.0;
        double lowest = 1e9;
        double highest = -1e9;
        std::string detail;
        for (const PacingCase& item : kPacingCases) {
            double before = 0.0;
            const FadeSchedule schedule = makeFadeSchedule(item.pacing, item.fps, 1.0, 7);
            const double measured = afterCut(probe, clips, effect, true, schedule, &before);
            const double model = fadeByTime(before, effect.base, schedule, true);
            const double ideal = fadeIdeal(before, effect.base, 1.0);
            worstModel = std::max(worstModel, std::fabs(measured - model));
            worstIdeal = std::max(worstIdeal, std::fabs(measured - ideal));
            lowest = std::min(lowest, measured);
            highest = std::max(highest, measured);
            detail += (detail.empty() ? "" : ", ") + std::string(fadePacingName(item.pacing)) + " " + std::to_string(item.fps) + ": " + fixed(measured, 1);
        }
        probe.record(std::string("fade_") + effect.key + "_by_time_equal_for_every_pacing", worstIdeal <= kFadeToleranceLevels, std::string(effect.name) + " one second after the cut with the switch on, ten frame rates and pacings (frames of 0.2 to 4 periods, hitches of 90 ms): " + fixed(lowest, 1) + " to " + fixed(highest, 1) + ", largest distance from the ideal by time " + fixed(worstIdeal, 2) + " levels (tolerance " + fixed(kFadeToleranceLevels, 1) + "): " + detail);
        probe.record(std::string("fade_") + effect.key + "_by_time_matches_the_model", worstModel <= 3.0, std::string(effect.name) + " the same ten runs against the model with 8 bit rounding, largest difference " + fixed(worstModel, 2) + " levels");
    }
}

void testStallIsClamped(Probe& probe, const Clips& clips) {
    for (const FadeEffect& effect : kFadeEffects) {
        double before = 0.0;
        const FadeSchedule schedule = makeFadeSchedule(FadePacing::Stall, 60, 1.0);
        const double measured = afterCut(probe, clips, effect, true, schedule, &before);
        const double model = fadeByTime(before, effect.base, schedule, true);
        const double ideal = fadeIdeal(before, effect.base, 1.0);
        probe.record(std::string("fade_") + effect.key + "_stall_over_100_ms_counts_as_100_ms", std::fabs(measured - model) <= 3.0 && measured - ideal > kFadeToleranceLevels, std::string(effect.name) + ": one frame of 250 ms inside one second of black at 60 fps gives " + fixed(measured, 1) + " (model with the clamp " + fixed(model, 1) + ", ideal by time " + fixed(ideal, 1) + "); the engine passes at most 0.1 s of a frame to the fade, see KI-66");
    }
}

void testTail(Probe& probe, const Clips& clips) {
    const FadeEffect& effect = kFadeEffects[0];
    double values[3] = {0.0, 0.0, 0.0};
    double models[3] = {0.0, 0.0, 0.0};
    const int rates[3] = {30, 60, 144};
    double before = 0.0;
    for (int i = 0; i < 3; ++i) {
        const FadeSchedule schedule = makeFadeSchedule(FadePacing::Steady, rates[i], 3.0);
        values[i] = afterCut(probe, clips, effect, true, schedule, &before);
        models[i] = fadeByTime(before, effect.base, schedule, true);
    }
    const double ideal = fadeIdeal(before, effect.base, 3.0);
    double worst = 0.0;
    for (int i = 0; i < 3; ++i) {
        worst = std::max(worst, std::fabs(values[i] - models[i]));
    }
    probe.record("fade_trails_by_time_tail_depends_on_the_rate_documented", worst <= 3.0 && values[1] - values[2] > 10.0 && values[0] < values[1], "Trails three seconds after the cut with the switch on: " + fixed(values[0], 1) + " at 30 fps, " + fixed(values[1], 1) + " at 60 fps, " + fixed(values[2], 1) + " at 144 fps, ideal by time " + fixed(ideal, 1) + ", model " + fixed(models[0], 1) + ", " + fixed(models[1], 1) + ", " + fixed(models[2], 1) + "; the 8 bit buffer stops the fade at " + fixed(fadeStallLevel(effect.base, 1.0), 0) + " at 60 fps and at " + fixed(fadeStallLevel(effect.base, 2.0), 0) + " at 30 fps, see KI-66");
}

size_t countDifferences(const std::vector<unsigned char>& a, const std::vector<unsigned char>& b, int& largest) {
    largest = 0;
    if (a.size() != b.size()) {
        largest = 255;
        return std::max(a.size(), b.size());
    }
    size_t differing = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        const int delta = std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i]));
        if (delta != 0) {
            ++differing;
            largest = std::max(largest, delta);
        }
    }
    return differing;
}

void testGoldenPicture(Probe& probe, const std::string& renderer) {
    const int plasma = clipIndexByName("Plasma");
    const int trails = effectIndexByName("Trails");
    if (plasma < 0 || trails < 0) {
        probe.record("fade_off_state_is_the_old_picture", false, "Plasma or Trails is not in the library");
        return;
    }
    const double clock = probe.engine().time();
    if (clock != 0.0) {
        probe.skip("fade_off_state_is_the_old_picture", "the engine clock is at " + fixed(clock, 3) + " s and Plasma depends on it, so the picture cannot be compared with the one of a program that was just started");
        return;
    }
    probe.reset();
    Composition scene;
    scene.name = "Empty";
    scene.layers[0].setCell(0, plasma);
    scene.layers[0].activeColumn = 0;
    setEffect(scene.master.fx[0], trails);
    scene.resolution = 0;
    probe.engine().applyComposition(scene);
    probe.engine().setResolutionIndex(0);
    probe.steps(kGoldenSceneFrames, 1.0 / 60.0);
    int width = 0;
    int height = 0;
    const std::vector<unsigned char> picture = probe.bytes(width, height);
    const std::uint64_t hash = fnv64(picture);
    if (renderer != kGoldenRenderer) {
        probe.skip("fade_off_state_is_the_old_picture", std::string("the golden hash was made with the renderer '") + kGoldenRenderer + "' and another renderer or Mesa version can round differently, so it is compared only there; this run reports " + hex64(hash) + " for '" + renderer + "', compare with an older program by scripts/measure_perf_matrix.py compare");
        return;
    }
    probe.record("fade_off_state_is_the_old_picture", !picture.empty() && hash == kGoldenPlasmaTrails, "Plasma with Trails on the master, switch off, " + std::to_string(kGoldenSceneFrames) + " frames of 1/60 s from a started program at " + std::to_string(width) + "x" + std::to_string(height) + ": hash " + hex64(hash) + ", golden value " + hex64(kGoldenPlasmaTrails) + ", the golden value is the hash of the picture of NyrexVJ 0.97.0-dev for the same scene (scripts/measure_perf_matrix.py compare)");
}

std::vector<unsigned char> sequenceBytes(Probe& probe, const Clips& clips, const char* name, bool byTime, int rate) {
    probe.reset();
    probe.engine().setFeedbackRateIndependent(byTime);
    probe.effect(0, name, 1.0f, 0.5f, 0.0f, 0.5f);
    probe.place(0, clips.bar);
    probe.steps(20 * rate / 60, 1.0 / static_cast<double>(rate));
    probe.place(0, clips.black);
    probe.steps(40 * rate / 60, 1.0 / static_cast<double>(rate));
    int width = 0;
    int height = 0;
    std::vector<unsigned char> pixels = probe.bytes(width, height);
    probe.engine().setFeedbackRateIndependent(false);
    return pixels;
}

void testSwitchAtSixtyFps(Probe& probe, const Clips& clips) {
    for (const FadeEffect& effect : kFadeEffects) {
        const std::vector<unsigned char> off = sequenceBytes(probe, clips, effect.name, false, 60);
        const std::vector<unsigned char> on = sequenceBytes(probe, clips, effect.name, true, 60);
        int largest = 0;
        const size_t same = countDifferences(off, on, largest);
        const std::vector<unsigned char> off144 = sequenceBytes(probe, clips, effect.name, false, 144);
        const std::vector<unsigned char> on144 = sequenceBytes(probe, clips, effect.name, true, 144);
        int largest144 = 0;
        const size_t other = countDifferences(off144, on144, largest144);
        probe.record(std::string("fade_") + effect.key + "_switch_on_at_60_fps_is_the_picture_of_the_old_fade", !off.empty() && same == 0 && other > 0, std::string(effect.name) + ", a bar cut to black after 20 and followed for 40 frames of 1/60 s: " + std::to_string(same) + " of " + std::to_string(off.size()) + " values differ between the switch off and on, by up to " + std::to_string(largest) + " levels; the same cut at 144 frames per second differs in " + std::to_string(other) + " values by up to " + std::to_string(largest144) + " levels, so the comparison does see a change");
    }
}

double smootherstep(double t) {
    t = std::clamp(t, 0.0, 1.0);
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

void beginTransition(Probe& probe, const Clips& clips) {
    probe.reset();
    probe.place(0, clips.red);
    probe.steps(3, 1.0 / 60.0);
    probe.engine().comp.layers[0].transitionType = TransitionFade;
    probe.engine().comp.layers[0].transitionSeconds = 1.0f;
    probe.steps(6, 1.0 / 60.0);
    probe.place(0, clips.green, 1);
}

void testLayerTransition(Probe& probe, const Clips& clips) {
    double worst = 0.0;
    std::string detail;
    const PacingCase cases[] = {
        {FadePacing::Steady, 30}, {FadePacing::Steady, 60}, {FadePacing::Steady, 120}, {FadePacing::Steady, 144},
        {FadePacing::Jitter, 60}, {FadePacing::Jitter, 144}, {FadePacing::Burst, 120}, {FadePacing::Drops, 144},
    };
    for (const PacingCase& item : cases) {
        beginTransition(probe, clips);
        const FadeSchedule schedule = makeFadeSchedule(item.pacing, item.fps, 0.5, 11);
        probe.run(schedule);
        const double elapsed = schedule.total() - (schedule.frames() > 0 ? schedule.frameSeconds.front() : 0.0);
        const double progress = smootherstep(elapsed);
        const Pixel pixel = probe.centre();
        const double expectedGreen = 255.0 * progress;
        const double expectedRed = 255.0 * (1.0 - progress);
        const double off = std::max(std::fabs(pixel.r - expectedRed), std::fabs(pixel.g - expectedGreen));
        worst = std::max(worst, off);
        detail += (detail.empty() ? "" : ", ") + std::string(fadePacingName(item.pacing)) + " " + std::to_string(item.fps) + ": (" + std::to_string(pixel.r) + "," + std::to_string(pixel.g) + ")";
    }
    probe.record("layer_transition_halfway_is_the_same_picture_at_every_rate", worst <= 3.0, "a layer transition of 1 s, picture after 0.5 s of frames for eight rates and pacings against the curve of the transition at the time of the last frame, largest difference " + fixed(worst, 2) + " levels, (red, green): " + detail);

    beginTransition(probe, clips);
    probe.steps(3, 1.0 / 60.0);
    const Pixel started = probe.centre();
    probe.run(makeFadeSchedule(FadePacing::Stall, 60, 1.5));
    const Pixel done = probe.centre();
    probe.record("layer_transition_ends_on_time_after_a_long_stall", started.r >= 240 && started.g <= 20 && done.g >= 252 && done.r <= 3, "three frames into the transition the layer still shows (" + std::to_string(started.r) + "," + std::to_string(started.g) + "), after 1.5 s of frames with one of 250 ms it shows (" + std::to_string(done.r) + "," + std::to_string(done.g) + "); the transition is driven by the clock of the engine, which counts the whole frame time");
}

void testBlendIsStatic(Probe& probe, const Clips& clips) {
    std::vector<std::vector<unsigned char>> pictures;
    std::string detail;
    const PacingCase cases[] = {{FadePacing::Steady, 30}, {FadePacing::Steady, 144}, {FadePacing::Jitter, 60}, {FadePacing::Burst, 120}};
    for (const PacingCase& item : cases) {
        probe.reset();
        probe.place(0, clips.bar);
        probe.place(1, clips.grey);
        EffectSlot& slot = probe.engine().comp.layers[1].fx[0];
        const int invert = effectIndexByName("Invert");
        if (invert < 0) {
            probe.record("effect_blend_picture_does_not_depend_on_the_frame_rate", false, "Invert is not in the library");
            return;
        }
        setEffect(slot, invert);
        slot.blend = BlendSoftLight;
        slot.opacity = 0.6f;
        probe.run(makeFadeSchedule(item.pacing, item.fps, 0.4, 3));
        int width = 0;
        int height = 0;
        pictures.push_back(probe.bytes(width, height));
    }
    size_t differing = 0;
    int largest = 0;
    for (size_t i = 1; i < pictures.size(); ++i) {
        int delta = 0;
        differing += countDifferences(pictures[0], pictures[i], delta);
        largest = std::max(largest, delta);
    }
    probe.record("effect_blend_picture_does_not_depend_on_the_frame_rate", !pictures[0].empty() && differing == 0, "Invert with Soft Light at 60 % over a bar, picture after 0.4 s at 30, 144, jittered 60 and bursty 120 frames per second: " + std::to_string(differing) + " values differ, largest " + std::to_string(largest));
}

void testTransformOpacity(Probe& probe, const Clips& clips) {
    std::vector<unsigned char> pictures[2];
    const float opacities[2] = {1.0f, 0.3f};
    for (int i = 0; i < 2; ++i) {
        probe.reset();
        probe.place(0, clips.bar);
        EffectSlot& slot = probe.engine().comp.layers[0].fx[0];
        setEffect(slot, effectIndexByName("Transform"));
        slot.transform.scaleX = 0.5f;
        slot.transform.scaleY = 0.5f;
        slot.opacity = opacities[i];
        probe.steps(4, 1.0 / 60.0);
        int width = 0;
        int height = 0;
        pictures[i] = probe.bytes(width, height);
    }
    int largest = 0;
    const size_t differing = countDifferences(pictures[0], pictures[1], largest);
    probe.record("transform_effect_ignores_its_opacity_documented", !pictures[0].empty() && differing == 0, "a Transform effect at scale 0.5 gives the same picture at opacity 100 % and 30 %: " + std::to_string(differing) + " values differ; the panel does not show the control and a mapped fx/N/opacity has no effect, KI-36 and ADR 0128 open decision");
}

int jsonInt(const json& item, const char* key) {
    return item.contains(key) && item[key].is_number() ? item[key].get<int>() : -1;
}

void testMatrixCell(Probe& probe, const std::string& scenario, const std::string& name) {
    const fs::path output = probe.root() / (name + ".json");
    const std::string spec = "8,60," + scenario + ",540";
    const int code = runSoakTest(probe.engine(), spec, output.string());
    json report;
    try {
        report = json::parse(readText(output));
    } catch (const std::exception&) {
        report = json::object();
    }
    const json cell = report.value("cell", json::object());
    const json work = cell.value("workMs", json::object());
    const int counted = work.value("count", 0);
    if (code == 0 && report.value("finished", false) && counted < 5) {
        probe.skip("matrix_cell_" + name + "_reports_percentiles_and_conditions", "the cell ran but counted only " + std::to_string(counted) + " frames after the 60 frames of warm up, the computer was too slow or too busy for a cell of 8 s; spec " + spec);
        return;
    }
    const bool percentiles = work.contains("p50") && work.contains("p95") && work.contains("p99");
    const bool ordered = percentiles && work["p50"].get<double>() <= work["p95"].get<double>() && work["p95"].get<double>() <= work["p99"].get<double>();
    const json graphics = report.value("conditions", json::object()).value("graphics", json::object());
    const bool named = !graphics.value("renderer", std::string()).empty() && !graphics.value("driver", std::string()).empty() && !graphics.value("validationClass", std::string()).empty();
    const bool gpuHonest = cell.contains("gpuTimer") && cell["gpuTimer"].contains("available") && (!cell["gpuTimer"]["available"].get<bool>() || cell.contains("gpuMs"));
    bool phases = true;
    if (scenario == "layer-transition") {
        const json transitions = cell.value("transitions", json::object());
        phases = jsonInt(transitions, "launches") >= 2 && cell.value("workMsInTransition", json::object()).value("count", 0) > 0 && cell.value("workMsOutsideTransition", json::object()).value("count", 0) > 0;
    }
    probe.record("matrix_cell_" + name + "_reports_percentiles_and_conditions", code == 0 && report.value("scenario", std::string()) == scenario && report.value("resolution", std::string()) == "960x540" && report.value("finished", false) && percentiles && ordered && named && gpuHonest && phases, "soak spec " + spec + ": exit " + std::to_string(code) + ", " + std::to_string(work.value("count", 0)) + " counted frames, p50 " + (work.contains("p50") ? fixed(work["p50"].get<double>(), 2) : std::string("n/a")) + " ms, p95 " + (work.contains("p95") ? fixed(work["p95"].get<double>(), 2) : std::string("n/a")) + " ms, p99 " + (work.contains("p99") ? fixed(work["p99"].get<double>(), 2) : std::string("n/a")) + " ms, GPU timer " + (cell.contains("gpuTimer") && cell["gpuTimer"].value("available", false) ? "available" : "not available") + ", renderer " + graphics.value("renderer", std::string("?")) + " (" + graphics.value("validationClass", std::string("?")) + ")");
}

}

int runPerfSelfTest(Engine& engine, const std::string& outputPath) {
    json report;
    const GLubyte* rendererText = glGetString(GL_RENDERER);
    const std::string renderer = rendererText != nullptr ? reinterpret_cast<const char*>(rendererText) : std::string();
    report["renderer"] = renderer;
    report["note"] = "pictures made on the renderer named above; on a software renderer the numbers show that the code runs, not how a graphics card behaves";
    Probe probe(engine);
    probe.prepare();
    Clips clips;
    clips.grey = probe.add("perf_grey", kGrey);
    clips.black = probe.add("perf_black", kBlack);
    clips.bar = probe.add("perf_bar", kBar);
    clips.red = probe.add("perf_red", kRed);
    clips.green = probe.add("perf_green", kGreen);
    probe.record("clips_found", clips.grey >= 0 && clips.black >= 0 && clips.bar >= 0 && clips.red >= 0 && clips.green >= 0, "the five test clips are in the library");
    if (clips.grey >= 0 && clips.black >= 0 && clips.bar >= 0 && clips.red >= 0 && clips.green >= 0) {
        testGoldenPicture(probe, renderer);
        testLegacyMatchesModel(probe, clips);
        testTimeBasedPacing(probe, clips);
        testStallIsClamped(probe, clips);
        testTail(probe, clips);
        testLayerTransition(probe, clips);
        testBlendIsStatic(probe, clips);
        testTransformOpacity(probe, clips);
        testSwitchAtSixtyFps(probe, clips);
        testMatrixCell(probe, "layer-transition", "layer_transition");
        testMatrixCell(probe, "feedback-time", "feedback_by_time");
    }
    report["checks"] = probe.items();
    report["failed"] = probe.failed();
    report["skipped"] = probe.skipped();
    report["passed"] = probe.failed() == 0;
    probe.finish();
    const std::string text = report.dump(2);
    logLine("Performance self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream out(outputPath);
        out << text << '\n';
    }
    return report["passed"].get<bool>() ? 0 : 1;
}

}
