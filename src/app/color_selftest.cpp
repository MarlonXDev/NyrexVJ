#include "app/color_selftest.hpp"

#include "audio/audio_features.hpp"
#include "core/color_lut.hpp"
#include "core/color_model.hpp"
#include "core/composition.hpp"
#include "core/display_path.hpp"
#include "core/hdr_metadata.hpp"
#include "core/linear_compose.hpp"
#include "core/log.hpp"
#include "media/video_recorder.hpp"
#include "media/video_types.hpp"
#include "render/asset_import.hpp"
#include "render/clip_library.hpp"
#include "render/color_gpu.hpp"
#include "render/color_stage.hpp"
#include "render/display_probe.hpp"
#include "render/engine.hpp"
#include "render/media_player.hpp"
#include "render/shader_source.hpp"
#include "render/video_gpu.hpp"

#include <glad/gl.h>

#include <GLFW/glfw3.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;
using Clock = std::chrono::steady_clock;
namespace fs = std::filesystem;

struct Pixel {
    int r = 0;
    int g = 0;
    int b = 0;
    int a = 0;
};

struct Shot {
    bool ok = false;
    std::vector<unsigned char> pixels;
    int width = 0;
    int height = 0;
    std::string route;
    std::string path;
    std::string error;

    Pixel at(double fx, double fy) const {
        if (width <= 0 || height <= 0) {
            return Pixel{};
        }
        const int x = std::clamp(static_cast<int>(fx * width), 0, width - 1);
        const int y = std::clamp(static_cast<int>(fy * height), 0, height - 1);
        const size_t index = (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u;
        return Pixel{pixels[index], pixels[index + 1], pixels[index + 2], pixels[index + 3]};
    }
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

std::string show(const Pixel& p) {
    return "(" + std::to_string(p.r) + "," + std::to_string(p.g) + "," + std::to_string(p.b) + "," + std::to_string(p.a) + ")";
}

std::string number(double value, int digits = 3) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.*f", digits, value);
    return text;
}

const char* kSolid = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.2, 0.5, 0.8, 1.0); }\n";
const char* kRed = "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0, 0.0, 0.0, 1.0); }\n";
const char* kHalf = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.5, 0.25, 0.0, 0.5); }\n";
const char* kRamp = "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = vec4(uv.x, uv.y, 0.25, 1.0); }\n";

CubeLut makeLut(int size, const char* title, Color3 (*function)(const Color3&)) {
    CubeLut lut;
    lut.size = size;
    lut.title = title;
    const double last = static_cast<double>(size - 1);
    for (int b = 0; b < size; ++b) {
        for (int g = 0; g < size; ++g) {
            for (int r = 0; r < size; ++r) {
                const Color3 out = function({r / last, g / last, b / last});
                lut.rgb.push_back(static_cast<float>(out[0]));
                lut.rgb.push_back(static_cast<float>(out[1]));
                lut.rgb.push_back(static_cast<float>(out[2]));
            }
        }
    }
    return lut;
}

Color3 invertColor(const Color3& c) {
    return {1.0 - c[0], 1.0 - c[1], 1.0 - c[2]};
}

Color3 mixedColor(const Color3& c) {
    return {std::pow(c[0], 1.6) * 0.8 + 0.15 * c[1], 0.5 * c[2] + 0.5 * std::sqrt(c[0]), std::clamp(c[1] * c[1] + 0.3 * c[2], 0.0, 1.0)};
}

class Probe {
public:
    explicit Probe(Engine& engine) : engine_(engine) {}

    Engine& engine() { return engine_; }
    json& summary() { return summary_; }
    json& items() { return items_; }
    int failed() const { return failed_; }
    long long frames() const { return frames_; }

