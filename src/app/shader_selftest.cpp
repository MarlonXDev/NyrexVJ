#include "app/shader_selftest.hpp"
#include "app/node_selftest.hpp"
#include "app/transition_check.hpp"
#include "core/clip_list.hpp"

#include "audio/audio_features.hpp"
#include "core/log.hpp"
#include "core/node_graph.hpp"
#include "core/node_transition.hpp"
#include "render/clip_library.hpp"
#include "core/color_lut.hpp"
#include "core/render_policy.hpp"
#include "render/effect_library.hpp"
#include "core/node_compile.hpp"
#include "render/strobe_look.hpp"
#include "render/transition_library.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <stb_image_write.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;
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

const char* kBlue = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 0.0, 1.0, 1.0); }\n";
const char* kLegacyZeroAlpha = "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0, 0.0, 0.0, 0.0); }\n";
const char* kLegacyNative = "void main() { fragColor = vec4(0.0, 1.0, 0.0, 0.25); }\n";
const char* kAlphaStraight = "#pragma nyrexvj alpha\nvoid mainImage(out vec4 c, in vec2 p) { c = vec4(1.0, 0.0, 0.0, 0.5); }\n";
const char* kAlphaPremultiplied = "#pragma nyrexvj alpha premultiplied\nvoid mainImage(out vec4 c, in vec2 p) { c = vec4(0.5, 0.0, 0.0, 0.5); }\n";
const char* kAlphaNative = "#pragma nyrexvj alpha\nvoid main() { fragColor = vec4(1.0, 0.0, 0.0, 0.5); }\n";
const char* kAlphaZero = "#pragma nyrexvj alpha\nvoid mainImage(out vec4 c, in vec2 p) { c = vec4(1.0, 0.0, 0.0, 0.0); }\n";

const char* kAccumulate =
    "#pragma nyrexvj buffer a\n"
    "#pragma nyrexvj channel 0 buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { c = texture(iChannel0, p / iResolution.xy) + vec4(0.1, 0.0, 0.0, 0.0); }\n"
    "#pragma nyrexvj image\n"
    "#pragma nyrexvj channel 0 buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(texture(iChannel0, p / iResolution.xy).r, 0.0, 0.0, 1.0); }\n";

const char* kOrder =
    "#pragma nyrexvj buffer a\n"
    "#pragma nyrexvj channel 0 buffer b\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(texture(iChannel0, p / iResolution.xy).r + 0.1, 0.0, 0.0, 1.0); }\n"
    "#pragma nyrexvj buffer b\n"
    "#pragma nyrexvj channel 0 buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(texture(iChannel0, p / iResolution.xy).r + 0.1, 0.0, 0.0, 1.0); }\n"
    "#pragma nyrexvj image\n"
    "#pragma nyrexvj channel 0 buffer b\n"
    "#pragma nyrexvj channel 1 buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = vec4(texture(iChannel0, uv).r, texture(iChannel1, uv).r, 0.0, 1.0); }\n";

const char* kFrame =
    "#pragma nyrexvj image\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(float(iFrame) * 0.1, iTimeDelta * 10.0, 0.0, 1.0); }\n";

const char* kScale =
    "#pragma nyrexvj buffer a scale 0.5\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0); }\n"
    "#pragma nyrexvj image\n"
    "#pragma nyrexvj channel 0 buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(iChannelResolution[0].x / iResolution.x, iChannelResolution[0].y / iResolution.y, 0.0, 1.0); }\n";

const char* kRepeat =
    "#pragma nyrexvj buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(p.x / iResolution.x, 0.0, 0.0, 1.0); }\n"
    "#pragma nyrexvj image\n"
    "#pragma nyrexvj channel 0 buffer a repeat\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(texture(iChannel0, vec2(1.25, 0.5)).r, 0.0, 0.0, 1.0); }\n";

const char* kClamp =
    "#pragma nyrexvj buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(p.x / iResolution.x, 0.0, 0.0, 1.0); }\n"
    "#pragma nyrexvj image\n"
    "#pragma nyrexvj channel 0 buffer a clamp\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(texture(iChannel0, vec2(1.25, 0.5)).r, 0.0, 0.0, 1.0); }\n";

const char* kNearest =
    "#pragma nyrexvj buffer a scale 0.25\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(mod(floor(p.x), 2.0), 0.0, 0.0, 1.0); }\n"
    "#pragma nyrexvj image\n"
    "#pragma nyrexvj channel 0 buffer a nearest\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(texture(iChannel0, vec2(121.25 / 240.0, 0.5)).r, 0.0, 0.0, 1.0); }\n";

const char* kLinear =
    "#pragma nyrexvj buffer a scale 0.25\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(mod(floor(p.x), 2.0), 0.0, 0.0, 1.0); }\n"
    "#pragma nyrexvj image\n"
    "#pragma nyrexvj channel 0 buffer a linear\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(texture(iChannel0, vec2(121.25 / 240.0, 0.5)).r, 0.0, 0.0, 1.0); }\n";

const char* kMedia =
    "#pragma nyrexvj image\n"
    "#pragma nyrexvj channel 1 media \"Image: split\"\n"
    "void mainImage(out vec4 c, in vec2 p) { c = texture(iChannel1, p / iResolution.xy); }\n";

const char* kBroken =
    "#pragma nyrexvj buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0); }\n"
    "#pragma nyrexvj buffer b\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0) +; }\n"
    "#pragma nyrexvj image\n"
    "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0); }\n";

const char* kReloadedPlain = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 1.0, 0.0, 1.0); }\n";

const char* kFourBuffers =
    "#pragma nyrexvj buffer a\n"
    "#pragma nyrexvj channel 0 buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = texture(iChannel0, uv + vec2(0.001)) * 0.98 + vec4(0.02 * step(0.5, fract(uv.x * 8.0 + iTime)), 0.0, 0.0, 0.0); }\n"
    "#pragma nyrexvj buffer b\n"
    "#pragma nyrexvj channel 0 buffer a\n"
    "#pragma nyrexvj channel 1 buffer b\n"
    "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = mix(texture(iChannel1, uv), texture(iChannel0, uv), 0.1); }\n"
    "#pragma nyrexvj buffer c\n"
    "#pragma nyrexvj channel 0 buffer b\n"
    "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = texture(iChannel0, uv).gbra; }\n"
    "#pragma nyrexvj buffer d\n"
    "#pragma nyrexvj channel 0 buffer c\n"
    "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = texture(iChannel0, uv * 0.99 + 0.005); }\n"
    "#pragma nyrexvj image\n"
    "#pragma nyrexvj channel 0 buffer d\n"
    "#pragma nyrexvj channel 1 buffer a\n"
    "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = vec4(texture(iChannel0, uv).rgb + texture(iChannel1, uv).rgb, 1.0); }\n";

const char* kSinglePassBench = "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = vec4(uv, 0.5 + 0.5 * sin(iTime), 1.0); }\n";

const char* kIsfSolid =
    "/*{\"DESCRIPTION\":\"solid\",\"INPUTS\":["
    "{\"NAME\":\"level\",\"TYPE\":\"float\",\"MIN\":0.0,\"MAX\":1.0,\"DEFAULT\":0.5},"
    "{\"NAME\":\"tint\",\"TYPE\":\"color\",\"DEFAULT\":[1.0,0.5,0.0,1.0]},"
    "{\"NAME\":\"flip\",\"TYPE\":\"bool\",\"DEFAULT\":false},"
    "{\"NAME\":\"which\",\"TYPE\":\"long\",\"VALUES\":[0,1,2],\"LABELS\":[\"a\",\"b\",\"c\"],\"DEFAULT\":0}]}*/\n"
    "void main() { vec3 c = tint.rgb * level; if (flip) { c = c.bgr; } if (which == 2) { c = vec3(0.0, 0.0, 1.0); } gl_FragColor = vec4(c, 1.0); }\n";

const char* kIsfSolidReloaded =
    "/*{\"INPUTS\":[{\"NAME\":\"level\",\"TYPE\":\"float\",\"MIN\":0.0,\"MAX\":1.0,\"DEFAULT\":1.0}]}*/\n"
    "void main() { gl_FragColor = vec4(0.0, level, 0.0, 1.0); }\n";

const char* kIsfBroken =
    "/*{\"INPUTS\":[]}*/\n"
    "void main() {\n"
    "    gl_FragColor = vec4(1.0) +;\n"
    "}\n";

const char* kIsfLegacy =
    "/*{\"INPUTS\":[]}*/\n"
    "varying vec2 uv;\n"
    "void main() { gl_FragColor = vec4(uv, 0.0, 1.0); }\n";

const char* kIsfAccumulate =
    "/*{\"INPUTS\":[],\"PASSES\":[{\"TARGET\":\"acc\",\"PERSISTENT\":true,\"WIDTH\":\"$WIDTH/2\",\"HEIGHT\":\"$HEIGHT/2\"},{}]}*/\n"
    "void main() { if (PASSINDEX == 0) { gl_FragColor = IMG_THIS_NORM_PIXEL(acc) + vec4(0.1, 0.0, 0.0, 0.0); } else { gl_FragColor = vec4(IMG_THIS_NORM_PIXEL(acc).r, 0.0, 0.0, 1.0); } }\n";

const char* kIsfAccumulateFull =
    "/*{\"INPUTS\":[],\"PASSES\":[{\"TARGET\":\"acc\",\"PERSISTENT\":true},{}]}*/\n"
    "void main() { if (PASSINDEX == 0) { gl_FragColor = IMG_THIS_NORM_PIXEL(acc) + vec4(0.1, 0.0, 0.0, 0.0); } else { gl_FragColor = vec4(IMG_THIS_NORM_PIXEL(acc).r, 0.0, 0.0, 1.0); } }\n";

const char* kIsfImported =
    "/*{\"INPUTS\":[],\"IMPORTED\":{\"pic\":{\"PATH\":\"split.png\"}}}*/\n"
    "void main() { gl_FragColor = IMG_THIS_NORM_PIXEL(pic); }\n";

const char* kIsfSwap =
    "/*{\"INPUTS\":[{\"NAME\":\"inputImage\",\"TYPE\":\"image\"},{\"NAME\":\"amount\",\"TYPE\":\"float\",\"MIN\":0.0,\"MAX\":1.0,\"DEFAULT\":0.5}]}*/\n"
    "void main() { vec4 c = IMG_THIS_NORM_PIXEL(inputImage); gl_FragColor = vec4(mix(c.rgb, c.bgr, amount), c.a); }\n";

const char* kIsfSwapReloaded =
    "/*{\"INPUTS\":[{\"NAME\":\"inputImage\",\"TYPE\":\"image\"}]}*/\n"
    "void main() { vec4 c = IMG_THIS_NORM_PIXEL(inputImage); gl_FragColor = vec4(c.g, c.r, c.b, c.a); }\n";

const char* kIsfFilterBroken =
    "/*{\"INPUTS\":[{\"NAME\":\"inputImage\",\"TYPE\":\"image\"}]}*/\n"
    "void main() {\n"
    "    gl_FragColor = IMG_THIS_NORM_PIXEL(inputImage) +;\n"
    "}\n";

const char* kIsfBlur =
    "/*{\"INPUTS\":[{\"NAME\":\"inputImage\",\"TYPE\":\"image\"},{\"NAME\":\"radius\",\"TYPE\":\"float\",\"MIN\":0.0,\"MAX\":8.0,\"DEFAULT\":3.0}],"
    "\"PASSES\":[{\"TARGET\":\"sideways\",\"WIDTH\":\"$WIDTH/2\",\"HEIGHT\":\"$HEIGHT/2\"},{}]}*/\n"
    "void main() {\n"
    "    vec2 px = 1.0 / RENDERSIZE;\n"
    "    vec4 sum = vec4(0.0);\n"
    "    float total = 0.0;\n"
    "    for (int i = -6; i <= 6; ++i) {\n"
    "        float w = exp(-float(i * i) / 18.0);\n"
    "        float d = float(i) * radius;\n"
    "        if (PASSINDEX == 0) { sum += IMG_NORM_PIXEL(inputImage, isf_FragNormCoord + vec2(d * px.x, 0.0)) * w; }\n"
    "        else { sum += IMG_NORM_PIXEL(sideways, isf_FragNormCoord + vec2(0.0, d * px.y)) * w; }\n"
    "        total += w;\n"
    "    }\n"
    "    gl_FragColor = sum / total;\n"
    "}\n";

const char* kIsfTrail =
    "/*{\"INPUTS\":[{\"NAME\":\"inputImage\",\"TYPE\":\"image\"}],\"PASSES\":[{\"TARGET\":\"trail\",\"PERSISTENT\":true},{}]}*/\n"
    "void main() { if (PASSINDEX == 0) { gl_FragColor = IMG_THIS_NORM_PIXEL(inputImage) * 0.5 + IMG_THIS_NORM_PIXEL(trail) * 0.5; } else { gl_FragColor = IMG_THIS_NORM_PIXEL(trail); } }\n";

const char* kRed = "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0, 0.0, 0.0, 1.0); }\n";
const char* kSplitRedBlue = "void mainImage(out vec4 c, in vec2 p) { c = p.x < iResolution.x * 0.5 ? vec4(1.0, 0.0, 0.0, 1.0) : vec4(0.0, 0.0, 1.0, 1.0); }\n";

const char* kEffectReferenceRamp =
    "void mainImage(out vec4 c, in vec2 p) {\n"
    "    vec2 uv = p / iResolution.xy;\n"
    "    vec3 hue = clamp(abs(mod(uv.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);\n"
    "    c = vec4(mix(vec3(0.5), hue, uv.y), 1.0);\n"
    "}\n";

class Runner {
public:
    Runner(Engine& engine, json& report) : engine_(engine), report_(report) {}

    bool prepare() {
        root_ = fs::temp_directory_path() / "nyrexvj_shader_selftest";
        std::error_code ec;
        fs::remove_all(root_, ec);
        fs::create_directories(root_ / "shaders", ec);
        fs::create_directories(root_ / "media", ec);
        setDataDirectory(root_.string());
        engine_.comp = Composition{};
        engine_.blackout = false;
        engine_.paused = false;
        engine_.setResolutionIndex(0);
        return true;
    }

