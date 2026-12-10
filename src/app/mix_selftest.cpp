#include "app/mix_selftest.hpp"

#include "audio/audio_features.hpp"
#include "core/log.hpp"
#include "core/mixer.hpp"
#include "core/routing.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/shader_source.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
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

double since(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

std::string show(const Pixel& p) {
    return "(" + std::to_string(p.r) + "," + std::to_string(p.g) + "," + std::to_string(p.b) + "," + std::to_string(p.a) + ")";
}

const char* kRed = "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0, 0.0, 0.0, 1.0); }\n";
const char* kGreen = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 1.0, 0.0, 1.0); }\n";
const char* kBlue = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 0.0, 1.0, 1.0); }\n";
const char* kHalf = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.5, 0.0, 0.0, 0.5); }\n";
const char* kRamp = "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = vec4(uv.x, uv.y, 0.25, 1.0); }\n";

class Probe {
public:
    Probe(Engine& engine, json& report) : engine_(engine), report_(report) {}

    void prepare() {
        root_ = fs::temp_directory_path() / "nyrexvj_mix_selftest";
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
        red_ = addClip("mx_red", kRed);
        green_ = addClip("mx_green", kGreen);
        blue_ = addClip("mx_blue", kBlue);
        half_ = addClip("mx_half", kHalf);
        ramp_ = addClip("mx_ramp", kRamp);
        for (const routing::Source& source : routing::clipSources()) {
            routes_.push_back(clipIndexByName(routing::sourceName(source)));
        }
    }

    void finish() {
        engine_.setMixPreviewsWanted(false);
        reset();
        step(4);
        clearDataDirectory();
        std::error_code ec;
        fs::remove_all(root_, ec);
        rescanLibrary();
        engine_.syncLibrary();
    }

    bool ready() const {
        if (red_ < 0 || green_ < 0 || blue_ < 0 || half_ < 0 || ramp_ < 0) {
            return false;
        }
        for (const int clip : routes_) {
            if (clip < 0) {
                return false;
            }
        }
        return !routes_.empty();
    }