    void record(const std::string& name, bool passed, const std::string& detail) {
        json item;
        item["name"] = name;
        item["passed"] = passed;
        item["detail"] = detail;
        items_.push_back(std::move(item));
        failed_ += passed ? 0 : 1;
        logLine("Colour self test " + name + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    }

    void prepare() {
        root_ = fs::temp_directory_path() / "nyrexvj_color_selftest";
        std::error_code ec;
        fs::remove_all(root_, ec);
        fs::create_directories(root_ / "shaders", ec);
        setDataDirectory(root_.string());
        engine_.comp = Composition{};
        engine_.blackout = false;
        engine_.paused = false;
        engine_.setGpuTiming(false);
        engine_.setResolutionIndex(0);
        for (int l = 0; l < kLayerCount; ++l) {
            engine_.clearLayer(l);
        }
        solid_ = addClip("cs_solid", kSolid);
        red_ = addClip("cs_red", kRed);
        half_ = addClip("cs_half", kHalf);
        ramp_ = addClip("cs_ramp", kRamp);
    }

    void finish() {
        engine_.setColorStage(false, nullptr, 1.0f);
        engine_.setLinearCompose(LinearCompose{});
        engine_.setHdrToSdr(std::nullopt);
        engine_.paused = false;
        reset();
        step(4);
        clearDataDirectory();
        std::error_code ec;
        fs::remove_all(root_, ec);
        rescanLibrary();
        engine_.syncLibrary();
    }

    bool ready() const { return solid_ >= 0 && red_ >= 0 && half_ >= 0 && ramp_ >= 0; }
    int solid() const { return solid_; }
    int red() const { return red_; }
    int half() const { return half_; }
    int ramp() const { return ramp_; }
    const fs::path& root() const { return root_; }

    int addClip(const std::string& stem, const std::string& text) {
        writeText(root_ / "shaders" / (stem + ".glsl"), text);
        rescanLibrary();
        engine_.syncLibrary();
        return clipIndexByName(shaderClipName(stem));
    }

    void step(int count) {
        for (int i = 0; i < count; ++i) {
            engine_.setAudio(virtualAudio(engine_.beat(), engine_.time()));
            engine_.update(1.0 / 60.0);
            engine_.render();
            glFinish();
            ++frames_;
        }
    }

    void reset() {
        engine_.comp = Composition{};
        engine_.setResolutionIndex(0);
        for (int l = 0; l < kLayerCount; ++l) {
            engine_.clearLayer(l);
        }
    }

    void place(int layer, int clip, int column = 0) {
        engine_.comp.layers[static_cast<size_t>(layer)].setCell(static_cast<size_t>(column), clip);
        engine_.trigger(layer, column);
    }

    Shot capture() {
        Shot shot;
        shot.ok = engine_.readOutput(shot.pixels, shot.width, shot.height) && shot.width > 0 && shot.height > 0;
        return shot;
    }

    Shot show(int clip, int frames = 4) {
        reset();
        place(0, clip);
        step(frames);
        return capture();
    }

private:
    Engine& engine_;
    json summary_ = json::object();
    json items_ = json::array();
    int failed_ = 0;
    long long frames_ = 0;
    fs::path root_;
    int solid_ = -1;
    int red_ = -1;
    int half_ = -1;
    int ramp_ = -1;
};

int maxDifference(const Shot& a, const Shot& b) {
    if (a.pixels.size() != b.pixels.size()) {
        return 255;
    }
    int worst = 0;
    for (size_t i = 0; i < a.pixels.size(); ++i) {
        worst = std::max(worst, std::abs(static_cast<int>(a.pixels[i]) - static_cast<int>(b.pixels[i])));
    }
    return worst;
}

bool identical(const Shot& a, const Shot& b) {
    return a.ok && b.ok && a.width == b.width && a.height == b.height && a.pixels.size() == b.pixels.size() && std::memcmp(a.pixels.data(), b.pixels.data(), a.pixels.size()) == 0;
}

int distinctLevels(const Shot& shot, double fy, int channel) {
    std::set<int> levels;
    for (int x = 0; x < shot.width; ++x) {
        const Pixel p = shot.at((x + 0.5) / shot.width, fy);
        levels.insert(channel == 0 ? p.r : (channel == 1 ? p.g : p.b));
    }
    return static_cast<int>(levels.size());
}

void testDepths(Probe& p) {
    Engine& e = p.engine();
    const FramebufferDepth window = measureDefaultFramebuffer();
    p.record("the window frame buffer reports its colour depth", window.ok, describeDepth(window));
    p.summary()["windowDepth"] = describeDepth(window);

    p.step(2);
    const FramebufferDepth master = e.outputDepth();
    p.record("the master picture is 8 bit integer per channel", master.ok && master.red == 8 && master.green == 8 && master.blue == 8 && !master.floating, describeDepth(master));
    p.summary()["masterDepth"] = describeDepth(master);

    RenderTarget half;
    const bool created = half.createFloat(64, 64);
    const FramebufferDepth floating = created ? measureFramebuffer(half.fbo) : FramebufferDepth{};
    half.destroy();
    p.record("the float chain target keeps 16 bit floating point", created && floating.ok && floating.red == 16 && floating.floating, describeDepth(floating));
    p.summary()["floatTargetDepth"] = describeDepth(floating);

    const Shot ramp = p.show(p.ramp());
    const int levels = distinctLevels(ramp, 0.5, 0);
    p.record("a full width ramp has at most 256 levels in the master picture", ramp.ok && levels >= 250 && levels <= 256, std::to_string(levels) + " distinct levels over " + std::to_string(ramp.width) + " pixels");
    p.summary()["rampLevels"] = levels;
}

void testOffState(Probe& p, const Shot& baseline) {
    Engine& e = p.engine();
    p.record("without the colour stage nothing is allocated", e.colorStageBytes() == 0 && !e.colorStageStatus().requested && !e.colorStageActive(), "bytes " + std::to_string(e.colorStageBytes()));

    const CubeLut invert = makeLut(9, "invert", invertColor);
    e.setColorStage(true, &invert, 1.0f);
    p.step(3);
    const bool wasActive = e.colorStageActive();
    e.setColorStage(false, nullptr, 1.0f);
    p.step(3);
    const Shot afterOff = p.show(p.ramp());
    p.record("switching the colour stage on and off leaves the picture bit identical", wasActive && identical(baseline, afterOff) && e.colorStageBytes() == 0, "stage was " + std::string(wasActive ? "active" : "inactive") + ", largest difference " + std::to_string(maxDifference(baseline, afterOff)));

    e.setColorStage(true, nullptr, 1.0f);
    const Shot noLut = p.show(p.ramp());
    p.record("the colour stage without a LUT leaves the picture bit identical", identical(baseline, noLut) && !e.colorStageActive() && e.colorStageStatus().requested, "largest difference " + std::to_string(maxDifference(baseline, noLut)));

    e.setColorStage(true, &invert, 0.0f);
    const Shot zero = p.show(p.ramp());
    p.record("a LUT at strength 0 leaves the picture bit identical", identical(baseline, zero) && !e.colorStageActive(), "largest difference " + std::to_string(maxDifference(baseline, zero)));
    e.setColorStage(false, nullptr, 1.0f);
}

void testLutAccuracy(Probe& p, const Shot& baseline) {
    Engine& e = p.engine();
    const CubeLut identity = makeIdentityLut(17);
    e.setColorStage(true, &identity, 1.0f);
    const Shot same = p.show(p.ramp());
    const int diff = maxDifference(baseline, same);
    const int levels = distinctLevels(same, 0.5, 0);
    p.record("an identity LUT keeps the ramp within one level", e.colorStageActive() && diff <= 1 && levels >= 250, "largest difference " + std::to_string(diff) + ", " + std::to_string(levels) + " levels");
    p.summary()["identityLutMaxDifference"] = diff;

    const CubeLut invert = makeLut(2, "invert", invertColor);
    e.setColorStage(true, &invert, 1.0f);
    const Shot solid = p.show(p.solid());
    const Pixel inverted = solid.at(0.5, 0.5);
    p.record("an inverting LUT turns a solid colour around", std::abs(inverted.r - 204) <= 1 && std::abs(inverted.g - 128) <= 1 && std::abs(inverted.b - 51) <= 1, "got " + show(inverted) + " expected (204,128,51)");
    const Shot invertedRamp = p.show(p.ramp());
    int worst = 0;
    for (int i = 0; i < 64; ++i) {
        const double fx = (i + 0.5) / 64.0;
        const Pixel a = baseline.at(fx, 0.5);
        const Pixel b = invertedRamp.at(fx, 0.5);
        worst = std::max({worst, std::abs(255 - a.r - b.r), std::abs(255 - a.g - b.g), std::abs(255 - a.b - b.b)});
    }
    p.record("an inverting LUT turns the whole ramp around within one level", worst <= 1, "largest difference " + std::to_string(worst));

    const CubeLut mixed = makeLut(33, "mixed", mixedColor);
    e.setColorStage(true, &mixed, 1.0f);
    const Shot graded = p.show(p.ramp());
    int gpuWorst = 0;
    double gpuSum = 0.0;
    int count = 0;
    for (int j = 0; j < 12; ++j) {
        for (int i = 0; i < 16; ++i) {
            const double fx = (i + 0.5) / 16.0;
            const double fy = (j + 0.5) / 12.0;
            const Pixel in = baseline.at(fx, fy);
            const Pixel out = graded.at(fx, fy);
            const Color3 expected = sampleCube(mixed, {in.r / 255.0, in.g / 255.0, in.b / 255.0});
            const int dr = std::abs(out.r - static_cast<int>(std::lround(expected[0] * 255.0)));
            const int dg = std::abs(out.g - static_cast<int>(std::lround(expected[1] * 255.0)));
            const int db = std::abs(out.b - static_cast<int>(std::lround(expected[2] * 255.0)));
            gpuWorst = std::max({gpuWorst, dr, dg, db});
            gpuSum += dr + dg + db;
            count += 3;
        }
    }
    p.record("a 33 point LUT with crossing channels matches the processor model", gpuWorst <= 2, "largest difference " + std::to_string(gpuWorst) + ", mean " + number(gpuSum / std::max(count, 1)) + " levels over 192 pixels");
    p.summary()["mixedLutMaxDifference"] = gpuWorst;

    const CubeParse domain = parseCube("LUT_3D_SIZE 2\nDOMAIN_MIN 0 0 0\nDOMAIN_MAX 0.5 0.5 0.5\n0 0 0\n1 0 0\n0 1 0\n1 1 0\n0 0 1\n1 0 1\n0 1 1\n1 1 1\n");
    bool domainOk = domain.ok;
    int domainWorst = 0;
    if (domainOk) {
        e.setColorStage(true, &domain.lut, 1.0f);
        const Shot clipped = p.show(p.ramp());
        for (int i = 0; i < 64; ++i) {
            const double fx = (i + 0.5) / 64.0;
            const Pixel in = baseline.at(fx, 0.5);
            const Pixel out = clipped.at(fx, 0.5);
            const Color3 expected = sampleCube(domain.lut, {in.r / 255.0, in.g / 255.0, in.b / 255.0});
            domainWorst = std::max(domainWorst, std::abs(out.r - static_cast<int>(std::lround(expected[0] * 255.0))));
        }
    }
    p.record("a LUT with a smaller input domain clips like the processor model", domainOk && domainWorst <= 2, "largest difference " + std::to_string(domainWorst));

    e.setColorStage(true, &invert, 0.5f);
    const Shot half = p.show(p.ramp());
    int halfWorst = 0;
    for (int i = 0; i < 64; ++i) {
        const Pixel out = half.at((i + 0.5) / 64.0, 0.5);
        halfWorst = std::max({halfWorst, std::abs(out.r - 128), std::abs(out.g - 128), std::abs(out.b - 128)});
    }
    p.record("an inverting LUT at half strength gives middle grey", halfWorst <= 2, "largest distance from 128 is " + std::to_string(halfWorst));

    e.setColorStage(false, nullptr, 1.0f);
    const Shot alphaBefore = p.show(p.half());
    e.setColorStage(true, &invert, 1.0f);
    const Shot alphaAfter = p.show(p.half());
    const Pixel a = alphaBefore.at(0.5, 0.5);
    const Pixel b = alphaAfter.at(0.5, 0.5);
    p.record("the LUT leaves the alpha channel alone", a.a == b.a && (a.r != b.r || a.g != b.g || a.b != b.b), "before " + show(a) + " after " + show(b));
    e.setColorStage(false, nullptr, 1.0f);
}

void testLifecycle(Probe& p) {
    Engine& e = p.engine();
    const CubeLut lut = makeLut(33, "mixed", mixedColor);
    e.setColorStage(true, &lut, 1.0f);
    p.step(3);
    const std::uint64_t expected = e.graphOptimizer() ? cubeGpuBytes(33) : colorStageBytes(e.width(), e.height(), 33);
    p.record("the colour stage reports the memory it uses", e.colorStageBytes() == expected && expected > 0, "measured " + std::to_string(e.colorStageBytes()) + " B, planned " + std::to_string(expected) + " B");
    p.summary()["stageBytes33"] = e.colorStageBytes();

    const CubeLut invert = makeLut(2, "invert", invertColor);
    e.setColorStage(true, &invert, 1.0f);
    p.show(p.solid());
    const bool resized = e.setResolutionIndex(1);
    p.place(0, p.solid());
    p.step(4);
    const Shot small = p.capture();
    const Pixel inverted = small.at(0.5, 0.5);
    const std::uint64_t smallBytes = e.graphOptimizer() ? cubeGpuBytes(2) : colorStageBytes(e.width(), e.height(), 2);
    p.record("the colour stage follows a change of the picture size", resized && std::abs(inverted.r - 204) <= 1 && std::abs(inverted.g - 128) <= 1 && std::abs(inverted.b - 51) <= 1 && e.colorStageBytes() == smallBytes, "got " + show(inverted) + " at " + std::to_string(small.width) + "x" + std::to_string(small.height) + ", " + std::to_string(e.colorStageBytes()) + " B");
    e.setResolutionIndex(0);
    p.step(3);

    e.setColorStage(false, nullptr, 1.0f);
    p.step(2);
    p.record("switching the colour stage off frees its memory", e.colorStageBytes() == 0, "bytes " + std::to_string(e.colorStageBytes()));

    CubeLut broken;
    broken.size = 4;
    e.setColorStage(true, &broken, 1.0f);
    p.record("a broken LUT is refused and the picture stays untouched", !e.colorStageActive() && !e.colorStageStatus().error.empty(), "error: " + e.colorStageStatus().error);
    e.setColorStage(false, nullptr, 1.0f);
}

void testTransition(Probe& p) {
    Engine& e = p.engine();
    const CubeLut invert = makeLut(2, "invert", invertColor);
    p.reset();
    p.place(0, p.red());
    e.comp.deckSettings.seconds = 1.5f;
    e.setColorStage(true, &invert, 1.0f);
    p.step(6);
    const Pixel before = p.capture().at(0.5, 0.5);
    const bool started = e.switchDeck(1);
    std::vector<Pixel> samples;
    for (int i = 0; i < 22; ++i) {
        p.step(5);
        samples.push_back(p.capture().at(0.5, 0.5));
    }
    p.step(60);
    const Pixel after = p.capture().at(0.5, 0.5);
    bool channelsHold = true;
    bool rising = true;
    for (size_t i = 0; i < samples.size(); ++i) {
        channelsHold = channelsHold && samples[i].g >= 253 && samples[i].b >= 253;
        rising = rising && (i == 0 || samples[i].r >= samples[i - 1].r - 2);
    }
    const bool passed = started && before.r <= 2 && before.g >= 253 && before.b >= 253 && channelsHold && rising && after.r >= 253 && after.g >= 253 && after.b >= 253 && samples.front().r < samples.back().r;
    p.record("the colour stage is applied after the deck transition", passed, "start " + show(before) + ", first " + show(samples.front()) + ", last " + show(samples.back()) + ", end " + show(after));
    e.switchDeck(0);
    p.step(120);
    e.setColorStage(false, nullptr, 1.0f);
}

struct HarnessCase {
    std::string name;
    HdrToSdr params;
};

double hdrHarness(Probe& p, const HdrToSdr& params, std::string& problem) {
    static const char* kVertex = R"glsl(#version 330 core
void main() {
    vec2 q = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(q * 2.0 - 1.0, 0.0, 1.0);
}
)glsl";
    const std::string fragment = std::string("#version 330 core\n") + colorGlslCommon() + colorGlslHdr() + R"glsl(
uniform vec3 uColor;
out vec4 fragColor;
void main() {
    fragColor = vec4(cmHdrToSdr(uColor), 1.0);
}
)glsl";
    std::string log;
    const GLuint program = buildProgram(kVertex, fragment, &log);
    if (program == 0) {
        problem = log;
        return 1.0;
    }
    RenderTarget target;
    FullscreenTriangle triangle;
    if (!target.createFloat(2, 2)) {
        glDeleteProgram(program);
        problem = "no float target";
        return 1.0;
    }
    triangle.create();
    HdrUniforms uniforms;
    uniforms.bind(program);
    const GLint colorLocation = glGetUniformLocation(program, "uColor");
    std::vector<Color3> inputs;
    for (int i = 0; i <= 20; ++i) {
        const double v = i / 20.0;
        inputs.push_back({v, v, v});
    }
    const std::array<Color3, 14> colours = {{{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}, {1.0, 1.0, 0.0}, {0.0, 1.0, 1.0}, {1.0, 0.0, 1.0}, {0.58, 0.30, 0.10}, {0.90, 0.20, 0.70}, {0.40, 0.55, 0.75}, {0.75, 0.75, 0.30}, {0.20, 0.05, 0.05}, {0.05, 0.30, 0.10}, {0.7, 0.2, 0.0}, {0.3, 0.8, 0.9}}};
    inputs.insert(inputs.end(), colours.begin(), colours.end());
    double worst = 0.0;
    glDisable(GL_BLEND);
    for (const Color3& input : inputs) {
        target.bind();
        glUseProgram(program);
        uniforms.upload(&params);
        glUniform3f(colorLocation, static_cast<float>(input[0]), static_cast<float>(input[1]), static_cast<float>(input[2]));
        triangle.draw();
        float out[4] = {0, 0, 0, 0};
        glReadPixels(0, 0, 1, 1, GL_RGBA, GL_FLOAT, out);
        const Color3 expected = hdrToSdr(input, params);
        for (int c = 0; c < 3; ++c) {
            worst = std::max(worst, std::fabs(static_cast<double>(out[c]) - expected[static_cast<size_t>(c)]));
        }
    }
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    triangle.destroy();
    target.destroy();
    glDeleteProgram(program);
    (void)p;
    return worst;
}

