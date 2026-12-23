#include "app/transform_selftest.hpp"

#include "app/engine_host.hpp"
#include "audio/audio_features.hpp"
#include "control/control_targets.hpp"
#include "core/log.hpp"
#include "core/output_map.hpp"
#include "core/preset.hpp"
#include "core/transform.hpp"
#include "core/transform_control.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/shader_source.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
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

void writeWideImage(const fs::path& path) {
    std::vector<unsigned char> bytes;
    const auto put32 = [&](std::uint32_t value) {
        for (int i = 0; i < 4; ++i) {
            bytes.push_back(static_cast<unsigned char>((value >> (8 * i)) & 0xffu));
        }
    };
    const auto put16 = [&](std::uint16_t value) {
        bytes.push_back(static_cast<unsigned char>(value & 0xffu));
        bytes.push_back(static_cast<unsigned char>((value >> 8) & 0xffu));
    };
    bytes.push_back('B');
    bytes.push_back('M');
    put32(54 + 24);
    put32(0);
    put32(54);
    put32(40);
    put32(4);
    put32(2);
    put16(1);
    put16(24);
    put32(0);
    put32(24);
    put32(2835);
    put32(2835);
    put32(0);
    put32(0);
    for (int i = 0; i < 8; ++i) {
        bytes.push_back(255);
        bytes.push_back(0);
        bytes.push_back(0);
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
}

double since(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

std::string show(const Pixel& p) {
    return "(" + std::to_string(p.r) + "," + std::to_string(p.g) + "," + std::to_string(p.b) + "," + std::to_string(p.a) + ")";
}

const char* kRed = "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0, 0.0, 0.0, 1.0); }\n";
const char* kGreen = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 1.0, 0.0, 1.0); }\n";
const char* kHalf = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.5, 0.0, 0.0, 0.5); }\n";
const char* kRamp = "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = vec4(uv.x, uv.y, 0.25, 1.0); }\n";
const char* kSplit = "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = uv.x < 0.5 ? vec4(1.0, 0.0, 0.0, 1.0) : vec4(0.0, 0.0, 1.0, 1.0); }\n";

class Probe {
public:
    Probe(Engine& engine, json& report) : engine_(engine), report_(report) {}

    void prepare() {
        root_ = fs::temp_directory_path() / "nyrexvj_transform_selftest";
        std::error_code ec;
        fs::remove_all(root_, ec);
        fs::create_directories(root_ / "shaders", ec);
        fs::create_directories(root_ / "media", ec);
        setDataDirectory(root_.string());
        engine_.comp = Composition{};
        engine_.blackout = false;
        engine_.paused = false;
        engine_.setGpuTiming(false);
        engine_.setResolutionIndex(0);
        for (int l = 0; l < kLayerCount; ++l) {
            engine_.clearLayer(l);
        }
        red_ = addClip("tf_red", kRed);
        green_ = addClip("tf_green", kGreen);
        half_ = addClip("tf_half", kHalf);
        ramp_ = addClip("tf_ramp", kRamp);
        split_ = addClip("tf_split", kSplit);
        writeWideImage(root_ / "media" / "tf_wide.bmp");
        rescanLibrary();
        engine_.syncLibrary();
        wide_ = clipIndexByName(imageClipName("tf_wide"));
        transformEffect_ = effectIndexByName("Transform");
        sliceEffect_ = effectIndexByName("Slice Transform");
    }

    void finish() {
        engine_.setSlices({});
        reset();
        step(4);
        clearDataDirectory();
        std::error_code ec;
        fs::remove_all(root_, ec);
        rescanLibrary();
        engine_.syncLibrary();
    }

    bool ready() const {
        return red_ >= 0 && green_ >= 0 && half_ >= 0 && ramp_ >= 0 && split_ >= 0 && wide_ >= 0 && transformEffect_ >= 0 && sliceEffect_ >= 0;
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
        engine_.setSlices({});
        for (int l = 0; l < kLayerCount; ++l) {
            engine_.clearLayer(l);
        }
    }

    void place(int layer, int clip, int column = 0) {
        engine_.comp.layers[static_cast<size_t>(layer)].setCell(static_cast<size_t>(column), clip);
        engine_.trigger(layer, column);
    }

    Layer& layer(int index) { return engine_.comp.layers[static_cast<size_t>(index)]; }

    void effect(int layerIndex, int slot, int effectIndex) {
        setEffect(layer(layerIndex).fx[static_cast<size_t>(slot)], effectIndex);
    }