    int routeOf(const routing::Source& source) const {
        const int at = routing::clipSourceIndex(source);
        return at >= 0 ? routes_[static_cast<size_t>(at)] : -1;
    }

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
        engine_.blackout = false;
        engine_.setResolutionIndex(0);
        for (int l = 0; l < kLayerCount; ++l) {
            engine_.clearLayer(l);
        }
    }

    void place(int layer, int clip, int column = 0) {
        engine_.comp.layers[static_cast<size_t>(layer)].setCell(static_cast<size_t>(column), clip);
        engine_.trigger(layer, column);
    }

    void opacity(int layer, float value) { engine_.comp.layers[static_cast<size_t>(layer)].opacity = value; }
    void bus(int layer, MixBus value) { engine_.comp.layers[static_cast<size_t>(layer)].bus = value; }
    void group(int layer, int value) { engine_.comp.layers[static_cast<size_t>(layer)].group = value; }
    void blend(int layer, int mode) { engine_.comp.layers[static_cast<size_t>(layer)].blend = mode; }

    void fader(float position, CrossfaderCurve curve = CrossfaderCurve::Linear, bool neutralBelow = false) {
        Crossfader& f = engine_.comp.crossfader;
        f.position = position;
        f.curve = curve;
        f.neutralBelow = neutralBelow;
    }

    void warm() {
        for (const int clip : {red_, green_, blue_, half_, ramp_}) {
            place(0, clip);
            step(8);
        }
        reset();
        step(2);
    }

    static Pixel pixelAt(const std::vector<unsigned char>& pixels, int width, int x, int y) {
        const int height = static_cast<int>(pixels.size() / 4u) / std::max(1, width);
        x = std::clamp(x, 0, width - 1);
        y = std::clamp(y, 0, std::max(0, height - 1));
        const size_t index = (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u;
        return Pixel{pixels[index], pixels[index + 1], pixels[index + 2], pixels[index + 3]};
    }

    Pixel outputAt(double fx, double fy) {
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
        if (engine_.readOutput(pixels, width, height) && width > 0 && height > 0) {
            return pixelAt(pixels, width, static_cast<int>(fx * width), static_cast<int>(fy * height));
        }
        return Pixel{};
    }

    Pixel centre() { return outputAt(0.5, 0.5); }

    Pixel textureAt(GLuint texture, int width, int height, double fx, double fy) {
        if (!texture || width <= 0 || height <= 0) {
            return Pixel{};
        }
        std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 0);
        GLuint fbo = 0;
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
        Pixel result;
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            result = pixelAt(pixels, width, static_cast<int>(fx * width), static_cast<int>(fy * height));
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &fbo);
        return result;
    }

    static bool near(const Pixel& a, const Pixel& b, int tolerance) {
        return std::abs(a.r - b.r) <= tolerance && std::abs(a.g - b.g) <= tolerance && std::abs(a.b - b.b) <= tolerance;
    }

    static bool near(const Pixel& p, int r, int g, int b, int tolerance) {
        return near(p, Pixel{r, g, b, 255}, tolerance);
    }

    void record(const std::string& name, bool passed, const std::string& detail) {
        json item;
        item["name"] = name;
        item["passed"] = passed;
        item["detail"] = detail;
        items_.push_back(std::move(item));
        failed_ += passed ? 0 : 1;
        logLine("Mix self test " + name + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    }

    void expect(const std::string& name, const Pixel& pixel, int r, int g, int b, int tolerance) {
        record(name, near(pixel, r, g, b, tolerance), "got " + show(pixel) + " expected (" + std::to_string(r) + "," + std::to_string(g) + "," + std::to_string(b) + ") +-" + std::to_string(tolerance));
    }

    void expectSame(const std::string& name, const Pixel& a, const Pixel& b, int tolerance) {
        record(name, near(a, b, tolerance), "got " + show(a) + " and " + show(b) + " +-" + std::to_string(tolerance));
    }

    int failed() const { return failed_; }
    json& items() { return items_; }
    long long frames() const { return frames_; }
    Engine& engine() { return engine_; }
    json& summary() { return report_; }

    int redClip() const { return red_; }
    int greenClip() const { return green_; }
    int blueClip() const { return blue_; }
    int halfClip() const { return half_; }
    int rampClip() const { return ramp_; }

private:
    Engine& engine_;
    json& report_;
    fs::path root_;
    json items_ = json::array();
    int failed_ = 0;
    long long frames_ = 0;
    int red_ = -1;
    int green_ = -1;
    int blue_ = -1;
    int half_ = -1;
    int ramp_ = -1;
    std::vector<int> routes_;
};

using routing::Source;
using routing::SourceKind;

Source layerSource(int index, bool previous = false) { return Source{SourceKind::Layer, index, previous}; }
Source groupSource(int count, bool previous = false) { return Source{SourceKind::Group, count, previous}; }
Source masterSource(bool previous = false) { return Source{SourceKind::Master, 0, previous}; }

int rounded(float value) { return static_cast<int>(std::lround(value * 255.0f)); }

void testBuses(Probe& p) {
    p.reset();
    p.place(0, p.redClip());
    p.bus(0, MixBus::A);
    p.fader(0.0f);
    p.step(6);
    p.expect("bus A at position 0 shows its layer", p.centre(), 255, 0, 0, 3);
    p.record("the mix reports itself active", p.engine().mixActive(), "active " + std::to_string(p.engine().mixActive()));
    p.fader(1.0f);
    p.step(2);
    p.expect("bus A at position 1 is silent", p.centre(), 0, 0, 0, 2);

    p.reset();
    p.place(0, p.greenClip());
    p.bus(0, MixBus::B);
    p.fader(1.0f);
    p.step(6);
    p.expect("bus B at position 1 shows its layer", p.centre(), 0, 255, 0, 3);
    p.fader(0.0f);
    p.step(2);
    p.expect("bus B at position 0 is silent", p.centre(), 0, 0, 0, 2);
}