void testHdrShader(Probe& p) {
    std::vector<HarnessCase> cases;
    HdrToSdr pq;
    pq.source = Transfer::Pq;
    cases.push_back({"PQ, soft shoulder", pq});
    HdrToSdr pqFilmic = pq;
    pqFilmic.mapper = ToneMapper::Filmic;
    cases.push_back({"PQ, filmic", pqFilmic});
    HdrToSdr pqDim = pq;
    pqDim.referenceWhite = 100.0;
    pqDim.peak = 4000.0;
    cases.push_back({"PQ, white 100, peak 4000", pqDim});
    HdrToSdr pqP3 = pq;
    pqP3.primaries = Primaries::DisplayP3;
    cases.push_back({"PQ, Display P3 primaries", pqP3});
    HdrToSdr hlg;
    hlg.source = Transfer::Hlg;
    cases.push_back({"HLG, soft shoulder", hlg});
    HdrToSdr hlgPeak = hlg;
    hlgPeak.peak = 600.0;
    hlgPeak.mapper = ToneMapper::Filmic;
    cases.push_back({"HLG, peak 600, filmic", hlgPeak});
    json report = json::object();
    for (const HarnessCase& test : cases) {
        std::string problem;
        const double error = hdrHarness(p, sanitized(test.params), problem);
        report[test.name] = error;
        p.record("the HDR shader matches the processor model: " + test.name, problem.empty() && error <= 0.006, problem.empty() ? "largest difference " + number(error, 5) + " (limit 0.006)" : problem);
    }
    p.summary()["hdrShaderMaxError"] = report;
}

Shot captureVideo(Probe& p, int clip, VideoDecodeMode mode, bool gpuConvert) {
    Engine& e = p.engine();
    Shot shot;
    e.clearLayer(0);
    e.setVideoSettings(mode == VideoDecodeMode::ForceSoftware ? VideoDecodeMode::Auto : VideoDecodeMode::ForceSoftware, true, !gpuConvert);
    p.step(3);
    e.setVideoSettings(mode, true, gpuConvert);
    e.clearLayer(0);
    e.comp.layers[0].cells[0] = clip;
    e.paused = true;
    e.trigger(0, 0);
    const auto start = Clock::now();
    MediaPlayer* player = e.mediaPlayer(clip);
    while (player != nullptr && !player->ready()) {
        p.step(1);
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
        if (player->state() == MediaState::Failed) {
            shot.error = player->error();
            return shot;
        }
        if (Clock::now() - start > std::chrono::seconds(30)) {
            shot.error = "the video did not become ready";
            return shot;
        }
    }
    p.step(4);
    if (player == nullptr || !e.readOutput(shot.pixels, shot.width, shot.height)) {
        shot.error = "the output could not be read";
        return shot;
    }
    shot.route = uploadRouteName(player->uploadRoute());
    shot.path = decodePathName(player->status().path);
    shot.ok = true;
    return shot;
}

struct ModelFit {
    double offLuma = 0.0;
    double onLuma = 0.0;
    int flat = 0;
    int total = 0;
    double fraction = 0.0;
    double meanError = 0.0;
    double meanChange = 0.0;
};

ModelFit fitToModel(const Shot& off, const Shot& on, const HdrToSdr& params) {
    double offLuma = 0.0;
    double onLuma = 0.0;
    int inBand = 0;
    int total = 0;
    double errorSum = 0.0;
    const HdrToSdr used = sanitized(params);
    int flat = 0;
    double changeSum = 0.0;
    for (int j = 0; j < 72; ++j) {
        for (int i = 0; i < 128; ++i) {
            const double fx = (i + 0.5) / 128.0;
            const double fy = (j + 0.5) / 72.0;
            const Pixel a = off.at(fx, fy);
            const Pixel b = on.at(fx, fy);
            offLuma += 0.2126 * a.r + 0.7152 * a.g + 0.0722 * a.b;
            onLuma += 0.2126 * b.r + 0.7152 * b.g + 0.0722 * b.b;
            changeSum += std::abs(b.r - a.r) + std::abs(b.g - a.g) + std::abs(b.b - a.b);
            ++total;
            bool locallyFlat = true;
            for (const std::array<double, 2>& offset : {std::array<double, 2>{-0.4, 0.0}, {0.4, 0.0}, {0.0, -0.4}, {0.0, 0.4}}) {
                const Pixel n = off.at(fx + offset[0] / 128.0, fy + offset[1] / 72.0);
                locallyFlat = locallyFlat && std::abs(n.r - a.r) <= 1 && std::abs(n.g - a.g) <= 1 && std::abs(n.b - a.b) <= 1;
            }
            if (!locallyFlat) {
                continue;
            }
            ++flat;
            std::array<double, 3> low = {1e9, 1e9, 1e9};
            std::array<double, 3> high = {-1e9, -1e9, -1e9};
            std::array<double, 3> centre = {0, 0, 0};
            for (int corner = 0; corner < 8; ++corner) {
                const Color3 input = {(a.r + ((corner & 1) ? 1.0 : -1.0)) / 255.0, (a.g + ((corner & 2) ? 1.0 : -1.0)) / 255.0, (a.b + ((corner & 4) ? 1.0 : -1.0)) / 255.0};
                const Color3 out = hdrToSdr({std::clamp(input[0], 0.0, 1.0), std::clamp(input[1], 0.0, 1.0), std::clamp(input[2], 0.0, 1.0)}, used);
                for (size_t c = 0; c < 3; ++c) {
                    low[c] = std::min(low[c], out[c] * 255.0);
                    high[c] = std::max(high[c], out[c] * 255.0);
                }
            }
            const Color3 mid = hdrToSdr({a.r / 255.0, a.g / 255.0, a.b / 255.0}, used);
            for (size_t c = 0; c < 3; ++c) {
                centre[c] = mid[c] * 255.0;
            }
            const std::array<int, 3> got = {b.r, b.g, b.b};
            bool inside = true;
            for (size_t c = 0; c < 3; ++c) {
                inside = inside && got[c] >= low[c] - 3.0 && got[c] <= high[c] + 3.0;
                errorSum += std::fabs(got[c] - centre[c]);
            }
            inBand += inside ? 1 : 0;
        }
    }
    const double fraction = static_cast<double>(inBand) / std::max(flat, 1);
    offLuma /= std::max(total, 1);
    onLuma /= std::max(total, 1);
    const double meanError = errorSum / std::max(flat * 3, 1);
    const double meanChange = changeSum / std::max(total * 3, 1);
    ModelFit fit;
    fit.offLuma = offLuma;
    fit.onLuma = onLuma;
    fit.flat = flat;
    fit.total = total;
    fit.fraction = fraction;
    fit.meanError = meanError;
    fit.meanChange = meanChange;
    return fit;
}