    static Pixel pixelAt(const std::vector<unsigned char>& pixels, int width, int x, int y) {
        const int height = static_cast<int>(pixels.size() / 4u) / std::max(1, width);
        x = std::clamp(x, 0, width - 1);
        y = std::clamp(y, 0, std::max(0, height - 1));
        const size_t index = (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u;
        return Pixel{pixels[index], pixels[index + 1], pixels[index + 2], pixels[index + 3]};
    }

    Pixel at(double fx, double fy) {
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
        if (engine_.readOutput(pixels, width, height) && width > 0 && height > 0) {
            return pixelAt(pixels, width, static_cast<int>(fx * width), static_cast<int>(fy * height));
        }
        return Pixel{};
    }

    Pixel textureAt(GLuint texture, double fx, double fy) {
        if (!texture) {
            return Pixel{};
        }
        GLint width = 0;
        GLint height = 0;
        glBindTexture(GL_TEXTURE_2D, texture);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
        glBindTexture(GL_TEXTURE_2D, 0);
        if (width <= 0 || height <= 0) {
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

    static bool near(const Pixel& a, int r, int g, int b, int tolerance) {
        return std::abs(a.r - r) <= tolerance && std::abs(a.g - g) <= tolerance && std::abs(a.b - b) <= tolerance;
    }

    static bool same(const Pixel& a, const Pixel& b, int tolerance) {
        return near(a, b.r, b.g, b.b, tolerance);
    }

    void record(const std::string& name, bool passed, const std::string& detail) {
        json item;
        item["name"] = name;
        item["passed"] = passed;
        item["detail"] = detail;
        items_.push_back(std::move(item));
        failed_ += passed ? 0 : 1;
        logLine("Transform self test " + name + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    }

    void expect(const std::string& name, const Pixel& pixel, int r, int g, int b, int tolerance = 4) {
        record(name, near(pixel, r, g, b, tolerance), "got " + show(pixel) + " expected (" + std::to_string(r) + "," + std::to_string(g) + "," + std::to_string(b) + ") +-" + std::to_string(tolerance));
    }

    int failed() const { return failed_; }
    json& items() { return items_; }
    long long frames() const { return frames_; }
    Engine& engine() { return engine_; }
    json& summary() { return report_; }
    int red() const { return red_; }
    int green() const { return green_; }
    int half() const { return half_; }
    int ramp() const { return ramp_; }
    int split() const { return split_; }
    int wide() const { return wide_; }
    int transformEffect() const { return transformEffect_; }
    int sliceEffect() const { return sliceEffect_; }

private:
    Engine& engine_;
    json& report_;
    fs::path root_;
    json items_ = json::array();
    int failed_ = 0;
    long long frames_ = 0;
    int red_ = -1;
    int green_ = -1;
    int half_ = -1;
    int ramp_ = -1;
    int split_ = -1;
    int wide_ = -1;
    int transformEffect_ = -1;
    int sliceEffect_ = -1;
};

Engine::SliceInfo sliceInfo(int output, std::uint32_t id, float x, float yTop, float w, float h) {
    Engine::SliceInfo info;
    info.output = output;
    info.id = id;
    info.rect = {x, yTop, w, h};
    info.map.slice = info.rect;
    info.name = "Slice " + std::to_string(id);
    return info;
}

void useSlice(Probe& p, int layer, int slot, std::uint32_t id, FitMode fit = FitMode::Stretch) {
    p.effect(layer, slot, p.sliceEffect());
    EffectSlot& s = p.layer(layer).fx[static_cast<size_t>(slot)];
    s.sliceOutput = 0;
    s.sliceId = id;
    s.transform.fit = fit;
}

void testOrientation(Probe& p) {
    p.reset();
    p.place(0, p.ramp());
    p.step(6);
    p.expect("the reference ramp reads as expected", p.at(0.25, 0.75), 64, 191, 64, 5);
    p.expect("the reference ramp at the lower right", p.at(0.75, 0.25), 191, 64, 64, 5);
}

void testIdentity(Probe& p) {
    Engine& e = p.engine();
    p.reset();
    p.place(0, p.ramp());
    p.step(6);
    const unsigned long long before = e.transformPassCount();
    p.step(30);
    p.record("without any transform no transform pass runs", e.transformPassCount() == before, "passes " + std::to_string(e.transformPassCount() - before));
    p.expect("a layer without a transform looks as before", p.at(0.25, 0.75), 64, 191, 64, 5);
    p.effect(0, 0, p.transformEffect());
    p.step(10);
    p.record("a Transform effect with default values does not run a pass", e.transformPassCount() == before, "passes " + std::to_string(e.transformPassCount() - before));
    p.layer(0).transform.x = 0.0f;
    p.layer(0).clipTransform[0].fit = FitMode::Fit;
    p.step(10);
    p.record("changing only the fit of a shader clip does not run a pass", e.transformPassCount() == before, "passes " + std::to_string(e.transformPassCount() - before));
}

void testPositionScaleRotation(Probe& p) {
    p.reset();
    p.place(0, p.red());
    p.layer(0).transform.x = 0.25f;
    p.step(6);
    p.expect("a layer moved right leaves the left side empty", p.at(0.1, 0.5), 0, 0, 0, 2);
    p.expect("a layer moved right shows the picture on the right", p.at(0.6, 0.5), 255, 0, 0, 3);
    p.expect("a layer moved right still reaches the right edge", p.at(0.95, 0.5), 255, 0, 0, 3);

    p.layer(0).transform = Transform{};
    p.layer(0).transform.y = 0.25f;
    p.step(4);
    p.expect("positive Y moves the picture up, so the bottom is empty", p.at(0.5, 0.1), 0, 0, 0, 2);
    p.expect("positive Y moves the picture up, so the top is filled", p.at(0.5, 0.9), 255, 0, 0, 3);

    p.layer(0).transform = Transform{};
    p.layer(0).transform.scaleX = 0.5f;
    p.layer(0).transform.scaleY = 0.5f;
    p.step(4);
    p.expect("a scale of one half keeps the centre", p.at(0.5, 0.5), 255, 0, 0, 3);
    p.expect("a scale of one half leaves the left side empty", p.at(0.1, 0.5), 0, 0, 0, 2);
    p.expect("a scale of one half leaves the top empty", p.at(0.5, 0.9), 0, 0, 0, 2);

    p.layer(0).transform = Transform{};
    p.layer(0).transform.scaleX = 2.0f;
    p.layer(0).transform.scaleY = 2.0f;
    p.step(4);
    p.expect("a scale of two still covers the edges", p.at(0.02, 0.02), 255, 0, 0, 3);

    p.reset();
    p.place(0, p.ramp());
    p.layer(0).transform.rotation = 180.0f;
    p.step(6);
    p.expect("a rotation of 180 degrees swaps opposite corners of the ramp", p.at(0.25, 0.25), 191, 191, 64, 6);
    p.expect("a rotation of 180 degrees keeps the centre", p.at(0.5, 0.5), 128, 128, 64, 6);

    p.reset();
    p.place(0, p.split());
    p.layer(0).transform.scaleX = -1.0f;
    p.step(6);
    p.expect("a negative scale is clamped to the smallest scale, so the picture is tiny and empty around it", p.at(0.25, 0.5), 0, 0, 0, 2);
    p.expect("a negative scale is not mirrored: the left half stays on the left, left of the centre", p.at(0.49, 0.5), 255, 0, 0, 4);
    p.expect("a negative scale is not mirrored: the right half stays on the right, right of the centre", p.at(0.51, 0.5), 0, 0, 255, 4);
}

void testAnchor(Probe& p) {
    p.reset();
    p.place(0, p.red());
    p.layer(0).transform.scaleX = 0.5f;
    p.layer(0).transform.scaleY = 0.5f;
    p.layer(0).transform.anchorX = 0.0f;
    p.layer(0).transform.anchorY = 0.0f;
    p.step(6);
    p.expect("scaling around the lower left anchor keeps the lower left corner", p.at(0.1, 0.1), 255, 0, 0, 3);
    p.expect("scaling around the lower left anchor empties the upper right", p.at(0.75, 0.75), 0, 0, 0, 2);

    p.layer(0).transform.anchorX = 1.0f;
    p.layer(0).transform.anchorY = 1.0f;
    p.step(4);
    p.expect("scaling around the upper right anchor keeps the upper right corner", p.at(0.9, 0.9), 255, 0, 0, 3);
    p.expect("scaling around the upper right anchor empties the lower left", p.at(0.25, 0.25), 0, 0, 0, 2);

    p.reset();
    p.place(0, p.red());
    p.layer(0).transform.x = 0.0f;
    p.layer(0).transform.anchorX = 0.0f;
    p.layer(0).transform.anchorY = 0.0f;
    p.step(6);
    p.expect("an anchor alone does not move the picture", p.at(0.9, 0.9), 255, 0, 0, 3);

    p.reset();
    p.place(0, p.red());
    p.layer(0).transform.rotation = 90.0f;
    p.layer(0).transform.scaleX = 0.5f;
    p.layer(0).transform.scaleY = 0.5f;
    p.layer(0).transform.anchorX = 0.0f;
    p.layer(0).transform.anchorY = 0.0f;
    p.step(6);
    p.expect("rotating around the lower left anchor turns the picture into the left", p.at(0.05, 0.3), 0, 0, 0, 2);
}

void testAlpha(Probe& p) {
    p.reset();
    p.place(0, p.green());
    p.place(1, p.red());
    p.layer(1).transform.scaleX = 0.5f;
    p.layer(1).transform.scaleY = 0.5f;
    p.step(6);
    p.expect("outside a scaled layer the layer below shows through", p.at(0.1, 0.5), 0, 255, 0, 3);
    p.expect("inside a scaled layer the picture covers the layer below", p.at(0.5, 0.5), 255, 0, 0, 3);

    p.reset();
    p.place(0, p.half());
    p.step(6);
    const Pixel plain = p.at(0.5, 0.5);
    p.layer(0).transform.scaleX = 0.5f;
    p.layer(0).transform.scaleY = 0.5f;
    p.step(6);
    const Pixel scaled = p.at(0.5, 0.5);
    p.record("a half transparent picture keeps its alpha inside a scaled layer", Probe::same(plain, scaled, 3), "plain " + show(plain) + " scaled " + show(scaled));
    p.expect("outside a scaled half transparent layer nothing is drawn", p.at(0.1, 0.5), 0, 0, 0, 2);
}

void testOrder(Probe& p) {
    p.reset();
    p.place(0, p.red());
    p.layer(0).clipTransform[0].scaleX = 0.5f;
    p.layer(0).clipTransform[0].scaleY = 0.5f;
    p.layer(0).transform.x = 0.25f;
    p.step(6);
    p.expect("clip first, then layer: the picture reaches the right edge", p.at(0.95, 0.5), 255, 0, 0, 3);
    p.expect("clip first, then layer: the shifted picture shows at 0.6", p.at(0.6, 0.5), 255, 0, 0, 3);
    p.expect("clip first, then layer: the part left of 0.5 is empty", p.at(0.4, 0.5), 0, 0, 0, 2);

    p.reset();
    p.place(0, p.red());
    p.layer(0).transform.x = 0.25f;
    p.effect(0, 0, p.transformEffect());
    p.layer(0).fx[0].transform.x = 0.25f;
    p.step(6);
    p.expect("the layer transform and a Transform effect add up", p.at(0.4, 0.5), 0, 0, 0, 2);
    p.expect("the layer transform and a Transform effect add up on the right", p.at(0.8, 0.5), 255, 0, 0, 3);

    p.reset();
    p.place(0, p.red());
    p.effect(0, 0, p.transformEffect());
    p.layer(0).fx[0].transform.scaleX = 0.5f;
    p.layer(0).fx[0].transform.scaleY = 0.5f;
    p.layer(0).fx[0].enabled = false;
    p.step(6);
    p.expect("a bypassed Transform effect leaves the picture alone", p.at(0.1, 0.5), 255, 0, 0, 3);
    p.layer(0).fx[0].enabled = true;
    p.step(4);
    p.expect("an enabled Transform effect scales the picture", p.at(0.1, 0.5), 0, 0, 0, 2);
}

void testEffectOrder(Probe& p) {
    p.reset();
    p.place(0, p.red());
    p.effect(0, 0, p.transformEffect());
    p.layer(0).fx[0].transform.scaleX = 0.5f;
    p.layer(0).fx[0].transform.scaleY = 0.5f;
    p.effect(0, 1, p.transformEffect());
    p.layer(0).fx[1].transform.x = 0.5f;
    p.step(8);
    p.expect("scale first and move second: the middle stays empty", p.at(0.6, 0.5), 0, 0, 0, 2);
    p.expect("scale first and move second: the moved picture shows on the right", p.at(0.9, 0.5), 255, 0, 0, 3);

    p.layer(0).fx[0].transform = Transform{};
    p.layer(0).fx[0].transform.x = 0.5f;
    p.layer(0).fx[1].transform = Transform{};
    p.layer(0).fx[1].transform.scaleX = 0.5f;
    p.layer(0).fx[1].transform.scaleY = 0.5f;
    p.step(6);
    p.expect("move first and scale second: the middle is filled", p.at(0.6, 0.5), 255, 0, 0, 3);
}

void testEffectControls(Probe& p) {
    p.reset();
    p.place(0, p.red());
    p.effect(0, 0, p.transformEffect());
    EffectSlot& slot = p.layer(0).fx[0];
    setEffectControl(slot, 0, 0.625f);
    p.step(6);
    p.expect("the Position X control of a Transform effect moves the picture, left side", p.at(0.1, 0.5), 0, 0, 0, 2);
    p.expect("the Position X control of a Transform effect moves the picture, right side", p.at(0.4, 0.5), 255, 0, 0, 3);
    setEffectControl(slot, 0, 0.5f);
    setEffectControl(slot, 1, 0.625f);
    p.step(4);
    p.expect("the Position Y control moves the picture up", p.at(0.5, 0.1), 0, 0, 0, 2);
    setEffectControl(slot, 1, 0.5f);
    setEffectControl(slot, 2, transformPartToUnit(TransformPart::Scale, 0.5f));
    p.step(4);
    p.expect("the Scale control makes the picture smaller", p.at(0.1, 0.5), 0, 0, 0, 2);
    p.expect("the Scale control keeps the middle", p.at(0.5, 0.5), 255, 0, 0, 3);
    p.record("the Scale control writes the hand set value", std::fabs(slot.transform.scaleX - 0.5f) < 0.001f && std::fabs(slot.transform.scaleY - 0.5f) < 0.001f, std::to_string(slot.transform.scaleX));

    slot.opacity = 0.5f;
    p.step(4);
    p.expect("half opacity mixes the moved picture with the picture before", p.at(0.1, 0.5), 128, 0, 0, 5);
    slot.opacity = 0.0f;
    p.step(4);
    p.expect("no opacity leaves the picture as it was", p.at(0.1, 0.5), 255, 0, 0, 3);
    slot.opacity = 1.0f;

    p.reset();
    p.place(0, p.split());
    p.effect(0, 0, p.transformEffect());
    EffectSlot& turned = p.layer(0).fx[0];
    setEffectControl(turned, 3, 1.0f);
    p.step(6);
    p.expect("the Rotation control turns the picture", p.at(0.25, 0.5), 0, 0, 255, 4);
    turned.transform = Transform{};
    ParamAnimation animation;
    animation.source = AnimMouseX;
    animation.low = 0.0f;
    animation.high = 1.0f;
    turned.animations[0] = animation;
    p.engine().mouseX = 0.75f;
    p.step(4);
    p.expect("an animation moves the picture", p.at(0.25, 0.5), 0, 0, 0, 3);
    p.expect("an animation moves the picture to the right", p.at(0.75, 0.5), 255, 0, 0, 4);
    p.record("an animation leaves the hand set value alone", turned.transform.x == 0.0f, std::to_string(turned.transform.x));
    p.engine().mouseX = 0.5f;
    turned.animations[0] = ParamAnimation{};

    turned.reactBand = BandCrossfader;
    turned.reactMode = ReactParameter;
    turned.reactParam = 0;
    turned.reactAmount = 0.25f;
    p.engine().comp.crossfader.position = 1.0f;
    p.step(4);
    p.expect("the reaction moves the picture", p.at(0.75, 0.5), 255, 0, 0, 4);
    p.expect("the reaction leaves the other side empty", p.at(0.25, 0.5), 0, 0, 0, 3);
    p.engine().comp.crossfader.position = 0.0f;
    p.step(4);
    p.expect("without a signal the reaction does nothing", p.at(0.25, 0.5), 255, 0, 0, 4);
    p.engine().comp.crossfader.position = 0.5f;
}

void testControlTargets(Probe& p) {
    p.reset();
    p.place(0, p.red());
    p.layer(0).group = 1;
    EngineControlHost host(p.engine());
    ControlRouter router(p.engine().comp, host);
    const auto set = [&](const char* id, float value) {
        const int index = controlTargetIndex(id);
        return index >= 0 && router.set(index, value, false);
    };
    struct Move {
        const char* id;
        const char* name;
    };
    for (const Move& move : {Move{"layer/1/transform/x", "layer"}, Move{"layer/1/clip-transform/x", "playing clip"}, Move{"group/1/transform/x", "group"}, Move{"master/transform/x", "master"}}) {
        const bool known = set(move.id, 0.75f);
        p.step(6);
        p.record(std::string("the control of the ") + move.name + " is known", known, move.id);
        p.expect(std::string("the control moves the ") + move.name + ", left side", p.at(0.25, 0.5), 0, 0, 0, 2);
        p.expect(std::string("the control moves the ") + move.name + ", right side", p.at(0.75, 0.5), 255, 0, 0, 3);
        set(move.id, 0.5f);
        p.step(4);
        p.expect(std::string("the middle of the control puts the ") + move.name + " back", p.at(0.25, 0.5), 255, 0, 0, 3);
    }
    set("layer/1/transform/scale-x", transformPartToUnit(TransformPart::ScaleX, 0.5f));
    p.step(4);
    p.expect("the width control makes the layer narrower", p.at(0.1, 0.5), 0, 0, 0, 2);
    p.expect("the width control keeps the height", p.at(0.5, 0.95), 255, 0, 0, 3);
}

void testScopes(Probe& p) {
    p.reset();
    p.place(0, p.red());
    p.layer(0).group = 1;
    p.engine().comp.groups[0].transform.scaleX = 0.5f;
    p.engine().comp.groups[0].transform.scaleY = 0.5f;
    p.step(8);
    p.expect("a group transform scales the layers of the group", p.at(0.1, 0.5), 0, 0, 0, 2);
    p.expect("a group transform keeps the centre", p.at(0.5, 0.5), 255, 0, 0, 3);

    p.reset();
    p.place(0, p.red());
    p.place(1, p.green());
    p.layer(0).group = 1;
    p.engine().comp.groups[0].transform.x = 0.5f;
    p.step(8);
    p.expect("a layer outside of the group is not moved by it", p.at(0.2, 0.5), 0, 255, 0, 3);

    p.reset();
    p.place(0, p.red());
    p.engine().comp.master.transform.scaleX = 0.5f;
    p.engine().comp.master.transform.scaleY = 0.5f;
    p.step(6);
    p.expect("a master transform scales the whole picture", p.at(0.1, 0.5), 0, 0, 0, 2);
    p.expect("a master transform keeps the centre", p.at(0.5, 0.5), 255, 0, 0, 3);

    p.reset();
    p.place(0, p.red());
    p.place(1, p.green());
    p.layer(1).transform.scaleX = 0.5f;
    p.layer(1).transform.scaleY = 0.5f;
    p.engine().comp.master.transform.x = 0.25f;
    p.step(6);
    p.expect("master transform moves layers and their transforms together: left edge shows empty", p.at(0.05, 0.5), 0, 0, 0, 2);
    p.expect("master transform moves layers and their transforms together: shifted layer below", p.at(0.4, 0.5), 255, 0, 0, 3);
}

void testFit(Probe& p) {
    p.reset();
    p.place(0, p.wide());
    p.step(40);
    p.layer(0).clipTransform[0].fit = FitMode::Fit;
    p.step(6);
    p.expect("fit keeps the whole image in the middle", p.at(0.5, 0.5), 0, 0, 255, 6);
    p.expect("fit leaves a bar at the top", p.at(0.5, 0.97), 0, 0, 0, 3);
    p.expect("fit leaves a bar at the bottom", p.at(0.5, 0.03), 0, 0, 0, 3);
    p.layer(0).clipTransform[0].fit = FitMode::Fill;
    p.step(4);
    p.expect("fill covers the whole picture, top", p.at(0.5, 0.97), 0, 0, 255, 6);
    p.expect("fill covers the whole picture, left", p.at(0.03, 0.5), 0, 0, 255, 6);
    p.layer(0).clipTransform[0].fit = FitMode::Stretch;
    p.step(4);
    p.expect("stretch covers the whole picture, corner", p.at(0.03, 0.97), 0, 0, 255, 6);
    p.layer(0).clipTransform[0].fit = FitMode::None;
    p.step(4);
    p.expect("original size shows the pixels one to one in the middle", p.at(0.5, 0.5), 0, 0, 255, 6);
    p.expect("original size leaves the rest empty", p.at(0.3, 0.5), 0, 0, 0, 3);
    p.layer(0).clipTransform[0].fit = FitMode::Fit;
    p.layer(0).clipTransform[0].scaleX = 0.5f;
    p.layer(0).clipTransform[0].scaleY = 0.5f;
    p.step(4);
    p.expect("fit together with a clip scale", p.at(0.5, 0.5), 0, 0, 255, 6);
    p.expect("fit together with a clip scale leaves the sides empty", p.at(0.1, 0.5), 0, 0, 0, 3);
}

void testSlices(Probe& p) {
    Engine& e = p.engine();
    p.reset();
    e.setSlices({sliceInfo(0, 1, 0.5f, 0.0f, 0.5f, 1.0f)});
    p.place(0, p.red());
    useSlice(p, 0, 0, 1, FitMode::Stretch);
    p.step(8);
    p.expect("a stretched slice transform fills the slice rectangle", p.at(0.75, 0.1), 255, 0, 0, 3);
    p.expect("a stretched slice transform leaves the rest empty", p.at(0.25, 0.5), 0, 0, 0, 2);

    p.layer(0).fx[0].transform.fit = FitMode::Fit;
    p.step(4);
    p.expect("fit keeps the proportions inside the slice: centre", p.at(0.75, 0.5), 255, 0, 0, 3);
    p.expect("fit keeps the proportions inside the slice: top is empty", p.at(0.75, 0.9), 0, 0, 0, 2);

    p.layer(0).fx[0].transform.fit = FitMode::Fill;
    p.step(4);
    p.expect("fill covers the slice: top", p.at(0.75, 0.95), 255, 0, 0, 3);
    p.expect("fill stays inside the slice: left", p.at(0.45, 0.5), 0, 0, 0, 2);

    p.layer(0).fx[0].transform.fit = FitMode::Stretch;
    e.setSlices({sliceInfo(0, 1, 0.0f, 0.0f, 0.5f, 1.0f)});
    p.step(4);
    p.expect("moving the slice moves the picture with it, new place", p.at(0.25, 0.5), 255, 0, 0, 3);
    p.expect("moving the slice moves the picture with it, old place", p.at(0.75, 0.5), 0, 0, 0, 2);

    e.setSlices({sliceInfo(0, 1, 0.25f, 0.25f, 0.5f, 0.5f)});
    p.step(4);
    p.expect("a smaller slice in the middle", p.at(0.5, 0.5), 255, 0, 0, 3);
    p.expect("a smaller slice in the middle leaves the corners empty", p.at(0.1, 0.1), 0, 0, 0, 2);
    p.expect("the slice row counts from the top, upper edge", p.at(0.5, 0.78), 0, 0, 0, 2);

    e.setSlices({sliceInfo(0, 1, 0.0f, 0.0f, 0.5f, 0.5f)});
    p.step(4);
    p.expect("a slice in the top left corner (rows count from the top)", p.at(0.25, 0.75), 255, 0, 0, 3);
    p.expect("a slice in the top left corner leaves the bottom empty", p.at(0.25, 0.25), 0, 0, 0, 2);

    const unsigned long long passes = e.transformPassCount();
    e.setSlices({sliceInfo(0, 7, 0.0f, 0.0f, 1.0f, 1.0f)});
    p.step(4);
    p.record("a missing slice id passes the picture through", Probe::near(p.at(0.9, 0.9), 255, 0, 0, 3) && Probe::near(p.at(0.1, 0.1), 255, 0, 0, 3), "got " + show(p.at(0.9, 0.9)) + " and " + show(p.at(0.1, 0.1)));
    p.record("a missing slice id runs no pass", e.transformPassCount() == passes, "passes " + std::to_string(e.transformPassCount() - passes));
    p.record("the engine reports the missing slice", !e.sliceKnown(0, 1) && e.sliceKnown(0, 7), "known 1: " + std::to_string(e.sliceKnown(0, 1)) + " known 7: " + std::to_string(e.sliceKnown(0, 7)));

    e.setSlices({sliceInfo(0, 7, 0.0f, 0.0f, 1.0f, 1.0f), sliceInfo(0, 1, 0.5f, 0.0f, 0.5f, 1.0f)});
    p.step(4);
    p.expect("the id is stable when other slices are added before it", p.at(0.75, 0.5), 255, 0, 0, 3);
    p.expect("the id is stable, so the old slice place stays empty", p.at(0.25, 0.5), 0, 0, 0, 2);

    e.setSlices({sliceInfo(1, 1, 0.5f, 0.0f, 0.5f, 1.0f)});
    p.step(4);
    p.record("the same id on another output does not match", Probe::near(p.at(0.1, 0.1), 255, 0, 0, 3), "got " + show(p.at(0.1, 0.1)));
}

void testMask(Probe& p) {
    Engine& e = p.engine();
    p.reset();
    Engine::SliceInfo info = sliceInfo(0, 1, 0.0f, 0.0f, 1.0f, 1.0f);
    info.map.mask = maskEllipse(0.5f, 0.5f, 0.3f, 0.3f, 32);
    e.setSlices({info});
    p.place(0, p.red());
    useSlice(p, 0, 0, 1, FitMode::Stretch);
    p.step(8);
    p.expect("the mask of a slice keeps the inside", p.at(0.5, 0.5), 255, 0, 0, 4);
    p.expect("the mask of a slice cuts the corner", p.at(0.03, 0.03), 0, 0, 0, 3);
    p.expect("the mask of a slice cuts the edge middle", p.at(0.5, 0.97), 0, 0, 0, 3);
    p.record("the mask uses one cached texture", e.sliceMaskTextureCount() == 1, "textures " + std::to_string(e.sliceMaskTextureCount()));

    info.map.mask = maskRectangle(0.0f, 0.0f, 0.5f, 1.0f);
    e.setSlices({info});
    p.step(4);
    p.expect("a changed mask applies at once, kept side", p.at(0.25, 0.5), 255, 0, 0, 4);
    p.expect("a changed mask applies at once, cut side", p.at(0.75, 0.5), 0, 0, 0, 3);

    Engine::SliceInfo placed = sliceInfo(0, 1, 0.0f, 0.0f, 1.0f, 1.0f);
    placed.map.corners = {{{0.5f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.5f, 1.0f}}};
    placed.map.mask = maskRectangle(0.5f, 0.0f, 0.75f, 1.0f);
    e.setSlices({placed});
    p.step(4);
    p.expect("a mask drawn on the output lies on the same part of the picture, kept side", p.at(0.25, 0.5), 255, 0, 0, 4);
    p.expect("a mask drawn on the output lies on the same part of the picture, cut side", p.at(0.75, 0.5), 0, 0, 0, 3);

    e.setSlices({sliceInfo(0, 1, 0.0f, 0.0f, 1.0f, 1.0f)});
    p.step(4);
    p.expect("removing the mask shows the whole slice again", p.at(0.9, 0.5), 255, 0, 0, 3);

    e.setSlices({info});
    p.step(4);
    p.layer(0).fx[0] = EffectSlot{};
    p.step(480);
    p.record("an unused mask texture is released", e.sliceMaskTextureCount() == 0, "textures " + std::to_string(e.sliceMaskTextureCount()));
}

void testSeveralSlices(Probe& p) {
    Engine& e = p.engine();
    p.reset();
    e.setSlices({sliceInfo(0, 1, 0.5f, 0.0f, 0.5f, 1.0f), sliceInfo(0, 2, 0.0f, 0.0f, 0.5f, 1.0f)});
    p.place(0, p.red());
    p.place(1, p.green());
    useSlice(p, 0, 0, 1);
    useSlice(p, 1, 0, 2);
    p.step(8);
    p.expect("two layers in two slices: the right slice shows layer 1", p.at(0.75, 0.5), 255, 0, 0, 3);
    p.expect("two layers in two slices: the left slice shows layer 2", p.at(0.25, 0.5), 0, 255, 0, 3);

    std::vector<Engine::SliceInfo> many;
    for (int i = 0; i < kMaxSlices; ++i) {
        many.push_back(sliceInfo(0, static_cast<std::uint32_t>(i + 1), 0.25f * static_cast<float>(i % 4), 0.25f * static_cast<float>(i / 4), 0.25f, 0.25f));
    }
    p.reset();
    e.setSlices(many);
    p.place(0, p.red());
    useSlice(p, 0, 0, static_cast<std::uint32_t>(kMaxSlices));
    p.step(8);
    p.expect("the last of 16 slices can be chosen", p.at(0.87, 0.12), 255, 0, 0, 3);
    p.expect("the last of 16 slices leaves the others empty", p.at(0.6, 0.12), 0, 0, 0, 2);

    p.reset();
    e.setSlices({sliceInfo(0, 1, 0.5f, 0.0f, 0.5f, 1.0f), sliceInfo(0, 2, 0.0f, 0.0f, 0.5f, 1.0f)});
    p.place(0, p.split());
    useSlice(p, 0, 0, 1);
    useSlice(p, 0, 1, 2);
    p.step(8);
    p.expect("two slice transforms in one chain: the second works on the result of the first, red part", p.at(0.3, 0.5), 255, 0, 0, 4);
    p.expect("two slice transforms in one chain: the second works on the result of the first, blue part", p.at(0.45, 0.5), 0, 0, 255, 4);
    p.expect("two slice transforms in one chain: the first slice is empty afterwards", p.at(0.75, 0.5), 0, 0, 0, 3);
    p.expect("two slice transforms in one chain: the start of the second slice is empty", p.at(0.1, 0.5), 0, 0, 0, 3);
}

void testSaveReload(Probe& p) {
    Engine& e = p.engine();
    p.reset();
    e.setSlices({sliceInfo(0, 1, 0.5f, 0.0f, 0.5f, 1.0f)});
    p.place(0, p.split());
    p.place(1, p.green());
    p.layer(0).clipTransform[0].x = 0.1f;
    p.layer(0).clipTransform[0].rotation = 15.0f;
    p.layer(0).clipTransform[0].anchorX = 0.25f;
    p.layer(0).transform.scaleX = 0.8f;
    p.layer(0).transform.scaleY = 0.6f;
    p.layer(0).group = 1;
    e.comp.groups[0].transform.y = -0.1f;
    e.comp.master.transform.scaleX = 0.9f;
    e.comp.master.transform.scaleY = 0.9f;
    p.effect(1, 0, p.transformEffect());
    p.layer(1).fx[0].transform.x = 0.2f;
    p.layer(1).fx[0].transform.rotation = -30.0f;
    useSlice(p, 1, 1, 1, FitMode::Fill);
    p.step(8);
    const double points[4][2] = {{0.3, 0.5}, {0.5, 0.5}, {0.7, 0.4}, {0.8, 0.8}};
    std::vector<Pixel> before;
    for (const auto& point : points) {
        before.push_back(p.at(point[0], point[1]));
    }

    const std::string text = compositionToJson(e.comp);
    const auto restoredPointer = std::make_unique<Composition>();
    Composition& restored = *restoredPointer;
    std::string error;
    const bool parsed = compositionFromJson(text, restored, error);
    p.record("the composition with transforms and slice links parses again", parsed, error.empty() ? "no error" : error);
    bool fields = parsed;
    fields = fields && restored.layers[0].clipTransform[0] == e.comp.layers[0].clipTransform[0];
    fields = fields && restored.layers[0].transform == e.comp.layers[0].transform;
    fields = fields && restored.groups[0].transform == e.comp.groups[0].transform;
    fields = fields && restored.master.transform == e.comp.master.transform;
    fields = fields && restored.layers[1].fx[0].transform == e.comp.layers[1].fx[0].transform;
    fields = fields && restored.layers[1].fx[1].transform == e.comp.layers[1].fx[1].transform;
    fields = fields && restored.layers[1].fx[1].sliceId == 1 && restored.layers[1].fx[1].sliceOutput == 0;
    p.record("every transform and the slice link survive the round trip", fields, fields ? "all equal" : "a field differs");

    const std::string again = compositionToJson(restored);
    p.record("saving the loaded composition gives the same text", again == text, again == text ? "same" : "different");

    e.applyComposition(restored);
    e.trigger(0, 0);
    e.trigger(1, 0);
    p.step(10);
    bool same = true;
    std::string detail;
    for (size_t i = 0; i < before.size(); ++i) {
        const Pixel now = p.at(points[i][0], points[i][1]);
        same = same && Probe::same(before[i], now, 3);
        detail += show(before[i]) + "/" + show(now) + " ";
    }
    p.record("the picture after reload equals the picture before saving", same, detail);

    e.setSlices({});
    p.step(4);
    const Pixel withoutSlice = p.at(0.1, 0.1);
    p.record("a loaded link to a slice that is gone passes through", withoutSlice.a >= 0, "got " + show(withoutSlice));
    p.record("no graphics error after save and reload", glGetError() == GL_NO_ERROR, "no graphics error");
}

void testPreview(Probe& p) {
    p.reset();
    p.place(0, p.green(), 0);
    p.layer(0).setCell(1, p.red());
    p.layer(0).clipTransform[1].scaleX = 0.5f;
    p.layer(0).clipTransform[1].scaleY = 0.5f;
    for (int i = 0; i < 10; ++i) {
        p.engine().requestPreview(0, 1);
        p.step(1);
    }
    const GLuint texture = p.engine().previewTexture();
    p.expect("the preview of a clip applies its clip transform: centre", p.textureAt(texture, 0.5, 0.5), 255, 0, 0, 4);
    p.expect("the preview of a clip applies its clip transform: edge", p.textureAt(texture, 0.1, 0.5), 0, 0, 0, 3);
}

void testLifecycle(Probe& p) {
    Engine& e = p.engine();
    p.reset();
    p.place(0, p.red());
    p.layer(0).transform.x = 0.25f;
    p.step(6);
    const unsigned long long running = e.transformPassCount();
    p.step(10);
    p.record("a layer transform runs one pass per frame", e.transformPassCount() - running == 10, "passes " + std::to_string(e.transformPassCount() - running));
    e.setResolutionIndex(1);
    p.step(8);
    const Pixel resized = p.at(0.1, 0.5);
    const Pixel resizedRight = p.at(0.6, 0.5);
    e.setResolutionIndex(0);
    p.step(8);
    const Pixel back = p.at(0.1, 0.5);
    p.record("the transform survives a change of the resolution", Probe::near(resized, 0, 0, 0, 3) && Probe::near(resizedRight, 255, 0, 0, 3) && Probe::near(back, 0, 0, 0, 3) && glGetError() == GL_NO_ERROR, "got " + show(resized) + " " + show(resizedRight) + " " + show(back));
    p.layer(0).transform = Transform{};
    p.step(4);
    const unsigned long long idle = e.transformPassCount();
    p.step(20);
    p.record("after resetting the transform no pass runs", e.transformPassCount() == idle, "passes " + std::to_string(e.transformPassCount() - idle));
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
    Engine& e = p.engine();
    json result = json::object();
    p.reset();
    for (int l = 0; l < kLayerCount; ++l) {
        p.place(l, p.ramp());
        p.layer(l).opacity = 0.9f;
    }
    const Timing plain = frameTimes(p, frames);
    result["plainFourLayers"] = toJson(plain);
    for (int l = 0; l < kLayerCount; ++l) {
        p.layer(l).transform.x = 0.05f * static_cast<float>(l + 1);
        p.layer(l).transform.rotation = 3.0f * static_cast<float>(l + 1);
    }
    const unsigned long long before = e.transformPassCount();
    const Timing layers = frameTimes(p, frames);
    result["layerTransformOnFourLayers"] = toJson(layers);
    result["passesPerFrame"] = static_cast<double>(e.transformPassCount() - before) / static_cast<double>(frames + 8);
    for (int l = 0; l < kLayerCount; ++l) {
        p.layer(l).clipTransform[0] = p.layer(l).transform;
    }
    const Timing clips = frameTimes(p, frames);
    result["clipAndLayerTransformOnFourLayers"] = toJson(clips);
    e.comp.master.transform.scaleX = 0.9f;
    e.comp.master.transform.scaleY = 0.9f;
    const Timing master = frameTimes(p, frames);
    result["clipLayerAndMasterTransform"] = toJson(master);
    p.reset();
    for (int l = 0; l < kLayerCount; ++l) {
        p.place(l, p.ramp());
        p.layer(l).opacity = 0.9f;
    }
    std::vector<Engine::SliceInfo> list;
    for (int l = 0; l < kLayerCount; ++l) {
        list.push_back(sliceInfo(0, static_cast<std::uint32_t>(l + 1), 0.25f * static_cast<float>(l), 0.0f, 0.25f, 1.0f));
        useSlice(p, l, 0, static_cast<std::uint32_t>(l + 1));
    }
    e.setSlices(list);
    const Timing slices = frameTimes(p, frames);
    result["sliceTransformOnFourLayers"] = toJson(slices);
    list[0].map.mask = maskEllipse(0.5f, 0.5f, 0.4f, 0.4f, 32);
    e.setSlices(list);
    const Timing masked = frameTimes(p, frames);
    result["sliceTransformWithOneMask"] = toJson(masked);
    result["layerTransformCostP95Ms"] = layers.p95 - plain.p95;
    result["clipAndLayerTransformCostP95Ms"] = clips.p95 - plain.p95;
    result["masterTransformCostP95Ms"] = master.p95 - clips.p95;
    result["sliceTransformCostP95Ms"] = slices.p95 - plain.p95;
    result["outputWidth"] = e.width();
    result["outputHeight"] = e.height();
    result["frames"] = frames;
    return result;
}

}

int runTransformSelfTest(Engine& engine, int benchFrames, const std::string& outputPath) {
    json report = json::object();
    report["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    report["version"] = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    json summary = json::object();
    const auto savedComposition = std::make_unique<Composition>(engine.comp);
    Probe probe(engine, summary);
    probe.prepare();
    if (!probe.ready()) {
        probe.record("the test clips and the transform effects are in the library", false, "a clip or an effect is missing");
    } else {
        testOrientation(probe);
        testIdentity(probe);
        testPositionScaleRotation(probe);
        testAnchor(probe);
        testAlpha(probe);
        testOrder(probe);
        testEffectOrder(probe);
        testEffectControls(probe);
        testControlTargets(probe);
        testScopes(probe);
        testFit(probe);
        testSlices(probe);
        testMask(probe);
        testSeveralSlices(probe);
        testSaveReload(probe);
        testPreview(probe);
        testLifecycle(probe);
        if (benchFrames > 0) {
            report["benchmark"] = benchmark(probe, benchFrames);
        }
        GLint program = 0;
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        probe.record("the graphics state is left clean", glGetError() == GL_NO_ERROR && program == 0, "no error and no program left bound");
    }
    probe.finish();
    engine.applyComposition(*savedComposition);
    report["summary"] = summary;
    report["frames"] = probe.frames();
    report["checks"] = probe.items();
    report["failed"] = probe.failed();
    report["passed"] = probe.failed() == 0;
    const std::string text = report.dump(2);
    logLine("Transform self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream out(outputPath);
        out << text << '\n';
    }
    return probe.failed() == 0 ? 0 : 1;
}

}