void testMix(Probe& p) {
    p.reset();
    p.place(0, p.redClip());
    p.place(1, p.greenClip());
    p.bus(0, MixBus::A);
    p.bus(1, MixBus::B);
    const float positions[5] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
    bool all = true;
    std::string detail;
    for (const float x : positions) {
        p.fader(x);
        p.step(3);
        const Pixel got = p.centre();
        const bool ok = Probe::near(got, rounded(1.0f - x), rounded(x), 0, 3);
        all = all && ok;
        detail += show(got) + " ";
    }
    p.record("a linear crossfade blends A and B along the whole travel", all, detail);

    p.fader(0.5f, CrossfaderCurve::ConstantPower);
    p.step(3);
    p.expect("constant power gives about 71 percent of each side in the middle", p.centre(), 180, 180, 0, 4);
    p.fader(0.5f, CrossfaderCurve::BothInMiddle);
    p.step(3);
    p.expect("both in the middle shows both sides fully", p.centre(), 255, 255, 0, 3);
    p.fader(0.25f, CrossfaderCurve::BothInMiddle);
    p.step(3);
    p.expect("both in the middle keeps A full and fades B", p.centre(), 255, 128, 0, 4);
    p.fader(0.49f, CrossfaderCurve::Cut);
    p.step(3);
    const Pixel before = p.centre();
    p.fader(0.5f, CrossfaderCurve::Cut);
    p.step(3);
    const Pixel after = p.centre();
    p.record("the cut curve jumps from A to B at the middle", Probe::near(before, 255, 0, 0, 3) && Probe::near(after, 0, 255, 0, 3), "before " + show(before) + " after " + show(after));
}

void testNeutral(Probe& p) {
    p.reset();
    p.place(0, p.blueClip());
    p.place(1, p.redClip());
    p.bus(1, MixBus::A);
    p.fader(1.0f);
    p.step(6);
    p.expect("a neutral layer stays when the faded side is silent", p.centre(), 0, 0, 255, 3);
    p.fader(0.0f);
    p.step(3);
    p.expect("a neutral layer lies over bus A by default", p.centre(), 0, 0, 255, 3);
    p.fader(0.0f, CrossfaderCurve::Linear, true);
    p.step(3);
    p.expect("a neutral layer can lie under bus A", p.centre(), 255, 0, 0, 3);
    p.fader(1.0f, CrossfaderCurve::Linear, true);
    p.step(3);
    p.expect("the neutral layer under bus A shows once A is faded out", p.centre(), 0, 0, 255, 3);

    p.reset();
    p.place(0, p.greenClip());
    p.bus(0, MixBus::A);
    p.place(1, p.redClip());
    p.opacity(1, 0.5f);
    p.fader(0.0f);
    p.step(6);
    p.expect("a half transparent neutral layer lets bus A through", p.centre(), 128, 128, 0, 5);
    p.fader(1.0f);
    p.step(3);
    p.expect("the same neutral layer stays when A is gone", p.centre(), 128, 0, 0, 5);
    p.fader(0.0f, CrossfaderCurve::Linear, true);
    p.step(3);
    p.expect("under bus A an opaque side hides a half transparent neutral layer", p.centre(), 0, 255, 0, 3);
}