void testHdrVideo(Probe& p, const std::string& directory, const std::string& file, Transfer source) {
    Engine& e = p.engine();
    const fs::path path = fs::path(directory) / file;
    std::error_code ec;
    if (!fs::exists(path, ec)) {
        p.record("the HDR test clip " + file + " is available", false, "not found in " + directory);
        return;
    }
    importAsset(path.string());
    rescanLibrary();
    e.syncLibrary();
    const std::string stem = path.stem().string();
    const int clip = clipIndexByName(videoClipName(stem));
    if (clip < 0) {
        p.record("the HDR test clip " + file + " is in the library", false, "clip not found");
        return;
    }
    p.record("the HDR test clip " + file + " is in the library", true, "clip " + std::to_string(clip));

    e.setHdrToSdr(std::nullopt);
    const Shot off = captureVideo(p, clip, VideoDecodeMode::Auto, true);
    HdrToSdr params;
    params.source = source;
    params.primaries = Primaries::Rec2020;
    e.setHdrToSdr(sanitized(params));
    const Shot on = captureVideo(p, clip, VideoDecodeMode::Auto, true);
    if (!off.ok || !on.ok || off.pixels.size() != on.pixels.size()) {
        p.record("the HDR video " + file + " renders with and without tone mapping", false, off.ok ? on.error : off.error);
        e.setHdrToSdr(std::nullopt);
        return;
    }
    const ModelFit fit = fitToModel(off, on, params);
    const double offLuma = fit.offLuma;
    const double onLuma = fit.onLuma;
    const int flat = fit.flat;
    const int total = fit.total;
    const double fraction = fit.fraction;
    const double meanError = fit.meanError;
    const double meanChange = fit.meanChange;
    const bool gpuRoute = off.route.find("gpu") != std::string::npos || off.route.find("convert") != std::string::npos;
    p.record("tone mapping changes the picture of " + file, meanChange > 3.0, "mean change " + number(meanChange, 1) + " levels per channel, mean luma without " + number(offLuma, 1) + " and with " + number(onLuma, 1) + ", route " + off.route);
    p.record("the tone mapped picture of " + file + " matches the processor model", flat >= 300 && fraction >= 0.97 && meanError < 2.0, number(fraction * 100.0, 1) + " % of " + std::to_string(flat) + " flat samples (of " + std::to_string(total) + ") inside the quantisation band, mean error " + number(meanError, 2) + " levels");
    p.summary()["hdrClips"][file] = {{"route", off.route}, {"flatSamples", flat}, {"bandFraction", fraction}, {"meanError", meanError}, {"meanChange", meanChange}, {"lumaOff", offLuma}, {"lumaOn", onLuma}, {"gpuRoute", gpuRoute}};

    const Shot software = captureVideo(p, clip, VideoDecodeMode::ForceSoftware, false);
    e.setHdrToSdr(std::nullopt);
    const Shot softwareOff = captureVideo(p, clip, VideoDecodeMode::ForceSoftware, false);
    const bool same = software.ok && softwareOff.ok && maxDifference(software, softwareOff) <= 1;
    p.record("on the processor conversion path the HDR option changes nothing for " + file, same, "largest difference " + std::to_string(software.ok && softwareOff.ok ? maxDifference(software, softwareOff) : -1) + ", route " + software.route);
    p.summary()["hdrClips"][file]["processorPathDifference"] = software.ok && softwareOff.ok ? maxDifference(software, softwareOff) : -1;

    e.paused = false;
    e.setVideoSettings(VideoDecodeMode::Auto, true, true);
    e.clearLayer(0);
}

int importClip(Probe& p, const std::string& directory, const std::string& file, const std::string& what) {
    Engine& e = p.engine();
    const fs::path path = fs::path(directory) / file;
    std::error_code ec;
    if (!fs::exists(path, ec)) {
        p.record("the " + what + " test clip " + file + " is available", false, "not found in " + directory);
        return -1;
    }
    importAsset(path.string());
    rescanLibrary();
    e.syncLibrary();
    const int clip = clipIndexByName(videoClipName(path.stem().string()));
    p.record("the " + what + " test clip " + file + " is in the library", clip >= 0, clip >= 0 ? "clip " + std::to_string(clip) : "clip not found");
    return clip;
}

json testFilePeak(Probe& p, int clip, const std::string& file, Transfer source, double filePeak, double settingPeak, int minimumChange) {
    Engine& e = p.engine();
    HdrToSdr setting;
    setting.source = source;
    setting.peak = settingPeak;
    HdrToSdr typed;
    typed.source = source;
    typed.peak = filePeak;
    HdrToSdr following;
    following.source = source;
    following.peak = settingPeak;
    following.followMetadata = true;

    e.setHdrToSdr(std::nullopt);
    const Shot flat = captureVideo(p, clip, VideoDecodeMode::Auto, true);
    e.setHdrToSdr(sanitized(setting));
    const Shot fromSetting = captureVideo(p, clip, VideoDecodeMode::Auto, true);
    VideoStatus status;
    if (MediaPlayer* player = e.mediaPlayer(clip)) {
        status = player->status();
    }
    e.setHdrToSdr(sanitized(typed));
    const Shot fromTyped = captureVideo(p, clip, VideoDecodeMode::Auto, true);
    e.setHdrToSdr(sanitized(following));
    const Shot fromFile = captureVideo(p, clip, VideoDecodeMode::Auto, true);
    if (!flat.ok || !fromSetting.ok || !fromTyped.ok || !fromFile.ok) {
        p.record("the clip " + file + " renders in all four states", false, flat.error + fromSetting.error + fromTyped.error + fromFile.error);
        e.setHdrToSdr(std::nullopt);
        return json::object();
    }
    p.record("the decoder reads the light level of " + file + " and the status shows it", status.hdr.hasContentLight && static_cast<double>(status.hdr.maxCll) == filePeak && status.hdr.maxFall > 0 && hdrContentPeakNits(status.hdr) == filePeak, "MaxCLL " + std::to_string(status.hdr.maxCll) + ", MaxFALL " + std::to_string(status.hdr.maxFall) + ", mastering " + (status.hdr.hasMasteringLuminance ? formatNits(status.hdr.masteringMinNits) + " to " + formatNits(status.hdr.masteringMaxNits) + " nit" : std::string("none")) + ", summary " + hdrSummaryText(status.transfer, status.primariesCode, status.hdr));
    const ModelFit settingFit = fitToModel(flat, fromSetting, setting);
    p.record("with the peak from the file switched off the picture of " + file + " matches the processor model with the peak setting", settingFit.flat >= 300 && settingFit.fraction >= 0.97 && settingFit.meanError < 2.0, number(settingFit.fraction * 100.0, 1) + " % of " + std::to_string(settingFit.flat) + " flat samples inside the band, mean error " + number(settingFit.meanError, 2) + " levels, peak setting " + number(settingPeak, 0));
    const ModelFit fileFit = fitToModel(flat, fromFile, typed);
    p.record("with the peak from the file switched on the picture of " + file + " matches the processor model with MaxCLL as the peak", fileFit.flat >= 300 && fileFit.fraction >= 0.97 && fileFit.meanError < 2.0, number(fileFit.fraction * 100.0, 1) + " % of " + std::to_string(fileFit.flat) + " flat samples inside the band, mean error " + number(fileFit.meanError, 2) + " levels, peak " + number(filePeak, 0));
    const int againstTyped = maxDifference(fromFile, fromTyped);
    const int againstSetting = maxDifference(fromFile, fromSetting);
    p.record("taking the peak from " + file + " gives the same picture as typing that peak into the setting", againstTyped == 0, "largest difference " + std::to_string(againstTyped));
    p.record("taking the peak from " + file + " replaces the peak setting for that clip", againstSetting >= minimumChange, "largest difference " + std::to_string(againstSetting) + " levels between the file peak " + number(filePeak, 0) + " and the setting " + number(settingPeak, 0) + ", at least " + std::to_string(minimumChange) + " expected");
    return {{"peakFromFileOffFlatSamples", settingFit.flat}, {"peakFromFileOffFraction", settingFit.fraction}, {"peakFromFileOffMeanError", settingFit.meanError}, {"peakFromFileOnFraction", fileFit.fraction}, {"peakFromFileOnMeanError", fileFit.meanError}, {"fileVersusTypedPeak", againstTyped}, {"fileVersusSetting", againstSetting}, {"summary", hdrSummaryText(status.transfer, status.primariesCode, status.hdr)}};
}