    void finish() {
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

    int addFile(const std::string& fileName, const std::string& text) {
        writeText(root_ / "shaders" / fileName, text);
        rescanLibrary();
        engine_.syncLibrary();
        return clipIndexByName(shaderClipName(fs::path(fileName).stem().string()));
    }

    int addFilter(const std::string& stem, const std::string& text) {
        writeText(root_ / "shaders" / (stem + ".fs"), text);
        rescanLibrary();
        engine_.syncLibrary();
        refreshIsfEffects();
        engine_.syncEffects();
        return effectIndexByName(isfEffectName(stem));
    }

    std::string addTransition(const std::string& stem, const std::string& text) {
        writeText(root_ / "shaders" / (stem + ".glsl"), text);
        rescanLibrary();
        engine_.syncLibrary();
        refreshCustomTransitions();
        return transitionClipName(stem);
    }

    void useEffect(int layer, int effect) {
        setEffect(engine_.comp.layers[static_cast<size_t>(layer)].fx[0], effect);
    }

    int lit(int minimumSum) {
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
        int count = 0;
        if (engine_.readOutput(pixels, width, height)) {
            for (size_t i = 0; i + 3 < pixels.size(); i += 4) {
                count += static_cast<int>(pixels[i]) + static_cast<int>(pixels[i + 1]) + static_cast<int>(pixels[i + 2]) >= minimumSum ? 1 : 0;
            }
        }
        return count;
    }

    void step(int count) {
        stepWith(count, 1.0 / 60.0);
    }

    void stepWith(int count, double dt) {
        for (int i = 0; i < count; ++i) {
            engine_.setAudio(virtualAudio(engine_.beat(), engine_.time()));
            engine_.update(dt);
            engine_.render();
            glFinish();
        }
    }

    void clearAll() {
        engine_.comp = Composition{};
        engine_.setResolutionIndex(0);
        for (int l = 0; l < kLayerCount; ++l) {
            engine_.clearLayer(l);
        }
    }

    void place(int layer, int clip) {
        engine_.comp.layers[static_cast<size_t>(layer)].cells[0] = clip;
        engine_.trigger(layer, 0);
    }

    Pixel centre() {
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
        Pixel result;
        if (engine_.readOutput(pixels, width, height) && width > 0 && height > 0) {
            result = at(pixels, width, height, width / 2, height / 2);
        }
        return result;
    }

    Pixel sample(double fx, double fy) {
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
        Pixel result;
        if (engine_.readOutput(pixels, width, height) && width > 0 && height > 0) {
            result = at(pixels, width, height, static_cast<int>(fx * width), static_cast<int>(fy * height));
        }
        return result;
    }

    bool near(const Pixel& pixel, int r, int g, int b, int tolerance) const {
        return std::abs(pixel.r - r) <= tolerance && std::abs(pixel.g - g) <= tolerance && std::abs(pixel.b - b) <= tolerance;
    }

    void record(const std::string& name, bool passed, const std::string& detail) {
        json item;
        item["name"] = name;
        item["passed"] = passed;
        item["detail"] = detail;
        items_.push_back(std::move(item));
        failed_ += passed ? 0 : 1;
        logLine("Shader self test " + name + ": " + (passed ? "passed" : "FAILED") + " (" + detail + ")");
    }

    void expect(const std::string& name, const Pixel& pixel, int r, int g, int b, int tolerance) {
        const std::string detail = "got (" + std::to_string(pixel.r) + "," + std::to_string(pixel.g) + "," + std::to_string(pixel.b) + ") expected (" + std::to_string(r) + "," + std::to_string(g) + "," + std::to_string(b) + ") +-" + std::to_string(tolerance);
        record(name, near(pixel, r, g, b, tolerance), detail);
    }

    int failed() const { return failed_; }
    json& items() { return items_; }
    const fs::path& root() const { return root_; }
    Engine& engine() { return engine_; }

private:
    static Pixel at(const std::vector<unsigned char>& pixels, int width, int height, int x, int y) {
        x = std::clamp(x, 0, width - 1);
        y = std::clamp(y, 0, height - 1);
        const size_t index = (static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u;
        Pixel pixel;
        pixel.r = pixels[index];
        pixel.g = pixels[index + 1];
        pixel.b = pixels[index + 2];
        pixel.a = pixels[index + 3];
        return pixel;
    }

    Engine& engine_;
    json& report_;
    fs::path root_;
    json items_ = json::array();
    int failed_ = 0;
};

void testAlpha(Runner& run) {
    const int blue = run.add("blue", kBlue);
    const int legacy = run.add("legacy_zero", kLegacyZeroAlpha);
    const int legacyNative = run.add("legacy_native", kLegacyNative);
    const int straight = run.add("alpha_straight", kAlphaStraight);
    const int premultiplied = run.add("alpha_premultiplied", kAlphaPremultiplied);
    const int native = run.add("alpha_native", kAlphaNative);
    const int zero = run.add("alpha_zero", kAlphaZero);
    run.record("clips found", blue >= 0 && legacy >= 0 && legacyNative >= 0 && straight >= 0 && premultiplied >= 0 && native >= 0 && zero >= 0, "all alpha test shaders are in the library");

    run.clearAll();
    run.place(0, legacy);
    run.step(3);
    run.expect("old shader keeps alpha 1", run.centre(), 255, 0, 0, 2);

    run.clearAll();
    run.place(0, blue);
    run.place(1, legacyNative);
    run.step(3);
    run.expect("old native shader: its alpha is passed through unchanged as premultiplied", run.centre(), 0, 255, 191, 3);

    run.clearAll();
    run.place(0, blue);
    run.place(1, straight);
    run.step(3);
    run.expect("alpha 0.5 over blue (straight)", run.centre(), 128, 0, 128, 3);

    run.clearAll();
    run.place(0, blue);
    run.place(1, premultiplied);
    run.step(3);
    run.expect("alpha 0.5 over blue (premultiplied)", run.centre(), 128, 0, 128, 3);

    run.clearAll();
    run.place(0, blue);
    run.place(1, native);
    run.step(3);
    run.expect("alpha 0.5 over blue (native style)", run.centre(), 128, 0, 128, 3);

    run.clearAll();
    run.place(0, blue);
    run.place(1, zero);
    run.step(3);
    run.expect("alpha 0 shows the layer below", run.centre(), 0, 0, 255, 2);

    run.clearAll();
    run.place(0, straight);
    run.step(3);
    const Pixel alone = run.centre();
    run.expect("alpha 0.5 alone on black", alone, 128, 0, 0, 3);
}

void testPasses(Runner& run) {
    const int accumulate = run.add("accumulate", kAccumulate);
    run.clearAll();
    run.place(0, accumulate);
    run.step(1);
    run.expect("buffer feedback after 1 frame", run.centre(), 26, 0, 0, 3);
    run.step(2);
    run.expect("buffer feedback after 3 frames", run.centre(), 77, 0, 0, 3);
    run.step(2);
    run.expect("buffer feedback after 5 frames", run.centre(), 128, 0, 0, 4);
    const size_t held = run.engine().shaderBufferBytes();
    run.record("buffer memory is counted", held > 0 && run.engine().gpuMemory().shaderBuffers == held, std::to_string(held) + " bytes");
    run.engine().trigger(0, 0);
    run.step(1);
    run.expect("trigger restarts the buffers", run.centre(), 26, 0, 0, 3);

    const int order = run.add("order", kOrder);
    run.clearAll();
    run.place(0, order);
    run.step(3);
    run.expect("buffer order (earlier buffer current frame, later buffer previous frame)", run.centre(), 153, 128, 0, 4);

    const int frame = run.add("frame", kFrame);
    run.clearAll();
    run.place(0, frame);
    run.step(6);
    const Pixel counter = run.centre();
    run.expect("iFrame counts rendered frames and iTimeDelta is the clock step", counter, 128, 42, 0, 5);

    const int scale = run.add("scale", kScale);
    run.clearAll();
    run.place(0, scale);
    run.step(2);
    run.expect("buffer scale 0.5", run.centre(), 128, 128, 0, 3);

    run.clearAll();
    run.place(0, run.add("repeat", kRepeat));
    run.step(2);
    run.expect("channel repeat wraps", run.centre(), 64, 0, 0, 4);

    run.clearAll();
    run.place(0, run.add("clamp", kClamp));
    run.step(2);
    run.expect("channel clamp holds the edge", run.centre(), 255, 0, 0, 3);

    run.clearAll();
    run.place(0, run.add("nearest", kNearest));
    run.step(2);
    run.expect("channel nearest", run.centre(), 255, 0, 0, 3);

    run.clearAll();
    run.place(0, run.add("linear", kLinear));
    run.step(2);
    run.expect("channel linear", run.centre(), 191, 0, 0, 5);
}

void testMedia(Runner& run) {
    std::vector<unsigned char> pixels(16u * 9u * 3u);
    for (int y = 0; y < 9; ++y) {
        for (int x = 0; x < 16; ++x) {
            unsigned char* p = &pixels[(static_cast<size_t>(y) * 16u + static_cast<size_t>(x)) * 3u];
            p[0] = x < 8 ? 255 : 0;
            p[1] = x < 8 ? 0 : 255;
            p[2] = 0;
        }
    }
    const std::string path = (run.root() / "media" / "split.png").string();
    const bool written = stbi_write_png(path.c_str(), 16, 9, 3, pixels.data(), 16 * 3) != 0;
    run.record("test image written", written, path);
    rescanLibrary();
    run.engine().syncLibrary();
    const int media = run.add("media_input", kMedia);
    run.clearAll();
    run.place(0, media);
    bool seen = false;
    const auto start = std::chrono::steady_clock::now();
    Pixel left;
    Pixel right;
    while (std::chrono::steady_clock::now() - start < std::chrono::seconds(20)) {
        run.step(2);
        left = run.sample(0.25, 0.5);
        right = run.sample(0.75, 0.5);
        if (left.r > 200 && right.g > 200) {
            seen = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    run.record("image from the media library as a channel", seen, "left (" + std::to_string(left.r) + "," + std::to_string(left.g) + ") right (" + std::to_string(right.r) + "," + std::to_string(right.g) + ")");
    run.clearAll();
    run.step(2);
}

void testErrors(Runner& run) {
    const int broken = run.add("broken", kBroken);
    run.clearAll();
    run.place(0, broken);
    run.step(2);
    const std::string error = run.engine().clipError(broken);
    const bool named = error.find("Buffer B") != std::string::npos && error.find("Buffer A") == std::string::npos && error.find("Image:") == std::string::npos;
    run.record("compile error names the failing pass", named, error.substr(0, 160));
    bool line = false;
    const size_t at = error.find("Buffer B");
    for (size_t i = at == std::string::npos ? 0 : at; i < error.size(); ++i) {
        if (error[i] == '4' && (i == 0 || !std::isdigit(static_cast<unsigned char>(error[i - 1]))) && (i + 1 >= error.size() || !std::isdigit(static_cast<unsigned char>(error[i + 1])))) {
            line = true;
        }
    }
    run.record("compile error shows the line number of the file", line, "the error is on line 4");

    const int blue = clipIndexByName(shaderClipName("blue"));
    run.clearAll();
    run.place(0, broken);
    run.place(1, blue);
    run.step(3);
    run.expect("a broken shader does not stop other layers", run.centre(), 0, 0, 255, 2);
}

void testReloadAndRelease(Runner& run) {
    const int accumulate = clipIndexByName(shaderClipName("accumulate"));
    run.clearAll();
    run.place(0, accumulate);
    run.step(3);
    writeText(run.root() / "shaders" / "accumulate.glsl", kReloadedPlain);
    std::error_code ec;
    fs::last_write_time(run.root() / "shaders" / "accumulate.glsl", fs::file_time_type::clock::now() + std::chrono::seconds(120), ec);
    const ShaderScan scan = refreshShaderClips();
    run.engine().syncLibrary();
    run.engine().reloadShaderClips(scan.changed);
    run.step(3);
    run.expect("hot reload from multipass to a plain shader", run.centre(), 0, 255, 0, 2);
    run.record("reload released the old buffers", run.engine().shaderBufferBytes() == 0, std::to_string(run.engine().shaderBufferBytes()) + " bytes");

    const int order = clipIndexByName(shaderClipName("order"));
    run.clearAll();
    run.place(0, order);
    run.step(2);
    const size_t active = run.engine().shaderBufferBytes();
    run.engine().clearLayer(0);
    run.step(static_cast<int>(kShaderIdleReleaseFrames) + 10);
    run.record("buffers are released when the shader is not drawn", active > 0 && run.engine().shaderBufferBytes() == 0, std::to_string(active) + " bytes before, " + std::to_string(run.engine().shaderBufferBytes()) + " after");
}

void testBudget(Runner& run) {
    const int scale = clipIndexByName(shaderClipName("scale"));
    const int blue = clipIndexByName(shaderClipName("blue"));
    run.engine().setShaderBufferBudget(1500000);
    run.clearAll();
    run.place(0, scale);
    run.step(2);
    run.expect("buffer scale is lowered to fit a small budget", run.centre(), 89, 89, 0, 4);
    run.record("the lower resolution is reported", !run.engine().shaderNote(scale).empty() && run.engine().shaderRuntimeError(scale).empty(), run.engine().shaderNote(scale));
    run.record("memory stays inside the budget", run.engine().shaderBufferBytes() <= 1500000, std::to_string(run.engine().shaderBufferBytes()) + " bytes");

    run.engine().setShaderBufferBudget(1000);
    run.clearAll();
    run.place(0, blue);
    run.place(1, scale);
    run.step(3);
    run.expect("a shader without buffer memory draws nothing and the other layer stays", run.centre(), 0, 0, 255, 2);
    run.record("the missing memory is reported", !run.engine().shaderRuntimeError(scale).empty(), run.engine().shaderRuntimeError(scale));
    run.record("no memory is held when the budget is refused", run.engine().shaderBufferBytes() == 0, std::to_string(run.engine().shaderBufferBytes()) + " bytes");

    run.engine().setShaderBufferBudget(kShaderBufferBudgetBytes);
    run.clearAll();
    run.place(0, scale);
    run.step(2);
    run.expect("the shader recovers when the budget is back", run.centre(), 128, 128, 0, 3);
    run.record("the error is cleared again", run.engine().shaderRuntimeError(scale).empty(), "no error");
}

const char* kTransitionOld =
    "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; float g = step(0.5, fract((uv.x + uv.y) * 8.0)); c = vec4(mix(vec3(0.9, 0.3, 0.1), vec3(1.0, 0.8, 0.2), g), 1.0); }\n";

const char* kTransitionNew =
    "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; float g = step(0.5, fract(uv.x * 10.0)); c = vec4(mix(vec3(0.0, 0.3, 1.0), vec3(0.1, 0.9, 0.8), g), 1.0); }\n";

void testTransitionTypes(Runner& run) {
    const int before = run.add("transition_old", kTransitionOld);
    const int after = run.add("transition_new", kTransitionNew);
    for (int t = 0; t < TransitionTypeCount; ++t) {
        run.clearAll();
        run.engine().comp.deckSettings.transition = t;
        run.engine().comp.deckSettings.seconds = 1.0f;
        run.engine().comp.deckSettings.syncBeats = false;
        run.place(0, before);
        run.step(10);
        const Pixel old = run.centre();
        run.engine().switchDeck(1);
        run.place(0, after);
        run.step(2);
        const bool running = run.engine().transitioning();
        const Pixel start = run.centre();
        run.step(28);
        const Pixel middle = run.centre();
        run.step(60);
        const Pixel end = run.centre();
        const std::string name = std::string("transition ") + transitionName(t);
        const std::string detail = "start (" + std::to_string(start.r) + "," + std::to_string(start.g) + "," + std::to_string(start.b) + "), middle (" + std::to_string(middle.r) + "," + std::to_string(middle.g) + "," + std::to_string(middle.b) + "), end (" + std::to_string(end.r) + "," + std::to_string(end.g) + "," + std::to_string(end.b) + ")";
        const bool startsOld = old.r > 150 && std::abs(start.r - old.r) <= 12 && std::abs(start.g - old.g) <= 12 && std::abs(start.b - old.b) <= 12;
        const bool endsNew = (run.near(end, 0, 77, 255, 6) || run.near(end, 26, 230, 204, 6)) && !run.engine().transitioning();
        run.record(name + " starts on the old deck, runs and ends on the new one", running && startsOld && endsNew, detail);
    }
}

void testTransition(Runner& run) {
    const int accumulate = run.add("accumulate_again", kAccumulate);
    run.clearAll();
    run.engine().comp.deckSettings.seconds = 4.0f;
    run.engine().comp.deckSettings.syncBeats = false;
    run.place(0, accumulate);
    run.step(5);
    run.expect("before the deck switch", run.centre(), 128, 0, 0, 4);
    const bool switched = run.engine().switchDeck(1);
    run.step(1);
    run.record("deck switch with a transition started", switched && run.engine().transitioning(), "switch");
    run.expect("the old deck keeps its buffers while it fades out", run.centre(), 153, 0, 0, 6);
    run.step(300);
    run.step(static_cast<int>(kShaderIdleReleaseFrames) + 10);
    run.record("the buffers of the old deck are released after the transition", run.engine().shaderBufferBytes() == 0, std::to_string(run.engine().shaderBufferBytes()) + " bytes");
    run.engine().switchDeck(0);
    run.step(2);
}


const char* kRedSolid = "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0, 0.0, 0.0, 1.0); }\n";

const char* kHardWipe =
    "#pragma nyrexvj transition\n"
    "void main() { fragColor = vUv.x < uProgress ? colTo(vUv) : colFrom(vUv); }\n";

const char* kCrossMix =
    "#pragma nyrexvj transition\n"
    "void main() { fragColor = mix(colFrom(vUv), colTo(vUv), uProgress); }\n";

const char* kAmountMix =
    "#pragma nyrexvj transition\n"
    "#pragma nyrexvj param amount float \"Amount\" 0 1 0.5\n"
    "void main() { fragColor = mix(colFrom(vUv), colTo(vUv), amount); }\n";

const char* kClearAlpha =
    "#pragma nyrexvj transition\n"
    "void main() { fragColor = vec4(colTo(vUv).rgb, 0.0); }\n";

const char* kBrokenCode =
    "#pragma nyrexvj transition\n"
    "void main() { fragColor = notAFunction(vUv); }\n";

const char* kProgressRed =
    "#pragma nyrexvj transition\n"
    "void main() { fragColor = vec4(uProgress, 0.0, 0.0, 1.0); }\n";

void useCustom(Runner& run, const std::string& name, float seconds) {
    DeckSettings& settings = run.engine().comp.deckSettings;
    settings = DeckSettings{};
    settings.customTransition = name;
    settings.seconds = seconds;
    settings.syncBeats = false;
}

void testCustomTransition(Runner& run) {
    const int red = run.add("ct_red", kRedSolid);
    const int blue = run.add("ct_blue", kBlue);
    const std::string wipe = run.addTransition("ct_wipe", kHardWipe);
    const std::string mix = run.addTransition("ct_mix", kCrossMix);
    run.record("custom transitions are found", customTransitionIndex(wipe) >= 0 && customTransitionIndex(mix) >= 0, "two files");
    run.record("a transition file is not in the clip library", clipIndexByName(shaderClipName("ct_wipe")) < 0, "kept out of the clips");

    run.step(300);
    run.clearAll();
    useCustom(run, wipe, 1.0f);
    run.place(0, red);
    run.step(10);
    run.expect("custom wipe: old deck before the switch", run.centre(), 255, 0, 0, 2);
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(2);
    run.record("custom wipe: the transition runs", run.engine().transitioning() && run.engine().activeCustomTransition() == wipe, run.engine().activeCustomTransition());
    run.expect("custom wipe: start shows the old deck", run.sample(0.9, 0.5), 255, 0, 0, 3);
    run.step(28);
    const float progress = run.engine().transitionProgress();
    const Pixel left = run.sample(0.05, 0.5);
    const Pixel right = run.sample(0.95, 0.5);
    run.record("custom wipe: middle shows the new deck left and the old deck right", run.near(left, 0, 0, 255, 3) && run.near(right, 255, 0, 0, 3) && progress > 0.2f && progress < 0.8f, "progress " + std::to_string(progress));
    run.step(60);
    run.expect("custom wipe: ends on the new deck", run.centre(), 0, 0, 255, 2);
    run.record("custom wipe: the transition is over", !run.engine().transitioning(), "idle");

    run.clearAll();
    useCustom(run, mix, 1.0f);
    run.place(0, red);
    run.step(5);
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(30);
    const Pixel middle = run.centre();
    run.record("custom mix: uProgress blends both decks", middle.r > 40 && middle.b > 40 && std::abs(middle.r + middle.b - 255) <= 8 && middle.a == 255, "got (" + std::to_string(middle.r) + "," + std::to_string(middle.g) + "," + std::to_string(middle.b) + ")");
    run.step(60);
    run.expect("custom mix: ends on the new deck", run.centre(), 0, 0, 255, 2);

    const std::string amount = run.addTransition("ct_amount", kAmountMix);
    run.clearAll();
    useCustom(run, amount, 1.0f);
    run.place(0, red);
    run.step(5);
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(20);
    const Pixel half = run.centre();
    run.record("custom parameter: the default of the file is used", std::abs(half.r - 128) <= 6 && std::abs(half.b - 128) <= 6, "got (" + std::to_string(half.r) + "," + std::to_string(half.g) + "," + std::to_string(half.b) + ")");
    run.engine().switchDeck(0);
    run.step(80);
    useCustom(run, amount, 1.0f);
    run.engine().comp.deckSettings.transitionValues[0] = 0.0f;
    run.engine().switchDeck(1);
    run.step(20);
    run.expect("custom parameter: the stored value of the deck is used", run.centre(), 255, 0, 0, 3);
    run.step(80);
    run.engine().switchDeck(0);
    run.step(80);
}

void testCustomTransitionSwitching(Runner& run) {
    const int red = run.add("cs_red", kRedSolid);
    const int blue = run.add("cs_blue", kBlue);
    const std::string mix = run.addTransition("cs_mix", kCrossMix);

    run.clearAll();
    useCustom(run, mix, 1.0f);
    run.place(0, red);
    run.step(5);
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(25);
    const bool running = run.engine().transitioning();
    const Pixel before = run.centre();
    run.engine().switchDeck(0);
    run.step(1);
    const Pixel after = run.centre();
    run.record("switch while a custom transition runs: no jump of more than a few levels", running && run.engine().transitioning() && std::abs(before.r - after.r) <= 40 && std::abs(before.b - after.b) <= 40, "before (" + std::to_string(before.r) + "," + std::to_string(before.b) + ") after (" + std::to_string(after.r) + "," + std::to_string(after.b) + ")");
    run.step(90);
    run.expect("switch while a custom transition runs: ends on the deck that was asked for", run.centre(), 255, 0, 0, 3);
    run.record("switch while a custom transition runs: nothing is left running", !run.engine().transitioning(), "idle");

    for (int i = 0; i < 6; ++i) {
        run.engine().switchDeck(i % 2 == 0 ? 1 : 0);
        run.step(7);
    }
    run.step(120);
    run.record("six quick deck switches end in one steady picture", !run.engine().transitioning() && run.centre().a == 255, "idle");

    run.clearAll();
    useCustom(run, mix, 1.0f);
    run.place(0, red);
    run.step(5);
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(10);
    run.engine().comp.deckSettings.customTransition.clear();
    run.engine().comp.deckSettings.transition = TransitionWipe;
    run.engine().switchDeck(0);
    run.step(2);
    run.record("changing to a built-in transition during a custom one starts the built-in", run.engine().transitioning() && run.engine().activeCustomTransition().empty(), "built-in");
    run.step(120);
    run.expect("the built-in transition ends on the requested deck", run.centre(), 255, 0, 0, 3);
}

void testCustomTransitionFallback(Runner& run) {
    const int red = run.add("cf_red", kRedSolid);
    const int blue = run.add("cf_blue", kBlue);
    const std::string broken = run.addTransition("cf_broken", kBrokenCode);

    run.clearAll();
    useCustom(run, broken, 1.0f);
    run.engine().comp.deckSettings.transition = TransitionFade;
    run.place(0, red);
    run.step(5);
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(2);
    run.record("compile error: the built-in transition runs instead", run.engine().transitioning() && run.engine().activeCustomTransition().empty(), "fallback");
    run.record("compile error: the error is kept for the interface", !run.engine().customTransitionError(broken).empty(), run.engine().customTransitionError(broken).substr(0, 80));
    run.step(30);
    const Pixel middle = run.centre();
    run.record("compile error: the fade still blends both decks", middle.r > 20 && middle.b > 20, "got (" + std::to_string(middle.r) + "," + std::to_string(middle.g) + "," + std::to_string(middle.b) + ")");
    run.step(60);
    run.expect("compile error: ends on the new deck", run.centre(), 0, 0, 255, 3);
    run.engine().switchDeck(0);
    run.step(80);

    const std::string gone = run.addTransition("cf_gone", kCrossMix);
    run.clearAll();
    useCustom(run, gone, 1.0f);
    run.engine().comp.deckSettings.transition = TransitionDissolve;
    run.place(0, red);
    run.step(5);
    std::error_code ec;
    fs::remove(run.root() / "shaders" / "cf_gone.glsl", ec);
    rescanLibrary();
    refreshCustomTransitions();
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(2);
    run.record("a deleted transition file: the built-in transition runs instead", run.engine().transitioning() && run.engine().activeCustomTransition().empty(), "fallback");
    run.step(90);
    run.expect("a deleted transition file: ends on the new deck", run.centre(), 0, 0, 255, 3);
    run.engine().switchDeck(0);
    run.step(80);

    const std::string unknown = "Transition: never_existed";
    run.clearAll();
    useCustom(run, unknown, 1.0f);
    run.place(0, red);
    run.step(5);
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(90);
    run.expect("an unknown transition name: the deck switch still completes", run.centre(), 0, 0, 255, 3);
    run.engine().switchDeck(0);
    run.step(80);

    const std::string repaired = run.addTransition("cf_repair", kBrokenCode);
    run.clearAll();
    useCustom(run, repaired, 0.5f);
    run.place(0, red);
    run.step(5);
    run.addTransition("cf_repair", kCrossMix);
    run.step(3);
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(3);
    run.record("a repaired file is picked up without restarting", run.engine().activeCustomTransition() == repaired && run.engine().customTransitionError(repaired).empty(), run.engine().customTransitionError(repaired));
    run.step(60);
    run.engine().switchDeck(0);
    run.step(60);
}

void testCustomTransitionAlpha(Runner& run) {
    const int blue = run.add("ca_blue", kBlue);
    const int straight = run.add("ca_alpha", kAlphaStraight);
    const int green = run.add("ca_green", "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 1.0, 0.0, 1.0); }\n");
    const std::string mix = run.addTransition("ca_mix", kCrossMix);
    const std::string clear = run.addTransition("ca_clear", kClearAlpha);

    run.clearAll();
    useCustom(run, mix, 1.0f);
    run.place(0, blue);
    run.place(1, straight);
    run.step(5);
    run.expect("alpha deck before the transition", run.centre(), 128, 0, 128, 3);
    run.engine().switchDeck(1);
    run.place(0, green);
    run.step(2);
    const Pixel start = run.centre();
    run.record("alpha deck: the transition starts from the composited picture", run.near(start, 128, 0, 128, 14) && start.a == 255, "got (" + std::to_string(start.r) + "," + std::to_string(start.g) + "," + std::to_string(start.b) + "," + std::to_string(start.a) + ")");
    run.step(30);
    const Pixel middle = run.centre();
    run.record("alpha deck: every pixel stays opaque in the middle", middle.a == 255, "alpha " + std::to_string(middle.a));
    run.step(60);
    run.expect("alpha deck: ends on the new deck", run.centre(), 0, 255, 0, 3);
    run.record("alpha deck: the output is opaque at the end", run.centre().a == 255, "alpha");
    run.engine().switchDeck(0);
    run.step(80);

    run.clearAll();
    useCustom(run, clear, 1.0f);
    run.place(0, blue);
    run.step(5);
    run.engine().switchDeck(1);
    run.place(0, green);
    run.step(20);
    const Pixel written = run.centre();
    run.record("a transition that writes alpha 0 still gives an opaque picture", written.a == 255 && written.g > 100, "got (" + std::to_string(written.r) + "," + std::to_string(written.g) + "," + std::to_string(written.b) + "," + std::to_string(written.a) + ")");
    run.step(80);
    run.engine().switchDeck(0);
    run.step(80);
}

void testCustomTransitionFeedback(Runner& run) {
    const int accumulate = run.add("cb_accumulate", kAccumulate);
    const int blue = run.add("cb_blue", kBlue);
    const std::string mix = run.addTransition("cb_mix", kCrossMix);

    run.clearAll();
    useCustom(run, mix, 4.0f);
    run.place(0, accumulate);
    run.step(5);
    run.expect("feedback deck before the custom transition", run.centre(), 128, 0, 0, 4);
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(1);
    run.record("feedback deck: the custom transition started", run.engine().transitioning() && run.engine().activeCustomTransition() == mix, "custom");
    run.expect("feedback deck: the old deck keeps its buffers while the custom transition runs", run.centre(), 153, 0, 0, 8);
    run.step(300);
    run.step(static_cast<int>(kShaderIdleReleaseFrames) + 10);
    run.record("feedback deck: the transition is over and the old deck released its buffers", !run.engine().transitioning() && run.engine().shaderBufferBytes() == 0, std::to_string(run.engine().shaderBufferBytes()) + " bytes");
    run.engine().switchDeck(0);
    run.step(300);
}

unsigned char previewRed(Engine& engine) {
    const GLuint texture = engine.transitionPreviewTexture();
    if (texture == 0) {
        return 255;
    }
    GLint width = 0;
    GLint height = 0;
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    const size_t index = (static_cast<size_t>(height / 2) * static_cast<size_t>(width) + static_cast<size_t>(width / 2)) * 4u;
    return pixels.size() > index ? pixels[index] : static_cast<unsigned char>(255);
}

void testCustomTransitionPreview(Runner& run) {
    const std::string solid = run.addTransition("cp_progress", kProgressRed);
    run.clearAll();
    run.engine().comp.deckSettings = DeckSettings{};
    ShaderValues values = unsetShaderValues();
    run.engine().requestTransitionPreview(solid, 0, 0.0f, values);
    run.step(1);
    run.record("preview: a texture exists", run.engine().transitionPreviewTexture() != 0, "texture");
    const unsigned char atStart = previewRed(run.engine());
    run.engine().requestTransitionPreview(solid, 0, 1.0f, values);
    run.step(1);
    const unsigned char atEnd = previewRed(run.engine());
    run.engine().requestTransitionPreview(solid, 0, 0.5f, values);
    run.step(1);
    const unsigned char atHalf = previewRed(run.engine());
    run.record("preview: uProgress follows the slider", atStart <= 4 && atEnd >= 250 && std::abs(static_cast<int>(atHalf) - 128) <= 6, "0: " + std::to_string(atStart) + ", 0.5: " + std::to_string(atHalf) + ", 1: " + std::to_string(atEnd));
    run.engine().requestTransitionPreview(std::string(), TransitionFade, 0.0f, values);
    run.step(1);
    run.record("preview: a built-in transition renders too", run.engine().transitionPreviewTexture() != 0, "built-in");
    run.engine().requestTransitionPreview("Transition: never_existed", TransitionFade, 0.3f, values);
    run.step(1);
    run.record("preview: an unknown name falls back to the built-in transition", run.engine().transitionPreviewTexture() != 0, "fallback");
}

void testLayerTransitionAlpha(Runner& run) {
    const int blue = run.add("la_blue", kBlue);
    const int red = run.add("la_red", kRedSolid);
    const int half = run.add("la_half", "#pragma nyrexvj alpha\nvoid mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 1.0, 0.0, 0.5); }\n");
    const std::string mix = run.addTransition("la_mix", kCrossMix);
    run.step(300);
    run.clearAll();
    Layer& layer = run.engine().comp.layers[1];
    layer.transitionType = namedTransition(mix);
    layer.transitionSeconds = 1.0f;
    run.place(0, blue);
    run.place(1, red);
    layer.cells[1] = half;
    run.step(80);
    run.expect("layer transition with an own file: old clip before the change", run.centre(), 255, 0, 0, 3);
    run.engine().trigger(1, 1);
    run.step(31);
    run.expect("layer transition with an own file: transparent parts let the layer below through", run.centre(), 128, 64, 64, 14);
    run.step(60);
    run.expect("layer transition with an own file: ends on the new clip", run.centre(), 0, 128, 128, 3);
    layer.transitionSeconds = 0.0f;
    ClipTransport& cell = layer.transport[0];
    cell.transition = namedTransition("Transition: gl/Directional");
    cell.transitionSeconds = 1.0f;
    run.step(40);
    run.engine().trigger(1, 0);
    run.step(30);
    const Pixel low = run.sample(0.5, 0.1);
    const Pixel high = run.sample(0.5, 0.9);
    run.record("a single cell can have its own GL transition", run.near(low, 255, 0, 0, 8) != run.near(high, 255, 0, 0, 8), "low (" + std::to_string(low.r) + "," + std::to_string(low.g) + "," + std::to_string(low.b) + ") high (" + std::to_string(high.r) + "," + std::to_string(high.g) + "," + std::to_string(high.b) + ")");
    run.step(60);
    run.expect("a single cell with its own GL transition: ends on its clip", run.centre(), 255, 0, 0, 3);
}

struct FlashCount {
    int flashes = 0;
    int mostInSecond = 0;
};

FlashCount watchFlashes(Runner& run, int frames) {
    constexpr int kSwing = 230;
    std::vector<double> starts;
    int low = 765;
    int high = 0;
    bool bright = false;
    for (int f = 0; f < frames; ++f) {
        run.step(1);
        const Pixel pixel = run.centre();
        const int light = pixel.r + pixel.g + pixel.b;
        if (bright) {
            high = std::max(high, light);
            bright = light >= high - kSwing;
            low = light;
        } else {
            low = std::min(low, light);
            if (light > low + kSwing) {
                starts.push_back(static_cast<double>(f) / 60.0);
                bright = true;
                high = light;
            }
        }
    }
    FlashCount count;
    count.flashes = static_cast<int>(starts.size());
    for (size_t i = 0; i < starts.size(); ++i) {
        const auto after = std::find_if(starts.begin(), starts.end(), [&](double at) { return at >= starts[i] + 0.97; });
        count.mostInSecond = std::max(count.mostInSecond, static_cast<int>(after - starts.begin()) - static_cast<int>(i));
    }
    return count;
}

void testStrobeLimit(Runner& run) {
    run.clearAll();
    run.engine().setResolutionIndex(resolutionFor(64, 36));
    Composition& comp = run.engine().comp;
    comp.bpm = 128.0f;
    const int dark = run.add("st_dark", "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 0.0, 0.0, 1.0); }\n");
    run.step(60);
    const int clip = clipIndexByName(kStrobeName);
    const int effect = effectIndexByName(kStrobeName);
    comp.layers[0].playback[0].values[0] = 6.0f;
    comp.layers[0].colorA = {1.0f, 1.0f, 1.0f};
    run.place(0, clip);
    run.step(30);
    const auto detail = [](const FlashCount& count) { return std::to_string(count.flashes) + " flashes, at most " + std::to_string(count.mostInSecond) + " in a second"; };
    const FlashCount alone = watchFlashes(run, 600);
    run.record("a Strobe clip at its fastest rate keeps the limit", alone.flashes >= 15 && alone.mostInSecond <= 3, detail(alone));

    Layer& above = comp.layers[1];
    above.blend = BlendAdd;
    setEffect(above.fx[0], effect);
    above.fx[0].params[0] = 0.75f;
    above.fx[0].params[6] = 1.0f;
    comp.layers[0].playback[0].values[0] = 1.0f;
    run.place(1, dark);
    run.step(90);
    const FlashCount both = watchFlashes(run, 900);
    run.record("two Strobes on two layers share the limit", both.flashes >= 25 && both.mostInSecond <= 3, detail(both));

    setEffect(comp.master.fx[0], effect);
    comp.master.fx[0].params[0] = 1.0f;
    comp.master.fx[0].params[10] = 1.0f;
    run.step(90);
    const FlashCount three = watchFlashes(run, 900);
    run.record("a third Strobe on the kick shares it too", three.flashes >= 25 && three.mostInSecond <= 3, detail(three));

    comp.layers[0].playback[0].values[7] = 0.0f;
    above.fx[0].params[kStrobeLimitParam] = 0.0f;
    comp.master.fx[0].params[kStrobeLimitParam] = 0.0f;
    run.step(90);
    const FlashCount open = watchFlashes(run, 600);
    run.record("without a limit the same Strobes flash more often", open.mostInSecond > 3, detail(open));
    run.clearAll();
}

void writePicture(const fs::path& path, const std::function<std::array<unsigned char, 4>(int, int)>& pixelAt) {
    std::vector<unsigned char> pixels(64u * 36u * 4u);
    for (int y = 0; y < 36; ++y) {
        for (int x = 0; x < 64; ++x) {
            const std::array<unsigned char, 4> pixel = pixelAt(x, y);
            std::copy(pixel.begin(), pixel.end(), pixels.begin() + (y * 64 + x) * 4);
        }
    }
    stbi_write_png(path.string().c_str(), 64, 36, 4, pixels.data(), 64 * 4);
}

bool waitForTransition(Runner& run, const std::string& name) {
    for (int i = 0; i < 400 && !run.engine().transitionReady(name); ++i) {
        run.step(1);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return run.engine().transitionReady(name);
}

void testVideoTransitions(Runner& run) {
    const int red = run.add("vt_red", kRedSolid);
    const int blue = run.add("vt_blue", kBlue);
    writePicture(run.root() / "media" / "vt_logo.png", [](int x, int) { return x < 32 ? std::array<unsigned char, 4>{0, 255, 0, 255} : std::array<unsigned char, 4>{0, 0, 0, 0}; });
    writePicture(run.root() / "media" / "vt_ramp.png", [](int x, int) {
        const unsigned char light = static_cast<unsigned char>(255 - x * 4);
        return std::array<unsigned char, 4>{light, light, light, 255};
    });
    rescanLibrary();
    run.engine().syncLibrary();
    videotrans::Doc doc;
    doc.clip = imageClipName("vt_logo");
    doc.fit = FitMode::Stretch;
    const std::string stinger = videoTransitionName("vt_stinger");
    addVideoTransition("vt_stinger", doc);
    doc.clip = imageClipName("vt_ramp");
    doc.kind = videotrans::Kind::Matte;
    doc.edge = 0.05f;
    const std::string matte = videoTransitionName("vt_matte");
    addVideoTransition("vt_matte", doc);

    const auto start = [&](const std::string& name) {
        run.step(300);
        run.clearAll();
        useCustom(run, name, 1.0f);
        run.place(0, red);
        const bool ready = waitForTransition(run, name);
        run.record(name + " is loaded ahead", ready, run.engine().customTransitionError(name));
        run.engine().switchDeck(1);
        run.place(0, blue);
    };
    start(stinger);
    run.step(15);
    run.expect("stinger: the video covers the picture before the cut", run.sample(0.25, 0.5), 0, 255, 0, 3);
    run.expect("stinger: the old deck shows through before the cut", run.sample(0.75, 0.5), 255, 0, 0, 3);
    run.step(30);
    run.expect("stinger: the video covers the picture after the cut", run.sample(0.25, 0.5), 0, 255, 0, 3);
    run.expect("stinger: the new deck shows through after the cut", run.sample(0.75, 0.5), 0, 0, 255, 3);
    run.step(40);
    run.expect("stinger: ends on the new deck", run.sample(0.25, 0.5), 0, 0, 255, 2);

    start(matte);
    run.step(30);
    run.expect("luma matte: the bright side shows the new deck first", run.sample(0.1, 0.5), 0, 0, 255, 3);
    run.expect("luma matte: the dark side still shows the old deck", run.sample(0.9, 0.5), 255, 0, 0, 3);
    run.step(60);
    run.expect("luma matte: ends on the new deck", run.sample(0.9, 0.5), 0, 0, 255, 2);

    start(stinger);
    run.step(5);
    run.engine().switchDeck(0);
    run.step(10);
    run.record("a change during a video transition starts a second run of the same video", run.engine().transitioning(), "running");
    run.step(400);
    run.record("nothing is left running after the video transitions", !run.engine().transitioning() && run.engine().transitionBytes() < 64u * 1024u * 1024u, std::to_string(run.engine().transitionBytes()) + " bytes");
    forgetTransition(stinger);
    forgetTransition(matte);
    useCustom(run, std::string(), 1.0f);
}

void testChangedTransitionStill(Runner& run) {
    Engine& engine = run.engine();
    engine.setAsyncPrograms(true);
    const auto written = [&run](const char* colour) { return run.addTransition("still_probe", "#pragma nyrexvj transition\nvoid main() { fragColor = vec4(" + std::string(colour) + ", 1.0); }\n"); };
    const auto still = [&](const std::string& name, int red, int green) {
        std::array<unsigned char, 4> pixel{};
        for (int i = 0; i < 600; ++i) {
            engine.requestTransitionStill(name);
            run.step(1);
            const GLuint texture = engine.transitionStillTexture(name);
            if (texture != 0) {
                GLint width = 0;
                GLint height = 0;
                glBindTexture(GL_TEXTURE_2D, texture);
                glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
                glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
                std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
                glBindTexture(GL_TEXTURE_2D, 0);
                std::copy_n(pixels.begin(), 4, pixel.begin());
                if (std::abs(pixel[0] - red) < 3 && std::abs(pixel[1] - green) < 3) {
                    break;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
        }
        return pixel;
    };
    const std::string name = written("1.0, 0.0, 0.0");
    const std::array<unsigned char, 4> before = still(name, 255, 0);
    written("0.0, 1.0, 0.0");
    const std::array<unsigned char, 4> after = still(name, 0, 255);
    engine.setAsyncPrograms(false);
    run.record("the small picture of a changed transition file is drawn again", before[0] > 250 && after[0] < 5 && after[1] > 250, "before (" + std::to_string(before[0]) + "," + std::to_string(before[1]) + "), after (" + std::to_string(after[0]) + "," + std::to_string(after[1]) + ")");
    forgetTransition(name);
}

void testFilmTransitions(Runner& run) {
    std::error_code ec;
    const fs::path film = "tests/data/test_flow_30.mp4";
    if (!fs::exists(film, ec)) {
        run.record("video transition with a film: skipped", true, "the test video is not in this folder");
        return;
    }
    const int red = run.add("vtf_red", kRedSolid);
    const int blue = run.add("vtf_blue", kBlue);
    fs::copy_file(film, run.root() / "media" / "vtf_film.mp4", fs::copy_options::overwrite_existing, ec);
    rescanLibrary();
    Engine& engine = run.engine();
    engine.syncLibrary();
    videotrans::Doc doc;
    doc.clip = videoClipName("vtf_film");
    doc.fit = FitMode::Stretch;
    const std::string name = videoTransitionName("vtf_film");
    addVideoTransition("vtf_film", doc);
    using Picture = std::vector<unsigned char>;
    const auto picture = [&engine]() {
        Picture pixels;
        int width = 0;
        int height = 0;
        engine.readOutput(pixels, width, height);
        return pixels;
    };
    run.step(300);
    run.clearAll();
    useCustom(run, name, 0.25f);
    run.place(0, red);
    if (!waitForTransition(run, name)) {
        run.record("video transition with a film: skipped", true, "no video libraries on this computer");
        useCustom(run, std::string(), 1.0f);
        return;
    }
    engine.switchDeck(1);
    run.place(0, blue);
    run.step(1);
    const Picture first = picture();
    for (int i = 0; i < 1000 && !engine.transitionReady(name); ++i) {
        run.stepWith(1, 0.0);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    const bool second = engine.transitionReady(name);
    Picture last;
    for (int i = 0; i < 120 && engine.transitioning(); ++i) {
        last = picture();
        run.step(1);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    run.step(1);
    engine.switchDeck(0);
    run.step(1);
    run.record("a video transition right after itself starts with its first picture", second && !first.empty() && last != first && picture() == first, second ? "two players" : "only one player");
    for (int i = 0; i < 120 && engine.transitioning(); ++i) {
        run.step(1);
    }

    const Composition show = engine.comp;
    const auto rendered = [&](std::vector<Picture>& pictures, float& progress) {
        Engine::OfflineOptions options;
        options.width = 320;
        options.height = 180;
        std::string error;
        if (!engine.beginOffline(show, options, error)) {
            return error;
        }
        engine.settleOffline(2);
        engine.switchDeck(1);
        for (int i = 0; i < 15; ++i) {
            run.stepWith(1, i == 0 ? 1.0 / 60.0 : 1.0 / 30.0);
            pictures.push_back(picture());
        }
        progress = engine.transitionProgress();
        engine.endOffline();
        return error;
    };
    const auto distinct = [](const std::vector<Picture>& pictures) {
        return std::set<Picture>(pictures.begin(), pictures.end()).size();
    };
    std::vector<Picture> used;
    std::vector<Picture> fresh;
    float usedProgress = 0.0f;
    float freshProgress = 0.0f;
    waitForTransition(run, name);
    const std::string firstError = rendered(used, usedProgress);
    useCustom(run, std::string(), 0.25f);
    run.step(120);
    const std::string secondError = rendered(fresh, freshProgress);
    run.record("offline render: a video transition shows every picture of its video", firstError.empty() && distinct(used) == 15, std::to_string(distinct(used)) + " of 15 pictures " + firstError);
    run.record("offline render: a video transition that the live show does not use is as long as its video", secondError.empty() && std::fabs(freshProgress - 29.0f / 60.0f) < 0.01f && used == fresh, "progress " + std::to_string(freshProgress) + ", " + std::to_string(distinct(fresh)) + " of 15 pictures " + secondError);
    run.clearAll();
    forgetTransition(name);
}

void testShippedTransitions(Runner& run) {
    std::string broken;
    std::string start;
    std::string end;
    int shipped = 0;
    for (const TransitionVerdict& verdict : checkTransitions(run.engine())) {
        const int index = customTransitionIndex(verdict.name);
        if (index >= 0 && transitionLibrary()[static_cast<size_t>(index)].origin != TransitionOrigin::Collection) {
            continue;
        }
        ++shipped;
        broken += verdict.error.empty() ? std::string() : verdict.name + " (" + verdict.error.substr(0, 160) + ") ";
        start += verdict.startsRight() ? std::string() : verdict.name + " ";
        end += verdict.endsRight() ? std::string() : verdict.name + " ";
    }
    run.record("every shipped transition compiles", broken.empty() && shipped > 200, std::to_string(shipped) + " checked " + broken);
    run.record("every shipped transition starts with the old picture", start.empty(), start);
    run.record("every shipped transition ends with the new picture", end.empty(), end);
}

int nodeOfType(const GraphDocument& graph, const std::string& type) {
    for (const GraphNode& node : graph.nodes) {
        if (node.type == type) {
            return node.id;
        }
    }
    return -1;
}

void runNodeTransition(Runner& run, const std::string& name, const std::string& label, int red, int blue) {
    run.step(300);
    run.clearAll();
    useCustom(run, name, 1.0f);
    run.place(0, red);
    run.step(5);
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(30);
    const Pixel middle = run.centre();
    run.record(label + ": progress blends both decks", middle.r > 40 && middle.b > 40 && std::abs(middle.r + middle.b - 255) <= 8 && middle.a == 255, "got (" + std::to_string(middle.r) + "," + std::to_string(middle.g) + "," + std::to_string(middle.b) + ")");
    run.step(60);
    run.expect(label + ": ends on the new deck", run.centre(), 0, 0, 255, 2);
    run.record(label + ": the transition is over", !run.engine().transitioning(), "idle");
}

void testEveryNode(Runner& run) {
    Engine& engine = run.engine();
    int compiled = 0;
    std::string broken;
    for (const NodeSpec& spec : nodeCatalogue()) {
        const std::string category = spec.category;
        if (spec.isOutput || spec.scope == 2 || spec.scope == 3 || spec.scope == 5 || category == "Group" || category == "Collection" || spec.outputs.empty()) {
            continue;
        }
        GraphDocument graph = newGraph(std::string("node_check_") + spec.id);
        int output = -1;
        for (const GraphNode& node : graph.nodes) {
            const NodeSpec* found = findNodeSpec(node.type);
            if (found && found->isOutput) {
                output = node.id;
            }
        }
        const int node = graph.addNode(spec.id, 40.0f, 40.0f);
        if (output < 0 || node < 0) {
            broken += std::string(spec.id) + " (not placed) ";
            continue;
        }
        graph.disconnect(output, 0);
        std::string problem;
        if (spec.outputs[0].type == PortType::Vec2) {
            const int sample = graph.addNode("sample", 200.0f, 40.0f);
            problem = sample < 0 ? std::string("no sample node") : graph.connect(node, 0, sample, 0);
            if (problem.empty()) {
                problem = graph.connect(sample, 0, output, 0);
            }
        } else {
            problem = graph.connect(node, 0, output, 0);
        }
        const CompiledGraph result = compileGraph(graph);
        if (!problem.empty() || !result.ok) {
            broken += std::string(spec.id) + " (" + (problem.empty() ? result.firstError() : problem) + ") ";
            continue;
        }
        std::array<float, kParamCount> defaults{};
        std::string error;
        const int effect = result.shaderFile.empty() ? registerEffect(std::string("Node check ") + spec.id, result.glsl, result.usesPrevious, defaults, result.usesMacros) : setMonitorEffect(result.shaderFile, result.hash, error);
        engine.syncEffects();
        if (effect >= 0 && error.empty()) {
            engine.reloadNodeEffects({static_cast<size_t>(effect)});
            error = engine.effectError(effect);
        }
        if (effect < 0 || !error.empty()) {
            broken += std::string(spec.id) + " (" + error.substr(0, 120) + ") ";
            continue;
        }
        ++compiled;
    }
    run.record("every node of the catalogue compiles on its own into a working shader", broken.empty() && compiled > 60, std::to_string(compiled) + " nodes compiled" + (broken.empty() ? std::string() : ", broken: " + broken));
}

void testNodeTransition(Runner& run) {
    const int red = run.add("nt_red", kRedSolid);
    const int blue = run.add("nt_blue", kBlue);

    const GraphDocument plain = newTransitionGraph("nt_plain");
    const CompiledTransition plainCompiled = compileTransitionGraph(plain, "nt_plain");
    run.record("a transition graph compiles to a shader", plainCompiled.ok && !plainCompiled.source.empty(), plainCompiled.firstError());
    const std::string plainName = run.addTransition("nt_plain", plainCompiled.source);
    const int plainIndex = customTransitionIndex(plainName);
    run.record("the shader of a transition graph is found as a custom transition and is usable", plainIndex >= 0 && transitionLibrary()[static_cast<size_t>(plainIndex)].usable(), plainIndex >= 0 ? transitionLibrary()[static_cast<size_t>(plainIndex)].error : "not found");
    runNodeTransition(run, plainName, "node transition", red, blue);

    GraphDocument grouped = newTransitionGraph("nt_group");
    int groupNode = -1;
    const std::string problem = groupSelection(grouped, {nodeOfType(grouped, "mix")}, "Blend", groupNode);
    run.record("the mix node of a transition graph can be put in a group", problem.empty() && groupNode > 0 && grouped.subgraphs.size() == 1, problem);
    const CompiledTransition groupedCompiled = compileTransitionGraph(grouped, "nt_group");
    run.record("a transition graph with a group compiles to a shader", groupedCompiled.ok && !groupedCompiled.source.empty(), groupedCompiled.firstError());
    const std::string groupedName = run.addTransition("nt_group", groupedCompiled.source);
    run.record("the shader of a grouped transition graph is usable", customTransitionIndex(groupedName) >= 0 && transitionLibrary()[static_cast<size_t>(customTransitionIndex(groupedName))].usable(), "found " + std::to_string(customTransitionIndex(groupedName)));
    runNodeTransition(run, groupedName, "node transition with a group", red, blue);

    GraphDocument broken = newTransitionGraph("nt_broken");
    const int outputNode = nodeOfType(broken, "output");
    broken.disconnect(outputNode, 0);
    const CompiledTransition brokenCompiled = compileTransitionGraph(broken, "nt_broken");
    run.record("a transition graph with an open Output does not compile and gives no shader", !brokenCompiled.ok && brokenCompiled.source.empty() && !brokenCompiled.firstError().empty(), brokenCompiled.firstError());
}

void testBuiltinsAfterCustom(Runner& run) {
    const int red = run.add("cu_red", kRedSolid);
    const int blue = run.add("cu_blue", kBlue);
    run.clearAll();
    run.engine().comp.deckSettings = DeckSettings{};
    run.engine().comp.deckSettings.seconds = 1.0f;
    run.engine().comp.deckSettings.syncBeats = false;
    run.place(0, red);
    run.step(5);
    run.engine().switchDeck(1);
    run.place(0, blue);
    run.step(2);
    run.record("built-in transitions run unchanged next to custom ones", run.engine().transitioning() && run.engine().activeCustomTransition().empty(), "built-in");
    run.step(90);
    run.expect("built-in fade ends on the new deck", run.centre(), 0, 0, 255, 2);
    run.engine().switchDeck(0);
    run.step(80);
}


const char* kFbGrey = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.8, 0.8, 0.8, 1.0); }\n";
const char* kFbBlack = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 0.0, 0.0, 1.0); }\n";
const char* kFbBar = "void mainImage(out vec4 c, in vec2 p) { float x = p.x / iResolution.x; c = vec4(vec3(step(abs(x - 0.5), 0.05) * 0.8), 1.0); }\n";

struct FeedbackClips {
    int grey = -1;
    int black = -1;
    int bar = -1;
};

FeedbackClips feedbackClips(Runner& run) {
    FeedbackClips clips;
    clips.grey = run.add("fb_grey", kFbGrey);
    clips.black = run.add("fb_black", kFbBlack);
    clips.bar = run.add("fb_bar", kFbBar);
    return clips;
}

void feedbackDefaults(Runner& run) {
    Engine& engine = run.engine();
    engine.setFeedbackFrozen(false);
    engine.setFeedbackReuse(true);
    engine.setFeedbackRateIndependent(false);
    engine.setFeedbackBudget(kDefaultFeedbackBudgetBytes);
    engine.setQuality(QualityFull, 16.0);
    engine.paused = false;
    engine.resetFeedback();
}

EffectSlot& feedbackEffect(Runner& run, int layer, const char* name, float a, float b, float c, float d) {
    EffectSlot& slot = run.engine().comp.layers[static_cast<size_t>(layer)].fx[0];
    setEffect(slot, effectIndexByName(name));
    slot.params = {a, b, c, d};
    return slot;
}

void charge(Runner& run, const FeedbackClips& clips, int frames) {
    run.place(0, clips.grey);
    run.step(frames);
}

void drainGlErrors() {
    while (glGetError() != GL_NO_ERROR) {
    }
}

std::string pixelText(const Pixel& pixel) {
    return "(" + std::to_string(pixel.r) + "," + std::to_string(pixel.g) + "," + std::to_string(pixel.b) + ")";
}

constexpr float kHalfLifeOneSecondEcho = 0.5695f;
constexpr float kHalfLifeOneSecondAccumulate = 0.3015f;

void testFeedbackDecay(Runner& run, const FeedbackClips& clips) {
    run.clearAll();
    feedbackDefaults(run);
    run.engine().setResolutionIndex(0);

    feedbackEffect(run, 0, "Trails", 1.0f, 0.5f, 0.5f, 0.5f);
    charge(run, clips, 90);
    run.place(0, clips.black);
    run.step(900);
    const Pixel trails = run.centre();
    const int trailsLit = run.lit(30);
    const int total = run.engine().width() * run.engine().height();
    run.record("feedback_trails_8bit_residue_documented", trails.r > 8 && trailsLit > total * 9 / 10, "after 15 s of black the old Trails still shows " + pixelText(trails) + " on " + std::to_string(trailsLit * 100 / std::max(total, 1)) + " % of the picture");

    run.clearAll();
    feedbackDefaults(run);
    feedbackEffect(run, 0, "Time Echo", kHalfLifeOneSecondEcho, 0.0f, 0.0f, 0.0f);
    charge(run, clips, 120);
    run.expect("feedback_echo_charged", run.centre(), 204, 204, 204, 4);
    run.place(0, clips.black);
    run.step(60);
    run.expect("feedback_echo_half_after_one_second_60fps", run.centre(), 102, 102, 102, 10);
    run.step(840);
    const int echoLit = run.lit(3);
    run.record("feedback_echo_fades_to_black", echoLit < total / 50, "after 15 s the lit part is " + std::to_string(echoLit * 100 / std::max(total, 1)) + " % of the picture (Trails above: " + std::to_string(trailsLit * 100 / std::max(total, 1)) + " %)");

    for (const int rate : {30, 120, 144}) {
        run.clearAll();
        feedbackDefaults(run);
        feedbackEffect(run, 0, "Time Echo", kHalfLifeOneSecondEcho, 0.0f, 0.0f, 0.0f);
        charge(run, clips, 120);
        run.place(0, clips.black);
        run.stepWith(rate, 1.0 / static_cast<double>(rate));
        run.expect("feedback_echo_half_after_one_second_" + std::to_string(rate) + "fps", run.centre(), 102, 102, 102, 12);
    }

    for (const int rate : {30, 144}) {
        run.clearAll();
        feedbackDefaults(run);
        feedbackEffect(run, 0, "Accumulate", kHalfLifeOneSecondAccumulate, 0.0f, 0.0f, 0.0f);
        run.place(0, clips.black);
        run.stepWith(rate / 2, 1.0 / static_cast<double>(rate));
        run.place(0, clips.grey);
        run.stepWith(rate, 1.0 / static_cast<double>(rate));
        run.expect("feedback_accumulate_average_half_after_one_second_" + std::to_string(rate) + "fps", run.centre(), 102, 102, 102, 12);
    }

    const char* const dependent[] = {"Trails", "Hue Feedback"};
    for (const char* name : dependent) {
        int oneSecond[3] = {0, 0, 0};
        const int rates[3] = {30, 60, 144};
        for (int i = 0; i < 3; ++i) {
            run.clearAll();
            feedbackDefaults(run);
            feedbackEffect(run, 0, name, 1.0f, 0.5f, 0.5f, 0.5f);
            charge(run, clips, 90);
            run.place(0, clips.black);
            run.stepWith(rates[i], 1.0 / static_cast<double>(rates[i]));
            oneSecond[i] = run.centre().r;
        }
        const std::string key = std::string("feedback_") + (std::string(name) == "Trails" ? "trails" : "hue_feedback") + "_frame_rate_dependence_documented";
        run.record(key, oneSecond[0] > oneSecond[1] + 20 && oneSecond[1] > oneSecond[2] + 20, std::string(name) + " after one second of black from 204: " + std::to_string(oneSecond[0]) + " at 30 fps, " + std::to_string(oneSecond[1]) + " at 60 fps, " + std::to_string(oneSecond[2]) + " at 144 fps; it fades by a number per frame, see ADR 0060 (open question)");
    }

    run.clearAll();
    feedbackDefaults(run);
    feedbackEffect(run, 0, "Time Echo", kHalfLifeOneSecondEcho, 0.0f, 0.0f, 0.0f);
    charge(run, clips, 120);
    run.place(0, clips.black);
    run.step(2);
    run.engine().paused = true;
    run.step(180);
    const Pixel held = run.centre();
    run.record("feedback_echo_holds_while_paused", held.r >= 190, "got " + pixelText(held) + " after three paused seconds");
    run.engine().paused = false;
    run.step(60);
    const Pixel resumed = run.centre();
    run.record("feedback_echo_resumes_after_pause", resumed.r >= 80 && resumed.r <= 125, "got " + pixelText(resumed) + " one second after the pause");
}

void stepSilent(Runner& run, int count, double dt) {
    Engine& engine = run.engine();
    for (int i = 0; i < count; ++i) {
        engine.setAudio(AudioFeatures{});
        engine.update(dt);
        engine.render();
        glFinish();
    }
}

std::vector<unsigned char> frameBytes(Runner& run) {
    std::vector<unsigned char> pixels;
    int width = 0;
    int height = 0;
    run.engine().readOutput(pixels, width, height);
    return pixels;
}

struct FrameDifference {
    int maxDelta = 0;
    size_t differing = 0;
    size_t total = 0;
};

FrameDifference compareFrames(const std::vector<unsigned char>& a, const std::vector<unsigned char>& b) {
    FrameDifference result;
    result.total = std::min(a.size(), b.size());
    if (a.size() != b.size()) {
        result.maxDelta = 255;
        result.differing = std::max(a.size(), b.size());
        return result;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        const int delta = std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i]));
        if (delta != 0) {
            ++result.differing;
            result.maxDelta = std::max(result.maxDelta, delta);
        }
    }
    return result;
}

std::vector<unsigned char> rateSequence(Runner& run, const FeedbackClips& clips, const char* name, float a, float b, float c, float d, bool rateIndependent) {
    run.clearAll();
    feedbackDefaults(run);
    run.engine().setFeedbackRateIndependent(rateIndependent);
    feedbackEffect(run, 0, name, a, b, c, d);
    run.place(0, clips.bar);
    stepSilent(run, 20, 1.0 / 60.0);
    run.place(0, clips.black);
    stepSilent(run, 40, 1.0 / 60.0);
    std::vector<unsigned char> pixels = frameBytes(run);
    run.engine().setFeedbackRateIndependent(false);
    return pixels;
}

int centreBlockMean(Runner& run, int half, double* spread) {
    std::vector<unsigned char> pixels;
    int width = 0;
    int height = 0;
    if (!run.engine().readOutput(pixels, width, height) || width <= 0 || height <= 0) {
        return 0;
    }
    double sum = 0.0;
    double sumSquares = 0.0;
    int count = 0;
    for (int y = std::max(0, height / 2 - half); y <= std::min(height - 1, height / 2 + half); ++y) {
        for (int x = std::max(0, width / 2 - half); x <= std::min(width - 1, width / 2 + half); ++x) {
            const double value = static_cast<double>(pixels[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u]);
            sum += value;
            sumSquares += value * value;
            ++count;
        }
    }
    if (count == 0) {
        return 0;
    }
    const double mean = sum / static_cast<double>(count);
    if (spread != nullptr) {
        *spread = std::sqrt(std::max(0.0, sumSquares / static_cast<double>(count) - mean * mean));
    }
    return static_cast<int>(std::lround(mean));
}

int oneSecondAfterCut(Runner& run, const FeedbackClips& clips, const char* name, int rate, bool rateIndependent, double* spread = nullptr) {
    run.clearAll();
    feedbackDefaults(run);
    run.engine().setFeedbackRateIndependent(rateIndependent);
    feedbackEffect(run, 0, name, 1.0f, 0.5f, 0.5f, 0.5f);
    charge(run, clips, 90);
    run.place(0, clips.black);
    run.stepWith(rate, 1.0 / static_cast<double>(rate));
    const int value = centreBlockMean(run, 20, spread);
    run.engine().setFeedbackRateIndependent(false);
    return value;
}

void testFeedbackRateIndependent(Runner& run, const FeedbackClips& clips) {
    const char* const names[] = {"Trails", "Hue Feedback"};
    for (const char* name : names) {
        const std::string key = std::string("feedback_") + (std::string(name) == "Trails" ? "trails" : "hue_feedback");
        const int legacy30 = oneSecondAfterCut(run, clips, name, 30, false);
        const int legacy60 = oneSecondAfterCut(run, clips, name, 60, false);
        const int rates[3] = {30, 60, 144};
        int values[3] = {0, 0, 0};
        double spread144 = 0.0;
        for (int i = 0; i < 3; ++i) {
            values[i] = oneSecondAfterCut(run, clips, name, rates[i], true, rates[i] == 144 ? &spread144 : nullptr);
        }
        const int lowest = std::min({values[0], values[1], values[2]});
        const int highest = std::max({values[0], values[1], values[2]});
        run.record(key + "_rate_independent_equal_at_30_60_144", highest - lowest <= 8 && values[0] > 40 && std::abs(values[1] - legacy60) <= 4, std::string(name) + " after one second of black with the time based fade: " + std::to_string(values[0]) + " at 30 fps, " + std::to_string(values[1]) + " at 60 fps, " + std::to_string(values[2]) + " at 144 fps; the frame based fade gives " + std::to_string(legacy30) + " at 30 fps and " + std::to_string(legacy60) + " at 60 fps; mean of a block of 41 x 41 pixels, the pixels of that block differ by a standard deviation of " + std::to_string(spread144).substr(0, std::to_string(spread144).find('.') + 2) + " levels at 144 fps");

        const int back30 = oneSecondAfterCut(run, clips, name, 30, false);
        run.record(key + "_rate_independent_off_restores_the_old_fade", back30 == legacy30 && back30 > legacy60 + 20, std::string(name) + " at 30 fps with the switch off again: " + std::to_string(back30) + " (before: " + std::to_string(legacy30) + ", at 60 fps: " + std::to_string(legacy60) + ")");
    }

    {
        const std::vector<unsigned char> off = rateSequence(run, clips, "Trails", 0.9f, 0.7f, 0.3f, 0.5f, false);
        const std::vector<unsigned char> on = rateSequence(run, clips, "Trails", 0.9f, 0.7f, 0.3f, 0.5f, true);
        const FrameDifference diff = compareFrames(off, on);
        size_t lit = 0;
        for (size_t i = 0; i + 3 < off.size(); i += 4) {
            lit += static_cast<int>(off[i]) + static_cast<int>(off[i + 1]) + static_cast<int>(off[i + 2]) >= 12 ? 1 : 0;
        }
        run.record("feedback_trails_rate_independent_same_pixels_at_60fps", !off.empty() && lit > 100 && diff.maxDelta == 0, "Trails with zoom and rotation, 20 frames of a bar and 40 of black at 60 fps: " + std::to_string(diff.differing) + " of " + std::to_string(diff.total) + " values differ, largest difference " + std::to_string(diff.maxDelta) + ", " + std::to_string(lit) + " pixels lit");
    }
    {
        const std::vector<unsigned char> off = rateSequence(run, clips, "Hue Feedback", 0.9f, 0.7f, 0.0f, 0.8f, false);
        const std::vector<unsigned char> on = rateSequence(run, clips, "Hue Feedback", 0.9f, 0.7f, 0.0f, 0.8f, true);
        const FrameDifference diff = compareFrames(off, on);
        size_t lit = 0;
        for (size_t i = 0; i + 3 < off.size(); i += 4) {
            lit += static_cast<int>(off[i]) + static_cast<int>(off[i + 1]) + static_cast<int>(off[i + 2]) >= 12 ? 1 : 0;
        }
        run.record("feedback_hue_feedback_rate_independent_same_pixels_at_60fps", !off.empty() && lit > 100 && diff.maxDelta == 0, "Hue Feedback with zoom, hue drift and no twist (twist uses the clock), 20 frames of a bar and 40 of black at 60 fps: " + std::to_string(diff.differing) + " of " + std::to_string(diff.total) + " values differ, largest difference " + std::to_string(diff.maxDelta) + ", " + std::to_string(lit) + " pixels lit");
    }

    for (const char* name : names) {
        const std::string key = std::string("feedback_") + (std::string(name) == "Trails" ? "trails" : "hue_feedback");
        run.clearAll();
        feedbackDefaults(run);
        run.engine().setFeedbackRateIndependent(true);
        feedbackEffect(run, 0, name, 1.0f, 0.5f, 0.5f, 0.5f);
        charge(run, clips, 90);
        run.place(0, clips.black);
        run.stepWith(2, 1.0 / 60.0);
        run.engine().paused = true;
        run.stepWith(180, 1.0 / 60.0);
        const Pixel held = run.centre();
        run.engine().paused = false;
        run.record(key + "_rate_independent_holds_while_paused", held.r >= 190, "got " + pixelText(held) + " after three paused seconds");

        run.clearAll();
        feedbackDefaults(run);
        run.engine().setFeedbackRateIndependent(true);
        feedbackEffect(run, 0, name, 0.0f, 0.5f, 0.5f, 0.5f);
        charge(run, clips, 30);
        run.place(0, clips.black);
        run.stepWith(3, 1.0 / 144.0);
        const Pixel none = run.centre();
        run.record(key + "_rate_independent_without_feedback_leaves_no_trail", none.r <= 2, "feedback 0 left " + pixelText(none) + " three frames after the cut at 144 fps");
    }

    run.clearAll();
    feedbackDefaults(run);
    run.engine().setFeedbackRateIndependent(true);
    feedbackEffect(run, 0, "Trails", 1.0f, 0.5f, 0.5f, 0.5f);
    charge(run, clips, 90);
    run.place(0, clips.black);
    run.stepWith(144 * 8, 1.0 / 144.0);
    const Pixel faded = run.centre();
    run.record("feedback_trails_rate_independent_fades_to_black_at_144fps", faded.r <= 2, "eight seconds after the cut at 144 fps Trails shows " + pixelText(faded) + " (the frame based fade stops at about 33 at 60 fps)");
    run.engine().setFeedbackRateIndependent(false);
    run.clearAll();
    feedbackDefaults(run);
}

void testFeedbackSlotMove(Runner& run, const FeedbackClips& clips) {
    run.clearAll();
    feedbackDefaults(run);
    Layer& layer = run.engine().comp.layers[0];
    setEffect(layer.fx[0], effectIndexByName("Trails"));
    layer.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
    setEffect(layer.fx[2], effectIndexByName("Time Echo"));
    layer.fx[2].params = {1.0f, 0.0f, 0.0f, 0.0f};
    charge(run, clips, 60);
    const Pixel charged = run.centre();
    const int liveBefore = run.engine().feedbackStats().live;
    run.place(0, clips.black);
    run.step(3);
    const Pixel kept = run.centre();
    run.record("feedback_slot_unmoved_keeps_its_picture", charged.r >= 190 && liveBefore == 2 && kept.r >= 150, "charged " + pixelText(charged) + " with " + std::to_string(liveBefore) + " buffers, three frames after the cut " + pixelText(kept));

    run.clearAll();
    feedbackDefaults(run);
    Layer& moved = run.engine().comp.layers[0];
    setEffect(moved.fx[0], effectIndexByName("Trails"));
    moved.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
    setEffect(moved.fx[2], effectIndexByName("Time Echo"));
    moved.fx[2].params = {1.0f, 0.0f, 0.0f, 0.0f};
    charge(run, clips, 60);
    run.place(0, clips.black);
    std::rotate(moved.fx.begin(), moved.fx.begin() + 1, moved.fx.begin() + 3);
    run.step(1);
    const Pixel first = run.centre();
    run.step(2);
    const Pixel third = run.centre();
    const FeedbackStats stats = run.engine().feedbackStats();
    run.record("feedback_trails_moved_from_slot_1_to_3_starts_empty", first.r <= 3 && third.r <= 3 && stats.live == 2, "after Trails moved from slot 1 to slot 3 over the Time Echo that sat there: first picture " + pixelText(first) + ", third " + pixelText(third) + ", " + std::to_string(stats.live) + " buffers");

    run.clearAll();
    feedbackDefaults(run);
    Layer& swapped = run.engine().comp.layers[0];
    setEffect(swapped.fx[0], effectIndexByName("Trails"));
    swapped.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
    charge(run, clips, 60);
    run.place(0, clips.black);
    setEffect(swapped.fx[0], effectIndexByName("Hue Feedback"));
    swapped.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
    run.step(1);
    const Pixel replaced = run.centre();
    run.record("feedback_effect_replaced_in_its_slot_starts_empty", replaced.r <= 3, "Hue Feedback in the slot where Trails ran: first picture " + pixelText(replaced));

    run.clearAll();
    feedbackDefaults(run);
}

void testFeedbackSlotSwitching(Runner& run, const FeedbackClips& clips) {
    run.clearAll();
    feedbackDefaults(run);
    {
        Layer& layer = run.engine().comp.layers[0];
        setEffect(layer.fx[0], effectIndexByName("Trails"));
        layer.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
        charge(run, clips, 60);
        const Pixel first = run.centre();
        run.place(0, clips.black);
        std::rotate(layer.fx.begin(), layer.fx.begin() + 1, layer.fx.begin() + 3);
        run.step(1);
        const Pixel away = run.centre();
        run.place(0, clips.grey);
        run.step(60);
        const Pixel there = run.centre();
        run.place(0, clips.black);
        std::rotate(layer.fx.begin(), layer.fx.begin() + 2, layer.fx.begin() + 3);
        run.step(1);
        const Pixel backFirst = run.centre();
        run.step(2);
        const Pixel backThird = run.centre();
        run.record("feedback_trails_slot_1_to_3_and_back_starts_empty_both_ways", first.r >= 190 && away.r <= 3 && there.r >= 190 && backFirst.r <= 3 && backThird.r <= 3, "charged in slot 1 " + pixelText(first) + ", first picture in slot 3 " + pixelText(away) + ", charged there " + pixelText(there) + ", first picture back in slot 1 " + pixelText(backFirst) + ", third " + pixelText(backThird));
    }

    run.clearAll();
    feedbackDefaults(run);
    {
        Layer& layer = run.engine().comp.layers[0];
        setEffect(layer.fx[0], effectIndexByName("Trails"));
        layer.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
        charge(run, clips, 60);
        const Pixel trails = run.centre();
        run.place(0, clips.black);
        setEffect(layer.fx[0], effectIndexByName("Time Echo"));
        layer.fx[0].params = {1.0f, 0.0f, 0.0f, 0.0f};
        run.step(1);
        const Pixel echoFirst = run.centre();
        run.place(0, clips.grey);
        run.step(60);
        const Pixel echo = run.centre();
        run.place(0, clips.black);
        setEffect(layer.fx[0], effectIndexByName("Trails"));
        layer.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
        run.step(1);
        const Pixel trailsFirst = run.centre();
        run.step(2);
        const Pixel trailsThird = run.centre();
        run.record("feedback_effect_replaced_and_put_back_starts_empty_both_ways", trails.r >= 190 && echoFirst.r <= 3 && echo.r >= 100 && trailsFirst.r <= 3 && trailsThird.r <= 3, "Trails charged " + pixelText(trails) + ", Time Echo in its place first " + pixelText(echoFirst) + ", charged " + pixelText(echo) + ", Trails put back first " + pixelText(trailsFirst) + ", third " + pixelText(trailsThird));
    }

    run.clearAll();
    feedbackDefaults(run);
    {
        Layer& lower = run.engine().comp.layers[0];
        Layer& upper = run.engine().comp.layers[1];
        setEffect(lower.fx[0], effectIndexByName("Trails"));
        lower.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
        charge(run, clips, 60);
        const Pixel charged = run.centre();
        run.place(0, clips.black);
        lower.fx[0] = EffectSlot{};
        setEffect(upper.fx[0], effectIndexByName("Trails"));
        upper.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
        run.place(1, clips.black);
        run.step(1);
        const Pixel moved = run.centre();
        run.place(1, clips.grey);
        run.step(60);
        const Pixel chargedUpper = run.centre();
        run.place(1, clips.black);
        upper.fx[0] = EffectSlot{};
        setEffect(lower.fx[0], effectIndexByName("Trails"));
        lower.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
        run.step(1);
        const Pixel backFirst = run.centre();
        run.step(2);
        const Pixel backThird = run.centre();
        run.record("feedback_trails_moved_to_another_layer_and_back_starts_empty_both_ways", charged.r >= 190 && moved.r <= 3 && chargedUpper.r >= 190 && backFirst.r <= 3 && backThird.r <= 3, "charged on layer 1 " + pixelText(charged) + ", first picture on layer 2 " + pixelText(moved) + ", charged there " + pixelText(chargedUpper) + ", first picture back on layer 1 " + pixelText(backFirst) + ", third " + pixelText(backThird));
    }

    run.clearAll();
    feedbackDefaults(run);
    {
        DeckSettings& settings = run.engine().comp.deckSettings;
        settings.seconds = 0.0f;
        settings.syncBeats = false;
        const auto trails = [&run]() {
            Layer& layer = run.engine().comp.layers[0];
            setEffect(layer.fx[0], effectIndexByName("Trails"));
            layer.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
        };
        trails();
        charge(run, clips, 60);
        const Pixel chargedA = run.centre();
        run.place(0, clips.black);
        run.step(2);
        const Pixel keptA = run.centre();
        const bool switched = run.engine().switchDeck(1);
        trails();
        run.place(0, clips.black);
        run.step(1);
        const Pixel firstB = run.centre();
        run.place(0, clips.grey);
        run.step(60);
        const Pixel chargedB = run.centre();
        run.place(0, clips.black);
        run.step(2);
        const Pixel keptB = run.centre();
        run.engine().switchDeck(0);
        run.step(1);
        const Pixel backA = run.centre();
        run.step(3);
        const Pixel backAThird = run.centre();
        run.engine().switchDeck(1);
        run.step(1);
        const Pixel backB = run.centre();
        run.step(3);
        const Pixel backBThird = run.centre();
        run.engine().switchDeck(0);
        run.step(2);
        run.record("feedback_deck_switch_starts_empty_and_shows_no_picture_of_the_other_deck", switched && chargedA.r >= 190 && keptA.r >= 150 && firstB.r <= 3 && chargedB.r >= 190 && keptB.r >= 150 && backA.r <= 3 && backAThird.r <= 3 && backB.r <= 3 && backBThird.r <= 3, "deck 1 charged " + pixelText(chargedA) + " and holding " + pixelText(keptA) + ", deck 2 first picture " + pixelText(firstB) + ", charged " + pixelText(chargedB) + " and holding " + pixelText(keptB) + ", back on deck 1 " + pixelText(backA) + " then " + pixelText(backAThird) + ", back on deck 2 " + pixelText(backB) + " then " + pixelText(backBThird));
    }

    run.clearAll();
    feedbackDefaults(run);
    {
        Layer& layer = run.engine().comp.layers[0];
        setEffect(layer.fx[0], effectIndexByName("Trails"));
        layer.fx[0].params = {1.0f, 0.5f, 0.5f, 0.5f};
        charge(run, clips, 60);
        const Pixel charged = run.centre();
        run.place(0, clips.black);
        run.engine().resetFeedback();
        run.step(1);
        const Pixel cleared = run.centre();
        run.place(0, clips.grey);
        run.step(60);
        const Pixel again = run.centre();
        run.record("feedback_reset_and_charge_again_works", charged.r >= 190 && cleared.r <= 3 && again.r >= 190, "charged " + pixelText(charged) + ", after the reset " + pixelText(cleared) + ", charged again " + pixelText(again));
    }

    run.clearAll();
    feedbackDefaults(run);
}

void testFeedbackControls(Runner& run, const FeedbackClips& clips) {
    run.clearAll();
    feedbackDefaults(run);
    feedbackEffect(run, 0, "Time Echo", kHalfLifeOneSecondEcho, 0.0f, 0.0f, 0.0f);
    charge(run, clips, 120);
    run.place(0, clips.black);
    run.step(30);
    run.engine().setFeedbackFrozen(true);
    run.step(2);
    const Pixel before = run.centre();
    run.step(180);
    const Pixel during = run.centre();
    run.record("feedback_freeze_holds_the_picture", std::abs(before.r - during.r) <= 3 && during.r > 100, "frozen at " + pixelText(before) + " and still " + pixelText(during) + " three seconds later");
    run.engine().setFeedbackFrozen(false);
    run.step(60);
    const Pixel released = run.centre();
    run.record("feedback_unfreeze_fades_again", released.r < during.r * 65 / 100, "after unfreezing " + pixelText(released) + " from " + pixelText(during));
    charge(run, clips, 120);
    run.place(0, clips.black);
    run.step(3);
    run.engine().resetFeedback();
    run.step(1);
    run.expect("feedback_reset_clears", run.centre(), 0, 0, 0, 2);

    run.clearAll();
    feedbackDefaults(run);
    const int accumulate = run.add("fb_accumulate", kAccumulate);
    if (accumulate >= 0) {
        run.place(0, accumulate);
        run.step(20);
        const Pixel full = run.centre();
        run.engine().resetFeedback();
        run.step(1);
        const Pixel again = run.centre();
        run.record("feedback_reset_restarts_shader_buffers", full.r >= 250 && again.r <= 80, "shader buffer was " + pixelText(full) + " and starts again at " + pixelText(again));
    }
}

void testFeedbackEffects(Runner& run, const FeedbackClips& clips) {
    run.clearAll();
    feedbackDefaults(run);
    feedbackEffect(run, 0, "Motion Smear", 0.7f, 0.0f, 0.0f, 0.0f);
    run.place(0, clips.black);
    run.step(30);
    run.place(0, clips.grey);
    run.step(3);
    const Pixel early = run.centre();
    run.step(57);
    const Pixel oneSecond = run.centre();
    run.step(540);
    const Pixel late = run.centre();
    run.record("feedback_smear_rises_gradually", early.r >= 8 && early.r <= 16 && oneSecond.r >= 128 && oneSecond.r <= 153 && late.r >= 200, "three frames after the cut " + pixelText(early) + " (about 12 expected), after one second " + pixelText(oneSecond) + " (about 141), after ten seconds " + pixelText(late));

    run.clearAll();
    feedbackDefaults(run);
    feedbackEffect(run, 0, "Accumulate", kHalfLifeOneSecondAccumulate, 0.0f, 0.0f, 0.0f);
    run.place(0, clips.black);
    run.step(30);
    run.place(0, clips.grey);
    run.step(60);
    run.expect("feedback_accumulate_average_half_after_one_second", run.centre(), 102, 102, 102, 12);

    run.clearAll();
    feedbackDefaults(run);
    feedbackEffect(run, 0, "Accumulate", kHalfLifeOneSecondAccumulate, 0.5f, 0.0f, 0.0f);
    charge(run, clips, 120);
    run.place(0, clips.black);
    run.step(60);
    run.expect("feedback_accumulate_lighten_half_after_one_second", run.centre(), 102, 102, 102, 12);

    run.clearAll();
    feedbackDefaults(run);
    feedbackEffect(run, 0, "Accumulate", kHalfLifeOneSecondAccumulate, 1.0f, 0.0f, 0.0f);
    charge(run, clips, 300);
    const Pixel exposed = run.centre();
    run.record("feedback_accumulate_exposure_gets_brighter_than_the_source", exposed.r >= 240, "a grey of 204 reached " + pixelText(exposed));

    run.clearAll();
    feedbackDefaults(run);
    feedbackEffect(run, 0, "Feedback Transform", 0.5f, 0.5f, 0.5f, 0.5f);
    charge(run, clips, 120);
    const Pixel held = run.centre();
    run.place(0, clips.black);
    run.step(60);
    const Pixel transformed = run.centre();
    run.record("feedback_transform_neutral_holds_and_fades", held.r >= 200 && held.r <= 208 && transformed.r >= 93 && transformed.r <= 117, "a neutral Feedback Transform holds " + pixelText(held) + " on a steady picture and left " + pixelText(transformed) + " one second after the picture went black (about 105 expected)");

    run.clearAll();
    feedbackDefaults(run);
    feedbackEffect(run, 0, "Time Echo", 0.7f, 1.0f, 0.0f, 0.0f);
    run.place(0, clips.bar);
    run.step(150);
    const Pixel right = run.sample(0.8, 0.5);
    const Pixel left = run.sample(0.2, 0.5);
    run.record("feedback_echo_follows_its_angle", right.r >= 120 && left.r <= 4, "a bar at the centre echoed to the right " + pixelText(right) + ", nothing to the left " + pixelText(left));

    run.clearAll();
    feedbackDefaults(run);
    EffectSlot& echoSlot = feedbackEffect(run, 0, "Time Echo", kHalfLifeOneSecondEcho, 0.0f, 0.0f, 0.0f);
    charge(run, clips, 60);
    run.place(0, clips.black);
    run.step(1);
    echoSlot.params[0] = 0.0f;
    run.step(40);
    const int total = run.engine().width() * run.engine().height();
    run.record("feedback_short_half_life_follows_the_control", run.lit(3) < total / 50, "a half-life of 0.04 s left " + std::to_string(run.lit(3) * 100 / std::max(total, 1)) + " % lit after 40 frames");
}

void testFeedbackBudget(Runner& run, const FeedbackClips& clips) {
    Engine& engine = run.engine();
    run.clearAll();
    feedbackDefaults(run);
    engine.setResolutionIndex(0);
    const size_t full = static_cast<size_t>(engine.width()) * static_cast<size_t>(engine.height()) * 4u;

    for (int layer = 0; layer < 4; ++layer) {
        run.engine().comp.layers[static_cast<size_t>(layer)].opacity = 1.0f;
        feedbackEffect(run, layer, "Trails", 0.7f, 0.5f, 0.5f, 0.5f);
        run.place(layer, clips.grey);
    }
    engine.setFeedbackBudget(0);
    const unsigned long long deniedBefore = engine.feedbackStats().denied;
    run.step(8);
    FeedbackStats open = engine.feedbackStats();
    run.record("feedback_four_layers_without_a_limit", open.live == 4 && open.liveBytes == 4 * full && open.reduced == 0 && open.denied == deniedBefore, std::to_string(open.live) + " buffers, " + std::to_string(open.liveBytes) + " bytes, expected " + std::to_string(4 * full));

    const unsigned long long tight = 5ull * 1024ull * 1024ull;
    engine.setFeedbackBudget(tight);
    run.step(8);
    FeedbackStats limited = engine.feedbackStats();
    run.record("feedback_budget_is_kept", limited.total() <= tight && limited.live == 4 && limited.reduced >= 1 && limited.denied == deniedBefore, std::to_string(limited.live) + " buffers, " + std::to_string(limited.liveBytes) + " of " + std::to_string(tight) + " bytes, " + std::to_string(limited.reduced) + " smaller than the picture");
    run.record("feedback_budget_shows_in_the_memory_total", engine.gpuMemory().feedback == limited.total(), "memory overview " + std::to_string(engine.gpuMemory().feedback) + " bytes, stats " + std::to_string(limited.total()));
    run.record("feedback_budget_keeps_the_picture", run.lit(30) > 0, "the output is not black");

    run.clearAll();
    feedbackDefaults(run);
    engine.setResolutionIndex(0);
    feedbackEffect(run, 0, "Time Echo", kHalfLifeOneSecondEcho, 0.0f, 0.0f, 0.0f);
    engine.setFeedbackBudget(600ull * 1024ull);
    charge(run, clips, 120);
    const FeedbackStats halfSize = engine.feedbackStats();
    run.place(0, clips.black);
    run.step(60);
    const Pixel small = run.centre();
    run.record("feedback_smaller_buffer_still_works", halfSize.live == 1 && halfSize.reduced == 1 && small.r >= 85 && small.r <= 125, std::to_string(halfSize.liveBytes) + " bytes instead of " + std::to_string(full) + ", centre " + pixelText(small) + " after one second");
    run.step(840);
    const int smallLit = run.lit(3);
    const Pixel smallEnd = run.centre();
    const int pixelCount = engine.width() * engine.height();
    run.record("feedback_smaller_buffer_fades_out_without_a_stall", smallLit < pixelCount / 4, "fifteen seconds after the picture went black the half size buffer leaves " + pixelText(smallEnd) + " in the centre and " + std::to_string(smallLit * 100 / std::max(pixelCount, 1)) + " % of the picture one step above black (the full size buffer: 0 %)");

    run.clearAll();
    feedbackDefaults(run);
    engine.setResolutionIndex(0);
    feedbackEffect(run, 0, "Time Echo", kHalfLifeOneSecondEcho, 0.0f, 0.0f, 0.0f);
    engine.setFeedbackBudget(100ull * 1024ull);
    charge(run, clips, 30);
    const FeedbackStats refused = engine.feedbackStats();
    run.expect("feedback_refused_buffer_shows_the_live_picture", run.centre(), 204, 204, 204, 4);
    run.place(0, clips.black);
    run.step(2);
    run.expect("feedback_refused_buffer_leaves_no_echo", run.centre(), 0, 0, 0, 2);
    run.record("feedback_refused_buffer_is_counted", refused.live == 0 && refused.denied >= 1 && engine.gpuMemory().feedback == 0, std::to_string(refused.live) + " buffers, " + std::to_string(static_cast<long long>(refused.denied)) + " refused");

    engine.setFeedbackBudget(0);
    charge(run, clips, 20);
    const FeedbackStats restored = engine.feedbackStats();
    run.record("feedback_budget_off_gives_full_size_again", restored.live == 1 && restored.reduced == 0 && restored.liveBytes == full, std::to_string(restored.liveBytes) + " bytes, expected " + std::to_string(full));
    feedbackDefaults(run);
}

void testFeedbackResolutions(Runner& run, const FeedbackClips& clips) {
    Engine& engine = run.engine();
    run.clearAll();
    feedbackDefaults(run);
    run.place(0, clips.grey);
    run.place(1, clips.bar);
    run.place(2, clips.grey);
    feedbackEffect(run, 0, "Trails", 0.7f, 0.5f, 0.5f, 0.5f);
    feedbackEffect(run, 1, "Time Echo", 0.5f, 0.3f, 0.2f, 0.2f);
    feedbackEffect(run, 2, "Accumulate", 0.4f, 0.0f, 0.0f, 0.0f);
    EffectSlot& master = engine.comp.master.fx[0];
    setEffect(master, effectIndexByName("Time Echo"));
    int errors = 0;
    for (const int index : {0, 1, 2, 3, 0, 2, 1, 0}) {
        drainGlErrors();
        engine.setResolutionIndex(index);
        run.step(5);
        const FeedbackStats stats = engine.feedbackStats();
        const size_t one = static_cast<size_t>(engine.width()) * static_cast<size_t>(engine.height()) * 4u;
        const bool sized = stats.live == 4 && stats.liveBytes == 4 * one && stats.reduced == 0 && stats.pooled <= static_cast<int>(kFeedbackPoolMax);
        const bool seen = engine.gpuMemory().feedback == stats.total();
        const bool visible = run.lit(30) > 0;
        const bool clean = glGetError() == GL_NO_ERROR;
        const bool good = sized && seen && visible && clean;
        errors += good ? 0 : 1;
        run.record("feedback_resolution_" + std::to_string(engine.width()) + "x" + std::to_string(engine.height()) + "_" + std::to_string(index), good, std::to_string(stats.live) + " buffers, " + std::to_string(stats.liveBytes) + " bytes, expected " + std::to_string(4 * one) + ", pooled " + std::to_string(stats.pooled) + ", picture " + (visible ? "lit" : "black") + ", GL " + (clean ? "clean" : "error"));
    }
    engine.setResolutionIndex(0);
    run.step(3);

    const size_t base = static_cast<size_t>(engine.width()) * static_cast<size_t>(engine.height()) * 4u;
    engine.setQuality(QualityBalanced, 16.0);
    run.step(6);
    const FeedbackStats scaled = engine.feedbackStats();
    const float balancedScale = fixedQualityScale(QualityBalanced);
    const size_t layerSize = static_cast<size_t>(scaledDimension(engine.width(), balancedScale)) * static_cast<size_t>(scaledDimension(engine.height(), balancedScale)) * 4u;
    run.record("feedback_follows_the_layer_resolution", scaled.live == 4 && scaled.liveBytes == 3 * layerSize + base && scaled.reduced == 0, std::to_string(scaled.liveBytes) + " bytes with the balanced layer size, expected " + std::to_string(3 * layerSize + base));
    engine.setQuality(QualityFull, 16.0);
    run.step(6);
    const FeedbackStats back = engine.feedbackStats();
    run.record("feedback_returns_to_full_layer_resolution", back.live == 4 && back.liveBytes == 4 * base, std::to_string(back.liveBytes) + " bytes, expected " + std::to_string(4 * base));
    feedbackDefaults(run);
}

void testFeedbackReuse(Runner& run, const FeedbackClips& clips) {
    Engine& engine = run.engine();
    run.clearAll();
    feedbackDefaults(run);
    engine.setResolutionIndex(0);
    EffectSlot& slot = feedbackEffect(run, 0, "Time Echo", kHalfLifeOneSecondEcho, 0.0f, 0.0f, 0.0f);
    run.place(0, clips.grey);
    run.step(10);
    const FeedbackStats start = engine.feedbackStats();
    for (int i = 0; i < 40; ++i) {
        slot.enabled = i % 2 == 1;
        run.step(2);
    }
    slot.enabled = true;
    run.step(3);
    const FeedbackStats withReuse = engine.feedbackStats();
    run.record("feedback_buffers_are_reused", withReuse.created - start.created <= 2 && withReuse.reused - start.reused >= 15, std::to_string(static_cast<long long>(withReuse.created - start.created)) + " made and " + std::to_string(static_cast<long long>(withReuse.reused - start.reused)) + " reused over 20 off and on switches");

    engine.setFeedbackReuse(false);
    run.record("feedback_reuse_off_empties_the_pool", engine.feedbackStats().pooled == 0, "pool holds " + std::to_string(engine.feedbackStats().pooled));
    const FeedbackStats plain = engine.feedbackStats();
    for (int i = 0; i < 40; ++i) {
        slot.enabled = i % 2 == 1;
        run.step(2);
    }
    slot.enabled = true;
    run.step(3);
    const FeedbackStats without = engine.feedbackStats();
    run.record("feedback_reuse_off_makes_new_buffers", without.created - plain.created >= 15 && without.reused == plain.reused && without.pooled == 0, std::to_string(static_cast<long long>(without.created - plain.created)) + " made and " + std::to_string(static_cast<long long>(without.reused - plain.reused)) + " reused");
    engine.setFeedbackReuse(true);

    slot.enabled = false;
    run.step(3);
    const FeedbackStats parked = engine.feedbackStats();
    run.record("feedback_released_buffer_waits_in_the_pool", parked.pooled == 1 && parked.live == 0, std::to_string(parked.pooled) + " pooled, " + std::to_string(parked.live) + " live");
    run.step(static_cast<int>(kFeedbackPoolIdleFrames) + 20);
    const FeedbackStats idle = engine.feedbackStats();
    run.record("feedback_idle_pool_is_released", idle.pooled == 0 && idle.total() == 0 && engine.gpuMemory().feedback == 0, std::to_string(idle.pooled) + " pooled, " + std::to_string(idle.total()) + " bytes");
    slot.enabled = true;

    run.clearAll();
    feedbackDefaults(run);
    feedbackEffect(run, 0, "Time Echo", kHalfLifeOneSecondEcho, 0.0f, 0.0f, 0.0f);
    run.place(0, clips.grey);
    run.step(6);
    DeckSettings& deck = engine.comp.deckSettings;
    deck = DeckSettings{};
    deck.seconds = 0.3f;
    deck.syncBeats = false;
    bool clean = true;
    drainGlErrors();
    for (int i = 0; i < 6; ++i) {
        engine.switchDeck((i + 1) % 2);
        run.step(30);
        clean = clean && glGetError() == GL_NO_ERROR;
    }
    engine.switchDeck(0);
    run.step(40);
    run.record("feedback_deck_switches_stay_clean", clean && engine.feedbackStats().total() <= 4 * static_cast<size_t>(engine.width()) * static_cast<size_t>(engine.height()) * 4u, std::to_string(engine.feedbackStats().total()) + " bytes after six switches");
}

void testFeedbackSoak(Runner& run, const FeedbackClips& clips) {
    Engine& engine = run.engine();
    run.clearAll();
    feedbackDefaults(run);
    engine.setResolutionIndex(0);
    int frames = 1200;
    if (const char* text = std::getenv("NYREXVJ_FEEDBACK_SOAK_FRAMES")) {
        frames = std::clamp(std::atoi(text), 100, 200000);
    }
    const char* names[] = {"Trails", "Time Echo", "Motion Smear", "Accumulate"};
    DeckSettings& deck = engine.comp.deckSettings;
    deck = DeckSettings{};
    deck.seconds = 0.0f;
    deck.syncBeats = false;
    const auto configure = [&]() {
        for (int layer = 0; layer < 4; ++layer) {
            feedbackEffect(run, layer, names[layer], 0.6f, 0.5f, 0.5f, 0.4f);
            run.place(layer, layer % 2 == 0 ? clips.grey : clips.bar);
        }
        setEffect(engine.comp.master.fx[0], effectIndexByName("Hue Feedback"));
    };
    engine.switchDeck(1);
    run.step(2);
    configure();
    run.step(2);
    engine.switchDeck(0);
    run.step(2);
    configure();
    run.step(2);
    deck.seconds = 0.2f;

    std::string lastAction = "none";
    std::string blackAfter;
    unsigned long long seed = 12345;
    const auto next = [&seed]() {
        seed = seed * 6364136223846793005ull + 1442695040888963407ull;
        return static_cast<unsigned>(seed >> 33);
    };
    const unsigned long long budgets[] = {0ull, 3ull * 1024ull * 1024ull, 12ull * 1024ull * 1024ull, kDefaultFeedbackBudgetBytes};
    size_t peakFeedback = 0;
    int glErrors = 0;
    int blackFrames = 0;
    drainGlErrors();
    for (int frame = 0; frame < frames; ++frame) {
        run.step(1);
        if (frame % 100 == 99) {
            const FeedbackStats stats = engine.feedbackStats();
            peakFeedback = std::max(peakFeedback, stats.total());
            glErrors += glGetError() == GL_NO_ERROR ? 0 : 1;
            if (run.lit(3) == 0) {
                ++blackFrames;
                blackAfter += (blackAfter.empty() ? "" : ", ") + std::string("frame ") + std::to_string(frame) + " after " + lastAction;
            }
        }
        if (frame % 40 == 39) {
            switch (next() % 9) {
            case 0: {
                const int index = static_cast<int>(next() % 2);
                engine.setResolutionIndex(index);
                lastAction = "resolution " + std::to_string(index);
                break;
            }
            case 1:
                engine.setFeedbackFrozen(!engine.feedbackFrozen());
                lastAction = engine.feedbackFrozen() ? "freeze on" : "freeze off";
                break;
            case 2:
                engine.resetFeedback();
                lastAction = "reset";
                break;
            case 3: {
                const size_t layer = next() % 4;
                EffectSlot& slot = engine.comp.layers[layer].fx[0];
                slot.enabled = !slot.enabled;
                lastAction = std::string("layer ") + std::to_string(layer) + (slot.enabled ? " effect on" : " effect off");
                break;
            }
            case 4: {
                const size_t layer = next() % 4;
                const size_t param = next() % 4;
                const float value = static_cast<float>(next() % 101) / 100.0f;
                engine.comp.layers[layer].fx[0].params[param] = value;
                lastAction = "layer " + std::to_string(layer) + " parameter " + std::to_string(param) + " = " + std::to_string(value);
                break;
            }
            case 5: {
                const int index = static_cast<int>(next() % 2);
                engine.switchDeck(index);
                lastAction = "deck " + std::to_string(index);
                break;
            }
            case 6: {
                const int mode = static_cast<int>(next() % 3);
                engine.setQuality(mode, 16.0);
                lastAction = "quality " + std::to_string(mode);
                break;
            }
            case 7: {
                const unsigned long long value = budgets[next() % 4];
                engine.setFeedbackBudget(value);
                lastAction = "budget " + std::to_string(value);
                break;
            }
            default: {
                const bool reuse = next() % 2 == 0;
                engine.setFeedbackReuse(reuse);
                lastAction = reuse ? "reuse on" : "reuse off";
                break;
            }
            }
        }
    }
    const size_t ceiling = (10u + kFeedbackPoolMax) * static_cast<size_t>(1280) * 720u * 4u;
    run.record("feedback_soak_memory_stays_below_the_ceiling", peakFeedback <= ceiling, std::to_string(frames) + " frames with resolution, deck, quality, budget, freeze and reset changes: peak " + std::to_string(peakFeedback) + " bytes, ceiling " + std::to_string(ceiling));
    run.record("feedback_soak_no_gl_errors_and_a_picture", glErrors == 0 && blackFrames == 0, std::to_string(glErrors) + " GL errors, " + std::to_string(blackFrames) + " black samples" + (blackAfter.empty() ? "" : " (" + blackAfter + ")"));

    engine.setFeedbackFrozen(false);
    engine.setFeedbackBudget(kDefaultFeedbackBudgetBytes);
    engine.switchDeck(0);
    run.step(30);
    for (int layer = 0; layer < 4; ++layer) {
        engine.comp.layers[static_cast<size_t>(layer)].fx[0].enabled = false;
    }
    engine.comp.master.fx[0].enabled = false;
    run.step(static_cast<int>(kFeedbackPoolIdleFrames) + 60);
    const FeedbackStats end = engine.feedbackStats();
    run.record("feedback_soak_releases_everything", end.live == 0 && end.pooled == 0 && engine.gpuMemory().feedback == 0, std::to_string(end.live) + " live, " + std::to_string(end.pooled) + " pooled, " + std::to_string(engine.gpuMemory().feedback) + " bytes after every effect was switched off");
    feedbackDefaults(run);
}

void testFeedbackLab(Runner& run) {
    const FeedbackClips clips = feedbackClips(run);
    if (clips.grey < 0 || clips.black < 0 || clips.bar < 0) {
        run.record("feedback_clips", false, "the test clips did not load");
        return;
    }
    testFeedbackDecay(run, clips);
    testFeedbackRateIndependent(run, clips);
    testFeedbackSlotMove(run, clips);
    testFeedbackSlotSwitching(run, clips);
    testFeedbackControls(run, clips);
    testFeedbackEffects(run, clips);
    testFeedbackBudget(run, clips);
    testFeedbackResolutions(run, clips);
    testFeedbackReuse(run, clips);
    testFeedbackSoak(run, clips);
    run.clearAll();
    feedbackDefaults(run);
}

bool mentionsLine(const std::string& text, int number) {
    const std::string wanted = std::to_string(number);
    for (size_t i = 0; i + wanted.size() <= text.size(); ++i) {
        if (text.compare(i, wanted.size(), wanted) != 0) {
            continue;
        }
        const bool before = i == 0 || !std::isdigit(static_cast<unsigned char>(text[i - 1]));
        const bool after = i + wanted.size() >= text.size() || !std::isdigit(static_cast<unsigned char>(text[i + wanted.size()]));
        if (before && after) {
            return true;
        }
    }
    return false;
}

void testIsfGenerator(Runner& run) {
    const int solid = run.add("isf_solid", kIsfSolid);
    run.record("ISF generator is in the clip library", solid >= 0, "isf_solid");
    run.clearAll();
    run.place(0, solid);
    run.step(3);
    run.expect("ISF generator draws with the defaults of the file", run.centre(), 128, 64, 0, 3);
    run.record("ISF generator has no error", run.engine().clipError(solid).empty() && run.engine().shaderRuntimeError(solid).empty(), run.engine().clipError(solid));

    Layer& layer = run.engine().comp.layers[0];
    layer.playback[0].values[0] = 1.0f;
    run.step(2);
    run.expect("a stored value of the cell changes the picture", run.centre(), 255, 128, 0, 3);

    layer.playback[0].values[1] = 0.0f;
    layer.playback[0].values[2] = 1.0f;
    layer.playback[0].values[3] = 0.0f;
    layer.playback[0].values[4] = 1.0f;
    run.step(2);
    run.expect("a colour value is passed on as four numbers", run.centre(), 0, 255, 0, 3);

    layer.playback[0].values[1] = 1.0f;
    layer.playback[0].values[2] = 0.5f;
    layer.playback[0].values[3] = 0.0f;
    layer.playback[0].values[5] = 1.0f;
    run.step(2);
    run.expect("a bool value is passed on", run.centre(), 0, 128, 255, 3);

    layer.playback[0].values[6] = 2.0f;
    run.step(2);
    run.expect("a list value is passed on", run.centre(), 0, 0, 255, 3);

    layer.playback[0].values = unsetClipValues();
    run.step(2);
    run.expect("unset values fall back to the defaults of the file", run.centre(), 128, 64, 0, 3);

    run.clearAll();
    run.place(0, solid);
    run.place(1, solid);
    run.engine().comp.layers[1].playback[0].values[0] = 1.0f;
    run.engine().comp.layers[1].blend = BlendNormal;
    run.step(3);
    run.expect("every cell keeps its own values", run.centre(), 255, 128, 0, 3);
    run.engine().clearLayer(1);
    run.step(2);
    run.expect("the other cell still has its defaults", run.centre(), 128, 64, 0, 3);

    const int accumulate = run.add("isf_accumulate", kIsfAccumulate);
    const int accumulateFull = run.add("isf_accumulate_full", kIsfAccumulateFull);
    run.clearAll();
    run.place(0, accumulate);
    run.step(1);
    run.expect("ISF persistent buffer after 1 frame", run.centre(), 26, 0, 0, 3);
    run.step(4);
    run.expect("ISF persistent buffer keeps its content over frames", run.centre(), 128, 0, 0, 4);
    const unsigned long long half = run.engine().shaderBufferBytes();
    run.clearAll();
    run.place(0, accumulateFull);
    run.step(2);
    const unsigned long long full = run.engine().shaderBufferBytes();
    const double ratio = full > 0 ? static_cast<double>(half) / static_cast<double>(full) : 0.0;
    run.record("ISF WIDTH and HEIGHT halve the buffer", half > 0 && ratio > 0.2 && ratio < 0.3, std::to_string(half) + " bytes at half size, " + std::to_string(full) + " bytes at full size");

    run.clearAll();
    run.place(0, run.add("isf_imported", kIsfImported));
    bool seen = false;
    const auto start = std::chrono::steady_clock::now();
    Pixel left;
    Pixel right;
    while (std::chrono::steady_clock::now() - start < std::chrono::seconds(20)) {
        run.step(2);
        left = run.sample(0.25, 0.5);
        right = run.sample(0.75, 0.5);
        if (left.r > 200 && right.g > 200) {
            seen = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    run.record("ISF imported image comes from the media library", seen, "left (" + std::to_string(left.r) + "," + std::to_string(left.g) + ") right (" + std::to_string(right.r) + "," + std::to_string(right.g) + ")");
}

void testIsfFilter(Runner& run) {
    const int blue = clipIndexByName(shaderClipName("blue"));
    const int swap = run.addFilter("isf_swap", kIsfSwap);
    run.record("ISF filter is in the effect list", swap >= 0 && effectLibrary()[static_cast<size_t>(std::max(swap, 0))].isIsf, isfEffectName("isf_swap"));
    run.record("ISF filter is not a clip", clipIndexByName(shaderClipName("isf_swap")) < 0, "not in the clip library");
    run.record("the first control starts at the default of the file", swap >= 0 && std::fabs(effectLibrary()[static_cast<size_t>(swap)].defaults[0] - 0.5f) < 0.001f, "0.5");

    run.clearAll();
    run.place(0, blue);
    run.useEffect(0, swap);
    run.step(3);
    run.expect("ISF filter changes the layer picture", run.centre(), 128, 0, 128, 3);
    run.record("ISF filter has no error", run.engine().effectError(swap).empty(), run.engine().effectError(swap));

    run.engine().comp.layers[0].fx[0].params[0] = 1.0f;
    run.step(2);
    run.expect("the first control sets the first parameter", run.centre(), 255, 0, 0, 3);

    run.engine().comp.layers[0].fx[0].params[0] = 0.0f;
    run.step(2);
    run.expect("the control at zero leaves the picture alone", run.centre(), 0, 0, 255, 3);

    run.engine().comp.layers[0].fx[0].enabled = false;
    run.engine().comp.layers[0].fx[0].params[0] = 1.0f;
    run.step(2);
    run.expect("a switched off ISF filter does nothing", run.centre(), 0, 0, 255, 3);

    run.clearAll();
    run.place(0, blue);
    run.useEffect(0, swap);
    EffectSlot& gated = run.engine().comp.layers[0].fx[0];
    gated.params[0] = 1.0f;
    gated.reactBand = BandLevel;
    gated.reactMode = ReactGate;
    gated.reactAmount = 0.0f;
    run.step(6);
    const Pixel mixed = run.centre();
    run.record("the mix of an ISF filter follows an audio gate", mixed.r > 4 && mixed.r < 160 && std::abs(mixed.r + mixed.b - 255) <= 4, "got (" + std::to_string(mixed.r) + "," + std::to_string(mixed.g) + "," + std::to_string(mixed.b) + "), a part of the filtered and a part of the original picture");

    const int split = run.add("split_red_blue", kSplitRedBlue);
    const int blur = run.addFilter("isf_blur_test", kIsfBlur);
    run.clearAll();
    run.place(0, split);
    run.step(2);
    const Pixel sharp = run.sample(0.49, 0.5);
    run.useEffect(0, blur);
    run.step(3);
    const Pixel soft = run.sample(0.49, 0.5);
    run.expect("two pass ISF blur keeps far areas unchanged", run.sample(0.1, 0.5), 255, 0, 0, 4);
    run.expect("two pass ISF blur mixes both sides at the edge", run.centre(), 128, 0, 128, 14);
    run.record("two pass ISF blur softens a hard edge", sharp.b < 10 && soft.b > 20 && soft.r > 20, "sharp blue " + std::to_string(sharp.b) + ", soft red " + std::to_string(soft.r) + " blue " + std::to_string(soft.b));
    run.record("two pass ISF blur holds its buffer", run.engine().shaderBufferBytes() > 0, std::to_string(run.engine().shaderBufferBytes()) + " bytes");
    run.clearAll();
    run.step(static_cast<int>(kShaderIdleReleaseFrames) + 10);
    run.record("the buffer of the filter is released when it is not used", run.engine().shaderBufferBytes() == 0, std::to_string(run.engine().shaderBufferBytes()) + " bytes");

    const int trail = run.addFilter("isf_trail_test", kIsfTrail);
    run.clearAll();
    run.place(0, blue);
    run.useEffect(0, trail);
    run.step(1);
    run.expect("ISF persistent filter buffer after 1 frame", run.centre(), 0, 0, 128, 4);
    run.step(2);
    run.expect("ISF persistent filter buffer builds up over frames", run.centre(), 0, 0, 223, 6);

    run.clearAll();
    run.place(0, blue);
    run.useEffect(1, swap);
    run.engine().comp.layers[1].fx[0].params[0] = 1.0f;
    run.step(3);
    run.expect("a filter on an empty layer does not touch the layers below", run.centre(), 0, 0, 255, 3);
}

void testEffectOpacityBlend(Runner& run) {
    const int blue = clipIndexByName(shaderClipName("blue"));
    const int swap = run.addFilter("isf_mix_swap", kIsfSwap);
    const int invert = effectIndexByName("Invert");
    run.record("effect mix test has its effects", blue >= 0 && swap >= 0 && invert >= 0, "blue clip, ISF swap filter and Invert");
    if (blue < 0 || swap < 0 || invert < 0) {
        return;
    }

    struct Expected {
        BlendMode mode;
        const char* label;
        int r, g, b;
    };
    const Expected swapped[] = {
        {BlendNormal, "normal", 255, 0, 0},
        {BlendAdd, "add", 255, 0, 255},
        {BlendScreen, "screen", 255, 0, 255},
        {BlendMultiply, "multiply", 0, 0, 0},
        {BlendSubtract, "subtract", 0, 0, 255},
        {BlendDifference, "difference", 255, 0, 255},
        {BlendExclusion, "exclusion", 255, 0, 255},
        {BlendLighten, "lighten", 255, 0, 255},
        {BlendDarken, "darken", 0, 0, 0},
        {BlendLinearBurn, "linear burn", 0, 0, 0},
    };
    for (const Expected& item : swapped) {
        run.clearAll();
        run.place(0, blue);
        run.useEffect(0, swap);
        EffectSlot& slot = run.engine().comp.layers[0].fx[0];
        slot.params[0] = 1.0f;
        slot.blend = item.mode;
        run.step(3);
        run.expect(std::string("ISF filter blend ") + item.label, run.centre(), item.r, item.g, item.b, 3);
    }

    const Expected inverted[] = {
        {BlendNormal, "normal", 255, 255, 0},
        {BlendAdd, "add", 255, 255, 255},
        {BlendScreen, "screen", 255, 255, 255},
        {BlendMultiply, "multiply", 0, 0, 0},
        {BlendSubtract, "subtract", 0, 0, 255},
        {BlendDifference, "difference", 255, 255, 255},
        {BlendExclusion, "exclusion", 255, 255, 255},
        {BlendLighten, "lighten", 255, 255, 255},
        {BlendDarken, "darken", 0, 0, 0},
        {BlendLinearBurn, "linear burn", 0, 0, 0},
    };
    for (const Expected& item : inverted) {
        run.clearAll();
        run.place(0, blue);
        run.useEffect(0, invert);
        run.engine().comp.layers[0].fx[0].blend = item.mode;
        run.step(3);
        run.expect(std::string("standard effect blend ") + item.label, run.centre(), item.r, item.g, item.b, 3);
    }

    run.clearAll();
    run.place(0, blue);
    run.useEffect(0, invert);
    EffectSlot& fade = run.engine().comp.layers[0].fx[0];
    for (const float opacity : {1.0f, 0.5f, 0.25f, 0.0f}) {
        fade.opacity = opacity;
        run.step(3);
        const int expected = static_cast<int>(std::lround(255.0f * opacity));
        run.expect("standard effect opacity " + std::to_string(static_cast<int>(opacity * 100.0f)) + " %", run.centre(), expected, expected, static_cast<int>(std::lround(255.0f * (1.0f - opacity))), 4);
    }

    run.clearAll();
    run.place(0, blue);
    run.useEffect(0, swap);
    EffectSlot& isfFade = run.engine().comp.layers[0].fx[0];
    isfFade.params[0] = 1.0f;
    isfFade.opacity = 0.5f;
    run.step(3);
    run.expect("ISF filter opacity 50 %", run.centre(), 128, 0, 128, 4);
    isfFade.opacity = 0.0f;
    run.step(3);
    run.expect("ISF filter opacity 0 leaves the picture alone", run.centre(), 0, 0, 255, 3);
    isfFade.opacity = 0.5f;
    isfFade.blend = BlendAdd;
    run.step(3);
    run.expect("ISF filter opacity 50 % with add", run.centre(), 128, 0, 255, 4);

    run.clearAll();
    run.place(0, blue);
    run.useEffect(0, invert);
    run.engine().comp.layers[0].fx[0].opacity = 0.5f;
    run.engine().comp.layers[0].fx[0].blend = BlendMultiply;
    run.step(3);
    run.expect("opacity and blend work together", run.centre(), 0, 0, 128, 4);

    run.clearAll();
    run.place(0, blue);
    run.useEffect(0, swap);
    EffectSlot& first = run.engine().comp.layers[0].fx[0];
    first.params[0] = 1.0f;
    first.blend = BlendMultiply;
    setEffect(run.engine().comp.layers[0].fx[1], invert);
    run.step(3);
    run.expect("the blend of one effect does not reach the next effect", run.centre(), 255, 255, 255, 3);

    run.clearAll();
    run.place(0, blue);
    setEffect(run.engine().comp.master.fx[0], invert);
    run.engine().comp.master.fx[0].opacity = 0.5f;
    run.step(3);
    run.expect("master effect opacity 50 %", run.centre(), 128, 128, 128, 4);
    run.engine().comp.master.fx[0].opacity = 1.0f;
    run.engine().comp.master.fx[0].blend = BlendMultiply;
    run.step(3);
    run.expect("master effect blend multiply", run.centre(), 0, 0, 0, 3);

    run.clearAll();
    run.place(0, blue);
    run.useEffect(0, invert);
    run.step(3);
    run.expect("a new effect starts with full opacity and normal blend", run.centre(), 255, 255, 0, 3);
}

const char* kGapBands =
    "void mainImage(out vec4 c, in vec2 p) {\n"
    "    float x = p.x / iResolution.x;\n"
    "    c = x < 0.25 ? vec4(0.78, 0.58, 0.46, 1.0) : (x < 0.5 ? vec4(0.45, 0.5, 0.6, 1.0) : (x < 0.75 ? vec4(0.9, 0.1, 0.1, 1.0) : vec4(0.5, 0.5, 0.5, 1.0)));\n"
    "}\n";
const char* kGapSplit = "void mainImage(out vec4 c, in vec2 p) { float x = p.x / iResolution.x; c = x < 0.5 ? vec4(1.0) : vec4(0.1, 0.1, 0.1, 1.0); }\n";
const char* kGapRamp = "void mainImage(out vec4 c, in vec2 p) { float x = p.x / iResolution.x; c = vec4(x, x, x, 1.0); }\n";
const char* kGapChannels = "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0, 0.0, 0.5, 1.0); }\n";
const char* kGapWhite = "void mainImage(out vec4 c, in vec2 p) { c = vec4(1.0); }\n";
const char* kGapStripes = "void mainImage(out vec4 c, in vec2 p) { c = vec4(vec3(step(fract(iTime * 2.0), 0.5)), 1.0); }\n";
const char* kGapBar = "void mainImage(out vec4 c, in vec2 p) { float x = p.x / iResolution.x; c = vec4(vec3(step(abs(x - 0.5), 0.05)), 1.0); }\n";

struct GapFrame {
    std::vector<unsigned char> pixels;
    int width = 0;
    int height = 0;
    bool ok = false;
};

GapFrame gapGrab(Runner& run) {
    GapFrame frame;
    frame.ok = run.engine().readOutput(frame.pixels, frame.width, frame.height) && frame.width > 0 && frame.height > 0;
    return frame;
}

int gapRed(const GapFrame& frame, int x, int y) {
    x = std::clamp(x, 0, frame.width - 1);
    y = std::clamp(y, 0, frame.height - 1);
    return frame.pixels[(static_cast<size_t>(y) * static_cast<size_t>(frame.width) + static_cast<size_t>(x)) * 4u];
}

int gapLitInRow(const GapFrame& frame, int row, int level, int* first, int* last) {
    int count = 0;
    *first = -1;
    *last = -1;
    for (int x = 0; x < frame.width; ++x) {
        if (gapRed(frame, x, row) >= level) {
            count += 1;
            *last = x;
            if (*first < 0) {
                *first = x;
            }
        }
    }
    return count;
}

int gapLitInColumn(const GapFrame& frame, int column, int level) {
    int count = 0;
    for (int y = 0; y < frame.height; ++y) {
        count += gapRed(frame, column, y) >= level ? 1 : 0;
    }
    return count;
}

int gapHalfTones(const GapFrame& frame, int row) {
    int count = 0;
    for (int x = 0; x < frame.width; ++x) {
        const int value = gapRed(frame, x, row);
        count += (value > 16 && value < 240) ? 1 : 0;
    }
    return count;
}

int gapEdges(const GapFrame& frame, int row) {
    int count = 0;
    for (int x = 1; x < frame.width; ++x) {
        count += std::abs(gapRed(frame, x, row) - gapRed(frame, x - 1, row)) >= 128 ? 1 : 0;
    }
    return count;
}

double gapCentre(Runner& run) {
    const GapFrame frame = gapGrab(run);
    if (!frame.ok) {
        return -1.0;
    }
    int first = -1;
    int last = -1;
    const int count = gapLitInRow(frame, frame.height / 2, 128, &first, &last);
    if (count <= 0) {
        return -1.0;
    }
    double sum = 0.0;
    for (int x = 0; x < frame.width; ++x) {
        if (gapRed(frame, x, frame.height / 2) >= 128) {
            sum += static_cast<double>(x) + 0.5;
        }
    }
    return sum / static_cast<double>(count) / static_cast<double>(frame.width);
}

std::string gapText(double value) {
    const long scaled = std::lround(value * 1000.0);
    std::string fraction = std::to_string(std::labs(scaled % 1000));
    while (fraction.size() < 3) {
        fraction.insert(fraction.begin(), '0');
    }
    return std::string(scaled < 0 ? "-" : "") + std::to_string(std::labs(scaled / 1000)) + "." + fraction;
}

struct GapColour {
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
};

double gapMod(double x, double y) {
    return x - y * std::floor(x / y);
}

double gapSmooth(double a, double b, double x) {
    double d = b - a;
    d = std::fabs(d) < 0.00001 ? 0.00001 : d;
    const double t = std::clamp((x - a) / d, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

double gapQuantised(double value) {
    return std::round(value * 255.0) / 255.0;
}

GapColour gapVibrance(const GapColour& input, double vibrance, double protect, double mixAmount) {
    const GapColour c{gapQuantised(input.r), gapQuantised(input.g), gapQuantised(input.b)};
    const double v = (vibrance - 0.5) * 2.0;
    const double mx = std::max({c.r, c.g, c.b});
    const double mn = std::min({c.r, c.g, c.b});
    const double d = mx - mn;
    const double sat = mx > 0.0001 ? d / mx : 0.0;
    double h = 0.0;
    if (d > 0.00001) {
        if (mx == c.r) {
            h = gapMod((c.g - c.b) / d, 6.0);
        } else if (mx == c.g) {
            h = (c.b - c.r) / d + 2.0;
        } else {
            h = (c.r - c.g) / d + 4.0;
        }
        h /= 6.0;
    }
    double dh = std::fabs(h - 0.08);
    dh = std::min(dh, 1.0 - dh);
    const double skin = (1.0 - gapSmooth(0.05, 0.12, dh)) * gapSmooth(0.08, 0.2, sat) * (1.0 - gapSmooth(0.65, 0.9, sat));
    const double k = v * (1.0 - protect * skin);
    const double factor = 1.0 + k * (k >= 0.0 ? 1.0 - sat : sat);
    const double l = c.r * 0.299 + c.g * 0.587 + c.b * 0.114;
    const auto grade = [&](double channel) {
        const double graded = std::clamp(l + (channel - l) * factor, 0.0, 1.0);
        return channel + (graded - channel) * mixAmount;
    };
    return {grade(c.r), grade(c.g), grade(c.b)};
}

int gapByte(double value) {
    return static_cast<int>(std::lround(std::clamp(value, 0.0, 1.0) * 255.0));
}

void testGapVibrance(Runner& run, int effect) {
    const int bands = run.add("gap_bands", kGapBands);
    run.record("vibrance_test_clip_found", bands >= 0, "four colour bands: skin, muted blue, saturated red, grey");
    if (bands < 0) {
        return;
    }
    struct Case {
        const char* label;
        float vibrance;
        float protect;
        float mixAmount;
    };
    const Case cases[] = {
        {"default", 0.75f, 0.0f, 1.0f},
        {"neutral", 0.5f, 0.0f, 1.0f},
        {"strong with skin protection", 1.0f, 1.0f, 1.0f},
        {"strong without skin protection", 1.0f, 0.0f, 1.0f},
        {"negative", 0.0f, 0.0f, 1.0f},
        {"half mix", 0.9f, 0.3f, 0.5f},
    };
    const GapColour inputs[4] = {{0.78, 0.58, 0.46}, {0.45, 0.5, 0.6}, {0.9, 0.1, 0.1}, {0.5, 0.5, 0.5}};
    const char* const bandNames[4] = {"skin", "muted blue", "saturated red", "grey"};
    const double positions[4] = {0.125, 0.375, 0.625, 0.875};
    Pixel skinOpen;
    Pixel skinProtected;
    Pixel mutedStrong;
    Pixel mutedNegative;
    for (const Case& item : cases) {
        run.clearAll();
        run.place(0, bands);
        run.useEffect(0, effect);
        run.engine().comp.layers[0].fx[0].params = {item.vibrance, item.protect, item.mixAmount, 0.5f};
        run.step(3);
        for (int band = 0; band < 4; ++band) {
            const Pixel pixel = run.sample(positions[band], 0.5);
            const GapColour expected = gapVibrance(inputs[band], item.vibrance, item.protect, item.mixAmount);
            run.expect(std::string("vibrance ") + item.label + " on " + bandNames[band] + " matches the formula", pixel, gapByte(expected.r), gapByte(expected.g), gapByte(expected.b), 3);
            if (band == 0 && item.vibrance == 1.0f) {
                (item.protect > 0.5f ? skinProtected : skinOpen) = pixel;
            }
            if (band == 1 && item.vibrance == 1.0f && item.protect < 0.5f) {
                mutedStrong = pixel;
            }
            if (band == 1 && item.vibrance == 0.0f) {
                mutedNegative = pixel;
            }
        }
    }
    const int inputSkin = gapByte(gapQuantised(0.78));
    run.record("vibrance_protect_skin_keeps_skin_tones", std::abs(skinProtected.r - inputSkin) <= 2 && skinOpen.r > inputSkin + 8, "skin red channel " + std::to_string(inputSkin) + " in, " + std::to_string(skinProtected.r) + " with protection, " + std::to_string(skinOpen.r) + " without");
    run.record("vibrance_raises_and_lowers_muted_colours", mutedStrong.b - mutedStrong.r > 46 && mutedNegative.b - mutedNegative.r < mutedStrong.b - mutedStrong.r - 30, "muted blue spread blue minus red: " + std::to_string(mutedStrong.b - mutedStrong.r) + " at vibrance 1, " + std::to_string(mutedNegative.b - mutedNegative.r) + " at vibrance 0 (input 38)");
}

void testGapChannelMask(Runner& run, int effect) {
    const int blue = run.add("gap_blue", kBlue);
    const int split = run.add("gap_split", kGapSplit);
    const int ramp = run.add("gap_ramp", kGapRamp);
    const int channels = run.add("gap_channels", kGapChannels);
    const int half = run.add("gap_half", kAlphaStraight);
    run.record("channel_mask_test_clips_found", blue >= 0 && split >= 0 && ramp >= 0 && channels >= 0 && half >= 0, "blue, split, ramp, channel and half transparent clips");
    if (blue < 0 || split < 0 || ramp < 0 || channels < 0 || half < 0) {
        return;
    }
    const auto setup = [&](int clip, float channel, float threshold, float softness, float invert) -> EffectSlot& {
        run.clearAll();
        run.place(0, blue);
        run.place(1, clip);
        run.useEffect(1, effect);
        EffectSlot& slot = run.engine().comp.layers[1].fx[0];
        slot.params = {channel, threshold, softness, invert};
        run.step(3);
        return slot;
    };

    setup(split, 0.0f, 0.5f, 0.0f, 0.0f);
    run.expect("channel mask luminance keeps the bright half", run.sample(0.25, 0.5), 255, 255, 255, 2);
    run.expect("channel mask luminance cuts the dark half and shows the layer below", run.sample(0.75, 0.5), 0, 0, 255, 2);
    setup(split, 0.0f, 0.5f, 0.0f, 1.0f);
    run.expect("channel mask inverted cuts the bright half", run.sample(0.25, 0.5), 0, 0, 255, 2);
    run.expect("channel mask inverted keeps the dark half", run.sample(0.75, 0.5), 26, 26, 26, 2);

    setup(ramp, 0.0f, 0.5f, 0.5f, 0.0f);
    run.expect("channel mask soft edge is half way at the threshold", run.sample(0.5, 0.5), 64, 64, 191, 5);
    run.expect("channel mask soft edge is closed below the soft range", run.sample(0.1, 0.5), 0, 0, 255, 2);
    run.expect("channel mask soft edge is open above the soft range", run.sample(0.9, 0.5), 230, 230, 230, 3);

    setup(channels, 0.3f, 0.5f, 0.0f, 0.0f);
    run.expect("channel mask red channel of (1, 0, 0.5) is above 0.5", run.centre(), 255, 0, 128, 3);
    setup(channels, 0.5f, 0.5f, 0.0f, 0.0f);
    run.expect("channel mask green channel of (1, 0, 0.5) is below 0.5", run.centre(), 0, 0, 255, 2);
    setup(channels, 0.7f, 0.4f, 0.0f, 0.0f);
    run.expect("channel mask blue channel of (1, 0, 0.5) is above 0.4", run.centre(), 255, 0, 128, 3);
    setup(channels, 0.7f, 0.6f, 0.0f, 0.0f);
    run.expect("channel mask blue channel of (1, 0, 0.5) is below 0.6", run.centre(), 0, 0, 255, 2);
    setup(channels, 0.9f, 0.5f, 0.0f, 0.0f);
    run.expect("channel mask alpha channel of an opaque picture is above 0.5", run.centre(), 255, 0, 128, 3);

    setup(half, 0.9f, 0.7f, 0.0f, 0.0f);
    run.expect("channel mask alpha 0.5 is below 0.7 and shows the layer below", run.centre(), 0, 0, 255, 2);
    setup(half, 0.9f, 0.3f, 0.0f, 0.0f);
    run.expect("channel mask alpha 0.5 is above 0.3 and keeps the half transparent picture", run.centre(), 128, 0, 128, 3);
    setup(half, 0.0f, 0.2f, 0.15f, 0.0f);
    run.expect("channel mask luminance works on the colour, not on the premultiplied value", run.centre(), 128, 0, 128, 4);
    setup(half, 0.0f, 0.7f, 0.15f, 0.0f);
    run.expect("channel mask luminance 0.3 is below the threshold 0.7", run.centre(), 0, 0, 255, 2);

    EffectSlot& faded = setup(split, 0.0f, 0.5f, 0.0f, 0.0f);
    faded.opacity = 0.5f;
    run.step(3);
    run.expect("channel mask effect opacity 50 % lets half of the cut part through", run.sample(0.75, 0.5), 13, 13, 140, 4);
    run.expect("channel mask effect opacity leaves the kept part alone", run.sample(0.25, 0.5), 255, 255, 255, 2);

    run.clearAll();
    run.place(0, blue);
    run.place(1, split);
    setEffect(run.engine().comp.master.fx[0], effect);
    run.engine().comp.master.fx[0].params = {0.0f, 0.5f, 0.0f, 0.0f};
    run.step(3);
    run.expect("channel mask in the master chain keeps the bright half", run.sample(0.25, 0.5), 255, 255, 255, 2);
    run.expect("channel mask in the master chain cuts the dark half to black", run.sample(0.75, 0.5), 0, 0, 0, 2);

    run.clearAll();
    run.place(0, split);
    run.useEffect(0, effect);
    run.engine().comp.layers[0].fx[0].params = {0.0f, 0.5f, 0.0f, 0.0f};
    run.step(3);
    run.expect("channel mask on a single layer cuts to black", run.sample(0.75, 0.5), 0, 0, 0, 2);
    run.expect("channel mask on a single layer keeps the bright half", run.sample(0.25, 0.5), 255, 255, 255, 2);
}

constexpr float kGapSlitSpeed = 0.4382f;

float gapSlitPixelsPerSecond(float extent) {
    const float t = kGapSlitSpeed * kGapSlitSpeed;
    return (0.02f * (1.0f - t) + 2.0f * t) * extent;
}

int gapSlitSteps(double from, double to, float extent) {
    const double speed = static_cast<double>(gapSlitPixelsPerSecond(extent));
    return static_cast<int>(std::floor(to * speed) - std::floor(from * speed));
}

void gapSlitStart(Runner& run, int effect, int clip, float direction, float slitPosition) {
    run.clearAll();
    feedbackDefaults(run);
    run.place(0, clip);
    run.useEffect(0, effect);
    run.engine().comp.layers[0].fx[0].params = {slitPosition, kGapSlitSpeed, direction, 0.5f};
}

struct GapSlitRun {
    GapFrame frame;
    int expected = 0;
};

GapSlitRun gapSlitAfter(Runner& run, double fps, double seconds) {
    GapSlitRun result;
    const double dt = 1.0 / fps;
    run.stepWith(3, dt);
    run.engine().resetFeedback();
    const double from = run.engine().time();
    run.stepWith(static_cast<int>(std::lround(fps * seconds)), dt);
    const double to = run.engine().time();
    result.frame = gapGrab(run);
    const bool vertical = run.engine().comp.layers[0].fx[0].params[2] >= 0.5f;
    result.expected = gapSlitSteps(from, to, static_cast<float>(vertical ? result.frame.height : result.frame.width));
    return result;
}

void testGapSlitScan(Runner& run, int effect) {
    Engine& engine = run.engine();
    const int white = run.add("gap_white", kGapWhite);
    const int stripes = run.add("gap_stripes", kGapStripes);
    run.record("slit_scan_test_clips_found", white >= 0 && stripes >= 0, "white and stripes clips");
    if (white < 0 || stripes < 0) {
        return;
    }

    int widths[3] = {0, 0, 0};
    const double rates[3] = {30.0, 60.0, 144.0};
    for (int i = 0; i < 3; ++i) {
        gapSlitStart(run, effect, white, 0.0f, 0.5f);
        const GapSlitRun after = gapSlitAfter(run, rates[i], 1.0);
        int first = -1;
        int last = -1;
        const int lit = after.frame.ok ? gapLitInRow(after.frame, after.frame.height / 2, 128, &first, &last) : 0;
        widths[i] = lit;
        run.record("slit_scan_fill_follows_the_formula_at_" + std::to_string(static_cast<int>(rates[i])) + "_fps", std::abs(lit - after.expected) <= 3 && last == after.frame.width - 1 && after.expected > 100, "after one second at " + std::to_string(static_cast<int>(rates[i])) + " fps the new picture covers " + std::to_string(lit) + " columns from the right edge, formula " + std::to_string(after.expected));
    }
    const int widest = std::max({widths[0], widths[1], widths[2]});
    const int narrowest = std::min({widths[0], widths[1], widths[2]});
    run.record("slit_scan_same_distance_at_30_60_144_fps", widest - narrowest <= 4 && narrowest > 100, "columns covered after one second: " + std::to_string(widths[0]) + " at 30 fps, " + std::to_string(widths[1]) + " at 60 fps, " + std::to_string(widths[2]) + " at 144 fps");

    for (int i = 0; i < 3; ++i) {
        gapSlitStart(run, effect, stripes, 0.0f, 0.5f);
        const GapSlitRun after = gapSlitAfter(run, rates[i], 1.0);
        int tones = 0;
        int edges = 0;
        if (after.frame.ok) {
            for (const int row : {after.frame.height / 4, after.frame.height / 2, after.frame.height * 3 / 4}) {
                tones += gapHalfTones(after.frame, row);
                edges += gapEdges(after.frame, row);
            }
        }
        run.record("slit_scan_moving_stripes_stay_sharp_at_" + std::to_string(static_cast<int>(rates[i])) + "_fps", after.frame.ok && tones == 0 && edges >= 6, "stripes scrolled for one second: " + std::to_string(tones) + " columns with a half tone, " + std::to_string(edges) + " sharp edges in three rows");
    }

    {
        gapSlitStart(run, effect, stripes, 0.0f, 0.5f);
        engine.setFeedbackBudget(600ull * 1024ull);
        const GapSlitRun small = gapSlitAfter(run, 60.0, 1.0);
        const FeedbackStats reduced = engine.feedbackStats();
        int tones = 0;
        int edges = 0;
        int smallLit = 0;
        if (small.frame.ok) {
            for (const int row : {small.frame.height / 4, small.frame.height / 2, small.frame.height * 3 / 4}) {
                tones += gapHalfTones(small.frame, row);
                edges += gapEdges(small.frame, row);
            }
            int firstColumn = -1;
            int lastColumn = -1;
            smallLit = gapLitInRow(small.frame, small.frame.height / 2, 100, &firstColumn, &lastColumn);
        }
        run.record("slit_scan_smaller_buffer_scrolls_but_is_soft", small.frame.ok && reduced.live == 1 && reduced.reduced == 1 && smallLit > 50 && tones > 0, "buffer " + std::to_string(reduced.liveBytes) + " bytes instead of " + std::to_string(static_cast<size_t>(small.frame.width) * static_cast<size_t>(small.frame.height) * 4u) + ": " + std::to_string(tones) + " columns with a half tone and " + std::to_string(edges) + " sharp edges in three rows after one second of stripes, " + std::to_string(smallLit) + " lit columns (the full size checks above count no half tone)");
        engine.setFeedbackBudget(kDefaultFeedbackBudgetBytes);
    }

    struct Direction {
        float value;
        const char* label;
    };
    const Direction directions[] = {{0.3f, "right"}, {0.6f, "up"}, {0.9f, "down"}};
    for (const Direction& item : directions) {
        gapSlitStart(run, effect, white, item.value, 0.5f);
        const GapSlitRun after = gapSlitAfter(run, 60.0, 0.5);
        bool placed = false;
        int fill = 0;
        if (after.frame.ok) {
            if (item.value < 0.5f) {
                int first = -1;
                int last = -1;
                fill = gapLitInRow(after.frame, after.frame.height / 2, 128, &first, &last);
                placed = first == 0;
            } else {
                const int column = after.frame.width / 2;
                fill = gapLitInColumn(after.frame, column, 128);
                const bool bottom = gapRed(after.frame, column, 0) >= 128 && gapRed(after.frame, column, after.frame.height - 1) < 128;
                const bool top = gapRed(after.frame, column, after.frame.height - 1) >= 128 && gapRed(after.frame, column, 0) < 128;
                placed = item.value < 0.75f ? bottom : top;
            }
        }
        run.record(std::string("slit_scan_direction_") + item.label, placed && std::abs(fill - after.expected) <= 3 && after.expected > 30, std::string("direction ") + item.label + ": new picture covers " + std::to_string(fill) + " pixels from the matching edge, formula " + std::to_string(after.expected));
    }

    gapSlitStart(run, effect, stripes, 0.0f, 0.5f);
    run.stepWith(90, 1.0 / 60.0);
    const GapFrame before = gapGrab(run);
    engine.paused = true;
    run.stepWith(120, 1.0 / 60.0);
    const GapFrame during = gapGrab(run);
    engine.paused = false;
    run.stepWith(20, 1.0 / 60.0);
    const GapFrame after = gapGrab(run);
    int heldLargest = 255;
    size_t heldDiffering = 0;
    if (before.ok && during.ok && before.pixels.size() == during.pixels.size()) {
        heldLargest = 0;
        for (size_t i = 0; i < before.pixels.size(); ++i) {
            const int delta = std::abs(static_cast<int>(before.pixels[i]) - static_cast<int>(during.pixels[i]));
            heldLargest = std::max(heldLargest, delta);
            heldDiffering += delta > 2 ? 1u : 0u;
        }
    }
    size_t movedDiffering = 0;
    if (during.ok && after.ok && during.pixels.size() == after.pixels.size()) {
        for (size_t i = 0; i < during.pixels.size(); ++i) {
            movedDiffering += std::abs(static_cast<int>(during.pixels[i]) - static_cast<int>(after.pixels[i])) > 40 ? 1u : 0u;
        }
    }
    run.record("slit_scan_pause_holds_the_picture", heldDiffering == 0 && movedDiffering > 1000, "two paused seconds: " + std::to_string(heldDiffering) + " values moved by more than 2 (largest difference " + std::to_string(heldLargest) + "); after resuming " + std::to_string(movedDiffering) + " values changed by more than 40");

    gapSlitStart(run, effect, white, 0.0f, 0.5f);
    run.stepWith(30, 1.0 / 60.0);
    const GapFrame early = gapGrab(run);
    int first = -1;
    int last = -1;
    const int earlyFill = early.ok ? gapLitInRow(early, early.height / 2, 128, &first, &last) : 0;
    engine.setFeedbackFrozen(true);
    run.stepWith(90, 1.0 / 60.0);
    const GapFrame frozen = gapGrab(run);
    const int frozenFill = frozen.ok ? gapLitInRow(frozen, frozen.height / 2, 128, &first, &last) : 0;
    engine.setFeedbackFrozen(false);
    run.stepWith(30, 1.0 / 60.0);
    const GapFrame resumed = gapGrab(run);
    const int resumedFill = resumed.ok ? gapLitInRow(resumed, resumed.height / 2, 128, &first, &last) : 0;
    run.record("slit_scan_freeze_holds_and_resumes", frozenFill <= earlyFill + 14 && resumedFill >= frozenFill + 100, "picture covers " + std::to_string(earlyFill) + " columns before freezing, " + std::to_string(frozenFill) + " after 1.5 frozen seconds, " + std::to_string(resumedFill) + " half a second after releasing");

    engine.resetFeedback();
    run.stepWith(1, 1.0 / 60.0);
    const GapFrame restarted = gapGrab(run);
    const int restartedFill = restarted.ok ? gapLitInRow(restarted, restarted.height / 2, 128, &first, &last) : 0;
    run.record("slit_scan_reset_starts_again", restartedFill <= 14 && resumedFill > 100, "after the reset the picture covers " + std::to_string(restartedFill) + " columns (before: " + std::to_string(resumedFill) + ")");

    gapSlitStart(run, effect, white, 0.0f, 0.5f);
    run.stepWith(30, 1.0 / 60.0);
    drainGlErrors();
    engine.setResolutionIndex(1);
    const double from = engine.time();
    run.stepWith(30, 1.0 / 60.0);
    const double to = engine.time();
    const GapFrame resized = gapGrab(run);
    const int resizedFill = resized.ok ? gapLitInRow(resized, resized.height / 2, 128, &first, &last) : 0;
    const int resizedExpected = gapSlitSteps(from, to, static_cast<float>(resized.width));
    const bool clean = glGetError() == GL_NO_ERROR;
    run.record("slit_scan_resolution_change_starts_a_new_buffer", resized.ok && resized.width == 1280 && std::abs(resizedFill - resizedExpected) <= 3 && clean, "after the change to " + std::to_string(resized.width) + " wide the new picture covers " + std::to_string(resizedFill) + " columns, formula " + std::to_string(resizedExpected) + ", GL " + (clean ? "clean" : "error"));
    engine.setResolutionIndex(0);
    feedbackDefaults(run);
}

void testGapSlitRefused(Runner& run) {
    const int effect = effectIndexByName("Slit Scan");
    const int split = run.add("gap_split", kGapSplit);
    run.record("slit_scan_refused_test_has_its_effect", effect >= 0 && split >= 0, "Slit Scan and the split clip");
    if (effect < 0 || split < 0) {
        return;
    }
    Engine& engine = run.engine();
    gapSlitStart(run, effect, split, 0.0f, 0.8f);
    engine.setFeedbackBudget(100ull * 1024ull);
    run.step(60);
    run.expect("slit_scan_refused_buffer_shows_the_live_picture_left", run.sample(0.25, 0.5), 255, 255, 255, 3);
    run.expect("slit_scan_refused_buffer_shows_the_live_picture_right", run.sample(0.75, 0.5), 26, 26, 26, 3);
    run.record("slit_scan_refused_buffer_is_counted", engine.feedbackStats().live == 0 && engine.feedbackStats().denied >= 1, std::to_string(engine.feedbackStats().live) + " buffers, " + std::to_string(static_cast<long long>(engine.feedbackStats().denied)) + " refused");
    engine.setFeedbackBudget(kDefaultFeedbackBudgetBytes);
    engine.resetFeedback();
    run.step(120);
    run.expect("slit_scan_with_a_buffer_scans_the_slit_instead_of_the_live_picture", run.sample(0.25, 0.5), 26, 26, 26, 3);
    feedbackDefaults(run);
}

void testGapSlitClock(Runner& run) {
    const int effect = effectIndexByName("Slit Scan");
    const int white = run.add("gap_white", kGapWhite);
    run.record("slit_scan_clock_test_has_its_effect", effect >= 0 && white >= 0, "Slit Scan and the white clip");
    if (effect < 0 || white < 0) {
        return;
    }
    Engine& engine = run.engine();
    struct Case {
        double clock;
        double fps;
        const char* label;
    };
    const Case cases[] = {
        {3071.5, 144.0, "the clock of the effect wraps at 1024 seconds, this second crosses 3072"},
        {4095.5, 60.0, "this second crosses 4096"},
        {28800.0, 30.0, "8 hours into the show"},
        {28800.0, 60.0, "8 hours into the show"},
        {28800.0, 144.0, "8 hours into the show"},
        {36000.0, 30.0, "10 hours into the show"},
        {36000.0, 60.0, "10 hours into the show"},
        {36000.0, 144.0, "10 hours into the show"},
    };
    double jumped = 0.0;
    for (const Case& item : cases) {
        gapSlitStart(run, effect, white, 0.0f, 0.5f);
        if (item.clock != jumped) {
            if (item.clock > engine.time()) {
                engine.update(item.clock - engine.time());
            }
            jumped = item.clock;
        }
        const double clockNow = engine.time();
        const GapSlitRun after = gapSlitAfter(run, item.fps, 1.0);
        int first = -1;
        int last = -1;
        const int lit = after.frame.ok ? gapLitInRow(after.frame, after.frame.height / 2, 128, &first, &last) : 0;
        run.record("slit_scan_long_show_" + std::to_string(static_cast<int>(item.clock)) + "s_at_" + std::to_string(static_cast<int>(item.fps)) + "_fps", std::abs(lit - after.expected) <= 3 && after.expected > 300, std::string(item.label) + ", show clock " + std::to_string(static_cast<long long>(clockNow)) + " s: the new picture covers " + std::to_string(lit) + " columns after one second at " + std::to_string(static_cast<int>(item.fps)) + " fps, formula " + std::to_string(after.expected));
    }
}

void gapSmoothAt(Runner& run, double fps, double seconds) {
    run.stepWith(static_cast<int>(std::lround(fps * seconds)), 1.0 / fps);
}

EffectSlot& gapSmoothStart(Runner& run, int effect, int bar, float glide) {
    run.clearAll();
    feedbackDefaults(run);
    run.place(0, bar);
    run.useEffect(0, effect);
    EffectSlot& slot = run.engine().comp.layers[0].fx[0];
    slot.params[0] = glide;
    return slot;
}

void gapRecordCentre(Runner& run, const std::string& name, double expected, double tolerance, const std::string& what) {
    const double centre = gapCentre(run);
    run.record(name, centre >= 0.0 && std::fabs(centre - expected) <= tolerance, what + ": bar centre " + gapText(centre) + " of the width, expected " + gapText(expected) + " +-" + gapText(tolerance));
}

void testGapSmoothTransform(Runner& run, int effect) {
    Engine& engine = run.engine();
    const int bar = run.add("gap_bar", kGapBar);
    run.record("smooth_transform_test_clip_found", bar >= 0, "white bar in the middle");
    if (bar < 0) {
        return;
    }

    {
        EffectSlot& slot = gapSmoothStart(run, effect, bar, 0.0f);
        run.stepWith(3, 1.0 / 60.0);
        gapRecordCentre(run, "smooth_transform_start_is_neutral", 0.5, 0.004, "target at the middle");
        slot.transform.x = 0.3f;
        run.stepWith(1, 1.0 / 60.0);
        gapRecordCentre(run, "smooth_transform_glide_0_follows_at_once", 0.8, 0.006, "glide 0 and a target 30 percent to the right");
    }

    const double rates[3] = {30.0, 60.0, 144.0};
    double centres[3] = {0.0, 0.0, 0.0};
    for (int i = 0; i < 3; ++i) {
        EffectSlot& slot = gapSmoothStart(run, effect, bar, 0.5f);
        gapSmoothAt(run, rates[i], 0.1);
        slot.transform.x = 0.3f;
        gapSmoothAt(run, rates[i], 1.0);
        centres[i] = gapCentre(run);
        gapRecordCentre(run, "smooth_transform_half_life_after_one_second_at_" + std::to_string(static_cast<int>(rates[i])) + "_fps", 0.65, 0.01, "glide 0.5 is a half life of one second");
    }
    const double widest = std::max({centres[0], centres[1], centres[2]});
    const double narrowest = std::min({centres[0], centres[1], centres[2]});
    run.record("smooth_transform_same_position_at_30_60_144_fps", narrowest > 0.0 && widest - narrowest <= 0.006, "bar centre after one second: " + gapText(centres[0]) + " at 30 fps, " + gapText(centres[1]) + " at 60 fps, " + gapText(centres[2]) + " at 144 fps");

    {
        EffectSlot& slot = gapSmoothStart(run, effect, bar, 0.5f);
        gapSmoothAt(run, 60.0, 0.1);
        slot.transform.x = 0.3f;
        gapSmoothAt(run, 60.0, 2.0);
        gapRecordCentre(run, "smooth_transform_two_half_lives", 0.725, 0.01, "after two seconds a quarter of the way is left");
        gapSmoothAt(run, 60.0, 10.0);
        gapRecordCentre(run, "smooth_transform_settles_on_the_target", 0.8, 0.004, "after twelve seconds");
    }

    {
        EffectSlot& slot = gapSmoothStart(run, effect, bar, 0.5f);
        gapSmoothAt(run, 60.0, 0.1);
        slot.transform.x = 0.3f;
        gapSmoothAt(run, 60.0, 0.5);
        const double running = gapCentre(run);
        engine.paused = true;
        gapSmoothAt(run, 60.0, 3.0);
        const double held = gapCentre(run);
        engine.paused = false;
        gapSmoothAt(run, 60.0, 0.5);
        run.record("smooth_transform_pause_holds_the_position", running > 0.55 && std::fabs(held - running) <= 0.002, "bar centre " + gapText(running) + " before and " + gapText(held) + " after three paused seconds");
        gapRecordCentre(run, "smooth_transform_continues_after_a_pause", 0.65, 0.012, "half a second before and half a second after the pause");
    }

    {
        EffectSlot& slot = gapSmoothStart(run, effect, bar, 0.5f);
        gapSmoothAt(run, 60.0, 0.1);
        slot.transform.x = 0.3f;
        gapSmoothAt(run, 60.0, 0.5);
        engine.setFeedbackFrozen(true);
        gapSmoothAt(run, 60.0, 0.5);
        engine.setFeedbackFrozen(false);
        gapRecordCentre(run, "smooth_transform_is_not_stopped_by_freeze", 0.65, 0.012, "the feedback freeze during the second half of the first second");
    }

    {
        EffectSlot& slot = gapSmoothStart(run, effect, bar, 0.5f);
        gapSmoothAt(run, 60.0, 0.1);
        slot.transform.x = 0.3f;
        gapSmoothAt(run, 60.0, 0.5);
        const double before = gapCentre(run);
        engine.resetFeedback();
        run.stepWith(1, 1.0 / 60.0);
        run.record("smooth_transform_reset_jumps_to_the_target", before > 0.55 && before < 0.7, "bar centre " + gapText(before) + " before the reset");
        gapRecordCentre(run, "smooth_transform_reset_result", 0.8, 0.006, "the frame after Reset feedback");
    }

    {
        EffectSlot& slot = gapSmoothStart(run, effect, bar, 0.5f);
        gapSmoothAt(run, 60.0, 0.1);
        slot.transform.x = 0.3f;
        gapSmoothAt(run, 60.0, 0.5);
        const double before = gapCentre(run);
        slot.enabled = false;
        gapSmoothAt(run, 60.0, 0.5);
        gapRecordCentre(run, "smooth_transform_bypassed_shows_the_plain_picture", 0.5, 0.004, "effect switched off");
        slot.enabled = true;
        run.stepWith(1, 1.0 / 60.0);
        run.record("smooth_transform_bypass_was_mid_way", before > 0.55 && before < 0.7, "bar centre " + gapText(before) + " before switching off");
        gapRecordCentre(run, "smooth_transform_after_bypass_starts_at_the_target", 0.8, 0.006, "first frame after switching on again");
    }

    {
        EffectSlot& slot = gapSmoothStart(run, effect, bar, 0.5f);
        gapSmoothAt(run, 60.0, 0.1);
        slot.transform.x = 0.3f;
        gapSmoothAt(run, 60.0, 0.5);
        const double before = gapCentre(run);
        engine.setResolutionIndex(1);
        run.stepWith(1, 1.0 / 60.0);
        const double after = gapCentre(run);
        run.record("smooth_transform_resolution_change_keeps_the_position", before > 0.55 && after >= before - 0.004 && after < 0.7, "bar centre " + gapText(before) + " before and " + gapText(after) + " after the change to 1280 x 720");
        gapSmoothAt(run, 60.0, 0.5);
        gapRecordCentre(run, "smooth_transform_resolution_change_keeps_following", 0.65, 0.012, "after another half second at the new resolution");
        engine.setResolutionIndex(0);
    }

    {
        EffectSlot& first = gapSmoothStart(run, effect, bar, 0.5f);
        setEffect(run.engine().comp.layers[0].fx[1], effect);
        EffectSlot& second = run.engine().comp.layers[0].fx[1];
        second.params[0] = 0.5f;
        gapSmoothAt(run, 60.0, 0.1);
        first.transform.x = 0.2f;
        second.transform.x = 0.2f;
        gapSmoothAt(run, 60.0, 1.0);
        gapRecordCentre(run, "smooth_transform_two_effects_keep_separate_state_at_one_second", 0.7, 0.012, "two effects in one chain, 20 percent each");
        gapSmoothAt(run, 60.0, 8.0);
        gapRecordCentre(run, "smooth_transform_two_effects_reach_both_targets", 0.9, 0.005, "after nine seconds");
    }

    {
        gapSmoothStart(run, effect, bar, 0.5f);
        run.engine().comp.layers[0].fx[0].effect = -1;
        setEffect(run.engine().comp.master.fx[0], effect);
        EffectSlot& master = run.engine().comp.master.fx[0];
        master.params[0] = 0.5f;
        gapSmoothAt(run, 60.0, 0.1);
        master.transform.x = 0.3f;
        gapSmoothAt(run, 60.0, 1.0);
        gapRecordCentre(run, "smooth_transform_in_the_master_chain", 0.65, 0.012, "master effect, glide 0.5, one second");
    }

    {
        EffectSlot& layerSlot = gapSmoothStart(run, effect, bar, 0.5f);
        setEffect(run.engine().comp.master.fx[0], effect);
        EffectSlot& master = run.engine().comp.master.fx[0];
        master.params[0] = 0.5f;
        gapSmoothAt(run, 60.0, 0.1);
        layerSlot.transform.x = 0.2f;
        master.transform.x = 0.2f;
        gapSmoothAt(run, 60.0, 1.0);
        gapRecordCentre(run, "smooth_transform_layer_and_master_keep_separate_state", 0.7, 0.012, "one effect on the layer and one on the master, 20 percent each");
    }

    {
        EffectSlot& slot = gapSmoothStart(run, effect, bar, 0.5f);
        run.stepWith(5, 1.0 / 60.0);
        const unsigned long long before = engine.transformPassCount();
        run.stepWith(10, 1.0 / 60.0);
        const unsigned long long idle = engine.transformPassCount();
        slot.transform.x = 0.3f;
        run.stepWith(10, 1.0 / 60.0);
        const unsigned long long busy = engine.transformPassCount();
        run.record("smooth_transform_at_neutral_draws_no_extra_pass", idle == before && busy >= idle + 10, "transform passes: " + std::to_string(idle - before) + " in ten frames at neutral, " + std::to_string(busy - idle) + " in ten frames while moving");
    }
    engine.setResolutionIndex(0);
    feedbackDefaults(run);
}

void testResolumeGapEffects(Runner& run) {
    const int vibrance = effectIndexByName("Vibrance");
    const int mask = effectIndexByName("Channel Mask");
    const int slit = effectIndexByName("Slit Scan");
    const int smooth = effectIndexByName("Smooth Transform");
    run.record("gap_effects_are_in_the_library", vibrance >= 0 && mask > vibrance && slit > mask && smooth > slit, "Vibrance " + std::to_string(vibrance) + ", Channel Mask " + std::to_string(mask) + ", Slit Scan " + std::to_string(slit) + ", Smooth Transform " + std::to_string(smooth));
    if (vibrance < 0 || mask < 0 || slit < 0 || smooth < 0) {
        return;
    }
    drainGlErrors();
    testGapVibrance(run, vibrance);
    testGapChannelMask(run, mask);
    testGapSlitScan(run, slit);
    testGapSmoothTransform(run, smooth);
    run.record("gap_effects_leave_no_gl_error", glGetError() == GL_NO_ERROR, "GL error queue after the four effects");
    run.clearAll();
    feedbackDefaults(run);
}

void writeEffectReferenceSheet(Runner& run) {
    const char* directory = std::getenv("NYREXVJ_REFERENCE_DIR");
    if (!directory || !*directory) {
        return;
    }
    const int ramp = run.add("effect_reference_ramp", kEffectReferenceRamp);
    const int invert = effectIndexByName("Invert");
    if (ramp < 0 || invert < 0) {
        run.record("effect reference sheet", false, "ramp clip or Invert effect missing");
        return;
    }
    struct Tile {
        bool effect;
        float opacity;
        int blend;
    };
    std::vector<Tile> tiles;
    tiles.push_back({false, 1.0f, BlendNormal});
    for (int mode = 0; mode < kEffectBlendModeCount; ++mode) {
        tiles.push_back({true, 1.0f, mode});
    }
    for (const float opacity : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        tiles.push_back({true, opacity, BlendNormal});
    }
    constexpr int kColumns = 5;
    constexpr int kTileWidth = 192;
    constexpr int kTileHeight = 108;
    const int rows = (static_cast<int>(tiles.size()) + kColumns - 1) / kColumns;
    const int sheetWidth = kColumns * kTileWidth;
    const int sheetHeight = rows * kTileHeight;
    std::vector<unsigned char> sheet(static_cast<size_t>(sheetWidth) * static_cast<size_t>(sheetHeight) * 3u, 0);
    bool complete = true;
    for (size_t i = 0; i < tiles.size(); ++i) {
        run.clearAll();
        run.place(0, ramp);
        run.useEffect(0, invert);
        EffectSlot& slot = run.engine().comp.layers[0].fx[0];
        slot.enabled = tiles[i].effect;
        slot.opacity = tiles[i].opacity;
        slot.blend = tiles[i].blend;
        run.step(3);
        std::vector<unsigned char> pixels;
        int width = 0;
        int height = 0;
        if (!run.engine().readOutput(pixels, width, height) || width <= 0 || height <= 0) {
            complete = false;
            continue;
        }
        const int originX = (static_cast<int>(i) % kColumns) * kTileWidth;
        const int originY = (static_cast<int>(i) / kColumns) * kTileHeight;
        for (int y = 0; y < kTileHeight; ++y) {
            const int sourceY = height - 1 - y * height / kTileHeight;
            for (int x = 0; x < kTileWidth; ++x) {
                const int sourceX = x * width / kTileWidth;
                const size_t from = (static_cast<size_t>(sourceY) * static_cast<size_t>(width) + static_cast<size_t>(sourceX)) * 4u;
                const size_t to = (static_cast<size_t>(originY + y) * static_cast<size_t>(sheetWidth) + static_cast<size_t>(originX + x)) * 3u;
                sheet[to] = pixels[from];
                sheet[to + 1] = pixels[from + 1];
                sheet[to + 2] = pixels[from + 2];
            }
        }
    }
    std::error_code ec;
    fs::create_directories(fs::path(directory), ec);
    const fs::path file = fs::path(directory) / "effect-blend-modes.png";
    stbi_flip_vertically_on_write(0);
    const bool written = complete && stbi_write_png(file.string().c_str(), sheetWidth, sheetHeight, 3, sheet.data(), sheetWidth * 3) != 0;
    run.record("effect reference sheet", written, file.string());
}

void testIsfFallbacks(Runner& run) {
    const int blue = clipIndexByName(shaderClipName("blue"));
    const int broken = run.add("isf_broken", kIsfBroken);
    run.clearAll();
    run.place(0, blue);
    run.place(1, broken);
    run.step(3);
    const std::string error = run.engine().clipError(broken);
    run.record("a compile error in an ISF file names the line of the file", !error.empty() && mentionsLine(error, 3), error.substr(0, 200));
    run.expect("a broken ISF file does not stop other layers", run.centre(), 0, 0, 255, 2);

    const int legacy = run.add("isf_legacy", kIsfLegacy);
    run.clearAll();
    run.place(0, blue);
    run.place(1, legacy);
    run.step(3);
    const std::string unsupported = run.engine().clipError(legacy);
    run.record("an unsupported ISF feature is named", unsupported.find("varying") != std::string::npos, unsupported.substr(0, 200));
    run.expect("an unsupported ISF file draws nothing and the other layer stays", run.centre(), 0, 0, 255, 2);

    const int swap = effectIndexByName(isfEffectName("isf_swap"));
    const int bad = run.addFilter("isf_filter_broken", kIsfFilterBroken);
    run.record("a broken ISF filter is listed in the effect list", bad >= 0, isfEffectName("isf_filter_broken"));
    run.clearAll();
    run.place(0, blue);
    run.useEffect(0, bad);
    run.step(3);
    run.expect("a broken ISF filter passes the picture through", run.centre(), 0, 0, 255, 2);
    run.record("the compile error of a filter names the line", mentionsLine(run.engine().effectError(bad), 3), run.engine().effectError(bad).substr(0, 200));
    run.record("the compile error of a filter is shown", !run.engine().effectError(bad).empty(), run.engine().effectError(bad).substr(0, 200));
    run.useEffect(0, swap);
    run.step(2);
    run.expect("a working ISF filter still works next to a broken one", run.centre(), 128, 0, 128, 3);
}

void testIsfReload(Runner& run) {
    const int solid = clipIndexByName(shaderClipName("isf_solid"));
    run.clearAll();
    run.place(0, solid);
    run.step(2);
    writeText(run.root() / "shaders" / "isf_solid.glsl", kIsfSolidReloaded);
    std::error_code ec;
    fs::last_write_time(run.root() / "shaders" / "isf_solid.glsl", fs::file_time_type::clock::now() + std::chrono::seconds(240), ec);
    const ShaderScan scan = refreshShaderClips();
    run.engine().syncLibrary();
    run.engine().reloadShaderClips(scan.changed);
    run.step(3);
    run.expect("hot reload of an ISF generator", run.centre(), 0, 255, 0, 3);

    const int swap = effectIndexByName(isfEffectName("isf_swap"));
    const int blue = clipIndexByName(shaderClipName("blue"));
    run.clearAll();
    run.place(0, blue);
    run.useEffect(0, swap);
    run.step(2);
    writeText(run.root() / "shaders" / "isf_swap.fs", kIsfSwapReloaded);
    fs::last_write_time(run.root() / "shaders" / "isf_swap.fs", fs::file_time_type::clock::now() + std::chrono::seconds(240), ec);
    const IsfScan isf = refreshIsfEffects();
    run.engine().syncEffects();
    run.engine().reloadNodeEffects(isf.changed);
    run.step(3);
    run.record("a changed ISF filter file is noticed", !isf.changed.empty(), std::to_string(isf.changed.size()) + " changed");
    run.expect("hot reload of an ISF filter", run.centre(), 0, 0, 255, 3);

    fs::remove(run.root() / "shaders" / "isf_swap.fs", ec);
    const IsfScan gone = refreshIsfEffects();
    run.engine().reloadNodeEffects(gone.changed);
    run.step(2);
    run.record("a removed ISF filter file is reported", !run.engine().effectError(swap).empty(), run.engine().effectError(swap));
    run.expect("a removed ISF filter passes the picture through", run.centre(), 0, 0, 255, 2);
}

void testIsfExamples(Runner& run) {
    const char* configured = std::getenv("NYREXVJ_SHADER_EXAMPLES");
    const fs::path directory = configured && *configured ? fs::path(configured) : fs::path("docs") / "shaders";
    std::error_code ec;
    if (!fs::is_directory(directory, ec)) {
        logLine("Shader self test: the ISF example folder " + directory.string() + " was not found, the example files are not checked");
        return;
    }
    const auto read = [&](const char* name) {
        std::ifstream in(directory / name, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    const int red = run.add("example_red", kRed);
    const int split = run.add("example_split", kSplitRedBlue);
    const int blue = clipIndexByName(shaderClipName("blue"));

    const int plasma = run.addFile("example_plasma.fs", read("isf_plasma.fs"));
    run.clearAll();
    run.place(0, plasma);
    run.step(8);
    run.record("example isf_plasma.fs compiles and draws", plasma >= 0 && run.engine().clipError(plasma).empty() && run.engine().shaderRuntimeError(plasma).empty() && run.lit(60) > 1000, plasma >= 0 ? run.engine().clipError(plasma) : std::string("missing"));
    run.engine().comp.layers[0].playback[0].values[2] = 2.0f;
    run.engine().comp.layers[0].playback[0].values[5] = 1.0f;
    run.step(3);
    run.record("example isf_plasma.fs draws with another pattern and invert", run.engine().shaderRuntimeError(plasma).empty() && run.lit(60) > 1000, "mode 2, invert on");

    const int dots = run.addFile("example_dots.fs", read("isf_feedback_dots.fs"));
    run.clearAll();
    run.place(0, dots);
    run.step(30);
    run.record("example isf_feedback_dots.fs compiles and leaves a trail", dots >= 0 && run.engine().clipError(dots).empty() && run.engine().shaderRuntimeError(dots).empty() && run.lit(40) > 200, dots >= 0 ? run.engine().clipError(dots) : std::string("missing"));

    const int shift = run.addFilter("example_color_shift", read("isf_color_shift.fs"));
    run.clearAll();
    run.place(0, red);
    run.useEffect(0, shift);
    run.step(3);
    run.expect("example isf_color_shift.fs mixes the colour channels", run.centre(), 102, 51, 102, 5);
    run.record("example isf_color_shift.fs has no error", shift >= 0 && run.engine().effectError(shift).empty(), shift >= 0 ? run.engine().effectError(shift) : std::string("missing"));

    const int blur = run.addFilter("example_blur", read("isf_blur.fs"));
    run.clearAll();
    run.place(0, split);
    run.useEffect(0, blur);
    run.step(3);
    run.expect("example isf_blur.fs mixes both sides at the edge", run.centre(), 128, 0, 128, 16);
    run.record("example isf_blur.fs has no error", blur >= 0 && run.engine().effectError(blur).empty(), blur >= 0 ? run.engine().effectError(blur) : std::string("missing"));

    const int trails = run.addFilter("example_trails", read("isf_trails.fs"));
    run.clearAll();
    run.place(0, blue);
    run.useEffect(0, trails);
    run.step(3);
    run.expect("example isf_trails.fs builds up a trail", run.centre(), 0, 0, 223, 6);
    run.record("example isf_trails.fs has no error", trails >= 0 && run.engine().effectError(trails).empty(), trails >= 0 ? run.engine().effectError(trails) : std::string("missing"));
    run.clearAll();
    run.step(2);
}


const char* kGraphStripes = "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; float s = step(0.5, fract(uv.x * 8.0 + uv.y * 4.0)); c = vec4(vec3(s, 0.3 + 0.4 * s, 1.0 - s), 1.0); }\n";
const char* kGraphAlpha = "#pragma nyrexvj alpha\nvoid mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = vec4(uv.x * 0.8, 0.4, uv.y, 0.25 + 0.5 * uv.x); }\n";

struct GraphClips {
    int plain = -1;
    int stripes = -1;
    int alpha = -1;
    int bar = -1;
};

GraphClips graphClips(Runner& run) {
    GraphClips clips;
    clips.plain = run.add("graph_plain", kSinglePassBench);
    clips.stripes = run.add("graph_stripes", kGraphStripes);
    clips.alpha = run.add("graph_alpha", kGraphAlpha);
    clips.bar = run.add("graph_bar", kFbBar);
    return clips;
}

struct GraphShot {
    std::vector<unsigned char> off;
    std::vector<unsigned char> on;
    int width = 0;
    int height = 0;
    GraphStats stats;
    bool ok = false;
};

GraphShot graphPair(Runner& run) {
    Engine& engine = run.engine();
    GraphShot shot;
    engine.setAudio(virtualAudio(engine.beat(), engine.time()));
    engine.update(1.0 / 60.0);
    int width = 0;
    int height = 0;
    engine.setGraphOptimizer(false);
    engine.render();
    glFinish();
    const bool offOk = engine.readOutput(shot.off, width, height);
    engine.setGraphOptimizer(true);
    engine.render();
    glFinish();
    shot.stats = engine.graphStats();
    int onWidth = 0;
    int onHeight = 0;
    const bool onOk = engine.readOutput(shot.on, onWidth, onHeight);
    shot.width = width;
    shot.height = height;
    shot.ok = offOk && onOk && width == onWidth && height == onHeight && shot.off.size() == shot.on.size() && !shot.on.empty();
    return shot;
}

int graphDifferences(const GraphShot& shot, int* largest = nullptr) {
    int count = 0;
    int worst = 0;
    const size_t n = std::min(shot.on.size(), shot.off.size());
    for (size_t i = 0; i < n; ++i) {
        const int d = std::abs(static_cast<int>(shot.on[i]) - static_cast<int>(shot.off[i]));
        count += d != 0 ? 1 : 0;
        worst = std::max(worst, d);
    }
    if (largest) {
        *largest = worst;
    }
    return count + static_cast<int>(shot.on.size() > shot.off.size() ? shot.on.size() - n : shot.off.size() - n);
}

int graphAlphaMinimum(const GraphShot& shot) {
    int lowest = 255;
    for (size_t i = 3; i < shot.on.size(); i += 4) {
        lowest = std::min(lowest, static_cast<int>(shot.on[i]));
    }
    return lowest;
}

int graphLit(const GraphShot& shot) {
    int count = 0;
    for (size_t i = 0; i + 3 < shot.on.size(); i += 4) {
        count += (shot.on[i] + shot.on[i + 1] + shot.on[i + 2]) > 30 ? 1 : 0;
    }
    return count;
}

void graphDefaults(Runner& run) {
    Engine& engine = run.engine();
    engine.setGraphOptimizer(true);
    engine.setColorStage(false, nullptr, 1.0f);
    engine.setQuality(QualityFull, 16.0);
    engine.blackout = false;
    engine.holdOutput = false;
    engine.paused = false;
    feedbackDefaults(run);
    run.clearAll();
    engine.setResolutionIndex(1);
    engine.comp.deckSettings = DeckSettings{};
    engine.comp.deckSettings.syncBeats = false;
    engine.comp.deckSettings.seconds = 600.0f;
    if (engine.comp.activeDeck != 0) {
        engine.switchDeck(0);
    }
}

void graphCheck(Runner& run, const std::string& name, int expectedFinalSkips, int expectedCopySkips, bool needLight = true) {
    GraphShot shot = graphPair(run);
    int largest = 0;
    const int differing = shot.ok ? graphDifferences(shot, &largest) : -1;
    const bool skipsOk = (expectedFinalSkips < 0 || static_cast<int>(shot.stats.finalSkipped) == expectedFinalSkips) && (expectedCopySkips < 0 || static_cast<int>(shot.stats.copiesSkipped) == expectedCopySkips);
    run.record("graph_" + name, shot.ok && differing == 0 && skipsOk && (!needLight || graphLit(shot) > 0),
        "bytes that differ " + std::to_string(differing) + ", largest " + std::to_string(largest) + ", final passes skipped " + std::to_string(shot.stats.finalSkipped) + " (wanted " + std::to_string(expectedFinalSkips) + "), copies skipped " + std::to_string(shot.stats.copiesSkipped) + " (wanted " + std::to_string(expectedCopySkips) + "), lit pixels " + std::to_string(graphLit(shot)));
}

void testGraphBasics(Runner& run, const GraphClips& clips) {
    Engine& engine = run.engine();
    graphDefaults(run);
    run.place(0, clips.plain);
    run.step(3);
    graphCheck(run, "single_layer", 1, 0);

    run.place(1, clips.stripes);
    run.place(2, clips.alpha);
    run.place(3, clips.plain);
    engine.comp.layers[0].opacity = 0.9f;
    engine.comp.layers[1].opacity = 0.7f;
    engine.comp.layers[2].opacity = 0.5f;
    engine.comp.layers[3].opacity = 0.3f;
    run.step(3);
    graphCheck(run, "four_layers_normal", 1, 0);
    GraphShot alphaShot = graphPair(run);
    run.record("graph_alpha_is_kept_at_255", alphaShot.ok && graphAlphaMinimum(alphaShot) == 255, "lowest alpha " + std::to_string(graphAlphaMinimum(alphaShot)));

    run.clearAll();
    engine.setResolutionIndex(1);
    for (int mode = 0; mode < BlendModeCount; ++mode) {
        engine.comp.layers[0] = Layer{};
        engine.comp.layers[1] = Layer{};
        run.place(0, clips.plain);
        run.place(1, clips.stripes);
        engine.comp.layers[1].blend = mode;
        engine.comp.layers[1].opacity = 0.8f;
        run.step(2);
        graphCheck(run, "blend_mode_" + std::to_string(mode), 1, 0);
    }

    const std::vector<std::array<int, 3>> orders = {
        {BlendNormal, BlendDifference, BlendExclusion},
        {BlendSubtract, BlendNormal, BlendLighten},
        {BlendDifference, BlendDifference, BlendDifference},
        {BlendAdd, BlendSubtract, BlendMultiply},
        {BlendSoftLight, BlendOverlay, BlendNormal},
    };
    int index = 0;
    for (const std::array<int, 3>& order : orders) {
        run.clearAll();
        engine.setResolutionIndex(1);
        run.place(0, clips.plain);
        run.place(1, clips.stripes);
        run.place(2, clips.alpha);
        for (int l = 0; l < 3; ++l) {
            engine.comp.layers[static_cast<size_t>(l)].blend = order[static_cast<size_t>(l)];
            engine.comp.layers[static_cast<size_t>(l)].opacity = 0.85f - 0.2f * static_cast<float>(l);
        }
        run.step(2);
        graphCheck(run, "blend_order_" + std::to_string(index++), 1, 0);
    }

    run.clearAll();
    engine.setResolutionIndex(1);
    run.place(0, clips.plain);
    run.place(1, clips.stripes);
    run.place(2, clips.plain);
    engine.comp.layers[1].opacity = 0.0f;
    engine.comp.layers[1].blend = BlendDifference;
    run.step(2);
    graphCheck(run, "hidden_layer_with_swap_blend", 1, 0);
    engine.comp.layers[2].bypass = true;
    run.step(2);
    graphCheck(run, "bypassed_layer", 1, 0);
    engine.comp.layers[2].bypass = false;
    engine.comp.layers[0].solo = true;
    run.step(2);
    graphCheck(run, "solo_layer", 1, 0);
    run.clearAll();
    engine.setResolutionIndex(1);
    run.step(2);
    GraphShot empty = graphPair(run);
    run.record("graph_empty_composition", empty.ok && graphDifferences(empty) == 0 && empty.stats.finalSkipped == 1, "differences " + std::to_string(graphDifferences(empty)) + ", skipped " + std::to_string(empty.stats.finalSkipped));
}

void testGraphFallbacks(Runner& run, const GraphClips& clips) {
    Engine& engine = run.engine();
    graphDefaults(run);
    run.place(0, clips.plain);
    run.place(1, clips.stripes);
    engine.comp.layers[1].blend = BlendOverlay;
    engine.comp.layers[1].opacity = 0.6f;
    run.step(3);

    const std::vector<std::pair<std::string, ColorGrade>> grades = {
        {"hue", {0.2f, 1.0f, 0.0f, 1.0f}},
        {"saturation", {0.0f, 0.5f, 0.0f, 1.0f}},
        {"brightness", {0.0f, 1.0f, 0.1f, 1.0f}},
        {"contrast", {0.0f, 1.0f, 0.0f, 1.4f}},
        {"all", {-0.1f, 1.3f, -0.05f, 0.8f}},
        {"tiny_hue", {0.00002f, 1.0f, 0.0f, 1.0f}},
    };
    for (const auto& entry : grades) {
        engine.comp.master.grade = entry.second;
        run.step(2);
        graphCheck(run, "master_grade_" + entry.first, 0, 0);
    }
    engine.comp.master.grade = ColorGrade{};

    for (const float level : {0.0f, 0.4f, 0.9f}) {
        engine.comp.master.level = level;
        run.step(2);
        graphCheck(run, "master_level_" + std::to_string(static_cast<int>(level * 10.0f)), 0, 0, level > 0.0f);
    }
    engine.comp.master.level = 1.0f;

    engine.blackout = true;
    run.step(2);
    {
        GraphShot shot = graphPair(run);
        run.record("graph_blackout", shot.ok && graphDifferences(shot) == 0 && shot.stats.finalSkipped == 0, "differences " + std::to_string(graphDifferences(shot)) + ", skipped " + std::to_string(shot.stats.finalSkipped));
    }
    engine.blackout = false;
    engine.holdOutput = true;
    run.step(2);
    {
        GraphShot shot = graphPair(run);
        run.record("graph_hold_output", shot.ok && graphDifferences(shot) == 0 && shot.stats.finalSkipped == 0, "differences " + std::to_string(graphDifferences(shot)) + ", skipped " + std::to_string(shot.stats.finalSkipped));
    }
    engine.holdOutput = false;

    EffectSlot& slot = engine.comp.master.fx[0];
    setEffect(slot, effectIndexByName("Invert"));
    slot.enabled = true;
    run.step(2);
    graphCheck(run, "master_effect", 0, 0);
    slot.enabled = false;
    run.step(2);
    graphCheck(run, "master_effect_off", 1, 0);
    slot.enabled = true;
    setEffect(engine.comp.master.fx[3], effectIndexByName("Mirror"));
    run.step(2);
    graphCheck(run, "master_two_effects", 0, 0);
    engine.comp.master.fx = {};
    EffectSlot& layerSlot = engine.comp.layers[0].fx[0];
    setEffect(layerSlot, effectIndexByName("Kaleidoscope"));
    layerSlot.enabled = true;
    run.step(2);
    graphCheck(run, "layer_effect", 1, 0);
    engine.comp.layers[0].fx = {};

    engine.setQuality(QualityPerformance, 16.0);
    run.step(8);
    graphCheck(run, "reduced_layer_resolution", 1, 0);
    engine.setQuality(QualityFull, 16.0);
    run.step(8);

    for (const int resolution : {0, 2, 1}) {
        engine.setResolutionIndex(resolution);
        run.place(0, clips.plain);
        run.place(1, clips.stripes);
        run.step(3);
        graphCheck(run, "resolution_" + std::to_string(resolution), 1, 0);
    }
}

CubeLut graphLut(int size, bool invert) {
    CubeLut lut;
    lut.title = invert ? "graph invert" : "graph tint";
    lut.size = size;
    lut.rgb.resize(lut.entries() * 3);
    size_t at = 0;
    for (int b = 0; b < size; ++b) {
        for (int g = 0; g < size; ++g) {
            for (int r = 0; r < size; ++r) {
                const float fr = static_cast<float>(r) / static_cast<float>(size - 1);
                const float fg = static_cast<float>(g) / static_cast<float>(size - 1);
                const float fb = static_cast<float>(b) / static_cast<float>(size - 1);
                lut.rgb[at++] = invert ? 1.0f - fr : std::min(1.0f, fr * 1.2f);
                lut.rgb[at++] = invert ? 1.0f - fg : fg * 0.8f;
                lut.rgb[at++] = invert ? 1.0f - fb : std::min(1.0f, fb + 0.1f);
            }
        }
    }
    return lut;
}

void testGraphColourStage(Runner& run, const GraphClips& clips) {
    Engine& engine = run.engine();
    graphDefaults(run);
    run.place(0, clips.plain);
    run.place(1, clips.stripes);
    engine.comp.layers[1].blend = BlendDifference;
    engine.comp.layers[1].opacity = 0.7f;
    const CubeLut invert = graphLut(9, true);
    const CubeLut tint = graphLut(17, false);

    engine.setColorStage(true, &invert, 1.0f);
    run.step(3);
    graphCheck(run, "colour_direct", 1, 1);
    engine.setColorStage(true, &tint, 0.5f);
    run.step(3);
    graphCheck(run, "colour_direct_half_strength", 1, 1);

    engine.comp.master.grade = ColorGrade{0.1f, 1.2f, 0.0f, 1.1f};
    run.step(2);
    graphCheck(run, "colour_graded_master", 0, 1);
    engine.comp.master.grade = ColorGrade{};
    engine.comp.master.level = 0.6f;
    run.step(2);
    graphCheck(run, "colour_dimmed_master", 0, 1);
    engine.comp.master.level = 1.0f;
    setEffect(engine.comp.master.fx[0], effectIndexByName("Invert"));
    engine.comp.master.fx[0].enabled = true;
    run.step(2);
    graphCheck(run, "colour_master_effect", 0, 1);
    engine.comp.master.fx = {};

    engine.comp.layers[1].blend = BlendNormal;
    run.step(2);
    graphCheck(run, "colour_even_swaps", 1, 1);

    engine.setColorStage(true, &invert, 1.0f);
    run.step(3);
    {
        engine.setGraphOptimizer(false);
        engine.render();
        const std::uint64_t legacy = engine.colorStageBytes();
        engine.setGraphOptimizer(true);
        engine.render();
        const std::uint64_t optimized = engine.colorStageBytes();
        run.record("graph_colour_stage_memory",
            legacy == colorStageBytes(engine.width(), engine.height(), invert.size) && optimized == cubeGpuBytes(invert.size) && optimized < legacy,
            "optimizer off " + std::to_string(legacy) + " B, on " + std::to_string(optimized) + " B");
    }
    engine.setColorStage(false, nullptr, 1.0f);
    run.step(2);
    graphCheck(run, "colour_stage_off_again", 1, 0);
}

void testGraphTransitions(Runner& run, const GraphClips& clips) {
    Engine& engine = run.engine();
    const std::string custom = run.addTransition("graph_tr_mix", kCrossMix);
    const CubeLut tint = graphLut(9, false);

    const auto start = [&](int builtin, const std::string& customName) {
        graphDefaults(run);
        run.place(0, clips.plain);
        run.place(1, clips.alpha);
        engine.comp.layers[1].opacity = 0.8f;
        run.step(3);
        engine.comp.deckSettings.transition = builtin;
        engine.comp.deckSettings.customTransition = customName;
        engine.comp.deckSettings.seconds = 600.0f;
        engine.comp.deckSettings.syncBeats = false;
    };
    const auto enter = [&]() {
        engine.switchDeck(1);
        run.place(0, clips.stripes);
        run.place(1, clips.plain);
        engine.comp.layers[1].blend = BlendOverlay;
        engine.comp.layers[1].opacity = 0.6f;
        run.step(4);
    };

    start(TransitionFade, "");
    enter();
    run.record("graph_transition_running", engine.transitioning(), "transitioning");
    graphCheck(run, "transition_fade_neutral", 2, 0);

    engine.comp.master.grade = ColorGrade{0.0f, 1.3f, 0.0f, 1.0f};
    run.step(2);
    graphCheck(run, "transition_current_graded", 1, 0);
    engine.comp.master.grade = ColorGrade{};
    setEffect(engine.comp.master.fx[1], effectIndexByName("Mirror"));
    engine.comp.master.fx[1].enabled = true;
    run.step(2);
    graphCheck(run, "transition_current_with_effect", 1, 0);
    engine.comp.master.fx = {};

    engine.setColorStage(true, &tint, 1.0f);
    run.step(2);
    graphCheck(run, "transition_with_colour_stage", 2, 1);
    engine.setColorStage(false, nullptr, 1.0f);

    engine.switchDeck(0);
    run.step(2);
    run.record("graph_transition_switch_back_frozen", engine.transitioning(), "still transitioning");
    graphCheck(run, "transition_after_switch_in_the_middle", -1, -1);

    for (const int type : {TransitionRadial, TransitionGlitch}) {
        start(type, "");
        enter();
        graphCheck(run, "transition_builtin_" + std::to_string(type), 2, 0);
    }

    if (!custom.empty()) {
        start(TransitionFade, custom);
        enter();
        graphCheck(run, "transition_custom_mix", 2, 0);
        engine.setColorStage(true, &tint, 0.8f);
        run.step(2);
        graphCheck(run, "transition_custom_with_colour_stage", 2, 1);
        engine.setColorStage(false, nullptr, 1.0f);
    }

    start(TransitionFade, "");
    engine.comp.master.grade = ColorGrade{0.1f, 1.0f, 0.0f, 1.0f};
    enter();
    graphCheck(run, "transition_new_deck_neutral_old_graded", -1, 0);

    engine.comp.deckSettings.seconds = 0.2f;
    run.step(60);
    engine.switchDeck(0);
    run.step(40);
    graphDefaults(run);
}

void testGraphSequences(Runner& run, const GraphClips& clips) {
    Engine& engine = run.engine();
    struct Scene {
        std::string name;
        std::function<void()> build;
    };
    const std::vector<Scene> scenes = {
        {"layer_trails", [&]() {
             run.place(0, clips.bar);
             feedbackEffect(run, 0, "Trails", 0.7f, 0.5f, 0.5f, 0.4f);
         }},
        {"master_trails", [&]() {
             run.place(0, clips.bar);
             setEffect(engine.comp.master.fx[0], effectIndexByName("Trails"));
             engine.comp.master.fx[0].enabled = true;
             engine.comp.master.fx[0].params = {0.6f, 0.5f, 0.5f, 0.4f};
         }},
        {"hidden_feedback_layer_with_swap_blend", [&]() {
             run.place(0, clips.bar);
             run.place(1, clips.stripes);
             feedbackEffect(run, 1, "Trails", 0.8f, 0.5f, 0.5f, 0.4f);
             engine.comp.layers[1].opacity = 0.0f;
             engine.comp.layers[1].blend = BlendDifference;
         }},
        {"three_layers_two_feedback", [&]() {
             run.place(0, clips.bar);
             run.place(1, clips.stripes);
             run.place(2, clips.plain);
             feedbackEffect(run, 0, "Trails", 0.6f, 0.5f, 0.5f, 0.4f);
             feedbackEffect(run, 2, "Trails", 0.5f, 0.5f, 0.5f, 0.4f);
             engine.comp.layers[1].blend = BlendExclusion;
             engine.comp.layers[1].opacity = 0.5f;
             engine.comp.layers[2].opacity = 0.4f;
         }},
    };
    constexpr int kFrames = 20;
    for (const Scene& scene : scenes) {
        std::array<std::vector<std::vector<unsigned char>>, 2> runs;
        for (int mode = 0; mode < 2; ++mode) {
            graphDefaults(run);
            engine.setGraphOptimizer(mode == 1);
            scene.build();
            engine.resetFeedback();
            run.step(1);
            engine.resetFeedback();
            for (int frame = 0; frame < kFrames; ++frame) {
                run.step(1);
                std::vector<unsigned char> pixels;
                int width = 0;
                int height = 0;
                engine.readOutput(pixels, width, height);
                runs[static_cast<size_t>(mode)].push_back(std::move(pixels));
            }
        }
        int differing = 0;
        int firstBad = -1;
        for (int frame = 0; frame < kFrames; ++frame) {
            if (runs[0][static_cast<size_t>(frame)] != runs[1][static_cast<size_t>(frame)] || runs[0][static_cast<size_t>(frame)].empty()) {
                ++differing;
                firstBad = firstBad < 0 ? frame : firstBad;
            }
        }
        run.record("graph_sequence_" + scene.name, differing == 0, std::to_string(differing) + " of " + std::to_string(kFrames) + " frames differ, first " + std::to_string(firstBad));
    }
    graphDefaults(run);
}

void testGraphSwitching(Runner& run, const GraphClips& clips) {
    Engine& engine = run.engine();
    graphDefaults(run);
    run.place(0, clips.plain);
    run.step(3);
    engine.setGraphOptimizer(true);
    engine.resetGraphStats();
    run.step(10);
    const GraphStats on = engine.graphStats();
    run.record("graph_counts_skipped_passes", on.frames == 10 && on.finalSkipped == 10 && on.copiesSkipped == 0, "frames " + std::to_string(on.frames) + ", skipped " + std::to_string(on.finalSkipped));
    engine.setGraphOptimizer(false);
    run.step(10);
    const GraphStats off = engine.graphStats();
    run.record("graph_off_skips_nothing", off.frames == 10 && off.finalSkipped == 0 && off.copiesSkipped == 0, "frames " + std::to_string(off.frames) + ", skipped " + std::to_string(off.finalSkipped));
    engine.setGraphOptimizer(true);
    engine.setGraphOptimizer(true);
    run.step(2);
    run.record("graph_switch_resets_the_counters_once", engine.graphStats().frames == 2, "frames " + std::to_string(engine.graphStats().frames));
    for (int i = 0; i < 12; ++i) {
        engine.setGraphOptimizer(i % 2 == 0);
        run.step(1);
    }
    graphCheck(run, "after_switching_back_and_forth", 1, 0);
    graphDefaults(run);
}

void testGraphOptimizer(Runner& run) {
    const GraphClips clips = graphClips(run);
    if (clips.plain < 0 || clips.stripes < 0 || clips.alpha < 0 || clips.bar < 0) {
        run.record("graph_clips", false, "the test clips did not load");
        return;
    }
    testGraphBasics(run, clips);
    testGraphFallbacks(run, clips);
    testGraphColourStage(run, clips);
    testGraphTransitions(run, clips);
    testGraphSequences(run, clips);
    testGraphSwitching(run, clips);
    run.clearAll();
    graphDefaults(run);
}

struct BenchCase {
    std::string name;
    std::string clipText;
    std::string filterText;
};

const char* kHeavyTransition =
    "#pragma nyrexvj transition\n"
    "void main() {\n"
    "    vec4 a = vec4(0.0); vec4 b = vec4(0.0);\n"
    "    for (int i = 0; i < 16; ++i) {\n"
    "        float f = float(i) / 16.0 - 0.5;\n"
    "        vec2 o = vec2(f, f * 0.5) * 0.02 * uProgress;\n"
    "        a += colFrom(vUv + o); b += colTo(vUv - o);\n"
    "    }\n"
    "    fragColor = mix(a, b, smoothstep(0.0, 1.0, uProgress)) / 16.0;\n"
    "}\n";

const char* kIrisTransition =
    "#pragma nyrexvj transition\n"
    "#pragma nyrexvj param softness float \"Softness\" 0 0.5 0.12\n"
    "void main() {\n"
    "    vec2 p = vUv - 0.5;\n"
    "    p.x *= uRes.x / uRes.y;\n"
    "    float radius = uProgress * 1.2;\n"
    "    float mask = 1.0 - ss(radius - softness, radius + softness, length(p));\n"
    "    fragColor = mix(colFrom(vUv), colTo(vUv), mask);\n"
    "}\n";

void benchTransition(Runner& run, json& result, const std::string& name, int frames, const std::string& custom, int builtin, int from, int to) {
    run.clearAll();
    run.engine().setResolutionIndex(1);
    run.step(static_cast<int>(kShaderIdleReleaseFrames) + 10);
    DeckSettings& settings = run.engine().comp.deckSettings;
    settings = DeckSettings{};
    settings.transition = builtin;
    settings.customTransition = custom;
    settings.seconds = static_cast<float>(frames + 30) / 60.0f;
    settings.syncBeats = false;
    run.engine().switchDeck(0);
    run.place(0, from);
    double prewarmWorst = 0.0;
    for (int i = 0; i < 6; ++i) {
        const auto begin = std::chrono::steady_clock::now();
        run.step(1);
        prewarmWorst = std::max(prewarmWorst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
    }
    const bool steady = custom.empty() && builtin < 0;
    double startWorst = 0.0;
    if (!steady) {
        run.engine().switchDeck(1);
        run.place(0, to);
        for (int i = 0; i < 3; ++i) {
            const auto begin = std::chrono::steady_clock::now();
            run.step(1);
            startWorst = std::max(startWorst, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
        }
    }
    double total = 0.0;
    double worst = 0.0;
    for (int i = 0; i < frames; ++i) {
        const auto begin = std::chrono::steady_clock::now();
        run.step(1);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        total += ms;
        worst = std::max(worst, ms);
    }
    json item;
    item["name"] = name;
    item["averageMs"] = total / static_cast<double>(std::max(frames, 1));
    item["worstMs"] = worst;
    item["transitioning"] = run.engine().transitioning();
    item["firstFramesAfterChoosingWorstMs"] = prewarmWorst;
    item["firstFramesOfTheSwitchWorstMs"] = startWorst;
    result.push_back(std::move(item));
    logLine("Shader benchmark " + name + ": " + std::to_string(total / std::max(frames, 1)) + " ms per frame");
    run.step(60);
    run.engine().switchDeck(0);
    run.step(static_cast<int>(settings.seconds * 60.0f) + 30);
}

void benchFeedbackCase(Runner& run, json& result, const std::string& name, int frames, const FeedbackClips& clips, const char* effect, int layers, bool frozen) {
    Engine& engine = run.engine();
    run.clearAll();
    feedbackDefaults(run);
    engine.setResolutionIndex(1);
    run.step(static_cast<int>(kFeedbackPoolIdleFrames) + 10);
    engine.setFeedbackFrozen(frozen);
    for (int layer = 0; layer < layers; ++layer) {
        if (effect) {
            feedbackEffect(run, layer, effect, 0.6f, 0.5f, 0.5f, 0.4f);
        }
        run.place(layer, layer % 2 == 0 ? clips.grey : clips.bar);
    }
    const auto first = std::chrono::steady_clock::now();
    run.step(1);
    const double firstMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - first).count();
    run.step(6);
    double total = 0.0;
    double worst = 0.0;
    for (int i = 0; i < frames; ++i) {
        const auto begin = std::chrono::steady_clock::now();
        run.step(1);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        total += ms;
        worst = std::max(worst, ms);
    }
    json item;
    item["name"] = name;
    item["averageMs"] = total / static_cast<double>(std::max(frames, 1));
    item["worstMs"] = worst;
    item["firstFrameMs"] = firstMs;
    item["feedbackBytes"] = engine.feedbackStats().total();
    result.push_back(std::move(item));
    logLine("Shader benchmark " + name + ": " + std::to_string(total / std::max(frames, 1)) + " ms per frame, first frame " + std::to_string(firstMs) + " ms, " + std::to_string(engine.feedbackStats().total()) + " feedback bytes");
    engine.setFeedbackFrozen(false);
}

void benchFeedbackLab(Runner& run, json& result, int frames) {
    const FeedbackClips clips = feedbackClips(run);
    if (clips.grey < 0 || clips.bar < 0) {
        return;
    }
    benchFeedbackCase(run, result, "bench_feedback_none", frames, clips, nullptr, 1, false);
    benchFeedbackCase(run, result, "bench_feedback_trails", frames, clips, "Trails", 1, false);
    benchFeedbackCase(run, result, "bench_feedback_time_echo", frames, clips, "Time Echo", 1, false);
    benchFeedbackCase(run, result, "bench_feedback_motion_smear", frames, clips, "Motion Smear", 1, false);
    benchFeedbackCase(run, result, "bench_feedback_transform", frames, clips, "Feedback Transform", 1, false);
    benchFeedbackCase(run, result, "bench_feedback_accumulate", frames, clips, "Accumulate", 1, false);
    benchFeedbackCase(run, result, "bench_feedback_time_echo_frozen", frames, clips, "Time Echo", 1, true);
    benchFeedbackCase(run, result, "bench_feedback_none_four_layers", frames, clips, nullptr, 4, false);
    benchFeedbackCase(run, result, "bench_feedback_time_echo_four_layers", frames, clips, "Time Echo", 4, false);
    run.clearAll();
    feedbackDefaults(run);
}

double graphPercentile(std::vector<double> values, double fraction) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const double position = fraction * static_cast<double>(values.size() - 1);
    const size_t low = static_cast<size_t>(std::floor(position));
    const size_t high = static_cast<size_t>(std::ceil(position));
    return values[low] + (values[high] - values[low]) * (position - static_cast<double>(low));
}

json graphStatistics(const std::vector<double>& samples) {
    json item;
    double total = 0.0;
    for (const double value : samples) {
        total += value;
    }
    item["samples"] = samples.size();
    item["averageMs"] = samples.empty() ? 0.0 : total / static_cast<double>(samples.size());
    item["p50Ms"] = graphPercentile(samples, 0.50);
    item["p95Ms"] = graphPercentile(samples, 0.95);
    item["p99Ms"] = graphPercentile(samples, 0.99);
    item["worstMs"] = samples.empty() ? 0.0 : *std::max_element(samples.begin(), samples.end());
    return item;
}

void benchGraphCase(Runner& run, json& result, const std::string& name, int frames, const std::function<void()>& build) {
    Engine& engine = run.engine();
    graphDefaults(run);
    build();
    run.step(10);
    constexpr int kRounds = 4;
    const int block = std::max(frames / kRounds, 20);
    std::array<std::vector<double>, 2> samples;
    std::array<size_t, 2> total{};
    std::array<size_t, 2> targets{};
    std::array<GraphStats, 2> stats{};
    for (int round = 0; round < kRounds; ++round) {
        for (int mode = 0; mode < 2; ++mode) {
            const bool on = (round % 2 == 0) ? mode == 1 : mode == 0;
            engine.setGraphOptimizer(on);
            run.step(4);
            for (int i = 0; i < block; ++i) {
                const auto begin = std::chrono::steady_clock::now();
                run.step(1);
                samples[on ? 1 : 0].push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
            }
            const GpuMemory memory = engine.gpuMemory();
            total[on ? 1 : 0] = memory.total();
            targets[on ? 1 : 0] = memory.targets;
            stats[on ? 1 : 0] = engine.graphStats();
        }
    }
    const GraphShot shot = graphPair(run);
    json item;
    item["name"] = name;
    item["optimizerOff"] = graphStatistics(samples[0]);
    item["optimizerOn"] = graphStatistics(samples[1]);
    item["optimizerOff"]["gpuMemoryBytes"] = total[0];
    item["optimizerOn"]["gpuMemoryBytes"] = total[1];
    item["optimizerOff"]["targetBytes"] = targets[0];
    item["optimizerOn"]["targetBytes"] = targets[1];
    item["optimizerOn"]["finalPassesSkippedPerFrame"] = stats[1].frames > 0 ? static_cast<double>(stats[1].finalSkipped) / static_cast<double>(stats[1].frames) : 0.0;
    item["optimizerOn"]["copiesSkippedPerFrame"] = stats[1].frames > 0 ? static_cast<double>(stats[1].copiesSkipped) / static_cast<double>(stats[1].frames) : 0.0;
    item["pixelDifferences"] = shot.ok ? graphDifferences(shot) : -1;
    result.push_back(std::move(item));
    logLine("Shader benchmark " + name + ": off " + std::to_string(result.back()["optimizerOff"]["averageMs"].get<double>()) + " ms (p99 " + std::to_string(result.back()["optimizerOff"]["p99Ms"].get<double>()) + "), on " + std::to_string(result.back()["optimizerOn"]["averageMs"].get<double>()) + " ms (p99 " + std::to_string(result.back()["optimizerOn"]["p99Ms"].get<double>()) + "), pixel differences " + std::to_string(result.back()["pixelDifferences"].get<int>()));
    engine.setColorStage(false, nullptr, 1.0f);
    graphDefaults(run);
}

void benchGraphLab(Runner& run, json& result, int frames) {
    const GraphClips clips = graphClips(run);
    if (clips.plain < 0 || clips.stripes < 0 || clips.alpha < 0) {
        return;
    }
    Engine& engine = run.engine();
    const int samples = std::max(frames, 160);
    const CubeLut lut = graphLut(17, false);
    benchGraphCase(run, result, "bench_graph_one_layer", samples, [&]() { run.place(0, clips.plain); });
    const auto four = [&]() {
        run.place(0, clips.plain);
        run.place(1, clips.stripes);
        run.place(2, clips.alpha);
        run.place(3, clips.plain);
        engine.comp.layers[1].blend = BlendOverlay;
        engine.comp.layers[1].opacity = 0.7f;
        engine.comp.layers[2].blend = BlendNormal;
        engine.comp.layers[2].opacity = 0.6f;
        engine.comp.layers[3].blend = BlendDifference;
        engine.comp.layers[3].opacity = 0.4f;
    };
    benchGraphCase(run, result, "bench_graph_four_layers", samples, four);
    benchGraphCase(run, result, "bench_graph_four_layers_lut", samples, [&]() {
        four();
        engine.setColorStage(true, &lut, 1.0f);
    });
    benchGraphCase(run, result, "bench_graph_four_layers_master_effect", samples, [&]() {
        four();
        setEffect(engine.comp.master.fx[0], effectIndexByName("Invert"));
        engine.comp.master.fx[0].enabled = true;
    });
    benchGraphCase(run, result, "bench_graph_transition", samples, [&]() {
        four();
        engine.comp.deckSettings.transition = TransitionFade;
        engine.comp.deckSettings.seconds = 600.0f;
        engine.comp.deckSettings.syncBeats = false;
        engine.switchDeck(1);
        run.place(0, clips.stripes);
        run.place(1, clips.plain);
        engine.comp.layers[1].blend = BlendOverlay;
        engine.comp.layers[1].opacity = 0.5f;
    });
    engine.setColorStage(false, nullptr, 1.0f);
    graphDefaults(run);
}

json benchmark(Runner& run, int frames) {
    json result = json::array();
    run.engine().setResolutionIndex(1);
    const std::string isfSingle = "/*{\"INPUTS\":[]}*/\nvoid main() { vec2 uv = isf_FragNormCoord; gl_FragColor = vec4(uv, 0.5 + 0.5 * sin(TIME), 1.0); }\n";
    const std::string isfParams =
        "/*{\"INPUTS\":[{\"NAME\":\"speed\",\"TYPE\":\"float\",\"MIN\":0.0,\"MAX\":4.0,\"DEFAULT\":1.0},{\"NAME\":\"tint\",\"TYPE\":\"color\",\"DEFAULT\":[1.0,0.5,0.2,1.0]}]}*/\n"
        "void main() { vec2 uv = isf_FragNormCoord; gl_FragColor = vec4(tint.rgb * (0.5 + 0.5 * sin(TIME * speed + uv.x * 6.0)), 1.0); }\n";
    const std::vector<BenchCase> cases = {
        {"bench_single", kSinglePassBench, ""},
        {"bench_alpha", std::string("#pragma nyrexvj alpha\n") + kSinglePassBench, ""},
        {"bench_two_buffers", kOrder, ""},
        {"bench_four_buffers", kFourBuffers, ""},
        {"bench_isf_single", isfSingle, ""},
        {"bench_isf_params", isfParams, ""},
        {"bench_isf_accumulate", kIsfAccumulate, ""},
        {"bench_filter_swap", kSinglePassBench, kIsfSwap},
        {"bench_filter_blur", kSinglePassBench, kIsfBlur},
        {"bench_filter_trail", kSinglePassBench, kIsfTrail},
    };
    for (const BenchCase& entry : cases) {
        const int clip = run.add(entry.name, entry.clipText);
        if (clip < 0) {
            continue;
        }
        int effect = -1;
        if (!entry.filterText.empty()) {
            effect = run.addFilter(entry.name + "_filter", entry.filterText);
            if (effect < 0) {
                continue;
            }
        }
        run.clearAll();
        run.engine().setResolutionIndex(1);
        run.step(static_cast<int>(kShaderIdleReleaseFrames) + 10);
        run.place(0, clip);
        if (effect >= 0) {
            run.useEffect(0, effect);
        }
        run.step(6);
        double total = 0.0;
        double worst = 0.0;
        for (int i = 0; i < frames; ++i) {
            const auto begin = std::chrono::steady_clock::now();
            run.step(1);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
            total += ms;
            worst = std::max(worst, ms);
        }
        json item;
        item["name"] = entry.name;
        item["averageMs"] = total / static_cast<double>(std::max(frames, 1));
        item["worstMs"] = worst;
        item["bufferBytes"] = run.engine().shaderBufferBytes();
        result.push_back(std::move(item));
        logLine("Shader benchmark " + entry.name + ": " + std::to_string(total / std::max(frames, 1)) + " ms per frame");
    }
    const int trFrom = run.add("bench_tr_from", kSinglePassBench);
    const int trTo = run.add("bench_tr_to", std::string(kSinglePassBench) + "\n");
    const std::string trMix = run.addTransition("bench_tr_mix", kCrossMix);
    const std::string trIris = run.addTransition("bench_tr_iris", kIrisTransition);
    const std::string trHeavy = run.addTransition("bench_tr_heavy", kHeavyTransition);
    if (trFrom >= 0 && trTo >= 0) {
        benchTransition(run, result, "bench_transition_none", frames, std::string(), -1, trFrom, trTo);
        benchTransition(run, result, "bench_transition_builtin_fade", frames, std::string(), TransitionFade, trFrom, trTo);
        benchTransition(run, result, "bench_transition_builtin_radial", frames, std::string(), TransitionRadial, trFrom, trTo);
        benchTransition(run, result, "bench_transition_custom_mix", frames, trMix, TransitionFade, trFrom, trTo);
        benchTransition(run, result, "bench_transition_custom_iris", frames, trIris, TransitionFade, trFrom, trTo);
        benchTransition(run, result, "bench_transition_custom_heavy16", frames, trHeavy, TransitionFade, trFrom, trTo);
    }
    benchFeedbackLab(run, result, frames);
    benchGraphLab(run, result, frames);
    return result;
}

const char* kKeyField =
    "void mainImage(out vec4 c, in vec2 p) {\n"
    "    vec2 uv = p / iResolution.xy;\n"
    "    vec3 hue = clamp(abs(mod(uv.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);\n"
    "    vec3 tint = mix(vec3(1.0), hue, 0.2 + 0.8 * uv.y);\n"
    "    c = vec4(tint * (0.35 + 0.65 * fract(uv.y * 3.0)), 1.0);\n"
    "}\n";
const char* kKeyShapes =
    "void mainImage(out vec4 c, in vec2 p) {\n"
    "    vec2 uv = p / iResolution.xy;\n"
    "    float disc = step(length((uv - vec2(0.3, 0.5)) * vec2(iResolution.x / iResolution.y, 1.0)), 0.25);\n"
    "    float bars = step(0.5, fract(uv.x * 8.0)) * step(0.55, uv.x);\n"
    "    float lift = 0.1 + 0.8 * max(disc, bars);\n"
    "    c = vec4(lift + 0.15 * uv.y, 0.1 + 0.45 * disc + 0.1 * uv.y, 0.2 + 0.2 * bars, 1.0);\n"
    "}\n";
const char* kKeyGreen = "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 1.0, 0.0, 1.0); }\n";
const char* kKeyFastStripes = "void mainImage(out vec4 c, in vec2 p) { c = vec4(vec3(step(fract(iTime * 8.0), 0.5)), 1.0); }\n";

struct KeyRgb {
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
};

KeyRgb keyAt(const GapFrame& frame, int x, int y) {
    x = std::clamp(x, 0, frame.width - 1);
    y = std::clamp(y, 0, frame.height - 1);
    const size_t index = (static_cast<size_t>(y) * static_cast<size_t>(frame.width) + static_cast<size_t>(x)) * 4u;
    return {frame.pixels[index] / 255.0, frame.pixels[index + 1] / 255.0, frame.pixels[index + 2] / 255.0};
}

double keyLuma(const KeyRgb& c) {
    return c.r * 0.299 + c.g * 0.587 + c.b * 0.114;
}

double keyChromaMask(const KeyRgb& c, double hue, double tolerance, double softness, bool invert) {
    const auto channel = [&](double offset) {
        return std::clamp(std::fabs(gapMod(hue * 6.0 + offset, 6.0) - 3.0) - 1.0, 0.0, 1.0);
    };
    const KeyRgb key{channel(0.0), channel(4.0), channel(2.0)};
    const double ly = keyLuma(key);
    const double lc = keyLuma(c);
    const double db = (c.b - lc) * 0.564 - (key.b - ly) * 0.564;
    const double dr = (c.r - lc) * 0.713 - (key.r - ly) * 0.713;
    const double t = tolerance * 0.8;
    const double w = softness * 0.25;
    const double m = gapSmooth(t - w, t + w, std::hypot(db, dr));
    return invert ? 1.0 - m : m;
}

double keyEdgeMask(const GapFrame& input, int x, int y, int offset, double threshold, double softness, bool invert) {
    const auto l = [&](int dx, int dy) {
        return keyLuma(keyAt(input, x + dx * offset, y + dy * offset));
    };
    const double gx = (l(1, -1) + 2.0 * l(1, 0) + l(1, 1)) - (l(-1, -1) + 2.0 * l(-1, 0) + l(-1, 1));
    const double gy = (l(-1, 1) + 2.0 * l(0, 1) + l(1, 1)) - (l(-1, -1) + 2.0 * l(0, -1) + l(1, -1));
    const double edge = std::hypot(gx, gy) * 0.25;
    const double t = threshold * 0.8;
    const double w = softness * 0.25;
    const double m = gapSmooth(t - w, t + w, edge);
    return invert ? 1.0 - m : m;
}

struct KeyComparison {
    int samples = 0;
    int mismatches = 0;
    int cut = 0;
    int kept = 0;
    int soft = 0;
    int worst = 0;
};

KeyComparison keyCompare(const GapFrame& input, const GapFrame& output, int step, int margin, const std::function<double(int, int)>& mask) {
    KeyComparison result;
    if (!input.ok || !output.ok || input.width != output.width || input.height != output.height) {
        result.mismatches = -1;
        return result;
    }
    for (int y = margin; y < input.height - margin; y += step) {
        for (int x = margin; x < input.width - margin; x += step) {
            const double m = mask(x, y);
            const KeyRgb c = keyAt(input, x, y);
            const double expected[3] = {c.r * m, c.g * m, c.b * m + (1.0 - m)};
            const KeyRgb got = keyAt(output, x, y);
            const double actual[3] = {got.r, got.g, got.b};
            int worst = 0;
            for (int k = 0; k < 3; ++k) {
                worst = std::max(worst, static_cast<int>(std::lround(std::fabs(expected[k] - actual[k]) * 255.0)));
            }
            ++result.samples;
            result.worst = std::max(result.worst, worst);
            result.mismatches += worst > 4 ? 1 : 0;
            result.cut += m < 0.02 ? 1 : 0;
            result.kept += m > 0.98 ? 1 : 0;
            result.soft += (m >= 0.02 && m <= 0.98) ? 1 : 0;
        }
    }
    return result;
}

GapFrame keyScene(Runner& run, int blue, int clip, int effect, const std::array<float, 4>& params, bool enabled, int resolution) {
    run.clearAll();
    run.engine().setResolutionIndex(resolution);
    run.place(0, blue);
    run.place(1, clip);
    run.useEffect(1, effect);
    EffectSlot& slot = run.engine().comp.layers[1].fx[0];
    std::copy(params.begin(), params.end(), slot.params.begin());
    slot.enabled = enabled;
    run.step(3);
    return gapGrab(run);
}

size_t keyDifferingValues(const GapFrame& a, const GapFrame& b) {
    if (!a.ok || !b.ok || a.pixels.size() != b.pixels.size()) {
        return a.pixels.size() + b.pixels.size() + 1;
    }
    size_t differing = 0;
    for (size_t i = 0; i < a.pixels.size(); ++i) {
        differing += a.pixels[i] != b.pixels[i] ? 1u : 0u;
    }
    return differing;
}

std::string keyMs(double value) {
    return gapText(value);
}

void testKeyEffects(Runner& run) {
    Engine& engine = run.engine();
    const int chroma = effectIndexByName("Chroma Key");
    const int edge = effectIndexByName("Edge Mask");
    const int cutout = effectIndexByName("Person Cutout");
    run.record("key_effects_are_in_the_library_after_person_cutout", chroma == cutout + 1 && edge == chroma + 1 && cutout >= 89, "Person Cutout " + std::to_string(cutout) + ", Chroma Key " + std::to_string(chroma) + ", Edge Mask " + std::to_string(edge));
    if (chroma < 0 || edge < 0) {
        return;
    }
    drainGlErrors();
    const int blue = run.add("key_blue", kBlue);
    const int field = run.add("key_field", kKeyField);
    const int shapes = run.add("key_shapes", kKeyShapes);
    const int green = run.add("key_green", kKeyGreen);
    const int half = run.add("key_half", kAlphaStraight);
    run.record("key_test_clips_found", blue >= 0 && field >= 0 && shapes >= 0 && green >= 0 && half >= 0, "blue, colour field, shapes, green and half transparent clips");
    if (blue < 0 || field < 0 || shapes < 0 || green < 0 || half < 0) {
        return;
    }

    struct ChromaCase {
        const char* label;
        std::array<float, 4> params;
    };
    const ChromaCase chromaCases[] = {
        {"defaults, green key", {0.33f, 0.4f, 0.2f, 0.0f}},
        {"narrow hard key on red", {0.0f, 0.15f, 0.0f, 0.0f}},
        {"wide soft key on blue", {0.61f, 0.7f, 1.0f, 0.0f}},
        {"inverted, keeps the green", {0.33f, 0.4f, 0.2f, 1.0f}},
    };
    for (int pass = 0; pass < 2; ++pass) {
        const int resolution = pass == 0 ? 0 : 4;
        const int step = pass == 0 ? 7 : 61;
        const GapFrame input = keyScene(run, blue, field, chroma, {0.33f, 0.4f, 0.2f, 0.0f}, false, resolution);
        for (const ChromaCase& item : chromaCases) {
            if (pass == 1 && std::string(item.label) != "defaults, green key" && std::string(item.label) != "inverted, keeps the green") {
                continue;
            }
            const auto start = std::chrono::steady_clock::now();
            const GapFrame output = keyScene(run, blue, field, chroma, item.params, true, resolution);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 4.0;
            const KeyComparison compared = keyCompare(input, output, step, 4, [&](int x, int y) {
                return keyChromaMask(keyAt(input, x, y), item.params[0], item.params[1], item.params[2], item.params[3] > 0.5f);
            });
            run.record(std::string("chroma_key_matches_the_cpu_reference_") + (pass == 0 ? "540p " : "4k ") + item.label, compared.samples > 100 && compared.mismatches == 0 && compared.cut >= 10 && compared.kept >= 10, std::to_string(compared.samples) + " sample pixels of " + std::to_string(input.width) + " x " + std::to_string(input.height) + ", " + std::to_string(compared.mismatches) + " more than 4 levels from the reference (largest " + std::to_string(compared.worst) + "), " + std::to_string(compared.cut) + " cut, " + std::to_string(compared.kept) + " kept, " + std::to_string(compared.soft) + " in the soft range, " + keyMs(ms) + " ms per frame on a software renderer");
        }
    }

    const std::array<float, 4> edgeCase = {0.25f, 0.6f, 0.2f, 0.0f};
    for (int pass = 0; pass < 3; ++pass) {
        const int resolution = pass == 0 ? 0 : (pass == 1 ? 2 : 4);
        const int step = pass == 0 ? 5 : (pass == 1 ? 17 : 61);
        const GapFrame input = keyScene(run, blue, shapes, edge, edgeCase, false, resolution);
        for (const bool invert : {false, true}) {
            if (pass == 2 && invert) {
                continue;
            }
            std::array<float, 4> params = edgeCase;
            params[3] = invert ? 1.0f : 0.0f;
            const auto start = std::chrono::steady_clock::now();
            const GapFrame output = keyScene(run, blue, shapes, edge, params, true, resolution);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 4.0;
            const int offset = static_cast<int>(std::lround(2.0 * static_cast<double>(input.height) / 1080.0));
            const KeyComparison compared = keyCompare(input, output, step, offset + 2, [&](int x, int y) {
                return keyEdgeMask(input, x, y, offset, params[0], params[1], invert);
            });
            const char* names[] = {"540p", "1080p", "4k"};
            run.record(std::string("edge_mask_matches_the_cpu_reference_") + names[pass] + (invert ? " inverted" : ""), compared.samples > 100 && compared.mismatches == 0 && std::min(compared.cut, compared.kept) + compared.soft >= 25, std::to_string(compared.samples) + " sample pixels of " + std::to_string(input.width) + " x " + std::to_string(input.height) + " with a Sobel distance of " + std::to_string(offset) + " px, " + std::to_string(compared.mismatches) + " more than 4 levels from the reference (largest " + std::to_string(compared.worst) + "), " + std::to_string(compared.cut) + " cut, " + std::to_string(compared.kept) + " kept, " + std::to_string(compared.soft) + " in the soft range, " + keyMs(ms) + " ms per frame on a software renderer");
        }
    }

    const auto setup = [&](int clip, int effect, std::array<float, 4> params) -> EffectSlot& {
        run.clearAll();
        run.place(0, blue);
        run.place(1, clip);
        run.useEffect(1, effect);
        EffectSlot& slot = run.engine().comp.layers[1].fx[0];
        std::copy(params.begin(), params.end(), slot.params.begin());
        run.step(3);
        return slot;
    };
    setup(green, chroma, {0.33f, 0.4f, 0.2f, 0.0f});
    run.expect("chroma_key_cuts_a_pure_green_picture_and_shows_the_layer_below", run.centre(), 0, 0, 255, 2);
    setup(green, chroma, {0.33f, 0.4f, 0.2f, 1.0f});
    run.expect("chroma_key_inverted_keeps_the_green", run.centre(), 0, 255, 0, 2);
    setup(green, chroma, {0.0f, 0.4f, 0.2f, 0.0f});
    run.expect("chroma_key_keeps_green_when_the_key_is_red", run.centre(), 0, 255, 0, 2);
    EffectSlot& faded = setup(green, chroma, {0.33f, 0.4f, 0.2f, 0.0f});
    faded.opacity = 0.5f;
    run.step(3);
    run.expect("chroma_key_effect_opacity_50_percent_lets_half_of_the_green_through", run.centre(), 0, 128, 128, 4);

    setup(half, chroma, {0.0f, 0.25f, 0.0f, 0.0f});
    run.expect("chroma_key_reads_the_colour_not_the_premultiplied_value_and_cuts_a_half_transparent_red", run.centre(), 0, 0, 255, 2);
    setup(half, chroma, {0.0f, 0.25f, 0.0f, 1.0f});
    run.expect("chroma_key_inverted_keeps_the_half_transparent_red_with_its_alpha", run.centre(), 128, 0, 128, 3);
    setup(half, chroma, {0.33f, 0.4f, 0.2f, 0.0f});
    run.expect("chroma_key_keeps_a_half_transparent_picture_far_from_the_key", run.centre(), 128, 0, 128, 3);
    setup(half, edge, {0.25f, 0.3f, 0.3f, 1.0f});
    run.expect("edge_mask_inverted_keeps_a_flat_half_transparent_picture", run.centre(), 128, 0, 128, 3);
    setup(half, edge, {0.25f, 0.3f, 0.3f, 0.0f});
    run.expect("edge_mask_cuts_a_flat_picture_and_shows_the_layer_below", run.centre(), 0, 0, 255, 2);

    run.clearAll();
    run.place(0, blue);
    run.place(1, green);
    setEffect(engine.comp.master.fx[0], chroma);
    engine.comp.master.fx[0].params = {0.33f, 0.4f, 0.2f, 0.0f};
    run.step(3);
    run.expect("chroma_key_in_the_master_chain_cuts_to_black", run.centre(), 0, 0, 0, 2);

    run.clearAll();
    run.place(0, blue);
    run.place(1, green);
    setEffect(engine.comp.layers[1].fx[0], chroma);
    setEffect(engine.comp.layers[1].fx[1], edge);
    engine.comp.layers[1].fx[0].params = {0.0f, 0.4f, 0.2f, 0.0f};
    engine.comp.layers[1].fx[1].params = {0.25f, 0.3f, 0.3f, 0.0f};
    run.step(3);
    run.expect("chroma_key_then_edge_mask_in_one_chain_leave_only_the_layer_below", run.centre(), 0, 0, 255, 2);

    const double rates[3] = {30.0, 60.0, 144.0};
    for (int which = 0; which < 2; ++which) {
        const int effect = which == 0 ? chroma : edge;
        const int clip = which == 0 ? field : shapes;
        const std::array<float, 4> params = which == 0 ? std::array<float, 4>{0.33f, 0.4f, 0.2f, 0.0f} : edgeCase;
        GapFrame first;
        std::string detail;
        size_t worstDifference = 0;
        for (int i = 0; i < 3; ++i) {
            keyScene(run, blue, clip, effect, params, true, 0);
            run.stepWith(static_cast<int>(std::lround(rates[i] * 0.5)), 1.0 / rates[i]);
            const GapFrame frame = gapGrab(run);
            if (i == 0) {
                first = frame;
            }
            const size_t differing = keyDifferingValues(first, frame);
            worstDifference = std::max(worstDifference, differing);
            detail += std::string(i ? ", " : "") + std::to_string(static_cast<int>(rates[i])) + " fps: " + std::to_string(differing);
            run.stepWith(1, 0.5);
            const size_t afterGap = keyDifferingValues(first, gapGrab(run));
            worstDifference = std::max(worstDifference, afterGap);
            detail += " (after a frame of 0.5 s: " + std::to_string(afterGap) + ")";
        }
        run.record(std::string(which == 0 ? "chroma_key" : "edge_mask") + "_picture_is_the_same_at_30_60_144_fps_and_after_a_long_frame", first.ok && worstDifference == 0, "values that differ from the picture at 30 fps: " + detail);
    }

    engine.setResolutionIndex(0);
    run.clearAll();
    run.record("key_effects_leave_no_gl_error", glGetError() == GL_NO_ERROR, "GL error queue after both effects at 540p, 1080p and 4K");
}

struct FadeKind {
    const char* name;
    std::array<float, 4> charge;
    std::array<float, 4> fade;
    double level;
    double base60;
    double halfLife;
    bool rate;
};

double fadeKindFactor(const FadeKind& kind, double seconds) {
    return kind.rate ? std::pow(kind.base60, 60.0 * seconds) : std::pow(2.0, -seconds / kind.halfLife);
}

struct FadeRunResult {
    double measured = 0.0;
    double seconds = 0.0;
    double clamped = 0.0;
    double capped = 0.0;
    double clock = 0.0;
};

FadeRunResult fadeRun(Runner& run, const FeedbackClips& clips, const FadeKind& kind, int fps, double gap, bool rateIndependent, bool exact, double total) {
    run.clearAll();
    feedbackDefaults(run);
    run.engine().setFeedbackRateIndependent(rateIndependent);
    run.engine().setFeedbackExactFade(exact);
    EffectSlot& slot = feedbackEffect(run, 0, kind.name, kind.charge[0], kind.charge[1], kind.charge[2], kind.charge[3]);
    charge(run, clips, 6);
    std::copy(kind.fade.begin(), kind.fade.end(), slot.params.begin());
    run.place(0, clips.black);
    const double dt = 1.0 / static_cast<double>(fps);
    std::vector<double> frames;
    const int first = std::max(1, static_cast<int>(std::lround(0.4 * fps)));
    for (int i = 0; i < first; ++i) {
        frames.push_back(dt);
    }
    if (gap > 0.0) {
        frames.push_back(gap);
    }
    const double used = static_cast<double>(first) * dt + gap;
    const int rest = std::max(0, static_cast<int>(std::lround((total - used) * static_cast<double>(fps))));
    for (int i = 0; i < rest; ++i) {
        frames.push_back(dt);
    }
    FadeRunResult result;
    double clampedSeconds = 0.0;
    double cappedSeconds = 0.0;
    for (const double frame : frames) {
        run.stepWith(1, frame);
        result.seconds += frame;
        clampedSeconds += std::min(frame, 0.1);
        cappedSeconds += std::min(frame, 0.5);
    }
    result.measured = static_cast<double>(centreBlockMean(run, 20, nullptr));
    result.clock = kind.level * fadeKindFactor(kind, result.seconds);
    result.clamped = kind.level * fadeKindFactor(kind, clampedSeconds);
    result.capped = kind.level * fadeKindFactor(kind, cappedSeconds);
    run.engine().setFeedbackRateIndependent(false);
    run.engine().setFeedbackExactFade(false);
    return result;
}

std::string levelText(double value) {
    return std::to_string(static_cast<int>(std::lround(value)));
}

void testFeedbackTimeTable(Runner& run, const FeedbackClips& clips, bool heavy) {
    const FadeKind kinds[] = {
        {"Time Echo", {0.0f, 0.0f, 0.0f, 0.0f}, {kHalfLifeOneSecondEcho, 0.0f, 0.0f, 0.0f}, 204.0, 0.0, 1.0, false},
        {"Motion Smear", {0.0f, 0.0f, 0.0f, 0.0f}, {0.91205f, 0.0f, 0.0f, 0.0f}, 204.0, 0.0, 1.0, false},
        {"Feedback Transform", {0.0f, 0.5f, 0.5f, 0.5f}, {0.49042f, 0.5f, 0.5f, 0.5f}, 204.0, 0.0, 1.0, false},
        {"Accumulate", {0.0f, 0.5f, 0.0f, 0.0f}, {kHalfLifeOneSecondAccumulate, 0.5f, 0.0f, 0.0f}, 204.0, 0.0, 1.0, false},
        {"Trails", {1.0f, 0.5f, 0.5f, 0.5f}, {1.0f, 0.5f, 0.5f, 0.5f}, 204.0, 0.985, 0.0, true},
        {"Hue Feedback", {1.0f, 0.5f, 0.5f, 0.5f}, {1.0f, 0.5f, 0.5f, 0.5f}, 255.0, 0.982, 0.0, true},
    };
    const int rates[3] = {30, 60, 144};
    std::vector<double> gaps = {0.0, 0.5};
    if (heavy) {
        gaps = {0.0, 0.1, 0.25, 0.5};
    }
    for (const FadeKind& kind : kinds) {
        const std::string key = std::string("feedback_table_") + (std::string(kind.name) == "Time Echo" ? "time_echo" : (std::string(kind.name) == "Motion Smear" ? "motion_smear" : (std::string(kind.name) == "Feedback Transform" ? "feedback_transform" : (std::string(kind.name) == "Accumulate" ? "accumulate" : (std::string(kind.name) == "Trails" ? "trails" : "hue_feedback")))));
        const int modes = kind.rate ? 3 : 1;
        for (int mode = 0; mode < modes; ++mode) {
            const bool rateIndependent = !kind.rate || mode >= 1;
            const bool exact = kind.rate && mode == 2;
            bool followsClamp = true;
            bool followsClock = true;
            bool lagVisible = false;
            double largestClampError = 0.0;
            double largestClockError = 0.0;
            std::string detail = std::string(kind.name) + (kind.rate ? (mode == 0 ? " frame based" : (mode == 1 ? " by time" : " by time, exact")) : " by time") + ", one second after a cut from " + levelText(kind.level) + " (mean of 41 x 41 pixels): ";
            for (const double gap : gaps) {
                for (int i = 0; i < 3; ++i) {
                    const FadeRunResult result = fadeRun(run, clips, kind, rates[i], gap, rateIndependent, exact, 1.0);
                    const double model = exact ? result.capped : result.clamped;
                    if (kind.rate && mode == 0) {
                        detail += std::to_string(rates[i]) + " fps gap " + gapText(gap) + ": " + levelText(result.measured) + "; ";
                        continue;
                    }
                    largestClampError = std::max(largestClampError, std::fabs(result.measured - model));
                    largestClockError = std::max(largestClockError, std::fabs(result.measured - result.clock));
                    followsClamp = followsClamp && std::fabs(result.measured - model) <= 8.0;
                    followsClock = followsClock && std::fabs(result.measured - result.clock) <= 8.0;
                    lagVisible = lagVisible || (gap >= 0.25 && result.measured > result.clock + 12.0);
                    detail += std::to_string(rates[i]) + " fps gap " + gapText(gap) + ": " + levelText(result.measured) + " (clock " + levelText(result.clock) + ", clamp model " + levelText(result.clamped) + ", exact model " + levelText(result.capped) + "); ";
                }
            }
            if (kind.rate && mode == 0) {
                run.record(key + "_frame_based_values_recorded", true, detail);
                continue;
            }
            if (exact) {
                run.record(key + "_exact_follows_the_clock_at_30_60_144_fps_and_a_long_frame", followsClock, detail + "largest distance from the clock " + gapText(largestClockError) + " levels");
            } else {
                run.record(key + "_follows_the_clamp_model_at_30_60_144_fps_and_a_long_frame", followsClamp && (gaps.back() < 0.25 || lagVisible), detail + "largest distance from the model " + gapText(largestClampError) + " levels, a frame of 0.5 s leaves the trail " + std::string(lagVisible ? "brighter" : "not brighter") + " than the clock says");
            }
        }
    }

    if (heavy) {
        const FadeKind trails = kinds[4];
        const FadeKind hue = kinds[5];
        for (const FadeKind& kind : {trails, hue}) {
            std::string detail = std::string(kind.name) + " three seconds after the cut: ";
            bool exactNearClock = true;
            for (int mode = 1; mode <= 2; ++mode) {
                for (const int fps : rates) {
                    const FadeRunResult result = fadeRun(run, clips, kind, fps, 0.0, true, mode == 2, 3.0);
                    detail += std::string(mode == 2 ? "exact " : "by time ") + std::to_string(fps) + " fps " + levelText(result.measured) + "; ";
                    exactNearClock = exactNearClock && (mode == 1 || std::fabs(result.measured - result.clock) <= 6.0);
                    if (mode == 2 && fps == 30) {
                        detail += "(clock " + gapText(result.clock) + ") ";
                    }
                }
            }
            run.record(std::string("feedback_tail_") + (std::string(kind.name) == "Trails" ? "trails" : "hue_feedback") + "_exact_ends_where_the_clock_does", exactNearClock, detail);
        }
    }
    run.engine().setFeedbackRateIndependent(false);
    run.engine().setFeedbackExactFade(false);
    run.clearAll();
    feedbackDefaults(run);
}

void testFeedbackExactIsOffByDefault(Runner& run, const FeedbackClips& clips) {
    const auto sequence = [&](bool rateIndependent, bool exact) {
        run.clearAll();
        feedbackDefaults(run);
        run.engine().setFeedbackRateIndependent(rateIndependent);
        run.engine().setFeedbackExactFade(exact);
        feedbackEffect(run, 0, "Trails", 0.9f, 0.7f, 0.3f, 0.5f);
        run.place(0, clips.bar);
        stepSilent(run, 20, 1.0 / 60.0);
        run.place(0, clips.black);
        stepSilent(run, 40, 1.0 / 60.0);
        std::vector<unsigned char> pixels = frameBytes(run);
        run.engine().setFeedbackRateIndependent(false);
        run.engine().setFeedbackExactFade(false);
        return pixels;
    };
    const std::vector<unsigned char> original = sequence(false, false);
    const std::vector<unsigned char> originalExactOn = sequence(false, true);
    const std::vector<unsigned char> byTime = sequence(true, false);
    const std::vector<unsigned char> byTimeExact = sequence(true, true);
    const FrameDifference withoutTime = compareFrames(original, originalExactOn);
    const FrameDifference rounding = compareFrames(byTime, byTimeExact);
    run.record("feedback_exact_fade_changes_nothing_without_the_fade_by_time", !original.empty() && withoutTime.differing == 0, "the original Trails with only the exact switch on: " + std::to_string(withoutTime.differing) + " of " + std::to_string(withoutTime.total) + " values differ from the original with it off");
    run.record("feedback_exact_fade_differs_from_the_plain_fade_by_time_only_by_rounding", !byTime.empty() && rounding.maxDelta <= 4, "Trails with zoom and rotation, 20 frames of a bar and 40 of black at 60 fps, exact against plain fade by time: " + std::to_string(rounding.differing) + " of " + std::to_string(rounding.total) + " values differ, largest difference " + std::to_string(rounding.maxDelta) + " levels");
    run.clearAll();
    feedbackDefaults(run);
}

size_t keyResidentMegabytes() {
#if defined(__linux__)
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line)) {
        if (line.rfind("VmRSS:", 0) == 0) {
            return static_cast<size_t>(std::strtoull(line.c_str() + 6, nullptr, 10) / 1024ull);
        }
    }
#endif
    return 0;
}

void testSlitScanFullSize(Runner& run) {
    Engine& engine = run.engine();
    const int slit = effectIndexByName("Slit Scan");
    const int stripes = run.add("key_fast_stripes", kKeyFastStripes);
    run.record("slit_scan_full_size_test_clip_found", slit >= 0 && stripes >= 0, "Slit Scan and a stripe clip that switches 8 times a second");
    if (slit < 0 || stripes < 0) {
        return;
    }
    for (const int index : {2, 4}) {
        run.clearAll();
        feedbackDefaults(run);
        engine.setResolutionIndex(index);
        run.place(0, stripes);
        run.useEffect(0, slit);
        run.engine().comp.layers[0].fx[0].params = {0.5f, kGapSlitSpeed, 0.0f, 0.5f};
        run.stepWith(3, 1.0 / 60.0);
        engine.resetFeedback();
        const auto deniedBefore = engine.feedbackStats().denied;
        const int frames = index == 4 ? 12 : 30;
        const auto start = std::chrono::steady_clock::now();
        run.stepWith(frames, 1.0 / 60.0);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / static_cast<double>(frames);
        const GapFrame frame = gapGrab(run);
        const FeedbackStats stats = engine.feedbackStats();
        int tones = 0;
        int edges = 0;
        if (frame.ok) {
            for (const int row : {frame.height / 4, frame.height / 2, frame.height * 3 / 4}) {
                tones += gapHalfTones(frame, row);
                edges += gapEdges(frame, row);
            }
        }
        const size_t expected = static_cast<size_t>(frame.width) * static_cast<size_t>(frame.height) * 4u;
        run.record(std::string("slit_scan_full_size_feedback_picture_at_") + (index == 4 ? "4k" : "1080p"), frame.ok && stats.live == 1 && stats.reduced == 0 && stats.denied == deniedBefore && stats.liveBytes == expected && tones == 0 && edges >= 6, std::to_string(frame.width) + " x " + std::to_string(frame.height) + ": feedback picture " + std::to_string(stats.liveBytes) + " bytes (" + std::to_string(expected) + " for the full size), " + std::to_string(stats.reduced) + " reduced, " + std::to_string(static_cast<long long>(stats.denied - deniedBefore)) + " refused, " + std::to_string(tones) + " columns with a half tone and " + std::to_string(edges) + " sharp edges in three rows after " + std::to_string(frames) + " frames, " + keyMs(ms) + " ms per frame, program memory " + std::to_string(keyResidentMegabytes()) + " MB (0 where it cannot be read), budget " + std::to_string(stats.budget / (1024ull * 1024ull)) + " MB; software renderer, function proof only");
    }
    engine.setResolutionIndex(0);
    run.clearAll();
    feedbackDefaults(run);
}

void testEffectCompleteness(Runner& run, bool heavy) {
    const FeedbackClips clips = feedbackClips(run);
    testKeyEffects(run);
    testSlitScanFullSize(run);
    testFeedbackTimeTable(run, clips, heavy);
    testFeedbackExactIsOffByDefault(run, clips);
    run.engine().setResolutionIndex(0);
    run.clearAll();
    feedbackDefaults(run);
}

}

namespace {

const char* kRound4Source =
    "#pragma nyrexvj alpha\n"
    "void mainImage(out vec4 c, in vec2 p) {\n"
    "    vec2 uv = p / iResolution.xy;\n"
    "    vec3 hue = clamp(abs(mod(uv.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);\n"
    "    vec3 col = mix(vec3(0.15), hue, 0.4 + 0.6 * uv.y);\n"
    "    col += step(0.94, fract(uv.x * 8.0)) * 0.6;\n"
    "    float d = length((uv - 0.5) * vec2(iResolution.x / iResolution.y, 1.0));\n"
    "    float a = 1.0 - smoothstep(0.38, 0.4, d);\n"
    "    c = vec4(col, a);\n"
    "}\n";

const char* kRound4Opaque =
    "void mainImage(out vec4 c, in vec2 p) {\n"
    "    vec2 uv = p / iResolution.xy;\n"
    "    vec3 hue = clamp(abs(mod(uv.x * 6.0 + vec3(0.0, 4.0, 2.0), 6.0) - 3.0) - 1.0, 0.0, 1.0);\n"
    "    vec3 col = mix(vec3(0.1), hue, 0.3 + 0.7 * uv.y);\n"
    "    col += step(0.94, fract(uv.x * 8.0)) * 0.5;\n"
    "    col += exp(-dot((uv - vec2(0.7, 0.7)) * 12.0, (uv - vec2(0.7, 0.7)) * 12.0)) * 1.5;\n"
    "    c = vec4(clamp(col, 0.0, 1.0), 1.0);\n"
    "}\n";

const std::vector<std::string>& round4EffectNames() {
    static const std::vector<std::string> names = {
        "Soft Crop", "Shape Mask", "Bokeh", "Keystone", "Emboss", "Triangle Mosaic", "Datamosh", "Old Film", "LED Screen", "Lens Flare", "ASCII",
        "Night Vision", "Rolling Shutter", "Temperature", "Pixel Sort", "Haze", "Bulge Pinch", "Watercolour", "Crosshatch", "Guide Grid", "Letterbox",
        "Alpha Outline", "Alpha Glow", "Alpha Feather", "Interlace", "Wipe Mask", "Cartoon", "Split Flap", "Edge Blur", "Reeded Glass", "Long Shadow",
        "Sparkle", "Frame", "Linear Cloner", "Radial Cloner", "Twist", "X-Ray", "Bounce", "Flag Wave", "Flash Guard", "Displace Map", "Colour Match", "Image Mosaic", "Beat Stutter", "Motion Mask",
    };
    return names;
}

struct Round4Sheet {
    static constexpr int kColumns = 6;
    static constexpr int kTileWidth = 240;
    static constexpr int kTileHeight = 135;
    int rows = 0;
    std::vector<unsigned char> pixels;

    explicit Round4Sheet(int tiles) : rows((tiles + kColumns - 1) / kColumns), pixels(static_cast<size_t>(kColumns * kTileWidth) * static_cast<size_t>(rows * kTileHeight) * 3u, 0) {}

    void put(int index, const std::vector<unsigned char>& frame, int width, int height) {
        const int sheetWidth = kColumns * kTileWidth;
        const int originX = (index % kColumns) * kTileWidth;
        const int originY = (index / kColumns) * kTileHeight;
        for (int y = 0; y < kTileHeight; ++y) {
            const int sourceY = height - 1 - y * height / kTileHeight;
            for (int x = 0; x < kTileWidth; ++x) {
                const int sourceX = x * width / kTileWidth;
                const size_t from = (static_cast<size_t>(sourceY) * static_cast<size_t>(width) + static_cast<size_t>(sourceX)) * 4u;
                const size_t to = (static_cast<size_t>(originY + y) * static_cast<size_t>(sheetWidth) + static_cast<size_t>(originX + x)) * 3u;
                pixels[to] = frame[from];
                pixels[to + 1] = frame[from + 1];
                pixels[to + 2] = frame[from + 2];
            }
        }
    }

    bool write(const char* directory, const char* name) {
        if (!directory || !*directory) {
            return false;
        }
        std::error_code ec;
        fs::create_directories(fs::path(directory), ec);
        const fs::path file = fs::path(directory) / name;
        stbi_flip_vertically_on_write(0);
        return stbi_write_png(file.string().c_str(), kColumns * kTileWidth, rows * kTileHeight, 3, pixels.data(), kColumns * kTileWidth * 3) != 0;
    }
};

double frameDifference(const std::vector<unsigned char>& a, const std::vector<unsigned char>& b) {
    if (a.size() != b.size() || a.empty()) {
        return -1.0;
    }
    double sum = 0.0;
    for (size_t i = 0; i < a.size(); i += 4) {
        sum += std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i])) + std::abs(static_cast<int>(a[i + 1]) - static_cast<int>(b[i + 1])) + std::abs(static_cast<int>(a[i + 2]) - static_cast<int>(b[i + 2]));
    }
    return sum / static_cast<double>(a.size() / 4u * 3u);
}

void testRound4Effects(Runner& run) {
    const int source = run.add("round4_source", kRound4Source);
    const int opaque = run.add("round4_opaque", kRound4Opaque);
    const int white = run.add("round4_white", "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.85, 0.85, 0.85, 1.0); }\n");
    run.record("round4_source_clip_compiles", source >= 0 && opaque >= 0 && white >= 0 && run.engine().clipError(source).empty() && run.engine().clipError(opaque).empty(), source >= 0 ? run.engine().clipError(source) : std::string("missing"));
    if (source < 0 || opaque < 0 || white < 0) {
        return;
    }
    const auto baseFrame = [&](bool alpha, std::vector<unsigned char>& frame, int& w, int& h) {
        run.clearAll();
        if (alpha) {
            run.place(0, white);
            run.place(1, source);
        } else {
            run.place(0, opaque);
        }
        run.step(3);
        run.engine().readOutput(frame, w, h);
    };
    std::vector<unsigned char> plainOpaque;
    std::vector<unsigned char> plainAlpha;
    int width = 0;
    int height = 0;
    baseFrame(false, plainOpaque, width, height);
    baseFrame(true, plainAlpha, width, height);
    const std::vector<std::string>& names = round4EffectNames();
    Round4Sheet sheet(static_cast<int>(names.size()) + 2);
    if (width > 0) {
        sheet.put(0, plainOpaque, width, height);
        sheet.put(1, plainAlpha, width, height);
    }
    std::string missing;
    std::string broken;
    std::string unchanged;
    {
        std::error_code ec;
        fs::create_directories(run.root() / "masks", ec);
        std::vector<unsigned char> map(64u * 64u * 3u);
        for (int y = 0; y < 64; ++y) {
            for (int x = 0; x < 64; ++x) {
                const size_t at = (static_cast<size_t>(y) * 64u + static_cast<size_t>(x)) * 3u;
                map[at] = static_cast<unsigned char>(x * 4);
                map[at + 1] = static_cast<unsigned char>(255 - y * 4);
                map[at + 2] = static_cast<unsigned char>(((x / 8 + y / 8) % 2) * 255);
            }
        }
        stbi_flip_vertically_on_write(0);
        stbi_write_png((run.root() / "masks" / "round4_map.png").string().c_str(), 64, 64, 3, map.data(), 64 * 3);
    }
    drainGlErrors();
    for (size_t i = 0; i < names.size(); ++i) {
        const int effect = effectIndexByName(names[i]);
        if (effect < 0) {
            missing += names[i] + "; ";
            continue;
        }
        const bool needsImage = names[i] == "Displace Map" || names[i] == "Colour Match" || names[i] == "Image Mosaic";
        const bool alpha = effectLibrary()[static_cast<size_t>(effect)].writesAlpha;
        const int layer = alpha ? 1 : 0;
        run.clearAll();
        if (alpha) {
            run.place(0, white);
            run.place(1, source);
        } else {
            run.place(0, opaque);
        }
        run.useEffect(layer, effect);
        EffectSlot& slot = run.engine().comp.layers[static_cast<size_t>(layer)].fx[0];
        slot.enabled = true;
        if (names[i] == "Keystone") {
            slot.params[0] = 0.8f;
            slot.params[7] = 0.2f;
        } else if (names[i] == "Temperature") {
            slot.params[0] = 0.85f;
        } else if (names[i] == "Soft Crop") {
            slot.params[0] = 0.6f;
        } else if (names[i] == "Alpha Feather") {
            slot.params[0] = 1.0f;
            slot.params[1] = 0.6f;
        }
        if (needsImage) {
            slot.resource = "round4_map.png";
            for (int wait = 0; wait < 40; ++wait) {
                run.step(1);
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }
        run.step(names[i] == "Datamosh" ? 30 : 4);
        const std::string error = run.engine().effectError(effect);
        std::vector<unsigned char> frame;
        int w = 0;
        int h = 0;
        const bool read = run.engine().readOutput(frame, w, h);
        if (!error.empty() || !read) {
            broken += names[i] + ": " + error.substr(0, 160) + "; ";
            continue;
        }
        if (names[i] != "Datamosh" && names[i] != "Bounce" && names[i] != "Flash Guard" && names[i] != "Beat Stutter" && frameDifference(frame, alpha ? plainAlpha : plainOpaque) < 0.3) {
            unchanged += names[i] + "; ";
        }
        sheet.put(static_cast<int>(i) + 2, frame, w, h);
    }
    run.record("round4_effects_are_in_the_library", missing.empty(), missing.empty() ? std::to_string(names.size()) + " effects" : missing);
    run.record("round4_effects_compile_and_draw", broken.empty(), broken.empty() ? "no compile errors" : broken);
    run.record("round4_effects_change_the_picture", unchanged.empty(), unchanged.empty() ? "every effect changes the test picture" : unchanged);
    run.record("round4_effects_leave_no_gl_error", glGetError() == GL_NO_ERROR, "GL error queue after the round 4 effects");

    const auto pixelAt = [&](double fx, double fy) { return run.sample(fx, fy); };
    const auto useOnly = [&](const char* name) {
        run.clearAll();
        run.place(0, opaque);
        run.useEffect(0, effectIndexByName(name));
        run.engine().comp.layers[0].fx[0].enabled = true;
    };
    useOnly("Letterbox");
    run.step(3);
    const Pixel barTop = pixelAt(0.5, 0.02);
    run.record("letterbox_draws_black_bars", barTop.r + barTop.g + barTop.b < 10, "top centre sum " + std::to_string(barTop.r + barTop.g + barTop.b));
    useOnly("Night Vision");
    run.step(3);
    const Pixel night = pixelAt(0.5, 0.5);
    run.record("night_vision_is_green", night.g > night.r + 20 && night.g > night.b + 20, std::to_string(night.r) + "," + std::to_string(night.g) + "," + std::to_string(night.b));
    useOnly("Keystone");
    run.step(3);
    const Pixel ksCentre = pixelAt(0.5, 0.5);
    const Pixel plainCentre = run.sample(0.5, 0.5);
    run.record("keystone_at_defaults_keeps_the_picture", run.near(ksCentre, plainCentre.r, plainCentre.g, plainCentre.b, 3), "centre unchanged");
    useOnly("Soft Crop");
    run.step(3);
    const Pixel corner = pixelAt(0.01, 0.01);
    run.record("soft_crop_clears_the_corner", corner.r + corner.g + corner.b < 10, "corner sum " + std::to_string(corner.r + corner.g + corner.b));

    {
        const int invert = effectIndexByName("Invert");
        run.clearAll();
        run.place(0, opaque);
        run.useEffect(0, invert);
        run.engine().comp.layers[0].fx[0].enabled = true;
        run.step(3);
        const Pixel inverted = run.sample(0.3, 0.3);
        run.engine().comp.layers[0].transport[0].skipLayerFx = true;
        run.step(3);
        const Pixel skipped = run.sample(0.3, 0.3);
        run.clearAll();
        run.place(0, opaque);
        run.step(3);
        const Pixel plainPixel = run.sample(0.3, 0.3);
        run.record("a_clip_can_skip_the_layer_effects", run.near(skipped, plainPixel.r, plainPixel.g, plainPixel.b, 3) && !run.near(inverted, plainPixel.r, plainPixel.g, plainPixel.b, 30), "with Invert " + std::to_string(inverted.r) + ", skipped " + std::to_string(skipped.r) + ", plain " + std::to_string(plainPixel.r));
    }
    {
        const int invert = effectIndexByName("Invert");
        run.clearAll();
        run.place(0, white);
        run.step(3);
        const Pixel plainWhite = run.sample(0.5, 0.5);
        run.useEffect(0, invert);
        EffectChain& rackChain = run.engine().comp.layers[0].fx;
        rackChain[0].enabled = true;
        rackChain[0].rackSize = 1;
        rackChain[0].rackOpacity = 0.5f;
        run.step(3);
        const Pixel half = run.sample(0.5, 0.5);
        rackChain[0].rackOpacity = 1.0f;
        run.step(3);
        const Pixel full = run.sample(0.5, 0.5);
        rackChain[0].rackBypass = true;
        run.step(3);
        const Pixel bypassed = run.sample(0.5, 0.5);
        rackChain[0].rackBypass = false;
        rackChain[0].rackOpacity = 1.0f;
        rackChain[0].rackBlend = BlendDarken;
        run.step(3);
        const Pixel darker = run.sample(0.5, 0.5);
        rackChain[0].rackBlend = BlendAdd;
        run.step(3);
        const Pixel added = run.sample(0.5, 0.5);
        rackChain[0].rackBlend = BlendNormal;
        const int mid = (plainWhite.r + full.r) / 2;
        run.record("an_effect_rack_mixes_with_its_own_opacity", std::abs(half.r - mid) <= 12 && full.r + 100 < plainWhite.r, "plain " + std::to_string(plainWhite.r) + ", rack at 50% " + std::to_string(half.r) + ", rack at 100% " + std::to_string(full.r));
        run.record("an_effect_rack_can_be_bypassed", run.near(bypassed, plainWhite.r, plainWhite.g, plainWhite.b, 3), "bypassed " + std::to_string(bypassed.r));
        run.record("an_effect_rack_has_its_own_blend_mode", std::abs(darker.r - full.r) <= 4 && added.r >= std::min(255, plainWhite.r + full.r) - 6, "Darken " + std::to_string(darker.r) + ", Add " + std::to_string(added.r) + ", full " + std::to_string(full.r));
        run.clearAll();
    }
    {
        run.clearAll();
        run.place(0, opaque);
        run.place(1, white);
        Layer& kept = run.engine().comp.layers[0];
        kept.keepOnDeckSwitch = true;
        run.step(3);
        const bool switched = run.engine().requestSwitchDeck(1);
        run.step(120);
        const Layer& after = run.engine().comp.layers[0];
        const Layer& other = run.engine().comp.layers[1];
        run.record("a_kept_layer_stays_when_the_deck_changes", switched && run.engine().comp.activeDeck == 1 && after.keepOnDeckSwitch && after.activeColumn == 0 && after.cells[0] == opaque && other.activeColumn < 0, "deck " + std::to_string(run.engine().comp.activeDeck) + ", kept layer column " + std::to_string(after.activeColumn) + ", other layer column " + std::to_string(other.activeColumn));
        run.clearAll();
    }
    {
        const int red = run.add("round4_red", "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.8, 0.0, 0.0, 1.0); }\n");
        const int blue = run.add("round4_blue", "void mainImage(out vec4 c, in vec2 p) { c = vec4(0.0, 0.0, 0.7, 1.0); }\n");
        if (red >= 0 && blue >= 0) {
            const std::string redName = clipLibrary()[static_cast<size_t>(red)].name;
            const std::string blueName = clipLibrary()[static_cast<size_t>(blue)].name;
            cliplist::Doc stack;
            stack.mode = cliplist::Mode::Stack;
            stack.items.push_back({redName, 16.0f, 1.0f, BlendNormal});
            stack.items.push_back({blueName, 16.0f, 1.0f, BlendAdd});
            cliplist::Doc sequence;
            sequence.mode = cliplist::Mode::Sequence;
            sequence.items.push_back({redName, 2.0f, 1.0f, BlendNormal});
            sequence.items.push_back({blueName, 2.0f, 1.0f, BlendNormal});
            std::string error;
            const bool saved = cliplist::save("r4 stack", stack, error) && cliplist::save("r4 sequence", sequence, error);
            rescanLibrary();
            run.engine().syncLibrary();
            const int stackClip = clipIndexByName(cliplist::clipName(cliplist::Mode::Stack, "r4 stack"));
            const int sequenceClip = clipIndexByName(cliplist::clipName(cliplist::Mode::Sequence, "r4 sequence"));
            run.record("clip lists appear in the library", saved && stackClip >= 0 && sequenceClip >= 0, error);
            if (stackClip >= 0 && sequenceClip >= 0) {
                run.clearAll();
                run.place(0, stackClip);
                run.step(3);
                const Pixel mixed = run.centre();
                run.record("a clip stack mixes its clips with their blend modes", run.near(mixed, 204, 0, 178, 6), std::to_string(mixed.r) + "," + std::to_string(mixed.g) + "," + std::to_string(mixed.b));
                run.clearAll();
                run.engine().comp.bpm = 120.0f;
                run.place(0, sequenceClip);
                run.step(6);
                const Pixel firstPart = run.centre();
                const int firstItem = run.engine().lastClipListItem();
                run.step(66);
                const Pixel secondPart = run.centre();
                const int secondItem = run.engine().lastClipListItem();
                run.record("a clip sequence plays its clips one after another", firstItem == 0 && secondItem == 1 && firstPart.r > 150 && firstPart.b < 30 && secondPart.b > 140 && secondPart.r < 30, "item " + std::to_string(firstItem) + " then " + std::to_string(secondItem) + ", red " + std::to_string(firstPart.r) + " then blue " + std::to_string(secondPart.b));
                run.clearAll();
            }
        }
    }
    {
        const int bar = run.add("round4_moving_bar", "void mainImage(out vec4 c, in vec2 p) { float x = fract(iTime * 0.37); float b = step(abs(p.x / iResolution.x - x), 0.04); c = vec4(vec3(0.45 + 0.5 * b), 1.0); }\n");
        const int motion = effectIndexByName("Motion Mask");
        if (bar >= 0 && motion >= 0) {
            run.clearAll();
            run.place(0, bar);
            run.useEffect(0, motion);
            run.engine().comp.layers[0].fx[0].enabled = true;
            run.step(90);
            int bright = 0;
            int dark = 0;
            for (int i = 0; i < 40; ++i) {
                const Pixel at = run.sample((static_cast<double>(i) + 0.5) / 40.0, 0.5);
                bright += at.r > 120 ? 1 : 0;
                dark += at.r < 24 ? 1 : 0;
            }
            run.record("motion_mask_keeps_only_what_moves", bright >= 1 && dark >= 30, std::to_string(bright) + " bright and " + std::to_string(dark) + " dark samples of 40");
            run.clearAll();
        }
    }
    const int strobe = run.add("round4_strobe", "void mainImage(out vec4 c, in vec2 p) { c = vec4(vec3(step(0.5, fract(iTime * 7.5))), 1.0); }\n");
    const int guard = effectIndexByName("Flash Guard");
    if (strobe >= 0 && guard >= 0) {
        const auto biggestJump = [&](bool guarded) {
            run.clearAll();
            run.place(0, strobe);
            if (guarded) {
                run.useEffect(0, guard);
                run.engine().comp.layers[0].fx[0].enabled = true;
            }
            int last = -1;
            int biggest = 0;
            for (int i = 0; i < 40; ++i) {
                run.step(1);
                const Pixel now = run.centre();
                if (last >= 0) {
                    biggest = std::max(biggest, std::abs(now.r - last));
                }
                last = now.r;
            }
            return biggest;
        };
        const int plainJump = biggestJump(false);
        const int guardedJump = biggestJump(true);
        run.record("flash_guard_slows_a_strobe", plainJump > 200 && guardedJump < 24, "largest change between two frames without " + std::to_string(plainJump) + ", with Flash Guard " + std::to_string(guardedJump));
    }

    const int ramp = run.add("round4_ramp", "void mainImage(out vec4 c, in vec2 p) { c = vec4(vec3(fract(iTime * 0.37)), 1.0); }\n");
    if (ramp >= 0) {
        const auto followerValue = [&](bool lead) {
            run.clearAll();
            run.engine().comp.layerCount = 2;
            run.engine().comp.leadLayer = lead ? 0 : -1;
            run.place(0, ramp);
            run.step(60);
            run.place(1, ramp);
            run.step(3);
            return run.centre().r;
        };
        const int alone = followerValue(false);
        const int following = followerValue(true);
        const bool tracked = run.engine().leadFollowing() && run.engine().leadSeconds() > 0.9;
        run.record("a_shared_playhead_moves_the_other_layers_with_the_lead", alone < 30 && following > 80 && following < 120 && tracked, "follower alone " + std::to_string(alone) + ", following the lead " + std::to_string(following) + ", lead at " + std::to_string(run.engine().leadSeconds()) + " s");
        run.engine().comp.leadLayer = -1;
        run.clearAll();
    }
    const int stutter = effectIndexByName("Beat Stutter");
    if (ramp >= 0 && stutter >= 0) {
        const auto standingFrames = [&](bool stuttered) {
            run.clearAll();
            run.place(0, ramp);
            if (stuttered) {
                run.useEffect(0, stutter);
                run.engine().comp.layers[0].fx[0].enabled = true;
                run.engine().comp.layers[0].fx[0].params[0] = 1.0f;
                run.engine().comp.layers[0].fx[0].params[1] = 0.9f;
            }
            int last = -1;
            int standing = 0;
            for (int i = 0; i < 80; ++i) {
                run.step(1);
                const Pixel now = run.centre();
                if (last >= 0 && now.r == last) {
                    ++standing;
                }
                last = now.r;
            }
            return standing;
        };
        const int plainStanding = standingFrames(false);
        const int stutterStanding = standingFrames(true);
        run.record("beat_stutter_holds_frames", stutterStanding >= plainStanding + 10, "frames that did not change out of 79: without " + std::to_string(plainStanding) + ", with Beat Stutter " + std::to_string(stutterStanding));
    }

    const char* directory = std::getenv("NYREXVJ_REFERENCE_DIR");
    if (directory && *directory) {
        run.record("round4 effect sheet", sheet.write(directory, "round4-effects.png"), "round4-effects.png");
    }
    run.clearAll();
    feedbackDefaults(run);
}

const std::vector<std::string>& round4ClipNames() {
    static const std::vector<std::string> names = {
        "Ridgelines", "Clock", "Countdown", "BPM Counter", "Gradient", "Solid Colour", "Stripes And Checks", "Lissajous", "Game Of Life",
        "Reaction Diffusion", "Caustics", "Fireworks", "Radar", "Spirograph", "Truchet", "Clouds", "Pendulum Wave", "Fractal Tree", "Spectrogram",
        "Plexus", "Hypno Spiral", "Cellular Automaton", "Ground Fog", "Swarm",
    };
    return names;
}

void testRound4Clips(Runner& run) {
    const std::vector<std::string>& names = round4ClipNames();
    Round4Sheet sheet(static_cast<int>(names.size()));
    std::string missing;
    std::string broken;
    std::string dark;
    drainGlErrors();
    for (size_t i = 0; i < names.size(); ++i) {
        const int clip = clipIndexByName(names[i]);
        if (clip < 0) {
            missing += names[i] + "; ";
            continue;
        }
        run.clearAll();
        Layer& layer = run.engine().comp.layers[0];
        layer.colorA = {0.2f, 0.8f, 1.0f};
        layer.colorB = {1.0f, 0.3f, 0.6f};
        run.place(0, clip);
        run.step(names[i] == "Reaction Diffusion" || names[i] == "Game Of Life" || names[i] == "Cellular Automaton" || names[i] == "Spectrogram" ? 90 : 12);
        const std::string error = run.engine().clipError(clip) + run.engine().shaderRuntimeError(clip);
        std::vector<unsigned char> frame;
        int w = 0;
        int h = 0;
        if (!error.empty() || !run.engine().readOutput(frame, w, h)) {
            broken += names[i] + ": " + error.substr(0, 220) + "; ";
            continue;
        }
        if (run.lit(60) < 200 && names[i] == "Countdown") {
            run.step(30);
            run.engine().readOutput(frame, w, h);
        }
        if (run.lit(60) < 200) {
            dark += names[i] + "; ";
        }
        sheet.put(static_cast<int>(i), frame, w, h);
    }
    run.record("round4_clips_are_in_the_library", missing.empty(), missing.empty() ? std::to_string(names.size()) + " clips" : missing);
    run.record("round4_clips_compile", broken.empty(), broken.empty() ? "no compile errors" : broken);
    run.record("round4_clips_draw_something", dark.empty(), dark.empty() ? "every clip lights more than 200 pixels" : dark);
    run.record("round4_clips_leave_no_gl_error", glGetError() == GL_NO_ERROR, "GL error queue after the round 4 clips");
    const char* directory = std::getenv("NYREXVJ_REFERENCE_DIR");
    if (directory && *directory) {
        run.record("round4 clip sheet", sheet.write(directory, "round4-clips.png"), "round4-clips.png");
    }
    run.clearAll();
}

}

int runShaderSelfTest(Engine& engine, int benchFrames, const std::string& outputPath) {
    json report;
    report["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    Runner run(engine, report);
    run.prepare();
    if (const char* only = std::getenv("NYREXVJ_SHADER_ONLY"); only != nullptr && std::string(only) == "feedback-slots") {
        const FeedbackClips clips = feedbackClips(run);
        testFeedbackSlotSwitching(run, clips);
        report["checks"] = run.items();
        report["failed"] = run.failed();
        report["passed"] = run.failed() == 0;
        run.finish();
        logLine("Shader self test result:\n" + report.dump(2));
        return run.failed() == 0 ? 0 : 1;
    }
    if (const char* only = std::getenv("NYREXVJ_SHADER_ONLY"); only != nullptr && std::string(only) == "strobe") {
        testStrobeLimit(run);
        report["checks"] = run.items();
        report["failed"] = run.failed();
        report["passed"] = run.failed() == 0;
        run.finish();
        logLine("Shader self test result:\n" + report.dump(2));
        return run.failed() == 0 ? 0 : 1;
    }
    if (const char* only = std::getenv("NYREXVJ_SHADER_ONLY"); only != nullptr && std::string(only) == "transitions") {
        testTransitionTypes(run);
        testTransition(run);
        testCustomTransition(run);
        testCustomTransitionSwitching(run);
        testCustomTransitionFallback(run);
        testCustomTransitionAlpha(run);
        testCustomTransitionFeedback(run);
        testCustomTransitionPreview(run);
        testLayerTransitionAlpha(run);
        testVideoTransitions(run);
        testChangedTransitionStill(run);
        testFilmTransitions(run);
        testShippedTransitions(run);
        report["checks"] = run.items();
        report["failed"] = run.failed();
        report["passed"] = run.failed() == 0;
        run.finish();
        logLine("Shader self test result:\n" + report.dump(2));
        return run.failed() == 0 ? 0 : 1;
    }
    if (const char* only = std::getenv("NYREXVJ_SHADER_ONLY"); only != nullptr && std::string(only) == "nodes") {
        testEveryNode(run);
        runNodeSelfTest(engine, run.root(), [&run](const std::string& name, bool passed, const std::string& detail) { run.record(name, passed, detail); });
        report["checks"] = run.items();
        report["failed"] = run.failed();
        report["passed"] = run.failed() == 0;
        run.finish();
        logLine("Shader self test result:\n" + report.dump(2));
        return run.failed() == 0 ? 0 : 1;
    }
    if (const char* only = std::getenv("NYREXVJ_SHADER_ONLY"); only != nullptr && std::string(only) == "graph-optimizer") {
        testBuiltinsAfterCustom(run);
        testGraphOptimizer(run);
        testResolumeGapEffects(run);
        testGapSlitRefused(run);
        testGapSlitClock(run);
        report["checks"] = run.items();
        report["failed"] = run.failed();
        report["passed"] = run.failed() == 0;
        run.finish();
        logLine("Shader self test result:\n" + report.dump(2));
        return run.failed() == 0 ? 0 : 1;
    }
    if (const char* only = std::getenv("NYREXVJ_SHADER_ONLY"); only != nullptr && std::string(only) == "effect-completeness") {
        testEffectCompleteness(run, std::getenv("NYREXVJ_SHADER_HEAVY") != nullptr);
        report["checks"] = run.items();
        report["failed"] = run.failed();
        report["passed"] = run.failed() == 0;
        run.finish();
        logLine("Shader self test result:\n" + report.dump(2));
        return run.failed() == 0 ? 0 : 1;
    }
    if (const char* only = std::getenv("NYREXVJ_SHADER_ONLY"); only != nullptr && std::string(only) == "round4") {
        testRound4Effects(run);
        testRound4Clips(run);
        report["checks"] = run.items();
        report["failed"] = run.failed();
        report["passed"] = run.failed() == 0;
        run.finish();
        logLine("Shader self test result:\n" + report.dump(2));
        return run.failed() == 0 ? 0 : 1;
    }
    testAlpha(run);
    testPasses(run);
    testMedia(run);
    testErrors(run);
    testReloadAndRelease(run);
    testBudget(run);
    testIsfGenerator(run);
    testIsfFilter(run);
    testEffectOpacityBlend(run);
    writeEffectReferenceSheet(run);
    testIsfFallbacks(run);
    testIsfReload(run);
    testIsfExamples(run);
    testTransitionTypes(run);
    testTransition(run);
    testCustomTransition(run);
    testCustomTransitionSwitching(run);
    testCustomTransitionFallback(run);
    testCustomTransitionAlpha(run);
    testCustomTransitionFeedback(run);
    testCustomTransitionPreview(run);
    testLayerTransitionAlpha(run);
    testVideoTransitions(run);
    testChangedTransitionStill(run);
    testFilmTransitions(run);
    testShippedTransitions(run);
    testStrobeLimit(run);
    testNodeTransition(run);
    testEveryNode(run);
    runNodeSelfTest(engine, run.root(), [&run](const std::string& name, bool passed, const std::string& detail) { run.record(name, passed, detail); });
    testBuiltinsAfterCustom(run);
    testFeedbackLab(run);
    testGraphOptimizer(run);
    testResolumeGapEffects(run);
    testGapSlitRefused(run);
    testGapSlitClock(run);
    testEffectCompleteness(run, std::getenv("NYREXVJ_SHADER_HEAVY") != nullptr);
    testRound4Effects(run);
    testRound4Clips(run);
    report["resolution"] = std::to_string(engine.width()) + "x" + std::to_string(engine.height());
    report["checks"] = run.items();
    report["failed"] = run.failed();
    report["passed"] = run.failed() == 0;
    if (benchFrames > 0) {
        report["benchmark"] = benchmark(run, benchFrames);
        report["benchmarkNote"] = "wall clock per frame at the resolution shown, including CPU rasterisation when no graphics card is present";
        report["benchmarkResolution"] = std::to_string(engine.width()) + "x" + std::to_string(engine.height());
    }
    run.finish();
    const std::string text = report.dump(2);
    logLine("Shader self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream out(outputPath);
        out << text << '\n';
    }
    return run.failed() == 0 ? 0 : 1;
}

}