void testLayerTransition(Probe& p) {
    Engine& e = p.engine();
    p.reset();
    p.place(0, p.redClip());
    p.step(6);
    p.expect("a layer without a transition shows its first clip", p.centre(), 255, 0, 0, 4);
    p.place(0, p.greenClip(), 1);
    p.step(2);
    p.expect("a layer without a transition switches at once", p.centre(), 0, 255, 0, 4);
    p.record("a layer without a transition holds no transition memory", e.layerFadeBytes() == 0, std::to_string(e.layerFadeBytes()) + " bytes");

    p.reset();
    p.place(0, p.redClip());
    e.comp.layers[0].transitionType = TransitionFade;
    e.comp.layers[0].transitionSeconds = 2.0f;
    p.step(6);
    p.expect("a layer with a transition still shows its first clip at once", p.centre(), 255, 0, 0, 4);
    p.place(0, p.greenClip(), 1);
    p.step(60);
    const Pixel middle = p.centre();
    p.record("halfway through the change both clips are visible", middle.r > 70 && middle.r < 190 && middle.g > 70 && middle.g < 190 && middle.b < 8, "got " + show(middle));
    p.record("the transition keeps two buffers while it runs", e.layerFadeBytes() > 0, std::to_string(e.layerFadeBytes()) + " bytes");
    p.step(75);
    p.expect("the new clip is shown alone after the transition", p.centre(), 0, 255, 0, 4);

    p.place(0, p.blueClip(), 2);
    p.step(30);
    const Pixel early = p.centre();
    p.place(0, p.redClip(), 3);
    p.step(2);
    const Pixel retargeted = p.centre();
    p.record("changing the clip again during a transition keeps the picture valid", early.a == 255 && retargeted.a == 255 && retargeted.g < 255, "early " + show(early) + " then " + show(retargeted));
    p.step(150);
    p.expect("the last clip wins after a quick second change", p.centre(), 255, 0, 0, 4);

    e.comp.layers[0].transitionSeconds = 0.0f;
    p.place(0, p.greenClip(), 4);
    p.step(2);
    p.expect("turning the transition off switches at once again", p.centre(), 0, 255, 0, 4);
    p.step(320);
    p.record("the transition buffers are released after they were idle", e.layerFadeBytes() == 0, std::to_string(e.layerFadeBytes()) + " bytes");

    p.reset();
    p.place(0, p.redClip());
    e.comp.layers[0].transitionType = TransitionWipe;
    e.comp.layers[0].transitionSeconds = 1.0f;
    p.step(6);
    p.place(0, p.greenClip(), 1);
    p.step(30);
    const Pixel wipe = p.centre();
    p.record("another transition type produces an in-between picture", wipe.a == 255 && wipe.b < 8 && !Probe::near(wipe, 255, 0, 0, 12) && !Probe::near(wipe, 0, 255, 0, 12), "got " + show(wipe));
    p.step(80);
    p.expect("the other transition ends on the new clip", p.centre(), 0, 255, 0, 4);

    p.reset();
    p.place(0, p.redClip());
    p.place(1, p.blueClip());
    e.comp.layers[0].transitionSeconds = 2.0f;
    p.step(6);
    p.place(0, p.greenClip(), 1);
    p.step(60);
    p.expect("a layer in a transition keeps the layer above it", p.centre(), 0, 0, 255, 6);
    p.reset();
}

void testClipChannels(Probe& p, Engine& e) {
    p.reset();
    p.place(0, p.greenClip());
    p.place(1, p.redClip());
    e.comp.layers[1].transport[0].redOff = true;
    p.step(6);
    p.expect("red off turns a red clip black", p.centre(), 0, 0, 0, 4);
    e.comp.layers[1].blend = BlendDifference;
    p.step(6);
    p.expect("red off also works with the blend shader", p.centre(), 0, 255, 0, 4);
    e.comp.layers[1].transport[0].redOff = false;
    p.step(6);
    p.expect("with red on again the difference shows yellow", p.centre(), 255, 255, 0, 4);
    e.comp.layers[1].blend = BlendNormal;
    p.reset();

    p.place(0, p.redClip());
    const int invert = effectIndexByName("Invert");
    e.setPreviewEffect(invert);
    p.step(4);
    std::array<unsigned char, 4> preview{};
    const GLuint texture = e.previewTexture();
    if (texture != 0) {
        GLint width = 0;
        GLint height = 0;
        glBindTexture(GL_TEXTURE_2D, texture);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
        std::vector<unsigned char> pixels(static_cast<size_t>(std::max(width, 1)) * static_cast<size_t>(std::max(height, 1)) * 4u);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        glBindTexture(GL_TEXTURE_2D, 0);
        const size_t centre = (static_cast<size_t>(height / 2) * static_cast<size_t>(width) + static_cast<size_t>(width / 2)) * 4u;
        std::copy_n(pixels.data() + centre, 4, preview.data());
    }
    const Pixel output = p.centre();
    p.record("the effect preview shows the effect over the output picture and leaves the output alone", invert >= 0 && texture != 0 && preview[0] < 8 && preview[1] > 247 && preview[2] > 247 && Probe::near(output, 255, 0, 0, 3), "preview " + std::to_string(preview[0]) + "," + std::to_string(preview[1]) + "," + std::to_string(preview[2]) + " output " + show(output));
    e.setPreviewEffect(-1);
    p.step(2);
    p.reset();
}