void testHdrMetadataVideo(Probe& p, const std::string& directory) {
    Engine& e = p.engine();
    const int tagged = importClip(p, directory, "test_hdr_pq_meta.mp4", "HDR metadata");
    const int hlgTagged = importClip(p, directory, "test_hdr_hlg_meta.mp4", "HLG metadata");
    const int bt709 = importClip(p, directory, "test_hdr_pq_709.mp4", "BT.709 PQ");
    if (tagged < 0 || hlgTagged < 0 || bt709 < 0) {
        return;
    }
    json report = json::object();
    HdrToSdr fixed;
    HdrToSdr following;
    following.followMetadata = true;

    report["metadataClip"] = testFilePeak(p, tagged, "test_hdr_pq_meta.mp4", Transfer::Pq, 900.0, 4000.0, 1);
    report["hlgMetadataClip"] = testFilePeak(p, hlgTagged, "test_hdr_hlg_meta.mp4", Transfer::Hlg, 500.0, 1000.0, 3);

    e.setHdrToSdr(std::nullopt);
    const Shot flat709 = captureVideo(p, bt709, VideoDecodeMode::Auto, true);
    e.setHdrToSdr(sanitized(fixed));
    const Shot treated2020 = captureVideo(p, bt709, VideoDecodeMode::Auto, true);
    VideoStatus status709;
    if (MediaPlayer* player = e.mediaPlayer(bt709)) {
        status709 = player->status();
    }
    e.setHdrToSdr(sanitized(following));
    const Shot treated709 = captureVideo(p, bt709, VideoDecodeMode::Auto, true);
    if (!flat709.ok || !treated2020.ok || !treated709.ok) {
        p.record("the BT.709 PQ clip renders in all three states", false, flat709.error + treated2020.error + treated709.error);
        e.setHdrToSdr(std::nullopt);
        return;
    }
    p.record("a clip tagged BT.709 with PQ has no HDR metadata and reports its primaries", status709.primariesCode == 1 && !status709.hdr.known() && status709.transfer == "PQ", "primaries code " + std::to_string(status709.primariesCode) + ", metadata " + (status709.hdr.known() ? "present" : "none"));
    HdrToSdr as2020 = fixed;
    HdrToSdr as709 = fixed;
    as709.primaries = Primaries::Rec709;
    const ModelFit fit2020 = fitToModel(flat709, treated2020, as2020);
    const ModelFit fit709 = fitToModel(flat709, treated709, as709);
    const ModelFit crossFit = fitToModel(flat709, treated709, as2020);
    p.record("with the file switch off a BT.709 PQ clip is still treated as BT.2020, as before", fit2020.flat >= 300 && fit2020.fraction >= 0.97 && fit2020.meanError < 2.0, number(fit2020.fraction * 100.0, 1) + " % of " + std::to_string(fit2020.flat) + " flat samples inside the band, mean error " + number(fit2020.meanError, 2) + " levels");
    p.record("with the file switch on a BT.709 PQ clip matches the processor model with BT.709 primaries", fit709.flat >= 300 && fit709.fraction >= 0.97 && fit709.meanError < 2.0, number(fit709.fraction * 100.0, 1) + " % of " + std::to_string(fit709.flat) + " flat samples inside the band, mean error " + number(fit709.meanError, 2) + " levels");
    const int primariesDifference = maxDifference(treated709, treated2020);
    p.record("the BT.709 primaries change the picture of that clip and the BT.2020 model does not describe it", primariesDifference >= 3 && crossFit.meanError > fit709.meanError + 0.2, "largest difference " + std::to_string(primariesDifference) + " levels, mean error against the BT.2020 model " + number(crossFit.meanError, 2) + " against the BT.709 model " + number(fit709.meanError, 2));
    report["bt709Clip"] = {{"treatedAs2020Fraction", fit2020.fraction}, {"treatedAs709Fraction", fit709.fraction}, {"treatedAs709MeanError", fit709.meanError}, {"treatedAs709AgainstBt2020MeanError", crossFit.meanError}, {"largestDifference", primariesDifference}};

    const Shot processorOn = captureVideo(p, tagged, VideoDecodeMode::ForceSoftware, false);
    e.setHdrToSdr(std::nullopt);
    const Shot processorOff = captureVideo(p, tagged, VideoDecodeMode::ForceSoftware, false);
    const int processorDifference = processorOn.ok && processorOff.ok ? maxDifference(processorOn, processorOff) : -1;
    p.record("on the processor conversion path the peak from the file changes nothing", processorOn.ok && processorOff.ok && processorDifference <= 1, "largest difference " + std::to_string(processorDifference) + ", route " + processorOn.route);
    report["processorPathDifference"] = processorDifference;
    p.summary()["hdrMetadata"] = report;

    e.paused = false;
    e.setVideoSettings(VideoDecodeMode::Auto, true, true);
    e.clearLayer(0);
}

void testSdrVideoUnchanged(Probe& p, const std::string& directory, const std::string& file) {
    Engine& e = p.engine();
    const fs::path path = fs::path(directory) / file;
    std::error_code ec;
    if (!fs::exists(path, ec)) {
        p.record("the SDR test clip " + file + " is available", false, "not found in " + directory);
        return;
    }
    importAsset(path.string());
    rescanLibrary();
    e.syncLibrary();
    const int clip = clipIndexByName(videoClipName(path.stem().string()));
    if (clip < 0) {
        p.record("the SDR test clip " + file + " is in the library", false, "clip not found");
        return;
    }
    e.setHdrToSdr(std::nullopt);
    const Shot off = captureVideo(p, clip, VideoDecodeMode::Auto, true);
    e.setHdrToSdr(sanitized(HdrToSdr{}));
    const Shot on = captureVideo(p, clip, VideoDecodeMode::Auto, true);
    e.setHdrToSdr(std::nullopt);
    const bool same = off.ok && on.ok && identical(off, on);
    p.record("the HDR option leaves an SDR video bit identical: " + file, same, same ? "route " + off.route + ", no pixel differs" : (off.ok && on.ok ? "largest difference " + std::to_string(maxDifference(off, on)) : "capture failed"));
    e.paused = false;
    e.setVideoSettings(VideoDecodeMode::Auto, true, true);
    e.clearLayer(0);
}

double frameMs(Probe& p, int frames) {
    p.step(10);
    const auto begin = Clock::now();
    p.step(frames);
    return std::chrono::duration<double, std::milli>(Clock::now() - begin).count() / std::max(frames, 1);
}

struct LinearLayerSpec {
    int clip = -1;
    Color3 encoded{};
    double opacity = 1.0;
    int blend = BlendNormal;
};

struct LinearScene {
    const char* name = "";
    std::vector<LinearLayerSpec> layers;
    LinearTone tone = LinearTone::Clip;
    double peak = 4.0;
};

Color3 modelOfScene(const LinearScene& scene) {
    Color3 back{0.0, 0.0, 0.0};
    for (const LinearLayerSpec& layer : scene.layers) {
        back = compositeOnto(back, layer.encoded, 1.0, layer.opacity, layer.blend);
    }
    return encodeForOutput(back, scene.tone, scene.peak);
}

void applyScene(Probe& p, const LinearScene& scene) {
    p.reset();
    for (size_t i = 0; i < scene.layers.size(); ++i) {
        const LinearLayerSpec& spec = scene.layers[i];
        p.place(static_cast<int>(i), spec.clip);
        Layer& layer = p.engine().comp.layers[i];
        layer.opacity = static_cast<float>(spec.opacity);
        layer.blend = spec.blend;
    }
}

int largestChannelError(const Pixel& pixel, const Color3& model) {
    const double expected[3] = {model[0] * 255.0, model[1] * 255.0, model[2] * 255.0};
    const int got[3] = {pixel.r, pixel.g, pixel.b};
    int worst = 0;
    for (int i = 0; i < 3; ++i) {
        worst = std::max(worst, static_cast<int>(std::lround(std::fabs(got[i] - expected[i]))));
    }
    return worst;
}

std::string pixelText(const Pixel& pixel) {
    return std::to_string(pixel.r) + "," + std::to_string(pixel.g) + "," + std::to_string(pixel.b);
}

std::string colorText(const Color3& color) {
    return number(color[0] * 255.0, 1) + "," + number(color[1] * 255.0, 1) + "," + number(color[2] * 255.0, 1);
}

void setLinear(Engine& e, bool enabled, LinearTone tone = LinearTone::Clip, double peak = 4.0) {
    LinearCompose settings;
    settings.enabled = enabled;
    settings.tone = tone;
    settings.peak = peak;
    e.setLinearCompose(settings);
}

void testLinearOffState(Probe& p, const Shot& baseline) {
    Engine& e = p.engine();
    p.record("without linear light nothing is allocated", e.linearBytes() == 0 && !e.linearProgramsBuilt() && !e.linearComposeStatus().requested && e.linearComposeStatus().framesLinear == 0 && e.linearComposeStatus().framesFallback == 0, "bytes " + std::to_string(e.linearBytes()));

    setLinear(e, true);
    p.step(3);
    const bool wasReady = e.linearComposeStatus().ready && e.linearProgramsBuilt();
    const std::uint64_t held = e.linearBytes();
    setLinear(e, false);
    p.step(3);
    const Shot afterOff = p.show(p.ramp());
    p.record("switching linear light on and off leaves the picture bit identical", wasReady && identical(baseline, afterOff) && e.linearBytes() == 0 && !e.linearProgramsBuilt(), "ready " + std::string(wasReady ? "yes" : "no") + ", largest difference " + std::to_string(maxDifference(baseline, afterOff)));
    p.summary()["linearBytes"] = held;
    p.summary()["linearPicture"] = std::to_string(e.width()) + "x" + std::to_string(e.height());
    p.record("linear light holds exactly two 16 bit float pictures", held == linearComposeBytes(e.width(), e.height()) && held > 0, std::to_string(held) + " bytes for " + std::to_string(e.width()) + "x" + std::to_string(e.height()));
}

void testLinearRamp(Probe& p, const Shot& baseline) {
    Engine& e = p.engine();
    setLinear(e, true);
    const Shot linear = p.show(p.ramp());
    const int difference = maxDifference(baseline, linear);
    const Engine::LinearComposeStatus& status = e.linearComposeStatus();
    p.record("an opaque layer comes out of linear light within one level of the normal path", linear.ok && difference <= 1 && status.framesLinear > 0, "largest difference " + std::to_string(difference) + " levels, " + std::to_string(status.framesLinear) + " pictures in linear light");
    p.summary()["linearRampDifference"] = difference;
    setLinear(e, false);
}

void testDeepCompose(Probe& p, const Shot& baseline) {
    Engine& e = p.engine();
    e.setDeepCompose(true);
    p.step(3);
    const Shot deep = p.show(p.ramp());
    const int difference = maxDifference(baseline, deep);
    p.record("16 bit composition keeps an opaque layer within one level of 8 bit", e.deepCompose() && deep.ok && difference <= 1, "largest difference " + std::to_string(difference) + " levels");
    e.setDeepCompose(false);
    p.step(3);
    const Shot back = p.show(p.ramp());
    p.record("switching 16 bit composition off gives the 8 bit picture again", !e.deepCompose() && identical(baseline, back), "largest difference " + std::to_string(maxDifference(baseline, back)));
    p.summary()["deepComposeDifference"] = difference;
}

void testLinearScenes(Probe& p) {
    Engine& e = p.engine();
    const int a = p.addClip("cs_lin_a", "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.2, 0.6, 0.8, 1.0); }\n");
    const int b = p.addClip("cs_lin_b", "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.4, 0.2, 0.6, 1.0); }\n");
    const Color3 colorA{51.0 / 255.0, 153.0 / 255.0, 204.0 / 255.0};
    const Color3 colorB{102.0 / 255.0, 51.0 / 255.0, 153.0 / 255.0};
    const Color3 colorRed{1.0, 0.0, 0.0};
    p.record("the test clips for linear light are in the library", a >= 0 && b >= 0 && p.red() >= 0, "clips " + std::to_string(a) + ", " + std::to_string(b));
    if (a < 0 || b < 0) {
        return;
    }

    std::vector<LinearScene> scenes;
    scenes.push_back({"normal over normal at 50 percent", {{a, colorA, 1.0, BlendNormal}, {b, colorB, 0.5, BlendNormal}}});
    scenes.push_back({"a fade to 50 percent over black", {{a, colorA, 0.5, BlendNormal}}});
    scenes.push_back({"add at 50 percent", {{a, colorA, 1.0, BlendNormal}, {p.red(), colorRed, 0.5, BlendAdd}}});
    scenes.push_back({"add that goes above white, clipped", {{a, colorA, 1.0, BlendNormal}, {a, colorA, 1.0, BlendAdd}}, LinearTone::Clip, 4.0});
    scenes.push_back({"add that goes above white, soft shoulder", {{a, colorA, 1.0, BlendNormal}, {a, colorA, 1.0, BlendAdd}}, LinearTone::Shoulder, 4.0});
    scenes.push_back({"add that goes above white, filmic", {{a, colorA, 1.0, BlendNormal}, {a, colorA, 1.0, BlendAdd}, {b, colorB, 1.0, BlendAdd}}, LinearTone::Filmic, 8.0});
    scenes.push_back({"screen at 70 percent", {{a, colorA, 1.0, BlendNormal}, {b, colorB, 0.7, BlendScreen}}});
    scenes.push_back({"multiply at 60 percent", {{a, colorA, 1.0, BlendNormal}, {b, colorB, 0.6, BlendMultiply}}});
    scenes.push_back({"three layers with add and normal", {{b, colorB, 1.0, BlendNormal}, {a, colorA, 0.4, BlendAdd}, {p.red(), colorRed, 0.3, BlendNormal}}});

    json list = json::array();
    for (const LinearScene& scene : scenes) {
        applyScene(p, scene);
        setLinear(e, false);
        p.step(3);
        const Shot normal = p.capture();
        setLinear(e, true, scene.tone, scene.peak);
        p.step(3);
        const Shot linear = p.capture();
        setLinear(e, false);
        const Pixel pixel = linear.at(0.5, 0.5);
        const Pixel normalPixel = normal.at(0.5, 0.5);
        const Color3 model = modelOfScene(scene);
        const int error = largestChannelError(pixel, model);
        const bool uniform = linear.ok && largestChannelError(linear.at(0.1, 0.9), model) <= 2 && largestChannelError(linear.at(0.9, 0.1), model) <= 2;
        p.record(std::string("linear light: ") + scene.name + " matches the model", linear.ok && error <= 2 && uniform, "picture " + pixelText(pixel) + ", model " + colorText(model) + ", normal path " + pixelText(normalPixel) + ", largest error " + std::to_string(error));
        json entry;
        entry["scene"] = scene.name;
        entry["linear"] = pixelText(pixel);
        entry["model"] = colorText(model);
        entry["normalPath"] = pixelText(normalPixel);
        entry["error"] = error;
        list.push_back(std::move(entry));
    }
    p.summary()["linearScenes"] = list;

    const LinearScene bright{"bright", {{a, colorA, 1.0, BlendNormal}, {a, colorA, 1.0, BlendAdd}}};
    applyScene(p, bright);
    setLinear(e, true, LinearTone::Clip);
    p.step(3);
    const Pixel clipped = p.capture().at(0.5, 0.5);
    setLinear(e, true, LinearTone::Shoulder, 4.0);
    p.step(3);
    const Pixel shoulder = p.capture().at(0.5, 0.5);
    setLinear(e, false);
    p.record("the soft shoulder keeps the colour balance that clipping destroys", clipped.b == 255 && shoulder.g < clipped.g && shoulder.b >= 250, "clipped " + pixelText(clipped) + ", soft shoulder " + pixelText(shoulder));
}

void testLinearFallback(Probe& p) {
    Engine& e = p.engine();
    p.reset();
    p.place(0, p.ramp());
    e.comp.layers[0].bus = MixBus::A;
    setLinear(e, false);
    p.step(3);
    const Shot normal = p.capture();
    setLinear(e, true);
    p.step(1);
    const unsigned long long before = e.linearComposeStatus().framesFallback;
    p.step(3);
    const Shot mixed = p.capture();
    const unsigned long long counted = e.linearComposeStatus().framesFallback - before;
    p.record("while a bus mixes, linear light steps aside and counts it", counted >= 3 && identical(normal, mixed), std::to_string(counted) + " pictures counted as normal path, largest difference " + std::to_string(maxDifference(normal, mixed)));
    p.reset();
    setLinear(e, true);
    p.place(0, p.ramp());
    p.step(3);
    const unsigned long long linearBefore = e.linearComposeStatus().framesLinear;
    p.step(3);
    p.record("without a mix the pictures are made in linear light", e.linearComposeStatus().framesLinear - linearBefore >= 3, std::to_string(e.linearComposeStatus().framesLinear - linearBefore) + " of 3 pictures");
    setLinear(e, false);
    p.reset();
}

void testLinearResize(Probe& p) {
    Engine& e = p.engine();
    p.reset();
    p.place(0, p.ramp());
    setLinear(e, true);
    p.step(3);
    const std::uint64_t first = e.linearBytes();
    const int before = e.comp.resolution;
    e.setResolutionIndex(before == 0 ? 1 : 0);
    p.step(3);
    const std::uint64_t second = e.linearBytes();
    const bool resized = second == linearComposeBytes(e.width(), e.height()) && second > 0;
    e.setResolutionIndex(before);
    p.step(3);
    const bool back = e.linearBytes() == first;
    setLinear(e, false);
    p.step(2);
    p.record("the float pictures follow a change of the picture size and are freed again", resized && back && e.linearBytes() == 0, std::to_string(first) + " then " + std::to_string(second) + " bytes, then " + std::to_string(e.linearBytes()) + " after switching off");
}

struct FrameSpread {
    double mean = 0.0;
    double p50 = 0.0;
    double p95 = 0.0;
    double p99 = 0.0;
};

FrameSpread frameSpread(Probe& p, int frames) {
    p.step(10);
    std::vector<double> times;
    times.reserve(static_cast<size_t>(frames));
    for (int i = 0; i < frames; ++i) {
        const auto begin = Clock::now();
        p.step(1);
        times.push_back(std::chrono::duration<double, std::milli>(Clock::now() - begin).count());
    }
    FrameSpread spread;
    if (times.empty()) {
        return spread;
    }
    double sum = 0.0;
    for (double value : times) {
        sum += value;
    }
    std::sort(times.begin(), times.end());
    const auto at = [&times](double fraction) {
        return times[std::min(times.size() - 1, static_cast<size_t>(fraction * static_cast<double>(times.size())))];
    };
    spread.mean = sum / static_cast<double>(times.size());
    spread.p50 = at(0.50);
    spread.p95 = at(0.95);
    spread.p99 = at(0.99);
    return spread;
}

json spreadJson(const FrameSpread& spread) {
    json value;
    value["mean"] = spread.mean;
    value["p50"] = spread.p50;
    value["p95"] = spread.p95;
    value["p99"] = spread.p99;
    return value;
}

void benchmarkLinearAt(Probe& p, int resolution, int frames, json& list) {
    Engine& e = p.engine();
    p.reset();
    e.setResolutionIndex(resolution);
    for (int l = 0; l < 4; ++l) {
        p.place(l, p.ramp());
        e.comp.layers[static_cast<size_t>(l)].opacity = 0.7f;
        e.comp.layers[static_cast<size_t>(l)].blend = l == 2 ? BlendAdd : BlendNormal;
    }
    setLinear(e, false);
    const FrameSpread off = frameSpread(p, frames);
    setLinear(e, true, LinearTone::Clip);
    const FrameSpread clip = frameSpread(p, frames);
    const std::uint64_t held = e.linearBytes();
    setLinear(e, true, LinearTone::Filmic, 8.0);
    const FrameSpread filmic = frameSpread(p, frames);
    setLinear(e, false);
    const FrameSpread offAgain = frameSpread(p, frames);
    json result;
    result["frames"] = frames;
    result["picture"] = std::to_string(e.width()) + "x" + std::to_string(e.height());
    result["layers"] = 4;
    result["off"] = spreadJson(off);
    result["linearClip"] = spreadJson(clip);
    result["linearFilmic"] = spreadJson(filmic);
    result["offAgain"] = spreadJson(offAgain);
    result["overheadClipMs"] = clip.mean - (off.mean + offAgain.mean) / 2.0;
    result["overheadFilmicMs"] = filmic.mean - (off.mean + offAgain.mean) / 2.0;
    result["linearBytes"] = held;
    result["note"] = "CPU frame times of the whole program on the software OpenGL renderer of this machine, not a graphics card number";
    list.push_back(result);
    p.record("linear light costs a measurable and bounded amount of frame time at " + result["picture"].get<std::string>(), clip.mean > 0.0 && filmic.mean > 0.0 && clip.mean < 4000.0 && filmic.mean < 4000.0 && std::fabs(offAgain.mean - off.mean) < std::max(off.mean, 1.0) && held == linearComposeBytes(e.width(), e.height()), "mean without " + number(off.mean, 2) + " ms (p95 " + number(off.p95, 2) + ", p99 " + number(off.p99, 2) + "), linear clip " + number(clip.mean, 2) + " ms (p95 " + number(clip.p95, 2) + ", p99 " + number(clip.p99, 2) + "), linear filmic " + number(filmic.mean, 2) + " ms (p95 " + number(filmic.p95, 2) + ", p99 " + number(filmic.p99, 2) + "), without again " + number(offAgain.mean, 2) + " ms, " + std::to_string(held) + " bytes held, 4 layers, software OpenGL");
}