void testLayerSettings(Probe& p) {
    p.reset();
    p.place(0, p.redClip());
    p.bus(0, MixBus::A);
    p.opacity(0, 0.5f);
    p.fader(0.0f);
    p.step(6);
    p.expect("layer opacity works inside a bus", p.centre(), 128, 0, 0, 4);

    p.reset();
    p.place(0, p.greenClip());
    p.place(1, p.redClip());
    p.opacity(1, 0.5f);
    p.step(6);
    const Pixel legacy = p.centre();
    p.bus(0, MixBus::A);
    p.bus(1, MixBus::A);
    p.fader(0.0f);
    p.step(6);
    const Pixel bussed = p.centre();
    p.record("a half transparent layer on a bus looks like in the plain mix", Probe::near(legacy, bussed, 2) && legacy.r > 100 && legacy.r < 156 && legacy.g > 100 && legacy.g < 156, "legacy " + show(legacy) + " bus " + show(bussed));

    p.reset();
    p.place(0, p.redClip());
    p.opacity(0, 0.5f);
    p.step(6);
    const Pixel legacyAlone = p.centre();
    p.bus(0, MixBus::B);
    p.fader(1.0f);
    p.step(6);
    const Pixel busAlone = p.centre();
    p.record("a half transparent single layer on a bus looks like in the plain mix", Probe::near(legacyAlone, busAlone, 2) && legacyAlone.r > 100 && legacyAlone.r < 156, "legacy " + show(legacyAlone) + " bus " + show(busAlone));

    p.reset();
    p.place(0, p.rampClip());
    p.place(1, p.redClip());
    p.place(2, p.blueClip());
    p.place(3, p.greenClip());
    p.opacity(1, 0.5f);
    p.blend(1, BlendAdd);
    p.opacity(2, 0.5f);
    p.blend(2, BlendSubtract);
    p.opacity(3, 0.4f);
    p.step(8);
    const double points[4][2] = {{0.2, 0.3}, {0.8, 0.7}, {0.5, 0.9}, {0.1, 0.1}};
    Pixel legacyPoints[4];
    for (int i = 0; i < 4; ++i) {
        legacyPoints[i] = p.outputAt(points[i][0], points[i][1]);
    }
    for (int l = 0; l < kLayerCount; ++l) {
        p.bus(l, MixBus::A);
    }
    p.fader(0.0f);
    p.step(8);
    bool same = true;
    std::string detail;
    for (int i = 0; i < 4; ++i) {
        const Pixel got = p.outputAt(points[i][0], points[i][1]);
        same = same && Probe::near(legacyPoints[i], got, 2);
        detail += show(legacyPoints[i]) + "/" + show(got) + " ";
    }
    p.record("four layers with add and subtract on one bus equal the plain mix", same, detail);
}