void benchmarkLinear(Probe& p, int frames) {
    json list = json::array();
    benchmarkLinearAt(p, 0, frames, list);
    benchmarkLinearAt(p, 2, frames, list);
    p.summary()["linearBenchmark"] = list;
    p.reset();
}

void testDisplayPath(Probe& p) {
    const DisplayPath path = readDisplayPath();
    json main;
    main["renderer"] = path.renderer;
    main["depth"] = describeDisplayDepth(path);
    main["verdict"] = displayPathVerdict(path);
    main["extensions"] = describeDisplayExtensions(path);
    p.summary()["displayPath"] = main;
    p.record("the main window reports its format and the extensions of the driver", path.contextKnown && path.depthMeasured, "format " + describeDisplayDepth(path) + ", verdict " + displayPathVerdict(path) + ", extensions " + describeDisplayExtensions(path));

    const DisplayDepthRequest request = requestDisplayDepth(glfwGetCurrentContext(), 10);
    json asked;
    asked["windowCreated"] = request.windowCreated;
    asked["depth"] = describeDisplayDepth(request.path);
    asked["verdict"] = displayPathVerdict(request.path);
    asked["tenBitMeasured"] = tenBitMeasured(request.path);
    asked["note"] = "a request for 10 bits per channel; only the reported format counts, not the request";
    p.summary()["tenBitRequest"] = asked;
    p.record("a window asked for 10 bits per channel reports what it really got", !request.windowCreated || request.path.depthMeasured, request.windowCreated ? "got " + describeDisplayDepth(request.path) + ", " + displayPathVerdict(request.path) : std::string("the driver did not create such a window"));
    GLFWwindow* current = glfwGetCurrentContext();
    p.record("the main context is current again after the request", current != nullptr, "context restored");
}

bool makeFloat32Target(RenderTarget& target, int width, int height) {
    if (!target.createFloat(width, height)) {
        return false;
    }
    glBindTexture(GL_TEXTURE_2D, target.texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
    glBindTexture(GL_TEXTURE_2D, 0);
    target.bytesPerPixel = 16;
    glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return complete;
}

const char* kFullscreenVertex = R"glsl(#version 330 core
void main() {
    vec2 q = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(q * 2.0 - 1.0, 0.0, 1.0);
}
)glsl";

struct RampResult {
    bool ok = false;
    std::string problem;
    std::vector<float> values;
};

RampResult renderRamp(const std::string& functionBody, int width) {
    RampResult result;
    const std::string fragment = std::string("#version 330 core\n") + colorGlslCommon() + colorGlslHdr() + "out vec4 fragColor;\n" + functionBody + "\nvoid main() {\n    float x = float(int(gl_FragCoord.x)) / " + std::to_string(width - 1) + ".0;\n    fragColor = rampFunction(x);\n}\n";
    std::string log;
    const GLuint program = buildProgram(kFullscreenVertex, fragment, &log);
    if (program == 0) {
        result.problem = log;
        return result;
    }
    RenderTarget target;
    FullscreenTriangle triangle;
    if (!makeFloat32Target(target, width, 1)) {
        target.destroy();
        glDeleteProgram(program);
        result.problem = "no 32 bit float target";
        return result;
    }
    triangle.create();
    target.bind();
    glDisable(GL_BLEND);
    glUseProgram(program);
    triangle.draw();
    result.values.assign(static_cast<size_t>(width) * 4, 0.0f);
    glReadPixels(0, 0, width, 1, GL_RGBA, GL_FLOAT, result.values.data());
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    triangle.destroy();
    target.destroy();
    glDeleteProgram(program);
    result.ok = true;
    return result;
}

double rampInput(int index, int width) {
    return static_cast<double>(static_cast<float>(index) / static_cast<float>(width - 1));
}

struct RampError {
    double worst = 0.0;
    int where = 0;
};

template <class F>
RampError compareChannel(const RampResult& result, int channel, int width, F&& reference, double floor) {
    RampError error;
    for (int i = 0; i < width; ++i) {
        const double expected = reference(rampInput(i, width));
        const double got = static_cast<double>(result.values[static_cast<size_t>(i) * 4 + static_cast<size_t>(channel)]);
        const double difference = std::fabs(got - expected) / std::max(std::fabs(expected), floor);
        if (difference > error.worst) {
            error.worst = difference;
            error.where = i;
        }
    }
    return error;
}

void testTransferShaders(Probe& p) {
    constexpr int kWidth = 1024;
    const RampResult first = renderRamp("vec4 rampFunction(float x) { return vec4(cmSrgbToLinear(x), cmLinearToDisplay(x, 0), cmLinearToDisplay(x, 1), cmLinearToDisplay(x, 2)); }", kWidth);
    const RampResult second = renderRamp("vec4 rampFunction(float x) { return vec4(cmLinearToDisplay(x, 3), cmPqToNits(x), cmHlgInverse(x), cmToneShoulder(x * 3.0, 3.0)); }", kWidth);
    const RampResult third = renderRamp("vec4 rampFunction(float x) { return vec4(cmToneFilmic(x * 3.0, 3.0), 0.0, 0.0, 1.0); }", kWidth);
    p.record("the transfer function shaders were built and ran on a 32 bit float target", first.ok && second.ok && third.ok, first.ok && second.ok && third.ok ? std::to_string(kWidth) + " samples per function" : first.problem + second.problem + third.problem);
    if (!first.ok || !second.ok || !third.ok) {
        return;
    }
    struct Row {
        const char* name;
        const RampResult* result;
        int channel;
        RampError error;
        double limit;
    };
    std::vector<Row> rows;
    rows.push_back({"sRGB decode", &first, 0, compareChannel(first, 0, kWidth, [](double v) { return sdrToLinear(Transfer::Srgb, v); }, 1e-3), 3e-5});
    rows.push_back({"sRGB encode", &first, 1, compareChannel(first, 1, kWidth, [](double v) { return linearToSdr(Transfer::Srgb, v); }, 1e-3), 3e-5});
    rows.push_back({"gamma 2.2 encode", &first, 2, compareChannel(first, 2, kWidth, [](double v) { return linearToSdr(Transfer::Gamma22, v); }, 1e-3), 3e-5});
    rows.push_back({"gamma 2.4 encode", &first, 3, compareChannel(first, 3, kWidth, [](double v) { return linearToSdr(Transfer::Gamma24, v); }, 1e-3), 3e-5});
    rows.push_back({"gamma 2.6 encode", &second, 0, compareChannel(second, 0, kWidth, [](double v) { return linearToSdr(Transfer::Gamma26, v); }, 1e-3), 3e-5});
    rows.push_back({"PQ to nits", &second, 1, compareChannel(second, 1, kWidth, [](double v) { return pqToNits(v); }, 1e-2), 4e-4});
    rows.push_back({"HLG inverse OETF", &second, 2, compareChannel(second, 2, kWidth, [](double v) { return hlgInverseOetf(v); }, 1e-3), 3e-5});
    rows.push_back({"soft shoulder tone map", &second, 3, compareChannel(second, 3, kWidth, [](double v) { return toneMapShoulder(v * 3.0, 3.0); }, 1e-3), 3e-5});
    rows.push_back({"filmic tone map", &third, 0, compareChannel(third, 0, kWidth, [](double v) { return toneMapFilmic(v * 3.0, 3.0); }, 1e-3), 3e-5});
    json report = json::object();
    for (const Row& row : rows) {
        report[row.name] = row.error.worst;
        p.record(std::string("the shader matches the processor reference: ") + row.name, row.error.worst <= row.limit, "largest relative difference " + number(row.error.worst * 1e6, 2) + " per million at sample " + std::to_string(row.error.where) + " (limit " + number(row.limit * 1e6, 0) + " per million)");
    }
    p.summary()["transferShaderMaxRelativeError"] = report;
}

Color3 identityColor(const Color3& c) {
    return c;
}

struct DitherShot {
    bool ok = false;
    int width = 0;
    int height = 0;
    std::vector<float> source;
    std::vector<unsigned char> plain;
    std::vector<unsigned char> dithered;
};

DitherShot runDitherStage(int width, int height) {
    DitherShot shot;
    shot.width = width;
    shot.height = height;
    const std::string fragment = std::string("#version 330 core\nout vec4 fragColor;\nvoid main() {\n    int x = int(gl_FragCoord.x);\n    int y = int(gl_FragCoord.y);\n    float level = y < ") + std::to_string(height / 2) + " ? 100.3 + 3.0 * float(x) / " + std::to_string(width - 1) + ".0 : float(x / 2);\n    fragColor = vec4(vec3(level / 255.0), 1.0);\n}\n";
    std::string log;
    const GLuint program = buildProgram(kFullscreenVertex, fragment, &log);
    RenderTarget source;
    RenderTarget destination;
    FullscreenTriangle triangle;
    ColorStage stage;
    const CubeLut lut = makeLut(2, "identity", identityColor);
    if (program == 0 || !makeFloat32Target(source, width, height) || !destination.create(width, height) || !stage.create() || !stage.setLut(lut)) {
        if (program != 0) {
            glDeleteProgram(program);
        }
        source.destroy();
        destination.destroy();
        stage.destroy();
        return shot;
    }
    triangle.create();
    source.bind();
    glDisable(GL_BLEND);
    glUseProgram(program);
    triangle.draw();
    glUseProgram(0);
    shot.source.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4, 0.0f);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_FLOAT, shot.source.data());
    for (bool dither : {false, true}) {
        stage.setDither(dither);
        stage.apply(source, destination, 0.0f, triangle);
        std::vector<unsigned char>& out = dither ? shot.dithered : shot.plain;
        out.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, destination.fbo);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, out.data());
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glUseProgram(0);
    triangle.destroy();
    stage.destroy();
    source.destroy();
    destination.destroy();
    glDeleteProgram(program);
    shot.ok = true;
    return shot;
}

void testColorDither(Probe& p) {
    constexpr int kWidth = 512;
    constexpr int kHeight = 64;
    const DitherShot shot = runDitherStage(kWidth, kHeight);
    p.record("the dither pass ran on a 32 bit float source", shot.ok, shot.ok ? std::to_string(kWidth) + "x" + std::to_string(kHeight) + " pixels, identity LUT at strength 0" : "a shader, target or LUT could not be made");
    if (!shot.ok) {
        return;
    }
    long long plainWrong = 0;
    long long plainOff = 0;
    long long ditherWrong = 0;
    int ditherWorst = 0;
    long long exactWrong = 0;
    long long exactTotal = 0;
    long long total = 0;
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            for (int c = 0; c < 3; ++c) {
                const size_t index = (static_cast<size_t>(y) * kWidth + static_cast<size_t>(x)) * 4 + static_cast<size_t>(c);
                const double value = static_cast<double>(shot.source[index]);
                const int rounded = std::clamp(static_cast<int>(std::lround(value * 255.0)), 0, 255);
                const int expectedDither = ditherQuantize8(value, x, y);
                const int plain = shot.plain[index];
                const int dithered = shot.dithered[index];
                ++total;
                plainOff += std::abs(plain - rounded) > 1 ? 1 : 0;
                plainWrong += plain != rounded ? 1 : 0;
                ditherWrong += dithered != expectedDither ? 1 : 0;
                ditherWorst = std::max(ditherWorst, std::abs(dithered - expectedDither));
                if (y >= kHeight / 2) {
                    ++exactTotal;
                    exactWrong += dithered != x / 2 ? 1 : 0;
                }
            }
        }
    }
    p.record("with the dither off the pass rounds to the nearest 8 bit level", plainOff == 0 && plainWrong * 1000 <= total, std::to_string(plainWrong) + " of " + std::to_string(total) + " values differ from plain rounding, none by more than one level");
    p.record("with the dither on the pass equals the processor model of the same pattern", ditherWorst <= 1 && ditherWrong * 1000 <= total, std::to_string(ditherWrong) + " of " + std::to_string(total) + " values differ from the model, largest difference " + std::to_string(ditherWorst) + " level");
    p.record("exact 8 bit levels pass the dither unchanged", exactWrong == 0, std::to_string(exactWrong) + " of " + std::to_string(exactTotal) + " values of the 256 level ramp changed");
    double plainTile = 0.0;
    double ditherTile = 0.0;
    int tiles = 0;
    for (int ty = 0; ty < kHeight / 2; ty += 8) {
        for (int tx = 0; tx + 8 <= kWidth; tx += 8) {
            double wanted = 0.0;
            double plainSum = 0.0;
            double ditherSum = 0.0;
            for (int y = ty; y < ty + 8; ++y) {
                for (int x = tx; x < tx + 8; ++x) {
                    const size_t index = (static_cast<size_t>(y) * kWidth + static_cast<size_t>(x)) * 4 + 1;
                    wanted += static_cast<double>(shot.source[index]) * 255.0;
                    plainSum += shot.plain[index];
                    ditherSum += shot.dithered[index];
                }
            }
            plainTile = std::max(plainTile, std::fabs(plainSum - wanted) / 64.0);
            ditherTile = std::max(ditherTile, std::fabs(ditherSum - wanted) / 64.0);
            ++tiles;
        }
    }
    json report;
    report["tiles"] = tiles;
    report["worstTileMeanErrorPlain"] = plainTile;
    report["worstTileMeanErrorDither"] = ditherTile;
    report["note"] = "the source is a smooth ramp from 100.3 to 103.3 levels; the error is the mean of an 8 by 8 tile of the 8 bit result against the mean of the float source, in levels";
    p.summary()["ditherTiles"] = report;
    p.record("the dither keeps the mean of a smooth gradient where plain rounding loses it", ditherTile < 0.05 && plainTile > 0.2, "worst tile mean error " + number(ditherTile, 4) + " levels with the dither, " + number(plainTile, 4) + " without, " + std::to_string(tiles) + " tiles");
}

void testColorDitherInEngine(Probe& p, const Shot& baseline) {
    Engine& e = p.engine();
    const CubeLut lut = makeLut(33, "identity", identityColor);
    e.setColorStage(true, &lut, 1.0f);
    e.setColorDither(false);
    const Shot plain = p.show(p.ramp());
    e.setColorDither(true);
    const Shot dithered = p.show(p.ramp());
    const bool flag = e.colorDither();
    e.setColorDither(false);
    e.setColorStage(false, nullptr, 1.0f);
    const Shot after = p.show(p.ramp());
    p.record("the dither switch is on in the engine when asked for", flag, flag ? "colorDither() is true" : "colorDither() is false");
    p.record("with the dither off an identity LUT leaves the master picture within one level", plain.ok && baseline.ok && maxDifference(plain, baseline) <= 1, plain.ok && baseline.ok ? "largest difference " + std::to_string(maxDifference(plain, baseline)) + " levels" : "no picture");
    p.record("with the dither on an identity LUT changes the master picture by at most one level", dithered.ok && plain.ok && maxDifference(dithered, plain) <= 1, dithered.ok && plain.ok ? "largest difference " + std::to_string(maxDifference(dithered, plain)) + " levels" : "no picture");
    p.record("after switching the stage and the dither off the master picture is bit identical to the picture before", after.ok && identical(after, baseline), after.ok ? std::to_string(maxDifference(after, baseline)) + " levels difference" : "no picture");
}

void benchmark(Probe& p, int frames) {
    Engine& e = p.engine();
    p.reset();
    for (int l = 0; l < 4; ++l) {
        p.place(l, p.ramp());
    }
    const CubeLut lut = makeLut(33, "mixed", mixedColor);
    e.setColorStage(false, nullptr, 1.0f);
    const double off = frameMs(p, frames);
    e.setColorStage(true, &lut, 1.0f);
    const double on = frameMs(p, frames);
    e.setColorStage(false, nullptr, 1.0f);
    const double offAgain = frameMs(p, frames);
    json result;
    result["frames"] = frames;
    result["picture"] = std::to_string(e.width()) + "x" + std::to_string(e.height());
    result["layers"] = 4;
    result["msOff"] = off;
    result["msOn"] = on;
    result["msOffAgain"] = offAgain;
    result["overheadMs"] = on - (off + offAgain) / 2.0;
    result["note"] = "measured on the software OpenGL renderer of this machine, not a graphics card number";
    p.summary()["benchmark"] = result;
    p.record("the colour stage costs a measurable and bounded amount of frame time", on > 0.0 && on < 1000.0 && std::fabs(offAgain - off) < std::max(off, 1.0), "without " + number(off, 2) + " ms, with " + number(on, 2) + " ms, without again " + number(offAgain, 2) + " ms per frame, " + result["picture"].get<std::string>() + ", 4 ramp layers, software OpenGL");
}

}

int runColorSelfTest(Engine& engine, const std::string& clipDirectory, const std::string& outputPath) {
    json report = json::object();
    report["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    report["version"] = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const Composition savedComposition = engine.comp;
    Probe probe(engine);
    probe.prepare();
    if (!probe.ready()) {
        probe.record("the test clips are in the library", false, "a clip is missing");
    } else {
        probe.step(8);
        testDepths(probe);
        const Shot baseline = probe.show(probe.ramp());
        testOffState(probe, baseline);
        testLutAccuracy(probe, baseline);
        testLifecycle(probe);
        testTransition(probe);
        testHdrShader(probe);
        testLinearOffState(probe, baseline);
        testLinearRamp(probe, baseline);
        testDeepCompose(probe, baseline);
        testLinearScenes(probe);
        testLinearFallback(probe);
        testLinearResize(probe);
        testDisplayPath(probe);
        testTransferShaders(probe);
        testColorDither(probe);
        testColorDitherInEngine(probe, baseline);
        const RecordCapabilities video = probeRecordCapabilities();
        const char* required = std::getenv("NYREXVJ_REQUIRE_VIDEO");
        if (video.ffmpegLoaded) {
            testHdrVideo(probe, clipDirectory, "test_hdr_pq.mp4", Transfer::Pq);
            testHdrVideo(probe, clipDirectory, "test_hdr_hlg.mp4", Transfer::Hlg);
            testHdrMetadataVideo(probe, clipDirectory);
            testSdrVideoUnchanged(probe, clipDirectory, "test_h264.mp4");
        } else if (required != nullptr && *required != '\0') {
            probe.record("the FFmpeg libraries are loaded", false, video.problem);
        } else {
            probe.summary()["videoSkipped"] = "FFmpeg is not available: " + video.problem;
            logLine("Colour self test: the video checks are skipped, FFmpeg is not available: " + video.problem);
        }
        benchmark(probe, 40);
        benchmarkLinear(probe, 40);
        GLint program = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        probe.record("the graphics state is left clean", glGetError() == GL_NO_ERROR && program == 0, "no error and no program left bound");
    }
    probe.finish();
    engine.applyComposition(savedComposition);
    report["summary"] = probe.summary();
    report["frames"] = probe.frames();
    report["checks"] = probe.items();
    report["failed"] = probe.failed();
    report["passed"] = probe.failed() == 0;
    const std::string text = report.dump(2);
    logLine("Colour self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream out(outputPath);
        out << text << '\n';
    }
    return probe.failed() == 0 ? 0 : 1;
}

}