void testGroups(Probe& p) {
    p.reset();
    p.place(0, p.redClip());
    p.group(0, 1);
    setEffect(p.engine().comp.groups[0].fx[0], effectIndexByName("Invert"));
    p.place(1, p.redClip());
    p.opacity(1, 0.5f);
    p.step(8);
    p.expect("effects of a group touch only its layers", p.centre(), 128, 128, 128, 6);

    p.reset();
    p.place(0, p.redClip());
    p.group(0, 1);
    p.engine().comp.groups[0].opacity = 0.5f;
    p.step(6);
    p.expect("group opacity fades the group", p.centre(), 128, 0, 0, 4);
    p.engine().comp.groups[0].bypass = true;
    p.step(3);
    p.expect("a bypassed group is skipped", p.centre(), 0, 0, 0, 2);

    p.reset();
    p.place(0, p.redClip());
    p.place(1, p.greenClip());
    p.group(1, 1);
    p.engine().comp.groups[0].blend = BlendAdd;
    p.step(6);
    p.expect("group blend add lies on the layers below", p.centre(), 255, 255, 0, 4);
    p.engine().comp.groups[0].blend = BlendSubtract;
    p.place(1, p.redClip());
    p.step(6);
    p.expect("group blend subtract works through the shader path", p.centre(), 0, 0, 0, 4);

    p.reset();
    p.place(0, p.redClip());
    p.place(1, p.greenClip());
    p.opacity(1, 0.5f);
    p.step(6);
    const Pixel plain = p.centre();
    p.group(0, 1);
    p.group(1, 1);
    p.step(6);
    p.expectSame("two layers in one group look like the plain mix", p.centre(), plain, 2);

    p.reset();
    p.place(0, p.redClip());
    p.place(1, p.greenClip());
    p.group(0, 1);
    p.group(1, 2);
    p.engine().comp.groups[0].bus = MixBus::A;
    p.engine().comp.groups[1].bus = MixBus::B;
    p.fader(0.5f);
    p.step(6);
    p.expect("groups can sit on bus A and bus B", p.centre(), 128, 128, 0, 4);
    p.bus(0, MixBus::B);
    p.fader(0.0f);
    p.step(3);
    p.expect("the bus of the group wins over the bus of its layer", p.centre(), 255, 0, 0, 3);

    p.reset();
    p.place(0, p.redClip());
    p.group(0, 1);
    setEffect(p.engine().comp.groups[0].fx[0], effectIndexByName("Trails"));
    p.step(40);
    const Pixel trails = p.centre();
    p.record("a feedback effect in a group runs without error", glGetError() == GL_NO_ERROR && trails.r > 200 && trails.g < 20, "got " + show(trails));
}

void testRoutes(Probe& p) {
    p.reset();
    p.place(0, p.redClip());
    p.bus(0, MixBus::B);
    p.opacity(0, 0.0f);
    p.fader(0.0f);
    p.place(1, p.routeOf(layerSource(0)));
    p.step(8);
    p.expect("a route clip shows a faded out layer that sits on a bus", p.centre(), 255, 0, 0, 3);

    p.reset();
    p.place(0, p.redClip());
    p.place(1, p.greenClip());
    p.bus(0, MixBus::A);
    p.bus(1, MixBus::B);
    p.fader(0.5f);
    p.place(2, p.routeOf(groupSource(2)));
    p.step(8);
    p.expect("the layers-below source is the mix of both buses", p.centre(), 128, 128, 0, 5);

    p.reset();
    p.place(0, p.redClip());
    p.bus(0, MixBus::A);
    p.fader(0.0f);
    p.place(3, p.routeOf(masterSource(true)));
    p.step(10);
    p.expect("the previous master source shows the mixed picture", p.centre(), 255, 0, 0, 4);
}

void testMonitor(Probe& p) {
    Engine& e = p.engine();
    p.reset();
    p.place(0, p.redClip());
    p.place(1, p.greenClip());
    p.bus(0, MixBus::A);
    p.bus(1, MixBus::B);
    p.fader(0.5f);
    e.setMixPreviewsWanted(true);
    p.step(8);
    const int w = e.mixPreviewWidth();
    const int h = e.mixPreviewHeight();
    const Pixel a = p.textureAt(e.mixPreviewTexture(0), w, h, 0.5, 0.5);
    const Pixel b = p.textureAt(e.mixPreviewTexture(1), w, h, 0.5, 0.5);
    const Pixel mix = p.textureAt(e.mixPreviewTexture(2), w, h, 0.5, 0.5);
    p.record("the monitor shows A, B and the mix", Probe::near(a, 255, 0, 0, 3) && Probe::near(b, 0, 255, 0, 3) && Probe::near(mix, 128, 128, 0, 5), "A " + show(a) + " B " + show(b) + " mix " + show(mix));
    e.setMixPreviewsWanted(false);
}

void testMasterAndSwitch(Probe& p) {
    Engine& e = p.engine();
    p.reset();
    p.place(0, p.redClip());
    p.bus(0, MixBus::A);
    p.fader(0.0f);
    e.comp.master.level = 0.5f;
    p.step(6);
    p.expect("the master level applies to the mix", p.centre(), 128, 0, 0, 4);
    e.comp.master.level = 1.0f;
    e.blackout = true;
    p.step(3);
    p.expect("blackout applies to the mix", p.centre(), 0, 0, 0, 2);
    e.blackout = false;

    p.reset();
    p.place(0, p.redClip());
    p.bus(0, MixBus::A);
    p.fader(0.0f);
    e.comp.deckSettings.seconds = 1.5f;
    p.step(4);
    const bool started = e.switchDeck(1);
    p.step(3);
    const Pixel start = p.centre();
    p.record("the outgoing deck keeps its buses during a transition", started && e.transitioning() && start.r > 200 && start.g < 10 && start.b < 10, "got " + show(start));
    p.step(120);
    p.record("the transition ends and the new deck is empty", !e.transitioning() && Probe::near(p.centre(), 0, 0, 0, 2), "got " + show(p.centre()));
    e.switchDeck(0);
    p.step(120);
    p.expect("switching back plays the buses of the first deck again", p.centre(), 255, 0, 0, 3);

    p.reset();
    p.place(0, p.redClip());
    p.group(0, 1);
    e.comp.groups[0].opacity = 0.5f;
    e.comp.deckSettings.seconds = 1.5f;
    p.step(6);
    e.switchDeck(1);
    p.step(3);
    const Pixel outgoing = p.centre();
    p.record("the outgoing deck keeps its groups during a transition", e.transitioning() && outgoing.r > 100 && outgoing.r < 160 && outgoing.g < 10, "got " + show(outgoing));
    p.step(120);
    e.switchDeck(0);
    p.step(120);
    p.expect("the groups of a deck come back with the deck", p.centre(), 128, 0, 0, 4);
    p.record("no graphics error after the transitions", glGetError() == GL_NO_ERROR, "no graphics error");
}

void testLifecycle(Probe& p, json& summary) {
    Engine& e = p.engine();
    p.reset();
    p.place(0, p.redClip());
    p.step(360);
    const unsigned long long before = e.mixPassCount();
    p.step(30);
    p.record("without any bus or group no mix pass runs and nothing is allocated", e.mixPassCount() == before && !e.mixActive() && !e.mixTargetsAlive(), "passes " + std::to_string(e.mixPassCount() - before));
    p.expect("a layer without a bus looks as before", p.centre(), 255, 0, 0, 2);
    summary["mixPassesUnused"] = e.mixPassCount() - before;

    p.bus(0, MixBus::A);
    p.fader(0.0f);
    p.step(6);
    p.record("a bus allocates the mix targets and runs the mix", e.mixActive() && e.mixTargetsAlive() && e.mixPassCount() > before, "alive " + std::to_string(e.mixTargetsAlive()));
    p.bus(0, MixBus::Neutral);
    p.step(360);
    p.record("the mix targets are released after the buses are gone", !e.mixActive() && !e.mixTargetsAlive(), "alive " + std::to_string(e.mixTargetsAlive()));

    p.bus(0, MixBus::A);
    p.step(6);
    e.setResolutionIndex(1);
    p.step(8);
    const Pixel resized = p.centre();
    e.setResolutionIndex(0);
    p.step(8);
    const Pixel back = p.centre();
    p.record("the mix survives a change of the resolution", Probe::near(resized, 255, 0, 0, 3) && Probe::near(back, 255, 0, 0, 3) && glGetError() == GL_NO_ERROR, "got " + show(resized) + " and " + show(back));
}

struct Timing {
    double p50 = 0.0;
    double p95 = 0.0;
    double p99 = 0.0;
    double mean = 0.0;
};

Timing frameTimes(Probe& p, int frames) {
    p.step(8);
    std::vector<double> samples;
    samples.reserve(static_cast<size_t>(frames));
    for (int i = 0; i < frames; ++i) {
        const auto begin = Clock::now();
        p.step(1);
        samples.push_back(since(begin));
    }
    std::sort(samples.begin(), samples.end());
    Timing t;
    double sum = 0.0;
    for (const double s : samples) {
        sum += s;
    }
    const size_t n = samples.size();
    t.mean = n ? sum / static_cast<double>(n) : 0.0;
    t.p50 = n ? samples[n / 2] : 0.0;
    t.p95 = n ? samples[std::min(n - 1, static_cast<size_t>(static_cast<double>(n) * 0.95))] : 0.0;
    t.p99 = n ? samples[std::min(n - 1, static_cast<size_t>(static_cast<double>(n) * 0.99))] : 0.0;
    return t;
}

json toJson(const Timing& t) {
    json j = json::object();
    j["meanMs"] = t.mean;
    j["p50Ms"] = t.p50;
    j["p95Ms"] = t.p95;
    j["p99Ms"] = t.p99;
    return j;
}

json benchmark(Probe& p, int frames) {
    json result = json::object();
    p.reset();
    for (int l = 0; l < kLayerCount; ++l) {
        p.place(l, p.rampClip());
        p.opacity(l, 0.9f);
    }
    const Timing plain = frameTimes(p, frames);
    result["plainFourLayers"] = toJson(plain);
    for (int l = 0; l < kLayerCount; ++l) {
        p.bus(l, l < 2 ? MixBus::A : MixBus::B);
    }
    p.fader(0.5f);
    const Timing buses = frameTimes(p, frames);
    result["twoAndTwoOnBuses"] = toJson(buses);
    for (int l = 0; l < kLayerCount; ++l) {
        p.bus(l, MixBus::Neutral);
        p.group(l, l < 2 ? 1 : 2);
    }
    const Timing groups = frameTimes(p, frames);
    result["twoGroupsOfTwo"] = toJson(groups);
    for (int l = 0; l < kLayerCount; ++l) {
        p.bus(l, l < 2 ? MixBus::A : MixBus::B);
        p.group(l, 0);
    }
    p.engine().setMixPreviewsWanted(true);
    const Timing monitor = frameTimes(p, frames);
    result["busesWithMonitor"] = toJson(monitor);
    p.engine().setMixPreviewsWanted(false);
    result["busCostP95Ms"] = buses.p95 - plain.p95;
    result["groupCostP95Ms"] = groups.p95 - plain.p95;
    result["monitorCostP95Ms"] = monitor.p95 - buses.p95;
    result["outputWidth"] = p.engine().width();
    result["outputHeight"] = p.engine().height();
    result["frames"] = frames;
    return result;
}

}

int runMixSelfTest(Engine& engine, int benchFrames, const std::string& outputPath) {
    json report = json::object();
    report["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    report["version"] = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    json summary = json::object();
    const Composition savedComposition = engine.comp;
    Probe probe(engine, summary);
    probe.prepare();
    if (!probe.ready()) {
        probe.record("the test clips and the route clips are in the library", false, "a clip is missing");
    } else {
        probe.warm();
        testBuses(probe);
        testMix(probe);
        testNeutral(probe);
        testClipChannels(probe, engine);
        testLayerSettings(probe);
        testLayerTransition(probe);
        testGroups(probe);
        testRoutes(probe);
        testMonitor(probe);
        testMasterAndSwitch(probe);
        testLifecycle(probe, summary);
        if (benchFrames > 0) {
            report["benchmark"] = benchmark(probe, benchFrames);
        }
        GLint program = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        probe.record("the graphics state is left clean", glGetError() == GL_NO_ERROR && program == 0, "no error and no program left bound");
    }
    probe.finish();
    engine.applyComposition(savedComposition);
    report["summary"] = summary;
    report["frames"] = probe.frames();
    report["checks"] = probe.items();
    report["failed"] = probe.failed();
    report["passed"] = probe.failed() == 0;
    const std::string text = report.dump(2);
    logLine("Mix self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream out(outputPath);
        out << text << '\n';
    }
    return probe.failed() == 0 ? 0 : 1;
}

}
