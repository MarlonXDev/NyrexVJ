#include "render/engine.hpp"
#include "core/clip_list.hpp"
#include "core/generator_files.hpp"

#include "core/color_lut.hpp"
#include "core/composition_shape.hpp"
#include "core/text_bitmap.hpp"

#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/hardware_sync_probe.hpp"
#include "render/program_builder.hpp"
#include "render/readback_ring.hpp"
#include "core/log.hpp"
#include "core/mask_images.hpp"
#include "core/picture_plan.hpp"
#include "render/ffgl_host.hpp"
#include "media/depth_model.hpp"
#include "media/media_jobs.hpp"
#include "core/modulation.hpp"
#include "core/node_compile.hpp"
#include "core/node_transition.hpp"
#include "core/node_graph.hpp"
#include "core/plugin_host.hpp"
#include "core/hardware_sync.hpp"
#include "core/utf.hpp"
#include "scene3d/image_decode.hpp"
#include "scene3d/procedural.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <atomic>
#include <chrono>
#include <ctime>
#include <thread>
#include <unordered_map>
#include <cmath>
#include <filesystem>
#include <utility>

namespace nvj {

namespace {

bool usesEffectImage(const std::string& name) {
    return name == "Mask Blend" || name == "Strokes" || name == "Displace Map" || name == "Colour Match" || name == "Image Mosaic";
}

std::array<float, 4> wallClockNow() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &seconds);
#else
    localtime_r(&seconds, &local);
#endif
    const double fraction = std::chrono::duration<double>(now.time_since_epoch()).count() - static_cast<double>(seconds);
    const float second = static_cast<float>(local.tm_sec) + static_cast<float>(std::clamp(fraction, 0.0, 0.999));
    const float daySeconds = static_cast<float>(local.tm_hour * 3600 + local.tm_min * 60) + second;
    return {static_cast<float>(local.tm_hour), static_cast<float>(local.tm_min), second, daySeconds};
}

constexpr int kThumbWidth = 160;
constexpr int kThumbHeight = 90;
constexpr int kPreviewWidth = 320;
constexpr int kPreviewHeight = 180;
constexpr int kPreviewBusWidth = 480;
constexpr int kPreviewBusHeight = 270;
constexpr double kImageOverLimitIdleSeconds = 2.0;
constexpr double kAbandonedLoadSeconds = 3.0;
constexpr std::uint64_t kSpareIdleFrames = 300;

bool softwareRendererInUse() {
    static int known = -1;
    if (known < 0) {
        const char* vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
        const char* renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        known = isSoftwareRenderer(vendor != nullptr ? vendor : "", renderer != nullptr ? renderer : "") ? 1 : 0;
    }
    return known == 1;
}

const char* kPassHeader = R"glsl(#version 330 core
in vec2 vUv;
out vec4 fragColor;
)glsl";

const char* kChannelsGlsl = R"glsl(
uniform vec4 uChannelsOff;
uniform vec4 uSrcFit;
vec2 nyrexFitUv(vec2 uv) {
    return uSrcFit.x > 0.0 ? (uv - 0.5) * uSrcFit.xy + 0.5 : uv;
}
float nyrexFitInside(vec2 q) {
    return uSrcFit.x > 0.0 ? step(0.0, q.x) * step(q.x, 1.0) * step(0.0, q.y) * step(q.y, 1.0) : 1.0;
}
vec4 nyrexClipChannels(vec4 t) {
    if (uChannelsOff.w > 1.5) {
        t.rgb *= t.a;
    } else if (uChannelsOff.w > 0.5) {
        t = vec4(t.a > 0.001 ? t.rgb / t.a : t.rgb, 1.0);
    }
    t.rgb *= vec3(1.0) - uChannelsOff.rgb;
    return t;
}
)glsl";

const char* kCompositeBody = R"glsl(
uniform sampler2D uTex;
uniform float uOpacity;
uniform int uMode;
uniform vec4 uGrade;
void main() {
    vec4 t = nyrexClipChannels(texture(uTex, nyrexFitUv(vUv))) * nyrexFitInside(nyrexFitUv(vUv));
    vec3 c = applyGrade(t.a > 0.001 ? t.rgb / t.a : t.rgb, uGrade) * t.a;
    if (uMode == 2) {
        fragColor = vec4(c * uOpacity, 1.0);
    } else if (uMode == 3) {
        fragColor = vec4(vec3(1.0 - t.a * uOpacity) + c * uOpacity, 1.0);
    } else if (uMode == 1) {
        fragColor = vec4(c, uOpacity);
    } else {
        fragColor = vec4(c * uOpacity, t.a * uOpacity);
    }
}
)glsl";

const char* kMixBody = R"glsl(
uniform sampler2D uNeutral;
uniform sampler2D uA;
uniform sampler2D uB;
uniform vec2 uGains;
uniform int uNeutralOn;
uniform int uNeutralBelow;
uniform float uBackground;
uniform int uCrossMode;
uniform float uCrossPos;
vec3 crossBlend(vec3 b, vec3 s, int mode) {
    if (mode == 1) {
        return b + s;
    }
    if (mode == 2) {
        return 1.0 - (1.0 - b) * (1.0 - s);
    }
    if (mode == 3) {
        return b * s;
    }
    return blendColors(b, s, mode);
}
void main() {
    vec4 m = texture(uA, vUv) * uGains.x + texture(uB, vUv) * uGains.y;
    if (uCrossMode > 0) {
        vec4 a = texture(uA, vUv);
        vec4 b = texture(uB, vUv);
        vec3 ac = a.a > 0.001 ? a.rgb / a.a : vec3(0.0);
        vec3 bc = b.a > 0.001 ? b.rgb / b.a : vec3(0.0);
        vec3 blended = clamp(crossBlend(ac, bc, uCrossMode), 0.0, 1.0);
        vec3 top = mix(bc, blended, a.a);
        float w = b.a * uCrossPos;
        m = vec4(a.rgb * (1.0 - w) + top * w, a.a + w * (1.0 - a.a));
    }
    vec4 r = m;
    if (uNeutralOn != 0) {
        vec4 n = texture(uNeutral, vUv);
        r = uNeutralBelow != 0 ? m + n * (1.0 - clamp(m.a, 0.0, 1.0)) : n + m * (1.0 - clamp(n.a, 0.0, 1.0));
    }
    r = clamp(r, 0.0, 1.0);
    r += vec4(0.0, 0.0, 0.0, uBackground) * (1.0 - r.a);
    fragColor = r;
}
)glsl";

const char* kTransformBody = R"glsl(
uniform sampler2D uTex;
uniform sampler2D uMask;
uniform int uMaskOn;
uniform vec2 uCanvas;
uniform mat3 uInverse;
uniform vec2 uAnchor;
uniform vec2 uOrigin;
uniform vec4 uRect;
uniform vec2 uExtent;
uniform int uMirror;
uniform int uSliceMode;
void main() {
    vec2 p = vUv * uCanvas;
    vec2 r = p - uRect.xy;
    vec2 inner = min(r, uRect.zw - r);
    float area = clamp(min(inner.x, inner.y) + 0.5, 0.0, 1.0);
    if (uMaskOn != 0) {
        vec2 q = r / uRect.zw;
        area *= texture(uMask, vec2(q.x, 1.0 - q.y)).r;
    }
    if (uSliceMode == 1) {
        fragColor = texture(uTex, vUv) * area;
        return;
    }
    if (uSliceMode == 2) {
        fragColor = texture(uTex, vUv) * (1.0 - area);
        return;
    }
    if (uSliceMode == 3) {
        fragColor = vec4(area);
        return;
    }
    vec2 d = p - uOrigin;
    vec3 h = uInverse * vec3(d, 1.0);
    if (h.z <= 1.0e-5) {
        fragColor = vec4(0.0);
        return;
    }
    vec2 u = uAnchor + h.xy / h.z;
    vec2 edge = min(u, 1.0 - u) * uExtent;
    float cover = clamp(min(edge.x, edge.y) + 0.5, 0.0, 1.0) * area;
    if ((uMirror & 1) != 0) {
        u.x = 1.0 - u.x;
    }
    if ((uMirror & 2) != 0) {
        u.y = 1.0 - u.y;
    }
    fragColor = texture(uTex, clamp(u, vec2(0.0), vec2(1.0))) * cover;
}
)glsl";

struct LutLoad {
    bool ok = false;
    bool unchanged = false;
    std::string error;
    long long stamp = 0;
    CubeLut lut;
};

struct EffectLut {
    GLuint texture = 0;
    int size = 0;
    std::array<float, 3> domainMin{0.0f, 0.0f, 0.0f};
    std::array<float, 3> domainMax{1.0f, 1.0f, 1.0f};
    long long stamp = 0;
    bool known = false;
    double checkedAt = -1.0e9;
    AsyncLoad<LutLoad> load;
};

constexpr double kLutCheckSeconds = 1.0;

std::unordered_map<std::string, EffectLut>& effectLuts() {
    static std::unordered_map<std::string, EffectLut> luts;
    return luts;
}

double steadySeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

class IdleClock {
public:
    void tick() {
        const double now = steadySeconds();
        gap_ = now - std::exchange(last_, now);
    }

    double since(double idleSeconds) const { return idleSeconds - gap_; }

private:
    double last_ = steadySeconds();
    double gap_ = 0.0;
};

LutLoad loadLutIfChanged(const std::filesystem::path& file, long long knownStamp, bool known) {
    LutLoad load;
    std::error_code ec;
    const auto time = std::filesystem::last_write_time(file, ec);
    load.stamp = ec ? -1 : static_cast<long long>(time.time_since_epoch().count());
    if (known && load.stamp == knownStamp) {
        load.ok = true;
        load.unchanged = true;
        return load;
    }
    if (ec) {
        load.error = "the LUT file is gone";
        return load;
    }
    CubeParse parsed = loadCubeFile(file);
    load.ok = parsed.ok && parsed.lut.valid();
    load.error = parsed.error;
    load.lut = std::move(parsed.lut);
    return load;
}

void installLut(EffectLut& entry, const LutLoad& load) {
    entry.known = true;
    if (load.unchanged) {
        return;
    }
    entry.stamp = load.stamp;
    if (entry.texture != 0) {
        glDeleteTextures(1, &entry.texture);
        entry.texture = 0;
    }
    if (!load.ok) {
        return;
    }
    glGenTextures(1, &entry.texture);
    glBindTexture(GL_TEXTURE_3D, entry.texture);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGB16F, load.lut.size, load.lut.size, load.lut.size, 0, GL_RGB, GL_FLOAT, load.lut.rgb.data());
    glBindTexture(GL_TEXTURE_3D, 0);
    entry.size = load.lut.size;
    entry.domainMin = load.lut.domainMin;
    entry.domainMax = load.lut.domainMax;
}

const EffectLut* effectLutFor(const std::string& name, bool wait) {
    if (name.empty() || !safeCubeName(name)) {
        return nullptr;
    }
    EffectLut& entry = effectLuts()[name];
    const double now = steadySeconds();
    if (wait) {
        if (!entry.known || now - entry.checkedAt >= kLutCheckSeconds) {
            entry.checkedAt = now;
            installLut(entry, loadLutIfChanged(lutDirectory() / utf::toPath(name), entry.stamp, entry.known));
        }
        return entry.texture != 0 ? &entry : nullptr;
    }
    if (entry.load.ready()) {
        installLut(entry, entry.load.take());
    } else if (!entry.load.valid() && now - entry.checkedAt >= kLutCheckSeconds) {
        const std::filesystem::path file = lutDirectory() / utf::toPath(name);
        const bool posted = entry.load.start(mediajobs::pictures(), [file, stamp = entry.stamp, known = entry.known](const std::atomic<bool>&) { return loadLutIfChanged(file, stamp, known); }, !entry.known);
        if (posted) {
            entry.checkedAt = now;
        }
    }
    return entry.texture != 0 ? &entry : nullptr;
}

struct EffectMaskImage {
    GLuint texture = 0;
    std::shared_ptr<const MaskBitmap> bitmap;
};

std::unordered_map<std::string, EffectMaskImage>& effectMaskImages() {
    static std::unordered_map<std::string, EffectMaskImage> images;
    return images;
}

void bindEffectMaskImage(GLuint program, const std::string& name) {
    GLuint texture = 0;
    if (!name.empty()) {
        std::shared_ptr<const MaskBitmap> bitmap = MaskImages::instance().get(name);
        EffectMaskImage& entry = effectMaskImages()[name];
        const bool usable = bitmap && bitmap->width > 0 && bitmap->height > 0 && bitmap->coverage.size() == static_cast<size_t>(bitmap->width) * static_cast<size_t>(bitmap->height);
        if (usable && entry.bitmap != bitmap) {
            if (entry.texture == 0) {
                glGenTextures(1, &entry.texture);
            }
            glBindTexture(GL_TEXTURE_2D, entry.texture);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, bitmap->width, bitmap->height, 0, GL_RED, GL_UNSIGNED_BYTE, bitmap->coverage.data());
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_2D, 0);
            entry.bitmap = bitmap;
        }
        if (usable && entry.bitmap == bitmap) {
            texture = entry.texture;
        }
    }
    const GLint sampler = glGetUniformLocation(program, "uMaskImage");
    const GLint on = glGetUniformLocation(program, "uMaskOn");
    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D, texture);
    glActiveTexture(GL_TEXTURE0);
    if (sampler >= 0) {
        glUniform1i(sampler, 6);
    }
    if (on >= 0) {
        glUniform1f(on, texture != 0 ? 1.0f : 0.0f);
    }
}

struct DepthGpu {
    GLuint texture = 0;
    std::uint64_t sequence = 0;
    RenderTarget capture;
    ReadbackRing readback;
    double capturedAt = 0.0;
    std::vector<std::uint8_t> pixels;
    std::vector<float> values;
    std::vector<float> flipped;
    std::uint64_t capturedFrame = 0;
};

DepthGpu& depthGpu() {
    static DepthGpu gpu;
    return gpu;
}

void releaseDepthGpu() {
    DepthGpu& gpu = depthGpu();
    if (gpu.capture.fbo == 0 && gpu.texture == 0 && gpu.pixels.capacity() == 0) {
        return;
    }
    gpu.readback.release();
    gpu.capture.destroy();
    if (gpu.texture != 0) {
        glDeleteTextures(1, &gpu.texture);
        gpu.texture = 0;
    }
    std::vector<std::uint8_t>().swap(gpu.pixels);
    std::vector<float>().swap(gpu.values);
    std::vector<float>().swap(gpu.flipped);
    gpu.sequence = 0;
}

void serviceDepth() {
    depth::Estimator& estimator = depth::Estimator::instance();
    if (!estimator.enabled()) {
        releaseDepthGpu();
        return;
    }
    DepthGpu& gpu = depthGpu();
    if (gpu.readback.copyNext(gpu.pixels)) {
        estimator.submit(gpu.pixels.data(), depth::kInputSize, depth::kInputSize, gpu.capturedAt);
    }
}

void captureDepthInput(const RenderTarget& input, std::uint64_t frame) {
    depth::Estimator& estimator = depth::Estimator::instance();
    DepthGpu& gpu = depthGpu();
    if (!estimator.enabled() || gpu.capturedFrame == frame || input.fbo == 0) {
        return;
    }
    const double now = steadySeconds();
    if (now - gpu.capturedAt < 1.0 / static_cast<double>(std::max(estimator.rate(), 1)) || !estimator.wantsPicture(now)) {
        return;
    }
    gpu.capturedFrame = frame;
    if (gpu.capture.fbo == 0 && !gpu.capture.create(depth::kInputSize, depth::kInputSize)) {
        return;
    }
    if (!gpu.readback.prepare(depth::kInputSize, depth::kInputSize, false)) {
        return;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, input.fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, gpu.capture.fbo);
    glBlitFramebuffer(0, 0, input.width, input.height, 0, 0, depth::kInputSize, depth::kInputSize, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, gpu.capture.fbo);
    if (gpu.readback.readBoundFramebuffer(false)) {
        gpu.capturedAt = now;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void bindEffectDepth(GLuint program) {
    depth::Estimator& estimator = depth::Estimator::instance();
    DepthGpu& gpu = depthGpu();
    if (estimator.enabled() && estimator.latest(gpu.values, gpu.sequence) && gpu.values.size() == static_cast<std::size_t>(depth::kInputSize) * static_cast<std::size_t>(depth::kInputSize)) {
        const int size = depth::kInputSize;
        gpu.flipped.resize(gpu.values.size());
        for (int y = 0; y < size; ++y) {
            std::copy(gpu.values.begin() + static_cast<std::ptrdiff_t>(y) * size, gpu.values.begin() + static_cast<std::ptrdiff_t>(y + 1) * size, gpu.flipped.begin() + static_cast<std::ptrdiff_t>(size - 1 - y) * size);
        }
        if (gpu.texture == 0) {
            glGenTextures(1, &gpu.texture);
        }
        glBindTexture(GL_TEXTURE_2D, gpu.texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, size, size, 0, GL_RED, GL_FLOAT, gpu.flipped.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    const bool ready = estimator.enabled() && gpu.texture != 0;
    const GLint sampler = glGetUniformLocation(program, "uDepth");
    const GLint on = glGetUniformLocation(program, "uDepthOn");
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, ready ? gpu.texture : 0);
    glActiveTexture(GL_TEXTURE0);
    if (sampler >= 0) {
        glUniform1i(sampler, 5);
    }
    if (on >= 0) {
        glUniform1f(on, ready ? 1.0f : 0.0f);
    }
}

bool isDepthEffect(const std::string& name) {
    return name.rfind("Depth ", 0) == 0;
}

struct MaskBelowPass {
    GLuint program = 0;
    GLint held = -1;
    GLint mask = -1;
    GLint opacity = -1;
    bool failed = false;
    RenderTarget heldTarget;
    RenderTarget outTarget;
    std::uint64_t usedFrame = 0;
};

MaskBelowPass& maskBelowPass() {
    static MaskBelowPass pass;
    return pass;
}

bool ensureMaskBelowTargets(MaskBelowPass& pass, int width, int height) {
    if (pass.failed) {
        return false;
    }
    if (pass.program == 0) {
        static const char* kMaskBelowBody = R"glsl(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uHeld;
uniform sampler2D uMask;
uniform float uOpacity;
void main() {
    vec4 h = texture(uHeld, vUv);
    vec4 m = texture(uMask, vUv);
    vec3 c = clamp(m.a > 0.001 ? m.rgb / m.a : m.rgb, 0.0, 1.0);
    float lum = dot(c, vec3(0.2126, 0.7152, 0.0722)) * m.a;
    fragColor = h * mix(1.0, lum, clamp(uOpacity, 0.0, 1.0));
}
)glsl";
        std::string error;
        pass.program = buildProgram(clipVertexSource(), kMaskBelowBody, &error);
        if (pass.program == 0) {
            pass.failed = true;
            logLine("Mask for the layer below could not be built: " + error);
            return false;
        }
        pass.held = glGetUniformLocation(pass.program, "uHeld");
        pass.mask = glGetUniformLocation(pass.program, "uMask");
        pass.opacity = glGetUniformLocation(pass.program, "uOpacity");
    }
    for (RenderTarget* target : {&pass.heldTarget, &pass.outTarget}) {
        if (target->fbo == 0 || target->width != width || target->height != height) {
            target->destroy();
            if (!target->create(width, height)) {
                return false;
            }
        }
    }
    return true;
}

void bindEffectLut(GLuint program, const std::string& name, bool wait) {
    const EffectLut* lut = effectLutFor(name, wait);
    const GLint sampler = glGetUniformLocation(program, "uLut");
    const GLint on = glGetUniformLocation(program, "uLutOn");
    const GLint scale = glGetUniformLocation(program, "uLutScale");
    const GLint offset = glGetUniformLocation(program, "uLutOffset");
    glActiveTexture(GL_TEXTURE7);
    glBindTexture(GL_TEXTURE_3D, lut ? lut->texture : 0);
    glActiveTexture(GL_TEXTURE0);
    if (sampler >= 0) {
        glUniform1i(sampler, 7);
    }
    if (on >= 0) {
        glUniform1f(on, lut ? 1.0f : 0.0f);
    }
    if (lut && scale >= 0 && offset >= 0) {
        float s[3];
        float o[3];
        for (int i = 0; i < 3; ++i) {
            const float range = std::max(lut->domainMax[static_cast<size_t>(i)] - lut->domainMin[static_cast<size_t>(i)], 1e-6f);
            const float texels = static_cast<float>(lut->size);
            s[i] = (texels - 1.0f) / texels / range;
            o[i] = 0.5f / texels - lut->domainMin[static_cast<size_t>(i)] * s[i];
        }
        glUniform3f(scale, s[0], s[1], s[2]);
        glUniform3f(offset, o[0], o[1], o[2]);
    }
}

struct EffectText {
    GLuint texture = 0;
    float aspect = 1.0f;
    std::uint64_t used = 0;
};

std::unordered_map<std::string, EffectText>& effectTexts() {
    static std::unordered_map<std::string, EffectText> texts;
    return texts;
}

const text::FontFace* effectTextFont() {
    static text::FontFace face;
    static bool tried = false;
    if (!tried) {
        tried = true;
        text::FontEntry entry;
        std::string error;
        if (!text::resolveFont("Sans Bold", entry) || !text::loadFontFile(entry.path, face, error)) {
            if (text::resolveFont("", entry)) {
                text::loadFontFile(entry.path, face, error);
            }
        }
    }
    return face.loaded() ? &face : nullptr;
}

const EffectText* effectTextFor(const std::string& resource) {
    static std::uint64_t clock = 0;
    ++clock;
    const std::string key = text::effectTextLines(resource);
    if (key.empty()) {
        return nullptr;
    }
    auto& cache = effectTexts();
    auto found = cache.find(key);
    if (found != cache.end()) {
        found->second.used = clock;
        return found->second.texture ? &found->second : nullptr;
    }
    if (cache.size() >= 32) {
        auto oldest = cache.begin();
        for (auto it = cache.begin(); it != cache.end(); ++it) {
            if (it->second.used < oldest->second.used) {
                oldest = it;
            }
        }
        if (oldest->second.texture) {
            glDeleteTextures(1, &oldest->second.texture);
        }
        cache.erase(oldest);
    }
    EffectText& entry = cache[key];
    entry.used = clock;
    const text::FontFace* face = effectTextFont();
    text::TextBitmap bitmap;
    std::string error;
    if (face == nullptr || !text::renderTextBitmap(key, *face, static_cast<float>(text::kEffectTextPixels), bitmap, error) || bitmap.empty()) {
        return nullptr;
    }
    std::vector<std::uint8_t> flipped(bitmap.alpha.size());
    for (int y = 0; y < bitmap.height; ++y) {
        std::copy_n(bitmap.alpha.begin() + static_cast<std::ptrdiff_t>(y) * bitmap.width, bitmap.width, flipped.begin() + static_cast<std::ptrdiff_t>(bitmap.height - 1 - y) * bitmap.width);
    }
    glGenTextures(1, &entry.texture);
    glBindTexture(GL_TEXTURE_2D, entry.texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, bitmap.width, bitmap.height, 0, GL_RED, GL_UNSIGNED_BYTE, flipped.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    entry.aspect = static_cast<float>(bitmap.width) / static_cast<float>(bitmap.height);
    return &entry;
}

void bindEffectText(GLuint program, const std::string& resource) {
    const EffectText* entry = effectTextFor(resource);
    const GLint sampler = glGetUniformLocation(program, "uTextImage");
    const GLint on = glGetUniformLocation(program, "uTextOn");
    const GLint aspect = glGetUniformLocation(program, "uTextAspect");
    glActiveTexture(GL_TEXTURE7);
    glBindTexture(GL_TEXTURE_2D, entry ? entry->texture : 0);
    glActiveTexture(GL_TEXTURE0);
    if (sampler >= 0) {
        glUniform1i(sampler, 7);
    }
    if (on >= 0) {
        glUniform1f(on, entry ? 1.0f : 0.0f);
    }
    if (aspect >= 0) {
        glUniform1f(aspect, entry ? entry->aspect : 1.0f);
    }
}

std::string blendModeDefines() {
    return "const int kMaskMode = " + std::to_string(static_cast<int>(BlendModeCount)) + ";\n";
}

static_assert(TransitionShiftRgb == 15 && TransitionToWhite == 16 && TransitionCube == 17 && TransitionTwitch == 18 && TransitionMultiTask == 19, "the transition shader numbers the types");
static_assert(BlendColorBurn == 14 && BlendDifferenceI == 15 && BlendCut == 16 && BlendLumaKey == 17 && BlendLumaKeyI == 18 && BlendLumaIsAlpha == 19 && BlendDisplace == 20 && BlendMask50 == 21 && BlendRgb == 22 && BlendVideoBumper == 23, "the blend shader numbers the modes");

std::array<float, 4> channelsOff(const Layer& layer) {
    if (layer.activeColumn < 0 || layer.activeColumn >= kColumnCount) {
        return {0.0f, 0.0f, 0.0f, 0.0f};
    }
    const ClipTransport& t = layer.transport[static_cast<size_t>(layer.activeColumn)];
    return {t.redOff ? 1.0f : 0.0f, t.greenOff ? 1.0f : 0.0f, t.blueOff ? 1.0f : 0.0f, t.alphaOff ? 1.0f : (t.straightAlpha ? 2.0f : 0.0f)};
}

float videoOpacity(const Layer& layer, float opacity) {
    if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount && layer.transport[static_cast<size_t>(layer.activeColumn)].hideVideo) {
        return 0.0f;
    }
    return opacity;
}

int effectiveBlend(const Layer& layer) {
    if (layer.maskMode == MaskAllBelow) {
        return static_cast<int>(BlendModeCount);
    }
    if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount) {
        const int own = layer.transport[static_cast<size_t>(layer.activeColumn)].blend;
        if (own >= 0 && own < BlendModeCount) {
            return own;
        }
    }
    return layer.blend;
}

const char* kBlendFunctions = R"glsl(
uniform sampler2D uTex;
uniform sampler2D uBack;
uniform float uOpacity;
uniform int uMode;
uniform vec4 uGrade;

vec3 blendColors(vec3 b, vec3 s, int mode) {
    if (mode == 4) {
        return max(b - s, 0.0);
    }
    if (mode == 5) {
        return abs(b - s);
    }
    if (mode == 6) {
        return b + s - 2.0 * b * s;
    }
    if (mode == 7) {
        return mix(2.0 * b * s, 1.0 - 2.0 * (1.0 - b) * (1.0 - s), step(0.5, b));
    }
    if (mode == 8) {
        vec3 d = mix(((16.0 * b - 12.0) * b + 4.0) * b, sqrt(b), step(0.25, b));
        return mix(b - (1.0 - 2.0 * s) * b * (1.0 - b), b + (2.0 * s - 1.0) * (d - b), step(0.5, s));
    }
    if (mode == 9) {
        return mix(2.0 * b * s, 1.0 - 2.0 * (1.0 - b) * (1.0 - s), step(0.5, s));
    }
    if (mode == 10) {
        return max(b, s);
    }
    if (mode == 11) {
        return min(b, s);
    }
    if (mode == 12) {
        return b / max(1.0 - s, vec3(0.001));
    }
    if (mode == 13) {
        return max(b + s - 1.0, 0.0);
    }
    if (mode == 14) {
        return 1.0 - (1.0 - b) / max(s, vec3(0.001));
    }
    if (mode == 15) {
        return 1.0 - abs(b - s);
    }
    return s;
}

float nyrexLuma(vec3 c) {
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

vec3 nyrexLayerBlend(vec3 b, vec3 s, float a) {
    float op = uOpacity;
    float l = nyrexLuma(s);
    if (uMode == kMaskMode) {
        return mix(b, b * l * a, op);
    }
    if (uMode == 16) {
        return mix(b, s, step(0.5, op) * step(0.5, a));
    }
    if (uMode == 17) {
        float th = 1.0 - op;
        return mix(b, s, smoothstep(th - 0.02, th + 0.02, l) * a);
    }
    if (uMode == 18) {
        float th = op;
        return mix(b, s, (1.0 - smoothstep(th - 0.02, th + 0.02, l)) * a);
    }
    if (uMode == 19) {
        return mix(b, s, l * a * op);
    }
    if (uMode == 20) {
        vec2 q = clamp(vUv + vec2((l - 0.5) * 0.2 * op * a, 0.0), vec2(0.0), vec2(1.0));
        return clamp(texture(uBack, q).rgb, 0.0, 1.0);
    }
    if (uMode == 21) {
        vec3 masked = b * mix(1.0, l * a, min(op * 2.0, 1.0));
        return mix(masked, s, a * max(op * 2.0 - 1.0, 0.0));
    }
    if (uMode == 23) {
        vec2 g = vec2(dFdx(l), dFdy(l)) * 6.0;
        vec3 n = normalize(vec3(-g, 1.0));
        float sh = dot(n, normalize(vec3(-0.5, 0.6, 0.65)));
        vec3 bumped = clamp(b * (0.35 + 0.9 * sh) + pow(max(sh, 0.0), 24.0) * 0.5, 0.0, 1.0);
        return mix(b, bumped, op * a);
    }
    if (uMode == 22) {
        float k = op * 3.0;
        vec3 w = clamp(vec3(k, k - 1.0, k - 2.0), 0.0, 1.0) * a;
        return mix(b, s, w);
    }
    vec3 r = clamp(blendColors(b, s, uMode), 0.0, 1.0);
    return mix(b, r, op * a);
}

)glsl";

const char* kBlendMain = R"glsl(void main() {
    vec4 t = nyrexClipChannels(texture(uTex, nyrexFitUv(vUv))) * nyrexFitInside(nyrexFitUv(vUv));
    vec3 s = clamp(applyGrade(t.a > 0.001 ? t.rgb / t.a : t.rgb, uGrade), 0.0, 1.0);
    vec3 b = texture(uBack, vUv).rgb;
    fragColor = vec4(nyrexLayerBlend(b, s, t.a), 1.0);
}
)glsl";

constexpr int kClipListInstanceBase = 1 << 20;
constexpr int kClipListInstanceStride = 64;

const char* kRackMain = R"glsl(uniform float uTopAlpha;
vec3 nyrexRackBlend(vec3 b, vec3 s, float a) {
    float k = clamp(uOpacity, 0.0, 1.0) * a;
    if (uMode == 1) {
        return mix(b, clamp(b + s, 0.0, 1.0), k);
    }
    if (uMode == 2) {
        return mix(b, 1.0 - (1.0 - clamp(b, 0.0, 1.0)) * (1.0 - clamp(s, 0.0, 1.0)), k);
    }
    if (uMode == 3) {
        return mix(b, b * s, k);
    }
    return nyrexLayerBlend(b, s, a);
}
void main() {
    vec4 t = texture(uTex, vUv);
    vec4 bk = texture(uBack, vUv);
    if (uTopAlpha > 0.5) {
        vec3 s = t.a > 0.001 ? t.rgb / t.a : t.rgb;
        vec3 b = bk.a > 0.001 ? bk.rgb / bk.a : bk.rgb;
        vec3 r = nyrexRackBlend(b, s, t.a);
        float a = bk.a + t.a * clamp(uOpacity, 0.0, 1.0) * (1.0 - bk.a);
        fragColor = vec4(r * a, a);
        return;
    }
    vec3 r = nyrexRackBlend(bk.rgb, t.rgb, 1.0);
    fragColor = vec4(r, mix(bk.a, t.a, clamp(uOpacity, 0.0, 1.0)));
}
)glsl";

const char* kLinearDecode = R"glsl(
float decodeOne(float v) {
    v = max(v, 0.0);
    return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
}

vec3 decodeExtended(vec3 v) {
    return vec3(decodeOne(v.r), decodeOne(v.g), decodeOne(v.b));
}
)glsl";

const char* kLinearCompositeBody = R"glsl(
uniform sampler2D uTex;
uniform float uOpacity;
uniform int uMode;
uniform vec4 uGrade;
void main() {
    vec4 t = nyrexClipChannels(texture(uTex, nyrexFitUv(vUv))) * nyrexFitInside(nyrexFitUv(vUv));
    vec3 c = decodeExtended(applyGrade(t.a > 0.001 ? t.rgb / t.a : t.rgb, uGrade)) * t.a;
    if (uMode == 2) {
        fragColor = vec4(min(c * uOpacity, vec3(1.0)), 1.0);
    } else if (uMode == 3) {
        fragColor = vec4(vec3(1.0 - t.a * uOpacity) + c * uOpacity, 1.0);
    } else if (uMode == 1) {
        fragColor = vec4(c, uOpacity);
    } else {
        fragColor = vec4(c * uOpacity, t.a * uOpacity);
    }
}
)glsl";

const char* kLinearBlendMain = R"glsl(void main() {
    vec4 t = nyrexClipChannels(texture(uTex, nyrexFitUv(vUv))) * nyrexFitInside(nyrexFitUv(vUv));
    vec3 s = clamp(decodeExtended(applyGrade(t.a > 0.001 ? t.rgb / t.a : t.rgb, uGrade)), 0.0, 1.0);
    vec3 b = clamp(texture(uBack, vUv).rgb, 0.0, 1.0);
    fragColor = vec4(nyrexLayerBlend(b, s, t.a), 1.0);
}
)glsl";

const char* kLinearEncodeBody = R"glsl(
uniform sampler2D uTex;
uniform int uTone;
uniform float uPeak;
void main() {
    vec4 t = texture(uTex, vUv);
    float a = clamp(t.a, 0.0, 1.0);
    vec3 c = a > 0.001 ? max(t.rgb, vec3(0.0)) / a : vec3(0.0);
    if (uTone == 0) {
        c = min(c, vec3(1.0));
    } else {
        float y = dot(c, vec3(0.2126, 0.7152, 0.0722));
        if (y > 0.0) {
            float mapped = uTone == 2 ? cmToneFilmic(y, uPeak) : cmToneShoulder(y, uPeak);
            c *= mapped / y;
            float highest = max(c.r, max(c.g, c.b));
            if (highest > 1.0) {
                c /= highest;
            }
        } else {
            c = vec3(0.0);
        }
    }
    fragColor = vec4(cmLinearToDisplay(c, 0) * a, a);
}
)glsl";

const char* kFinalBody = R"glsl(
uniform sampler2D uTex;
uniform float uLevel;
uniform vec4 uGrade;
uniform float uKeepAlpha;
void main() {
    vec4 t = texture(uTex, vUv);
    if (uKeepAlpha > 0.5) {
        vec3 straight = applyGrade(t.a > 0.001 ? t.rgb / t.a : vec3(0.0), uGrade);
        fragColor = vec4(clamp(straight, 0.0, 1.0), clamp(t.a * uLevel, 0.0, 1.0));
    } else {
        vec3 c = applyGrade(t.rgb, uGrade);
        fragColor = vec4(clamp(c, 0.0, 1.0) * uLevel, 1.0);
    }
}
)glsl";

const char* kTransitionBody = R"glsl(
uniform sampler2D uA;
uniform sampler2D uB;
uniform float uP;
uniform int uType;
uniform float uAspect;
uniform float uTime;
const float PI = 3.14159265;

float h21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float vn(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(h21(i), h21(i + vec2(1.0, 0.0)), f.x), mix(h21(i + vec2(0.0, 1.0)), h21(i + vec2(1.0, 1.0)), f.x), f.y);
}

float fbm(vec2 p) {
    float s = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i) {
        s += vn(p) * a;
        p = p * 2.03 + 11.7;
        a *= 0.5;
    }
    return s / 0.9375;
}

mat2 rot(float a) {
    float c = cos(a);
    float s = sin(a);
    return mat2(c, -s, s, c);
}

vec2 mrep(vec2 q) {
    return 1.0 - abs(mod(q, 2.0) - 1.0);
}

float reveal(float x, float p, float w) {
    float thr = p * (1.0 + 2.0 * w) - w;
    return smoothstep(x - w, x + w, thr);
}

vec3 colA(vec2 uv) {
    return texture(uA, clamp(uv, 0.0, 1.0)).rgb;
}

vec3 colB(vec2 uv) {
    return texture(uB, clamp(uv, 0.0, 1.0)).rgb;
}

vec3 colAm(vec2 uv) {
    return texture(uA, mrep(uv)).rgb;
}

vec3 colBm(vec2 uv) {
    return texture(uB, mrep(uv)).rgb;
}

void main() {
    vec2 uv = vUv;
    float t = clamp(uP, 0.0, 1.0);
    float p = t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
    vec2 asp = vec2(uAspect, 1.0);
    vec3 c;
    if (uType == 1) {
        float n = fbm(uv * asp * 5.0 + vec2(0.0, uTime * 0.2));
        float m = reveal(n, p, 0.22);
        float edge = 4.0 * m * (1.0 - m);
        c = mix(colA(uv), colB(uv), m);
        c += vec3(1.0, 0.55, 0.18) * edge * edge * 0.55;
    } else if (uType == 2) {
        float za = 1.0 + p * 1.6;
        float zb = mix(0.45, 1.0, p);
        vec2 q = uv - 0.5;
        vec3 a = colAm(q / za + 0.5);
        vec3 b = colBm(q * zb + 0.5);
        float m = smoothstep(0.15, 0.85, p);
        c = mix(a, b, m);
    } else if (uType == 3) {
        float x = dot(uv - 0.5, normalize(vec2(1.0, 0.45))) * 0.78 + 0.5;
        float m = reveal(x, p, 0.14);
        c = mix(colA(uv), colB(uv), m);
    } else if (uType == 4) {
        float r = length((uv - 0.5) * asp) / (0.5 * length(asp));
        float m = reveal(r, p, 0.16);
        float ring = 4.0 * m * (1.0 - m);
        c = mix(colA(uv), colB(uv), m);
        c += vec3(0.35, 0.55, 1.0) * ring * ring * 0.4;
    } else if (uType == 5) {
        vec2 q = (uv - 0.5) * asp;
        float ang = 1.4;
        vec2 qa = rot(-p * ang) * q / (1.0 + p * 1.1);
        vec2 qb = rot((1.0 - p) * ang) * q * mix(0.55, 1.0, p);
        vec3 a = colAm(qa / asp + 0.5);
        vec3 b = colBm(qb / asp + 0.5);
        float m = smoothstep(0.2, 0.8, p);
        c = mix(a, b, m);
    } else if (uType == 6) {
        float edge = 1.0 - p;
        float soft = 0.02;
        float m = smoothstep(edge - soft, edge + soft, uv.x);
        vec3 a = colA(vec2(uv.x + p, uv.y));
        vec3 b = colB(vec2(uv.x - edge, uv.y));
        c = mix(a, b, m);
        c *= 1.0 - 0.35 * exp(-abs(uv.x - edge) * 14.0);
    } else if (uType == 7) {
        float k = sin(p * PI);
        float cells = mix(240.0, 14.0, k);
        vec2 g = vec2(cells * uAspect, cells);
        vec2 q = mix(uv, (floor(uv * g) + 0.5) / g, smoothstep(0.0, 0.15, k));
        c = mix(colA(q), colB(q), smoothstep(0.35, 0.65, p));
    } else if (uType == 8) {
        float k = sin(p * PI);
        float slot = floor(uTime * 20.0);
        float band = floor(uv.y * 28.0);
        float hit = step(1.0 - k * 0.9, h21(vec2(band, slot + 3.0)));
        float shift = (h21(vec2(band * 1.7, slot)) - 0.5) * 0.4 * k * hit;
        float d = 0.018 * k * (0.4 + hit);
        float useB = step(h21(vec2(band, 7.3)), p);
        vec2 q = uv + vec2(shift, 0.0);
        vec3 a = vec3(colA(q + vec2(d, 0.0)).r, colA(q).g, colA(q - vec2(d, 0.0)).b);
        vec3 b = vec3(colB(q + vec2(d, 0.0)).r, colB(q).g, colB(q - vec2(d, 0.0)).b);
        c = mix(a, b, useB);
    } else if (uType == 9) {
        float f = fract(uv.x * 12.0);
        float m = reveal(f, p, 0.04);
        float edge = 4.0 * m * (1.0 - m);
        c = mix(colA(uv), colB(uv), m) * (1.0 - 0.35 * edge);
    } else if (uType == 10) {
        vec2 d = (uv - 0.5) * asp;
        float r = length(d);
        float rr = r / (0.5 * length(asp));
        float m = reveal(rr, p, 0.25);
        float edge = 4.0 * m * (1.0 - m);
        vec2 dir = d / max(r, 0.001);
        vec2 q = uv + dir * sin(rr * 60.0 - p * 30.0) * 0.03 * edge / asp;
        c = mix(colAm(q), colBm(q), m);
    } else if (uType == 11) {
        float f = pow(sin(p * PI), 4.0);
        c = mix(colA(uv), colB(uv), smoothstep(0.42, 0.58, p));
        c = mix(c, vec3(1.0, 0.97, 0.9), f);
    } else if (uType == 12) {
        float rad = sin(p * PI) * 0.04;
        vec3 a = vec3(0.0);
        vec3 b = vec3(0.0);
        for (int i = 0; i < 16; ++i) {
            float f = (float(i) + 0.5) / 16.0;
            float ang = float(i) * 2.39996;
            vec2 o = vec2(cos(ang), sin(ang)) * sqrt(f) * rad / asp;
            a += colAm(uv + o);
            b += colBm(uv + o);
        }
        c = mix(a, b, smoothstep(0.35, 0.65, p)) / 16.0;
    } else if (uType == 13) {
        float n = 10.0;
        vec2 g = uv * vec2(n * uAspect, n);
        vec2 id = floor(g);
        vec2 f = fract(g) - 0.5;
        float delay = (id.x / (n * uAspect) + id.y / n) * 0.24 + h21(id) * 0.18;
        float local = clamp((p - delay) / 0.3, 0.0, 1.0);
        float s = abs(local * 2.0 - 1.0);
        float visible = smoothstep(0.5 * s + 0.004, 0.5 * s - 0.004, abs(f.x));
        vec3 tile = local < 0.5 ? colA(uv) : colB(uv);
        c = tile * mix(1.0, visible, step(0.0001, local) * step(local, 0.9999));
    } else if (uType == 14) {
        float k = sin(p * PI);
        vec2 cell = floor(uv * asp * 160.0);
        vec2 jit = (vec2(h21(cell), h21(cell + 9.0)) - 0.5) * 0.05 * k;
        float rad = 0.035 * k;
        vec3 a = vec3(0.0);
        vec3 b = vec3(0.0);
        for (int i = 0; i < 16; ++i) {
            float f = (float(i) + 0.5) / 16.0;
            float ang = float(i) * 2.39996;
            vec2 o = vec2(cos(ang), sin(ang)) * sqrt(f) * rad / asp + jit;
            a += colAm(uv + o);
            b += colBm(uv + o);
        }
        float m = reveal(fbm(uv * asp * 3.0), p, 0.3);
        c = mix(a, b, m) / 16.0;
        c = mix(c, vec3(dot(c, vec3(0.299, 0.587, 0.114)) * 0.6 + 0.55), k * 0.2) + vec3(0.1 * k);
    } else if (uType == 15) {
        float k = sin(p * PI);
        float d = 0.08 * k;
        float m = smoothstep(0.3, 0.7, p);
        vec3 a = vec3(colA(uv + vec2(d, 0.0)).r, colA(uv + vec2(0.0, d * 0.5)).g, colA(uv - vec2(d, 0.0)).b);
        vec3 b = vec3(colB(uv + vec2(d, 0.0)).r, colB(uv + vec2(0.0, d * 0.5)).g, colB(uv - vec2(d, 0.0)).b);
        c = mix(a, b, m);
    } else if (uType == 16) {
        c = p < 0.5 ? mix(colA(uv), vec3(1.0), p * 2.0) : mix(vec3(1.0), colB(uv), p * 2.0 - 1.0);
    } else if (uType == 17) {
        float th = p * PI * 0.5;
        float cs = cos(th);
        float sn = sin(th);
        float span = cs + sn;
        float shrink = 1.0 + 0.3 * sin(2.0 * th);
        float X = (uv.x - 0.5) * span * shrink;
        float y = (uv.y - 0.5) * shrink + 0.5;
        float seam = 0.5 * cs - 0.5 * sn;
        if (abs(X) > 0.5 * span || y < 0.0 || y > 1.0) {
            c = vec3(0.0);
        } else if (X < seam) {
            c = colA(vec2((X + 0.5 * sn) / max(cs, 0.0001) + 0.5, y)) * (0.45 + 0.55 * cs);
        } else {
            c = colB(vec2(0.5 - (0.5 * cs - X) / max(sn, 0.0001), y)) * (0.45 + 0.55 * sn);
        }
    } else if (uType == 18) {
        float k = sin(p * PI);
        float slot = floor(uTime * 24.0);
        vec2 jit = (vec2(h21(vec2(slot, 1.3)), h21(vec2(slot, 7.1))) - 0.5) * 0.12 * k;
        float zoom = 1.0 + (h21(vec2(slot, 4.4)) - 0.3) * 0.25 * k;
        vec2 q = (uv - 0.5) / zoom + 0.5 + jit;
        float useB = step(h21(vec2(slot, 9.9)), smoothstep(0.1, 0.9, p));
        c = mix(colA(q), colB(q), useB) * (1.0 + 0.4 * k * step(0.8, h21(vec2(slot, 2.2))));
    } else if (uType == 19) {
        float e = p * p * (3.0 - 2.0 * p);
        float s = 1.0 - 0.3 * sin(p * PI);
        c = vec3(0.0);
        for (int i = 0; i < 2; ++i) {
            float cx = i == 0 ? 0.5 - e * 1.15 : 0.5 + (1.0 - e) * 1.15;
            float tilt = clamp((cx - 0.5) * 1.6, -0.7, 0.7);
            vec2 l = vec2((uv.x - cx) / s + 0.5, uv.y);
            float ys = 1.0 + tilt * (l.x - 0.5);
            l.y = (l.y - 0.5) * ys + 0.5;
            if (l.x >= 0.0 && l.x <= 1.0 && l.y >= 0.0 && l.y <= 1.0) {
                vec3 card = i == 0 ? colA(l) : colB(l);
                c = card * (1.0 - abs(tilt) * 0.5);
            }
        }
    } else {
        c = mix(colA(uv), colB(uv), p);
    }
    fragColor = vec4(c, 1.0);
}
)glsl";

const char* kSpoutBody = R"glsl(
uniform sampler2D uTex;
uniform vec2 uFit;
uniform float uFlip;
void main() {
    vec2 p = (vUv - 0.5) * uFit + 0.5;
    vec2 inside = step(vec2(0.0), p) * step(p, vec2(1.0));
    vec2 s = vec2(p.x, mix(p.y, 1.0 - p.y, uFlip));
    fragColor = vec4(texture(uTex, s).rgb * inside.x * inside.y, 1.0);
}
)glsl";

const char* kMediaBody = R"glsl(
uniform sampler2D uTex;
uniform vec2 uFit;
uniform float uPremult;
uniform float uBackdrop;
uniform vec2 uTexScale;
uniform float uYcocg;
void main() {
    vec2 p = (vUv - 0.5) * uFit + 0.5;
    vec2 inside = step(vec2(0.0), p) * step(p, vec2(1.0));
    float mask = inside.x * inside.y;
    vec4 t = texture(uTex, vec2(p.x, 1.0 - p.y) * uTexScale);
    if (uYcocg > 0.5) {
        float k = t.z * (255.0 / 8.0) + 1.0;
        float co = (t.x - 0.50196) / k;
        float cg = (t.y - 0.50196) / k;
        t = vec4(t.w + co - cg, t.w + cg, t.w - co - cg, 1.0);
    }
    float a = t.a * mask;
    vec3 c = (uPremult > 0.5 ? t.rgb : t.rgb * t.a) * mask;
    if (uBackdrop > 0.5) {
        vec2 g = floor(vUv * vec2(16.0, 9.0));
        vec3 back = mix(vec3(0.10), vec3(0.16), mod(g.x + g.y, 2.0));
        fragColor = vec4(c + back * (1.0 - a), 1.0);
    } else {
        fragColor = vec4(c, a);
    }
}
)glsl";

const char* kThumbBody = R"glsl(
uniform sampler2D uTex;
uniform vec2 uTexel;
void main() {
    vec3 acc = vec3(0.0);
    for (int j = 0; j < 4; ++j) {
        for (int i = 0; i < 4; ++i) {
            vec2 o = (vec2(float(i), float(j)) - 1.5) * 3.0 * uTexel;
            acc += texture(uTex, vUv + o).rgb;
        }
    }
    fragColor = vec4(acc / 16.0, 1.0);
}
)glsl";

void applyBlend(int mode) {
    switch (mode) {
    case BlendAdd:
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        break;
    case BlendScreen:
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_COLOR);
        break;
    case BlendMultiply:
        glBlendFunc(GL_DST_COLOR, GL_ZERO);
        break;
    default:
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        break;
    }
}

constexpr unsigned long long kHiddenPreviewInterval = 8;

bool chainHasFeedback(const EffectChain& slots) {
    const std::vector<EffectDef>& library = effectLibrary();
    for (const EffectSlot& slot : slots) {
        if (slot.enabled && slot.effect >= 0 && slot.effect < static_cast<int>(library.size()) && library[static_cast<size_t>(slot.effect)].usesPrevious) {
            return true;
        }
    }
    return false;
}

void clearTarget(const RenderTarget& target) {
    target.bind();
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

}

bool Engine::buildPrograms() {
    std::string error;

    const std::string grade = gradeGlsl();
    composite_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + grade + kChannelsGlsl + kCompositeBody, &error);
    if (!composite_.id) {
        logLine("Composite shader failed: " + error);
        return false;
    }
    composite_.tex = glGetUniformLocation(composite_.id, "uTex");
    composite_.opacity = glGetUniformLocation(composite_.id, "uOpacity");
    composite_.mode = glGetUniformLocation(composite_.id, "uMode");
    composite_.grade = glGetUniformLocation(composite_.id, "uGrade");

    error.clear();
    blend_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + grade + kChannelsGlsl + blendModeDefines() + kBlendFunctions + kBlendMain, &error);
    if (!blend_.id) {
        logLine("Blend shader failed: " + error);
        return false;
    }
    blend_.tex = glGetUniformLocation(blend_.id, "uTex");
    blend_.back = glGetUniformLocation(blend_.id, "uBack");
    blend_.opacity = glGetUniformLocation(blend_.id, "uOpacity");
    blend_.mode = glGetUniformLocation(blend_.id, "uMode");
    blend_.grade = glGetUniformLocation(blend_.id, "uGrade");

    error.clear();
    rack_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + grade + kChannelsGlsl + blendModeDefines() + kBlendFunctions + kRackMain, &error);
    if (!rack_.id) {
        logLine("Rack shader failed: " + error);
        return false;
    }
    rack_.tex = glGetUniformLocation(rack_.id, "uTex");
    rack_.back = glGetUniformLocation(rack_.id, "uBack");
    rack_.opacity = glGetUniformLocation(rack_.id, "uOpacity");
    rack_.mode = glGetUniformLocation(rack_.id, "uMode");

    error.clear();
    mix_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + grade + kChannelsGlsl + blendModeDefines() + kBlendFunctions + kMixBody, &error);
    if (!mix_.id) {
        logLine("Mix shader failed: " + error);
        return false;
    }
    mix_.neutral = glGetUniformLocation(mix_.id, "uNeutral");
    mix_.a = glGetUniformLocation(mix_.id, "uA");
    mix_.b = glGetUniformLocation(mix_.id, "uB");
    mix_.gains = glGetUniformLocation(mix_.id, "uGains");
    mix_.neutralOn = glGetUniformLocation(mix_.id, "uNeutralOn");
    mix_.neutralBelow = glGetUniformLocation(mix_.id, "uNeutralBelow");
    mix_.crossMode = glGetUniformLocation(mix_.id, "uCrossMode");
    mix_.crossPos = glGetUniformLocation(mix_.id, "uCrossPos");
    mix_.background = glGetUniformLocation(mix_.id, "uBackground");

    error.clear();
    transform_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + kTransformBody, &error);
    if (!transform_.id) {
        logLine("Transform shader failed: " + error);
        return false;
    }
    transform_.tex = glGetUniformLocation(transform_.id, "uTex");
    transform_.mask = glGetUniformLocation(transform_.id, "uMask");
    transform_.maskOn = glGetUniformLocation(transform_.id, "uMaskOn");
    transform_.canvas = glGetUniformLocation(transform_.id, "uCanvas");
    transform_.inverse = glGetUniformLocation(transform_.id, "uInverse");
    transform_.anchor = glGetUniformLocation(transform_.id, "uAnchor");
    transform_.origin = glGetUniformLocation(transform_.id, "uOrigin");
    transform_.rect = glGetUniformLocation(transform_.id, "uRect");
    transform_.extent = glGetUniformLocation(transform_.id, "uExtent");
    transform_.mirror = glGetUniformLocation(transform_.id, "uMirror");
    transform_.sliceMode = glGetUniformLocation(transform_.id, "uSliceMode");

    error.clear();
    final_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + grade + kFinalBody, &error);
    if (!final_.id) {
        logLine("Final shader failed: " + error);
        return false;
    }
    final_.tex = glGetUniformLocation(final_.id, "uTex");
    final_.level = glGetUniformLocation(final_.id, "uLevel");
    final_.grade = glGetUniformLocation(final_.id, "uGrade");
    final_.keepAlpha = glGetUniformLocation(final_.id, "uKeepAlpha");

    error.clear();
    transition_program_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + kTransitionBody, &error);
    if (!transition_program_.id) {
        logLine("Transition shader failed: " + error);
        return false;
    }
    transition_program_.a = glGetUniformLocation(transition_program_.id, "uA");
    transition_program_.b = glGetUniformLocation(transition_program_.id, "uB");
    transition_program_.progress = glGetUniformLocation(transition_program_.id, "uP");
    transition_program_.type = glGetUniformLocation(transition_program_.id, "uType");
    transition_program_.aspect = glGetUniformLocation(transition_program_.id, "uAspect");
    transition_program_.time = glGetUniformLocation(transition_program_.id, "uTime");

    error.clear();
    thumb_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + kThumbBody, &error);
    if (!thumb_.id) {
        logLine("Thumbnail shader failed: " + error);
        return false;
    }
    thumb_.tex = glGetUniformLocation(thumb_.id, "uTex");
    thumb_.texel = glGetUniformLocation(thumb_.id, "uTexel");

    error.clear();
    spoutProgram_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + kSpoutBody, &error);
    if (!spoutProgram_.id) {
        logLine("Spout shader failed: " + error);
        return false;
    }
    spoutProgram_.tex = glGetUniformLocation(spoutProgram_.id, "uTex");
    spoutProgram_.fit = glGetUniformLocation(spoutProgram_.id, "uFit");
    spoutProgram_.flip = glGetUniformLocation(spoutProgram_.id, "uFlip");
    spoutLastUse_.fill(-1.0e9);

    error.clear();
    mediaProgram_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + kMediaBody, &error);
    if (!mediaProgram_.id) {
        logLine("Media shader failed: " + error);
        return false;
    }
    mediaProgram_.tex = glGetUniformLocation(mediaProgram_.id, "uTex");
    mediaProgram_.fit = glGetUniformLocation(mediaProgram_.id, "uFit");
    mediaProgram_.premult = glGetUniformLocation(mediaProgram_.id, "uPremult");
    mediaProgram_.backdrop = glGetUniformLocation(mediaProgram_.id, "uBackdrop");
    mediaProgram_.texScale = glGetUniformLocation(mediaProgram_.id, "uTexScale");
    mediaProgram_.ycocg = glGetUniformLocation(mediaProgram_.id, "uYcocg");

    clips_.assign(clipLibrary().size(), ClipProgram{});
    effects_.assign(effectLibrary().size(), EffectProgram{});

    scenes_.clear();
    scenes_.resize(clipLibrary().size());
    for (size_t i = 0; i < scenes_.size(); ++i) {
        scenes_[i] = makeScene(clipLibrary()[i]);
    }
    if (!sceneRenderer_.init()) {
        logLine("3D clips are unavailable");
    }
    media_.clear();
    freshMedia_.clear();
    media_.resize(clipLibrary().size());
    for (size_t i = 0; i < media_.size(); ++i) {
        media_[i] = makeMedia(clipLibrary()[i]);
    }
    generators_.clear();
    generators_.resize(clipLibrary().size());
    for (size_t i = 0; i < generators_.size(); ++i) {
        generators_[i] = makeGenerator(clipLibrary()[i]);
    }
    return true;
}

VideoOptions Engine::videoOptions() const {
    VideoOptions options;
    options.mode = videoMode_;
    options.gpu = videoGpuChoice_;
    options.gpuConversion = gpuConversion_ && videoGpu_.caps().conversion;
    options.compressedTextures = videoGpu_.caps().compressedTextures;
    options.hapDirect = hapDirect_ && videoGpu_.caps().compressedTextures;
    options.zeroCopy = zeroCopy_;
    return options;
}

void Engine::setVideoZeroCopy(bool on) {
    if (on == zeroCopy_) {
        return;
    }
    zeroCopy_ = on;
    const VideoOptions options = videoOptions();
    for (std::unique_ptr<MediaPlayer>& player : media_) {
        if (!player || !player->isVideo()) {
            continue;
        }
        player->setVideoOptions(options);
        if (player->state() != MediaState::Idle) {
            player->release();
        }
    }
}

std::vector<const MediaPlayer*> Engine::activeVideos() const {
    std::vector<const MediaPlayer*> result;
    for (const std::unique_ptr<MediaPlayer>& player : media_) {
        if (player && player->isVideo() && player->state() == MediaState::Ready) {
            result.push_back(player.get());
        }
    }
    return result;
}

void Engine::setVideoSettings(VideoDecodeMode mode, bool hapDirect, bool gpuConversion, const std::string& gpu) {
    if (mode == videoMode_ && hapDirect == hapDirect_ && gpuConversion == gpuConversion_ && gpu == videoGpuChoice_) {
        return;
    }
    videoMode_ = mode;
    videoGpuChoice_ = gpu;
    hapDirect_ = hapDirect;
    gpuConversion_ = gpuConversion;
    const VideoOptions options = videoOptions();
    for (std::unique_ptr<MediaPlayer>& player : media_) {
        if (!player || !player->isVideo()) {
            continue;
        }
        player->setVideoOptions(options);
        if (player->state() != MediaState::Idle) {
            player->release();
        }
    }
}

void Engine::setFlowSettings(const flow::Settings& settings) {
    const flow::Settings next = flow::sanitised(settings);
    if (next == flowSettings_) {
        return;
    }
    flowSettings_ = next;
    flow::globalBudget().setLimit(static_cast<std::uint64_t>(next.budgetMb) * 1024ull * 1024ull);
    for (std::unique_ptr<MediaPlayer>& player : media_) {
        if (player && player->isVideo()) {
            player->setFlowSettings(next);
        }
    }
}

std::unique_ptr<MediaPlayer> Engine::makeMedia(const ClipDef& def) {
    if (def.kind == ClipKind::ImageFile || def.kind == ClipKind::VideoFile) {
        const bool video = def.kind == ClipKind::VideoFile;
        std::unique_ptr<MediaPlayer> player = std::make_unique<MediaPlayer>(def.name, def.path, video, video ? &videoGpu_ : nullptr, videoOptions());
        if (video) {
            player->setFlowSettings(flowSettings_);
            player->setMemoryProbe([this]() { return measureDriverMemory(); });
        }
        return player;
    }
    return nullptr;
}

std::unique_ptr<GeneratorPlayer> Engine::makeGenerator(const ClipDef& def) const {
    if (def.kind == ClipKind::TextFile) {
        return std::make_unique<TextPlayer>(def.name, generatorStem(def));
    }
    if (def.kind == ClipKind::ParticleClip) {
        auto player = std::make_unique<ParticlePlayer>(def.name, generatorStem(def), def.path.empty(), particleLimit_);
        player->setGpu(gpuParticles_);
        return player;
    }
    return nullptr;
}

std::unique_ptr<ScenePlayer> Engine::makeScene(const ClipDef& def) const {
    if (def.kind == ClipKind::BuiltinScene) {
        const size_t sceneIndex = static_cast<size_t>(def.sceneIndex);
        return std::make_unique<ScenePlayer>(def.name, [sceneIndex](const GltfLimits&) {
            GltfResult result;
            result.scene = builtinScenes()[sceneIndex].build();
            result.ok = true;
            return result;
        });
    }
    if (def.kind == ClipKind::ScenePack) {
        const std::string path = def.path;
        return std::make_unique<ScenePlayer>(def.name, [path](const GltfLimits& limits) {
            GltfResult result;
            ScenePack pack;
            if (!readScenePackFile(pathFromUtf8(path), pack, result.error)) {
                return result;
            }
            AssetSource source({pathFromUtf8(modelDirectory()), pathFromUtf8(texturesDirectory()), pathFromUtf8(shaderDirectory())}, std::make_shared<ScenePack>(pack));
            return buildSceneFromDoc(pack.doc, source.assets(), limits);
        });
    }
    if (def.kind == ClipKind::ModelFile) {
        const std::string path = def.path;
        return std::make_unique<ScenePlayer>(def.name, [path](const GltfLimits& limits) { return loadGltfFile(std::filesystem::path(std::u8string(path.begin(), path.end())), limits); });
    }
    return nullptr;
}

void Engine::reloadShaderClips(const std::vector<size_t>& indices) {
    for (size_t index : indices) {
        if (index >= clips_.size()) {
            continue;
        }
        releaseClipProgram(clips_[index]);
        clips_[index] = ClipProgram{};
        forgetPrepared(ProgramKind::Clip, std::to_string(index));
        clearShaderStates(static_cast<int>(index));
        if (std::find(reloadThumbs_.begin(), reloadThumbs_.end(), index) == reloadThumbs_.end()) {
            reloadThumbs_.push_back(index);
        }
    }
}

void Engine::syncEffects() {
    const size_t size = effectLibrary().size();
    if (effects_.size() < size) {
        effects_.resize(size);
    }
}

void Engine::reloadNodeEffects(const std::vector<size_t>& indices) {
    const std::vector<EffectDef>& library = effectLibrary();
    for (size_t index : indices) {
        if (index >= effects_.size() || index >= library.size()) {
            continue;
        }
        if (!library[index].error.empty() && (effects_[index].id || !effects_[index].passes.empty())) {
            continue;
        }
        if (effects_[index].id) {
            glDeleteProgram(effects_[index].id);
        }
        for (const PassProgram& pass : effects_[index].passes) {
            glDeleteProgram(pass.id);
        }
        effects_[index] = EffectProgram{};
        forgetPrepared(ProgramKind::Effect, std::to_string(index));
        clearShaderStates(kEffectStateBase + static_cast<int>(index));
    }
}

std::string Engine::effectError(int effect) const {
    const std::vector<EffectDef>& library = effectLibrary();
    if (effect < 0 || static_cast<size_t>(effect) >= library.size()) {
        return std::string();
    }
    if (!library[static_cast<size_t>(effect)].error.empty()) {
        return library[static_cast<size_t>(effect)].error;
    }
    if (static_cast<size_t>(effect) < effects_.size()) {
        return effects_[static_cast<size_t>(effect)].error;
    }
    return std::string();
}

int Engine::checkNodeCatalogue(std::string& report) {
    int failed = 0;
    const auto test = [&](const GraphDocument& graph, const std::string& label) {
        if (graph.mode == GraphMode::Transition) {
            const CompiledTransition made = compileTransitionGraph(graph, "Catalogue");
            if (!made.ok) {
                ++failed;
                report += "node transition " + label + ": " + made.firstError() + "\n";
                return;
            }
            const ShaderSource prepared = prepareShaderSource(made.source);
            if (!prepared.ok || !prepared.plan) {
                ++failed;
                report += "node transition " + label + ": " + prepared.error + "\n";
                return;
            }
            std::vector<PassProgram> passes;
            std::string errors;
            if (!buildPlanPasses(*prepared.plan, false, label, passes, errors)) {
                ++failed;
                report += "node transition " + label + ": " + errors + "\n";
                return;
            }
            for (const PassProgram& pass : passes) {
                glDeleteProgram(pass.id);
            }
            return;
        }
        const CompiledGraph compiled = compileGraph(graph);
        if (!compiled.ok) {
            ++failed;
            report += "node graph " + label + ": " + compiled.firstError() + "\n";
            return;
        }
        if (!compiled.shaderFile.empty()) {
            const ShaderSource prepared = prepareShaderSource(compiled.shaderFile);
            if (!prepared.ok || !prepared.plan) {
                ++failed;
                report += "node graph " + label + ": " + prepared.error + "\n";
                return;
            }
            std::vector<PassProgram> passes;
            std::string errors;
            if (!buildPlanPasses(*prepared.plan, false, label, passes, errors)) {
                ++failed;
                report += "node graph " + label + ": " + errors + "\n";
                return;
            }
            for (const PassProgram& pass : passes) {
                glDeleteProgram(pass.id);
            }
            return;
        }
        std::string error;
        const GLuint program = buildProgram(clipVertexSource(), graph.mode == GraphMode::Mixer ? assembleMixerSource(compiled.glsl) : assembleEffectSource(compiled.glsl), &error);
        if (!program) {
            ++failed;
            report += "node graph " + label + ": " + error + "\n";
            return;
        }
        glDeleteProgram(program);
    };
    int graphs = 0;
    for (const NodeSpec& spec : nodeCatalogue()) {
        for (const GraphDocument& graph : catalogueGraphs(spec)) {
            test(graph, graph.name);
            ++graphs;
        }
    }
    for (const ExampleGraph& example : exampleGraphs()) {
        test(example.build(), example.name);
        ++graphs;
    }
    logLine("Node catalogue: " + std::to_string(graphs) + " graphs compiled, " + std::to_string(failed) + " failed");
    return failed;
}

std::string Engine::clipError(int clip) const {
    if (clip < 0 || static_cast<size_t>(clip) >= clips_.size()) {
        return std::string();
    }
    const ClipDef& def = clipLibrary()[static_cast<size_t>(clip)];
    if (!def.error.empty()) {
        return def.error;
    }
    if (static_cast<size_t>(clip) < generators_.size() && generators_[static_cast<size_t>(clip)]) {
        const std::string& own = generators_[static_cast<size_t>(clip)]->error();
        if (own.empty() && generatorGl_.failed()) {
            return generatorGl_.failure();
        }
        return own;
    }
    return clips_[static_cast<size_t>(clip)].error;
}

int Engine::playingFaults(std::vector<std::string>* names) {
    int faults = 0;
    for (const Layer& layer : comp.layers) {
        if (layer.activeColumn < 0 || layer.activeColumn >= static_cast<int>(kColumnCount)) {
            continue;
        }
        const int clip = layer.cells[static_cast<size_t>(layer.activeColumn)];
        if (clip < 0 || static_cast<size_t>(clip) >= clips_.size()) {
            continue;
        }
        bool failed = false;
        if (isMediaClip(clip)) {
            const MediaPlayer* player = mediaPlayer(clip);
            failed = player != nullptr && player->state() == MediaState::Failed;
        } else {
            failed = !clipError(clip).empty();
        }
        if (failed) {
            ++faults;
            if (names != nullptr) {
                names->push_back(clipLibrary()[static_cast<size_t>(clip)].name);
            }
        }
    }
    return faults;
}

std::string Engine::shaderRuntimeError(int clip) const {
    if (clip < 0 || static_cast<size_t>(clip) >= clips_.size()) {
        return std::string();
    }
    return clips_[static_cast<size_t>(clip)].runtimeError;
}

std::string Engine::shaderNote(int clip) const {
    if (clip < 0 || static_cast<size_t>(clip) >= clips_.size()) {
        return std::string();
    }
    return clips_[static_cast<size_t>(clip)].note;
}

void Engine::setShaderBufferBudget(unsigned long long bytes) {
    shaderBudget_ = bytes;
    playground_.state.destroy();
    playground_.restart = true;
    for (auto& entry : shaderStates_) {
        entry.second.destroy();
    }
    shaderStates_.clear();
}

size_t Engine::shaderBufferBytes() const {
    size_t total = playground_.state.bytes();
    for (const auto& entry : shaderStates_) {
        total += entry.second.bytes();
    }
    return total;
}

void Engine::syncLibrary() {
    const std::vector<ClipDef>& library = clipLibrary();
    const size_t before = clips_.size();
    for (const size_t index : takeResolvedClips()) {
        if (index < before && index < media_.size() && index < library.size()) {
            std::unique_ptr<MediaPlayer> fresh = makeMedia(library[index]);
            if (fresh && media_[index] && media_[index]->state() == MediaState::Ready && clipOnScreen(static_cast<int>(index))) {
                freshMedia_[index] = FreshMedia{std::move(fresh)};
                continue;
            }
            freshMedia_.erase(index);
            loopTwins_.erase(static_cast<int>(index));
            media_[index] = std::move(fresh);
            if (media_[index]) {
                deferredMediaThumbs_.push_back(index);
            }
        }
    }
    if (library.size() <= before) {
        return;
    }
    clips_.resize(library.size());
    scenes_.resize(library.size());
    media_.resize(library.size());
    generators_.resize(library.size());
    clipThumbs_.resize(library.size());
    for (size_t i = before; i < library.size(); ++i) {
        clipThumbs_[i].create(kThumbWidth, kThumbHeight);
        scenes_[i] = makeScene(library[i]);
        media_[i] = makeMedia(library[i]);
        generators_[i] = makeGenerator(library[i]);
        if (media_[i]) {
            deferredMediaThumbs_.push_back(i);
        }
        if (library[i].kind == ClipKind::ScenePack) {
            deferredThumbs_.push_back(i);
        }
    }
}

bool Engine::isMediaClip(int clip) const {
    return clip >= 0 && static_cast<size_t>(clip) < media_.size() && media_[static_cast<size_t>(clip)];
}

MediaPlayer* Engine::mediaPlayer(int clip) {
    return isMediaClip(clip) ? media_[static_cast<size_t>(clip)].get() : nullptr;
}

int Engine::loadedMediaCount() const {
    int count = 0;
    for (const std::unique_ptr<MediaPlayer>& player : media_) {
        if (player && player->state() == MediaState::Ready) {
            ++count;
        }
    }
    return count;
}

bool Engine::ensureMedia(size_t index, bool urgent) {
    if (index >= media_.size() || !media_[index]) {
        return false;
    }
    MediaPlayer& player = *media_[index];
    player.touch();
    player.setExactFrames(offline_);
    if (player.poll(urgent) != MediaState::Ready) {
        return false;
    }
    if (!player.update(player.lastClock())) {
        return false;
    }
    if (!player.thumbnailDone && !offline_) {
        renderMediaThumbnail(index);
    }
    return true;
}

void Engine::renderMediaThumbnail(size_t index) {
    MediaPlayer& player = *media_[index];
    player.thumbnailDone = true;
    if (index >= clipThumbs_.size() || !clipThumbs_[index].fbo) {
        return;
    }
    clipThumbs_[index].bind();
    glDisable(GL_BLEND);
    drawMedia(player, 1.0f, true, player.lastClock());
}

bool Engine::drawMedia(MediaPlayer& player, float scale, bool backdrop, double clock, const ClipPlayback* playback, FitMode fit) {
    glClearColor(0.0f, 0.0f, 0.0f, backdrop ? 1.0f : 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (playback != nullptr) {
        player.setPlayback(*playback);
    }
    if (!player.update(clock, beat_) || player.texture() == 0 || player.width() <= 0 || player.height() <= 0) {
        return false;
    }
    drawMediaQuad(player, scale, backdrop, fit);
    return true;
}

void Engine::drawMediaQuad(MediaPlayer& player, float scale, bool backdrop, FitMode fit) {
    const float zoom = std::max(scale, 0.05f);
    glUseProgram(mediaProgram_.id);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, player.texture());
    glUniform1i(mediaProgram_.tex, 0);
    const std::array<float, 2> fitted = fitVector(fit, static_cast<float>(player.width()), static_cast<float>(player.height()), static_cast<float>(out_.width), static_cast<float>(out_.height));
    glUniform2f(mediaProgram_.fit, fitted[0] / zoom, fitted[1] / zoom);
    glUniform1f(mediaProgram_.premult, player.premultiplied() ? 1.0f : 0.0f);
    glUniform1f(mediaProgram_.backdrop, backdrop ? 1.0f : 0.0f);
    glUniform2f(mediaProgram_.texScale, player.scaleX(), player.scaleY());
    glUniform1f(mediaProgram_.ycocg, player.ycocg() ? 1.0f : 0.0f);
    triangle_.draw();
    glBindTexture(GL_TEXTURE_2D, 0);
}

bool Engine::drawMediaOver(MediaPlayer& player, float scale, double clock, const ClipPlayback& playback, FitMode fit, float weight) {
    player.setPlayback(playback);
    if (!player.update(clock, beat_) || player.texture() == 0 || player.width() <= 0 || player.height() <= 0) {
        return false;
    }
    GLint srcRgb = GL_ONE;
    GLint dstRgb = GL_ZERO;
    GLint srcAlpha = GL_ONE;
    GLint dstAlpha = GL_ZERO;
    glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
    const GLboolean wasBlending = glIsEnabled(GL_BLEND);
    glEnable(GL_BLEND);
    glBlendColor(0.0f, 0.0f, 0.0f, std::clamp(weight, 0.0f, 1.0f));
    glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
    drawMediaQuad(player, scale, false, fit);
    glBlendFuncSeparate(static_cast<GLenum>(srcRgb), static_cast<GLenum>(dstRgb), static_cast<GLenum>(srcAlpha), static_cast<GLenum>(dstAlpha));
    if (!wasBlending) {
        glDisable(GL_BLEND);
    }
    return true;
}

void Engine::drawLoopFade(int clipIndex, const ClipDef& def, const ClipPlayback& playback, float scale, double clock, FitMode fit) {
    MediaPlayer* primary = media_[static_cast<size_t>(clipIndex)].get();
    if (primary == nullptr || !primary->isVideo() || !primary->controllable()) {
        return;
    }
    LoopTwin& twin = loopTwins_[clipIndex];
    twin.lastUsed = time_;
    if (twin.player && twin.player->path() != primary->path()) {
        twin.player.reset();
        twin.state = LoopFadeState{};
    }
    if (!twin.player) {
        twin.player = makeMedia(def);
        twin.state = LoopFadeState{};
        if (!twin.player) {
            return;
        }
        twin.player->setExactFrames(true);
    }
    twin.player->poll();
    if (twin.player->state() != MediaState::Ready) {
        twin.state = LoopFadeState{};
        return;
    }
    const Playhead& head = primary->playhead();
    const PlayRange range{head.in(), head.out()};
    const LoopFadeStep step = stepLoopFade(twin.state, playback, range, primary->position());
    if (!step.active) {
        return;
    }
    if (step.startTwin) {
        twin.player->setPlayback(playback);
        twin.player->scrubTo(step.twinStart);
    }
    if (step.swap) {
        if (drawMedia(*twin.player, scale, false, clock, &playback, fit)) {
            std::swap(media_[static_cast<size_t>(clipIndex)], twin.player);
            ++loopFadeSwaps_;
        }
        return;
    }
    if (twin.state.twinActive) {
        drawMediaOver(*twin.player, scale, clock, playback, fit, step.weight);
    }
}

Engine::ClipListCache& Engine::clipListOf(int clipIndex, const ClipDef& def) {
    ClipListCache& cache = clipLists_[clipIndex];
    if (cache.path != def.path || cache.stamp != def.stamp) {
        cache = ClipListCache{};
        cache.path = def.path;
        cache.stamp = def.stamp;
        std::string text;
        std::string error;
        if (gen::readLimited(pathFromUtf8(def.path), text, error)) {
            cliplist::fromJson(text, cache.doc, error);
        }
        cache.resolvedFrame = 0;
    }
    if (cache.resolvedFrame == 0 || frameId_ - cache.resolvedFrame > 120) {
        cache.clips.assign(cache.doc.items.size(), -1);
        for (size_t i = 0; i < cache.doc.items.size(); ++i) {
            const int found = clipIndexByName(cache.doc.items[i].clip);
            if (found >= 0 && found < static_cast<int>(clipLibrary().size())) {
                const ClipKind kind = clipLibrary()[static_cast<size_t>(found)].kind;
                if (kind != ClipKind::Sequence && kind != ClipKind::Stack && kind != ClipKind::AudioFile) {
                    cache.clips[i] = found;
                }
            }
        }
        cache.resolvedFrame = std::max<unsigned long long>(frameId_, 1);
    }
    return cache;
}

void Engine::drawClipList(int clipIndex, const ClipDef& def, int instance, const Layer& source, float scale, double clock, const RenderTarget& target, FitMode fit) {
    target.bind();
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (clipListDepth_ > 0) {
        return;
    }
    ClipListCache& cache = clipListOf(clipIndex, def);
    if (cache.doc.items.empty()) {
        return;
    }
    const double bpm = std::max(static_cast<double>(comp.bpm), 1.0);
    const ClipPlayback plain;
    const auto itemInstance = [instance, &cache](size_t item) {
        const int clip = item < cache.clips.size() ? cache.clips[item] : -1;
        if (clip >= 0 && clipLibrary()[static_cast<size_t>(clip)].isRoute()) {
            return instance;
        }
        return kClipListInstanceBase + std::max(instance, 0) * kClipListInstanceStride + static_cast<int>(item % static_cast<size_t>(kClipListInstanceStride));
    };
    ++clipListDepth_;
    if (def.kind == ClipKind::Sequence) {
        std::vector<double> lengths(cache.doc.items.size(), 0.0);
        for (size_t i = 0; i < cache.doc.items.size(); ++i) {
            double beats = cache.doc.items[i].beats;
            const int clip = cache.clips[i];
            if (beats <= 0.0f && clip >= 0 && media_[static_cast<size_t>(clip)] && media_[static_cast<size_t>(clip)]->controllable()) {
                beats = media_[static_cast<size_t>(clip)]->videoInfo().duration * bpm / 60.0;
            }
            lengths[i] = clip >= 0 ? (beats > 0.0 ? beats : 16.0) : 0.0;
        }
        const cliplist::Pick pick = cliplist::pickSequence(lengths, std::max(clock, 0.0) * bpm / 60.0);
        clipListItem_ = pick.item;
        if (pick.item >= 0 && cache.clips[static_cast<size_t>(pick.item)] >= 0 && ensureClip(static_cast<size_t>(cache.clips[static_cast<size_t>(pick.item)]))) {
            drawLayerSource(cache.clips[static_cast<size_t>(pick.item)], itemInstance(static_cast<size_t>(pick.item)), source, plain, scale, pick.localBeats * 60.0 / bpm, target, false, false, fit);
        }
    } else {
        std::vector<size_t> drawn;
        for (size_t i = 0; i < cache.doc.items.size(); ++i) {
            const int clip = cache.clips[i];
            if (clip >= 0 && cache.doc.items[i].opacity > 0.002f && ensureClip(static_cast<size_t>(clip))) {
                drawn.push_back(i);
            }
        }
        const int key = target.width * 100000 + target.height;
        RenderTarget& top = clipListTargets_[{0, key}];
        RenderTarget& accA = clipListTargets_[{1, key}];
        RenderTarget& accB = clipListTargets_[{2, key}];
        for (RenderTarget* t : {&top, &accA, &accB}) {
            noteSpareUse(*t);
            if (t->fbo && (t->width != target.width || t->height != target.height)) {
                t->destroy();
            }
            if (!t->fbo && drawn.size() > 1) {
                t->create(target.width, target.height);
            }
        }
        const RenderTarget* current = nullptr;
        RenderTarget* spare[2] = {&accA, &accB};
        int nextSpare = 0;
        for (size_t n = 0; n < drawn.size(); ++n) {
            const size_t i = drawn[n];
            const int clip = cache.clips[i];
            const cliplist::Item& item = cache.doc.items[i];
            const bool last = n + 1 == drawn.size();
            if (!last && (!top.fbo || !accA.fbo || !accB.fbo || !rack_.id)) {
                continue;
            }
            const RenderTarget& destination = last ? target : *spare[nextSpare];
            if (current == nullptr && item.opacity >= 0.998f && item.blend == BlendNormal) {
                destination.bind();
                glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
                glClear(GL_COLOR_BUFFER_BIT);
                drawLayerSource(clip, itemInstance(i), source, plain, scale, clock, destination, false, false, fit);
            } else {
                if (!top.fbo || !rack_.id) {
                    continue;
                }
                top.bind();
                glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
                glClear(GL_COLOR_BUFFER_BIT);
                drawLayerSource(clip, itemInstance(i), source, plain, scale, clock, top, false, false, fit);
                destination.bind();
                glDisable(GL_BLEND);
                glUseProgram(rack_.id);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, top.texture);
                glUniform1i(rack_.tex, 0);
                glActiveTexture(GL_TEXTURE1);
                glBindTexture(GL_TEXTURE_2D, current != nullptr ? current->texture : blackTexture_);
                glUniform1i(rack_.back, 1);
                glUniform1f(rack_.opacity, item.opacity);
                glUniform1i(rack_.mode, std::clamp(item.blend, 0, BlendModeCount - 1));
                glUniform1f(glGetUniformLocation(rack_.id, "uTopAlpha"), 1.0f);
                triangle_.draw();
                glActiveTexture(GL_TEXTURE1);
                glBindTexture(GL_TEXTURE_2D, 0);
                glActiveTexture(GL_TEXTURE0);
            }
            if (!last) {
                current = spare[nextSpare];
                nextSpare = 1 - nextSpare;
            }
        }
        target.bind();
    }
    --clipListDepth_;
}

void Engine::releaseIdleLoopTwins() {
    for (auto it = loopTwins_.begin(); it != loopTwins_.end();) {
        if (time_ - it->second.lastUsed > 10.0) {
            it = loopTwins_.erase(it);
        } else {
            ++it;
        }
    }
}

bool Engine::isGeneratorClip(int clip) const {
    return clip >= 0 && static_cast<size_t>(clip) < generators_.size() && generators_[static_cast<size_t>(clip)];
}

GeneratorPlayer* Engine::generatorPlayer(int clip) {
    return isGeneratorClip(clip) ? generators_[static_cast<size_t>(clip)].get() : nullptr;
}

void Engine::setParticleLimit(int limit) {
    particleLimit_ = particles::clampLimit(limit);
    for (std::unique_ptr<GeneratorPlayer>& player : generators_) {
        if (auto* particle = dynamic_cast<ParticlePlayer*>(player.get())) {
            particle->setLimit(particleLimit_);
        }
    }
    if (particleEditor_) {
        particleEditor_->setLimit(particleLimit_);
    }
}

void Engine::setGpuParticles(bool enabled, int budgetMb) {
    gpuParticles_ = enabled;
    gpuParticleBudgetMb_ = gpuparticles::clampBudgetMb(budgetMb);
    generatorGl_.gpuParticles.budget->setLimit(static_cast<std::uint64_t>(gpuParticleBudgetMb_) * 1024ull * 1024ull);
    for (std::unique_ptr<GeneratorPlayer>& player : generators_) {
        if (auto* particle = dynamic_cast<ParticlePlayer*>(player.get())) {
            particle->setGpu(gpuParticles_);
        }
    }
    if (particleEditor_) {
        particleEditor_->setGpu(gpuParticles_);
    }
}

void Engine::setColorStage(bool enabled, const CubeLut* lut, float strength) {
    colorStatus_ = ColorStageStatus{};
    colorStatus_.requested = enabled;
    colorStrength_ = std::clamp(strength, 0.0f, 1.0f);
    colorActive_ = false;
    if (!enabled) {
        colorStage_.destroy();
        colorScratch_.destroy();
        return;
    }
    if (!colorStage_.ready() && !colorStage_.create(&colorStatus_.error)) {
        return;
    }
    if (lut == nullptr) {
        colorStage_.clearLut();
        return;
    }
    if (!colorStage_.setLut(*lut)) {
        colorStatus_.error = lut->valid() ? "the graphics card could not create the LUT texture" : "the LUT is not valid";
        return;
    }
    colorStatus_.lutLoaded = true;
    colorStatus_.lutSize = colorStage_.lutSize();
    colorActive_ = colorStrength_ > 0.0f;
    colorStatus_.active = colorActive_;
}

void Engine::setColorStrength(float strength) {
    colorStrength_ = std::clamp(strength, 0.0f, 1.0f);
    if (!colorStatus_.lutLoaded) {
        return;
    }
    colorActive_ = colorStrength_ > 0.0f;
    colorStatus_.active = colorActive_;
}

void Engine::setColorDither(bool enabled) {
    colorStage_.setDither(enabled);
}

FramebufferDepth Engine::outputDepth() const {
    return out_.fbo != 0 ? measureFramebuffer(out_.fbo) : FramebufferDepth{};
}

std::uint64_t Engine::colorStageBytes() const {
    return static_cast<std::uint64_t>(colorScratch_.bytes()) + colorStage_.lutBytes();
}

void Engine::applyColorStageFrom(const RenderTarget& source) {
    profiler_.mark(PassKind::Other, 0, 0, 0, "colour");
    colorStage_.apply(source, out_, colorStrength_, triangle_);
    ++graphStats_.copiesSkipped;
}

void Engine::setGraphOptimizer(bool on) {
    if (on == graphOptimizer_) {
        return;
    }
    if (on) {
        colorScratch_.destroy();
    }
    graphOptimizer_ = on;
    graphStats_ = GraphStats{};
}

void Engine::applyColorStage() {
    if (!colorScratch_.fbo || colorScratch_.width != out_.width || colorScratch_.height != out_.height) {
        if (!colorScratch_.create(out_.width, out_.height)) {
            colorActive_ = false;
            colorStatus_.active = false;
            colorStatus_.error = "the graphics card could not create the colour stage target";
            return;
        }
    }
    profiler_.mark(PassKind::Other, 0, 0, 0, "colour");
    colorStage_.apply(out_, colorScratch_, colorStrength_, triangle_);
    blit(colorScratch_, out_);
}

bool Engine::buildLinearPrograms() {
    std::string error;
    const std::string grade = gradeGlsl();
    const auto locate = [](LinearProgram& program) {
        program.tex = glGetUniformLocation(program.id, "uTex");
        program.back = glGetUniformLocation(program.id, "uBack");
        program.opacity = glGetUniformLocation(program.id, "uOpacity");
        program.mode = glGetUniformLocation(program.id, "uMode");
        program.grade = glGetUniformLocation(program.id, "uGrade");
        program.tone = glGetUniformLocation(program.id, "uTone");
        program.peak = glGetUniformLocation(program.id, "uPeak");
    };
    compositeLin_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + grade + kChannelsGlsl + kLinearDecode + kLinearCompositeBody, &error);
    if (!compositeLin_.id) {
        linearStatus_.error = "the linear composite shader failed: " + error;
        return false;
    }
    locate(compositeLin_);
    error.clear();
    blendLin_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + grade + kChannelsGlsl + kLinearDecode + blendModeDefines() + kBlendFunctions + kLinearBlendMain, &error);
    if (!blendLin_.id) {
        linearStatus_.error = "the linear blend shader failed: " + error;
        return false;
    }
    locate(blendLin_);
    error.clear();
    encodeLin_.id = buildProgram(clipVertexSource(), std::string(kPassHeader) + colorGlslCommon() + colorGlslHdr() + kLinearEncodeBody, &error);
    if (!encodeLin_.id) {
        linearStatus_.error = "the linear encode shader failed: " + error;
        return false;
    }
    locate(encodeLin_);
    return true;
}

void Engine::destroyLinear() {
    for (GLuint program : {compositeLin_.id, blendLin_.id, encodeLin_.id}) {
        if (program) {
            glDeleteProgram(program);
        }
    }
    compositeLin_ = LinearProgram{};
    blendLin_ = LinearProgram{};
    encodeLin_ = LinearProgram{};
    linA_.destroy();
    linB_.destroy();
}

void Engine::setLinearCompose(const LinearCompose& requested) {
    const LinearCompose clean = sanitized(requested);
    const bool wasBuilt = encodeLin_.id != 0;
    const bool wasEnabled = linearSettings_.enabled;
    linearSettings_ = clean;
    if (!clean.enabled) {
        if (wasEnabled || wasBuilt) {
            destroyLinear();
            linearStatus_ = LinearComposeStatus{};
            linearFailed_ = false;
        }
        return;
    }
    linearStatus_.requested = true;
    if (wasBuilt || (wasEnabled && linearFailed_)) {
        return;
    }
    linearStatus_ = LinearComposeStatus{};
    linearStatus_.requested = true;
    linearFailed_ = false;
    if (!buildLinearPrograms()) {
        const std::string error = linearStatus_.error;
        destroyLinear();
        linearStatus_.requested = true;
        linearStatus_.error = error;
        linearFailed_ = true;
        logLine("Linear light composition is off: " + error);
    }
}

std::uint64_t Engine::linearBytes() const {
    return static_cast<std::uint64_t>(linA_.bytes()) + static_cast<std::uint64_t>(linB_.bytes());
}

bool Engine::ensureLinearTargets() {
    if (linearFailed_ || !out_.fbo) {
        return false;
    }
    if (linA_.fbo && linB_.fbo && linA_.width == out_.width && linA_.height == out_.height) {
        return true;
    }
    linA_.destroy();
    linB_.destroy();
    if (!linA_.createFloat(out_.width, out_.height) || !linB_.createFloat(out_.width, out_.height)) {
        linA_.destroy();
        linB_.destroy();
        linearFailed_ = true;
        linearStatus_.ready = false;
        linearStatus_.error = "the graphics card could not create the 16 bit float targets";
        logLine("Linear light composition is off: " + linearStatus_.error);
        return false;
    }
    linearStatus_.ready = true;
    return true;
}

void Engine::linearEncodePass(const RenderTarget& source, const RenderTarget& destination) {
    profiler_.mark(PassKind::Other, 0, 0, 0, "linear");
    destination.bind();
    glDisable(GL_BLEND);
    glUseProgram(encodeLin_.id);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source.texture);
    glUniform1i(encodeLin_.tex, 0);
    glUniform1i(encodeLin_.tone, linearSettings_.tone == LinearTone::Filmic ? 2 : (linearSettings_.tone == LinearTone::Shoulder ? 1 : 0));
    glUniform1f(encodeLin_.peak, static_cast<float>(linearSettings_.peak));
    triangle_.draw();
}

void Engine::reloadGeneratorClips(const std::vector<size_t>& indices) {
    for (size_t index : indices) {
        if (index >= generators_.size() || !generators_[index]) {
            continue;
        }
        generators_[index]->reload();
        generators_[index]->thumbnailDone = false;
        if (std::find(deferredGeneratorThumbs_.begin(), deferredGeneratorThumbs_.end(), index) == deferredGeneratorThumbs_.end()) {
            deferredGeneratorThumbs_.push_back(index);
        }
    }
}

Layer Engine::coloured(const Layer& layer) const {
    Layer copy = layer;
    if (layer.paletteBeats <= 0.0f || paletteColors_.size() < 2) {
        return copy;
    }
    const size_t count = paletteColors_.size();
    const double steps = std::max(beat_, 0.0) / static_cast<double>(std::max(layer.paletteBeats, 0.25f));
    const size_t index = static_cast<size_t>(std::floor(steps)) % count;
    const float t = layer.paletteBlend ? static_cast<float>(steps - std::floor(steps)) : 0.0f;
    const auto pick = [&](size_t at) {
        const std::array<float, 3>& from = paletteColors_[at % count];
        const std::array<float, 3>& to = paletteColors_[(at + 1) % count];
        return std::array<float, 3>{from[0] + (to[0] - from[0]) * t, from[1] + (to[1] - from[1]) * t, from[2] + (to[2] - from[2]) * t};
    };
    copy.colorA = pick(index);
    copy.colorB = pick(index + 1);
    copy.rainbow = false;
    return copy;
}

GeneratorFrame Engine::generatorFrame(const Layer& source, float scale, double clock, int width, int height) const {
    const Layer layer = coloured(source);
    GeneratorFrame frame;
    frame.clock = clock;
    frame.beat = beat_;
    frame.level = audio_.level;
    frame.colorA = {layer.colorA[0], layer.colorA[1], layer.colorA[2]};
    frame.colorB = {layer.colorB[0], layer.colorB[1], layer.colorB[2]};
    frame.rainbow = layer.rainbow;
    frame.scale = scale;
    frame.width = width;
    frame.height = height;
    frame.bpm = comp.bpm;
    frame.beatsPerBar = comp.beatsPerBar;
    frame.title = trackTitle_;
    if (clipTimecodeRunning_[0]) {
        frame.timecodeSeconds = clipTimecodeSeconds_[0];
        frame.timecodeFps = clipTimecodeFps_[0];
    }
    return frame;
}

bool Engine::ensureGenerator(size_t index) {
    if (index >= generators_.size() || !generators_[index]) {
        return false;
    }
    GeneratorPlayer& player = *generators_[index];
    player.touch();
    player.setExact(offline_);
    std::string error;
    if (!generatorGl_.ensure(error)) {
        return false;
    }
    if (player.poll(out_.height) != GeneratorState::Ready) {
        return false;
    }
    if (!player.thumbnailDone && !offline_) {
        renderGeneratorThumbnail(index);
    }
    return true;
}

void Engine::renderGeneratorThumbnail(size_t index) {
    GeneratorPlayer& player = *generators_[index];
    player.thumbnailDone = true;
    if (index >= clipThumbs_.size() || !clipThumbs_[index].fbo) {
        return;
    }
    clipThumbs_[index].bind();
    glDisable(GL_BLEND);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    const Layer defaults;
    GeneratorFrame frame = generatorFrame(defaults, 1.0f, 1.2, kThumbWidth, kThumbHeight);
    frame.beat = 2.4;
    frame.level = 0.5f;
    if (auto* particle = dynamic_cast<ParticlePlayer*>(&player)) {
        particle->drawThumbnail(generatorGl_, frame);
    } else {
        player.draw(generatorGl_, frame, -1);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

bool Engine::drawGenerator(size_t index, int instance, const Layer& layer, float scale, double clock, const RenderTarget& target) {
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    GeneratorPlayer& player = *generators_[index];
    player.touch();
    return player.draw(generatorGl_, generatorFrame(layer, scale, clock, target.width, target.height), instance);
}

void Engine::serviceGenerators() {
    constexpr double kIdleSeconds = 120.0;
    for (const Layer& layer : comp.layers) {
        for (const int cell : layer.cells) {
            if (cell >= 0 && static_cast<size_t>(cell) < generators_.size() && generators_[static_cast<size_t>(cell)] && layer.activeColumn >= 0 && layer.cells[static_cast<size_t>(layer.activeColumn)] == cell) {
                generators_[static_cast<size_t>(cell)]->touch();
            }
        }
    }
    if (!deferredGeneratorThumbs_.empty()) {
        const size_t i = deferredGeneratorThumbs_.front();
        if (i >= generators_.size() || !generators_[i] || generators_[i]->state() == GeneratorState::Failed) {
            deferredGeneratorThumbs_.erase(deferredGeneratorThumbs_.begin());
        } else {
            ensureGenerator(i);
            if (generators_[i]->thumbnailDone || generators_[i]->state() == GeneratorState::Failed) {
                deferredGeneratorThumbs_.erase(deferredGeneratorThumbs_.begin());
            }
        }
    }
    for (std::unique_ptr<GeneratorPlayer>& player : generators_) {
        if (player && player->state() == GeneratorState::Ready && player->idleSeconds() > kIdleSeconds) {
            if (dynamic_cast<TextPlayer*>(player.get()) != nullptr) {
                player->release();
                logLine("Text '" + player->label() + "' was unloaded because it was not used for two minutes");
            }
        }
    }
}

bool Engine::drawTextPreview(const text::TextDoc& doc, RenderTarget& target, double clock) {
    std::string error;
    if (!generatorGl_.ensure(error) || !target.fbo) {
        return false;
    }
    if (!textEditor_) {
        textEditor_ = std::make_unique<TextPlayer>("editor", std::string());
    }
    const std::string key = text::textDocToJson(doc);
    if (key != textEditorKey_) {
        textEditorKey_ = key;
        textEditor_->setDocument(doc);
    }
    textEditor_->touch();
    target.bind();
    glDisable(GL_BLEND);
    glClearColor(0.05f, 0.05f, 0.06f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (textEditor_->poll(out_.height) != GeneratorState::Ready) {
        return false;
    }
    const Layer defaults;
    GeneratorFrame frame = generatorFrame(defaults, 1.0f, clock, target.width, target.height);
    const bool drawn = textEditor_->draw(generatorGl_, frame, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return drawn;
}

bool Engine::drawParticlePreview(const particles::Params& params, RenderTarget& target, double clock) {
    std::string error;
    if (!generatorGl_.ensure(error) || !target.fbo) {
        return false;
    }
    if (!particleEditor_) {
        particleEditor_ = std::make_unique<ParticlePlayer>("editor", std::string(), false, particleLimit_);
        particleEditor_->setGpu(gpuParticles_);
    }
    const std::string key = particles::paramsToJson(params);
    if (key != particleEditorKey_) {
        particleEditorKey_ = key;
        particleEditor_->setParams(params);
    }
    particleEditor_->setLimit(particleLimit_);
    particleEditor_->touch();
    target.bind();
    glDisable(GL_BLEND);
    glClearColor(0.05f, 0.05f, 0.06f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    const Layer defaults;
    GeneratorFrame frame = generatorFrame(defaults, 1.0f, clock, target.width, target.height);
    const bool drawn = particleEditor_->draw(generatorGl_, frame, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return drawn;
}

void Engine::requestTextPreview(const text::TextDoc& doc, double clock) {
    generatorPreviewKind_ = EditorPreviewKind::Text;
    generatorPreviewText_ = doc;
    generatorPreviewClock_ = clock;
}

void Engine::requestParticlePreview(const particles::Params& params, double clock) {
    generatorPreviewKind_ = EditorPreviewKind::Particles;
    generatorPreviewParticles_ = params;
    generatorPreviewClock_ = clock;
}

void Engine::requestChainPreview(const EffectChain& slots, double clock) {
    chainPreviewRequested_ = true;
    chainPreviewSlots_ = slots;
    chainPreviewClock_ = clock;
}

void Engine::renderEditorPreviews() {
    constexpr int kEditorWidth = 480;
    constexpr int kEditorHeight = 270;
    generatorPreviewReady_ = false;
    if (generatorPreviewKind_ == EditorPreviewKind::None) {
        if (generatorPreview_.fbo) {
            generatorPreview_.destroy();
        }
        textEditor_.reset();
        particleEditor_.reset();
        textEditorKey_.clear();
        particleEditorKey_.clear();
    } else {
        if (!generatorPreview_.fbo && !generatorPreview_.create(kEditorWidth, kEditorHeight)) {
            generatorPreview_.destroy();
        } else if (generatorPreviewKind_ == EditorPreviewKind::Text) {
            particleEditor_.reset();
            particleEditorKey_.clear();
            generatorPreviewReady_ = drawTextPreview(generatorPreviewText_, generatorPreview_, generatorPreviewClock_) || generatorPreview_.fbo != 0;
        } else {
            textEditor_.reset();
            textEditorKey_.clear();
            drawParticlePreview(generatorPreviewParticles_, generatorPreview_, generatorPreviewClock_);
            generatorPreviewReady_ = generatorPreview_.fbo != 0;
        }
        generatorPreviewKind_ = EditorPreviewKind::None;
    }

    chainPreviewResult_ = nullptr;
    if (!chainPreviewRequested_) {
        if (chainPreviewA_.fbo) {
            chainPreviewA_.destroy();
            chainPreviewB_.destroy();
            for (RenderTarget& target : chainPreviewFeedback_) {
                target.destroy();
            }
        }
        return;
    }
    chainPreviewRequested_ = false;
    if (chainPreviewClip_ == -2) {
        chainPreviewClip_ = -1;
        const std::vector<ClipDef>& library = clipLibrary();
        for (size_t i = 0; i < library.size(); ++i) {
            if (library[i].name == "Plasma" && library[i].error.empty() && !library[i].isScene()) {
                chainPreviewClip_ = static_cast<int>(i);
                break;
            }
        }
    }
    if (chainPreviewClip_ < 0 || !ensureClip(static_cast<size_t>(chainPreviewClip_))) {
        return;
    }
    if (!chainPreviewA_.fbo && !(chainPreviewA_.create(kEditorWidth, kEditorHeight) && chainPreviewB_.create(kEditorWidth, kEditorHeight))) {
        chainPreviewA_.destroy();
        chainPreviewB_.destroy();
        return;
    }
    chainPreviewFeedbackUsed_.fill(false);
    const Layer defaults;
    drawLayerSource(chainPreviewClip_, kLayerCount * 2, defaults, ClipPlayback{}, 1.0f, chainPreviewClock_, chainPreviewA_);
    chainPreviewResult_ = runChain(chainPreviewSlots_, chainPreviewFeedback_.data(), chainPreviewFeedbackUsed_.data(), &chainPreviewA_, &chainPreviewB_, 0, -1);
    for (size_t k = 0; k < chainPreviewFeedback_.size(); ++k) {
        if (chainPreviewFeedback_[k].fbo && !chainPreviewFeedbackUsed_[k]) {
            releaseFeedback(chainPreviewFeedback_[k]);
        }
    }
}

bool Engine::clipOnScreen(int clip) const {
    const auto playing = [clip](const std::array<Layer, kLayerCount>& layers) {
        return std::any_of(layers.begin(), layers.end(), [clip](const Layer& layer) {
            return layer.activeColumn >= 0 && layer.activeColumn < kColumnCount && layer.cells[static_cast<size_t>(layer.activeColumn)] == clip;
        });
    };
    return playing(comp.layers) || (transition_.active && playing(outLayers_));
}

ClipPlayback Engine::playbackOnScreen(int clip) const {
    for (const Layer& layer : comp.layers) {
        if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount && layer.cells[static_cast<size_t>(layer.activeColumn)] == clip) {
            return layer.playback[static_cast<size_t>(layer.activeColumn)];
        }
    }
    return ClipPlayback{};
}

void Engine::serviceFreshMedia() {
    constexpr int kMostFrames = 240;
    for (auto entry = freshMedia_.begin(); entry != freshMedia_.end();) {
        const size_t index = entry->first;
        FreshMedia& fresh = entry->second;
        MediaPlayer& next = *fresh.player;
        next.touch();
        const MediaState state = index < media_.size() ? next.poll() : MediaState::Failed;
        if (state == MediaState::Loading || state == MediaState::Idle) {
            ++entry;
            continue;
        }
        if (state == MediaState::Ready) {
            const MediaPlayer* old = media_[index].get();
            if (next.controllable() && old != nullptr) {
                if (!fresh.started) {
                    fresh.started = true;
                    next.setPlayback(playbackOnScreen(static_cast<int>(index)));
                    next.scrubTo(std::min(old->position(), next.videoInfo().duration));
                }
                next.update(old->lastClock(), beat_);
                if (!next.ready() && ++fresh.frames < kMostFrames) {
                    ++entry;
                    continue;
                }
            }
            loopTwins_.erase(static_cast<int>(index));
            media_[index] = std::move(fresh.player);
            deferredMediaThumbs_.push_back(index);
            logLine("Media '" + media_[index]->label() + "' was read again because its file changed");
        } else {
            logLine("Media '" + next.label() + "' changed on the disk but could not be read, the loaded picture stays: " + next.error());
        }
        entry = freshMedia_.erase(entry);
    }
}

std::uint64_t Engine::imagePreloadLimit() const {
    return picturePreloadLimit(driverMemory_);
}

void Engine::preloadImages() {
    std::uint64_t loaded = 0;
    for (const std::unique_ptr<MediaPlayer>& player : media_) {
        if (player && !player->isVideo()) {
            loaded += player->gpuBytes();
        }
    }
    PicturePlan plan(imagePreloadLimit(), loaded, memoryTrimming());
    std::vector<char> handled = activeAndNextCells(media_.size(), true);
    for (size_t i = 0; i < handled.size(); ++i) {
        if (handled[i] != 0 && media_[i] && !media_[i]->isVideo() && media_[i]->state() != MediaState::Failed) {
            media_[i]->usedByDeck = true;
            ensureMedia(i, false);
            plan.need(media_[i]->knownGpuBytes());
        }
    }
    for (const Layer& layer : comp.layers) {
        for (const int cell : layer.cells) {
            if (cell < 0 || static_cast<size_t>(cell) >= media_.size() || handled[static_cast<size_t>(cell)] != 0) {
                continue;
            }
            const size_t index = static_cast<size_t>(cell);
            handled[index] = 1;
            if (!media_[index] || media_[index]->isVideo() || media_[index]->state() == MediaState::Failed) {
                continue;
            }
            MediaPlayer& player = *media_[index];
            if (plan.keep(player.knownGpuBytes())) {
                player.usedByDeck = true;
                ensureMedia(index, false);
            } else if (!player.thumbnailDone && plan.visit(player.state() == MediaState::Loading)) {
                if (ensureMedia(index, false) && player.thumbnailDone) {
                    player.release();
                }
            }
        }
    }
    imagesOverLimit_ = plan.overLimit();
}

void Engine::serviceMedia() {
    constexpr double kImageIdleSeconds = 120.0;
    constexpr double kVideoIdleSeconds = 6.0;
    static IdleClock clock;
    clock.tick();
    serviceFreshMedia();
    preloadImages();
    if (!deferredMediaThumbs_.empty()) {
        const size_t i = deferredMediaThumbs_.front();
        if (i >= media_.size() || !media_[i] || media_[i]->state() == MediaState::Failed) {
            deferredMediaThumbs_.erase(deferredMediaThumbs_.begin());
        } else if (!imagesOverLimit_ || media_[i]->state() == MediaState::Loading || media_[i]->isVideo()) {
            ensureMedia(i, false);
            if (media_[i]->thumbnailDone || media_[i]->state() == MediaState::Failed) {
                deferredMediaThumbs_.erase(deferredMediaThumbs_.begin());
            }
        }
    }
    for (std::unique_ptr<MediaPlayer>& player : media_) {
        if (!player || (player->state() != MediaState::Ready && player->state() != MediaState::Loading)) {
            continue;
        }
        const bool abandoned = player->state() == MediaState::Loading;
        const bool keepLonger = !player->isVideo() && !abandoned && player->usedByDeck && !imagesOverLimit_;
        const double deckLimit = imagesOverLimit_ ? kImageOverLimitIdleSeconds : kImageIdleSeconds;
        const double imageLimit = abandoned ? kAbandonedLoadSeconds : (player->usedByDeck ? deckLimit : kVideoIdleSeconds);
        if (clock.since(player->idleSeconds()) > (player->isVideo() ? kVideoIdleSeconds : imageLimit)) {
            player->release();
            player->usedByDeck = false;
            if (keepLonger) {
                logLine("Image '" + player->label() + "' was unloaded because it was not used for two minutes");
            }
        }
    }
}

void Engine::prewarmMedia() {
    if (!prewarmNext || (memoryTrimming() && !gpudiag::preparingAllowed(pressure_.level()))) {
        return;
    }
    std::array<int, kLayerCount> prepared{};
    prepared.fill(-1);
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        if (layer.activeColumn < 0) {
            continue;
        }
        for (int step = 1; step < kColumnCount; ++step) {
            const int column = (layer.activeColumn + step) % kColumnCount;
            const int clip = layer.cells[static_cast<size_t>(column)];
            if (clip < 0) {
                continue;
            }
            bool playing = false;
            for (const Layer& other : comp.layers) {
                playing = playing || (other.activeColumn >= 0 && other.cells[static_cast<size_t>(other.activeColumn)] == clip);
            }
            const bool taken = std::find(prepared.begin(), prepared.end(), clip) != prepared.end();
            if (!playing && !taken && isMediaClip(clip) && media_[static_cast<size_t>(clip)]->isVideo()) {
                prepared[static_cast<size_t>(l)] = clip;
                MediaPlayer& player = *media_[static_cast<size_t>(clip)];
                player.touch();
                if (player.poll(false) == MediaState::Ready) {
                    player.prepare(layer.playback[static_cast<size_t>(column)]);
                }
            }
            break;
        }
    }
    prewarmNextDeck();
}

void Engine::prewarmNextDeck() {
    constexpr size_t kMostClips = 6;
    int deck = std::exchange(deckHint, -1);
    if (deck < 0) {
        deck = quantizer_.pendingDeck();
    }
    if (deck < 0) {
        deck = nextUsedDeck(comp, comp.activeDeck, 1);
    }
    if (deck < 0 || deck >= kDeckCount || deck == comp.activeDeck || !comp.deckUsed[static_cast<size_t>(deck)]) {
        return;
    }
    const std::array<Layer, kLayerCount>& layers = std::as_const(comp.decks)[static_cast<size_t>(deck)].layers;
    std::array<int, kMostClips> prepared{};
    size_t count = 0;
    for (int l = kLayerCount - 1; l >= 0 && count < kMostClips; --l) {
        const Layer& layer = layers[static_cast<size_t>(l)];
        const int column = layer.activeColumn >= 0 ? layer.activeColumn : (layer.triggerFirst ? firstFilledColumn(layer) : -1);
        if (column < 0 || column >= kColumnCount || layer.bypass || comp.layers[static_cast<size_t>(l)].keepOnDeckSwitch) {
            continue;
        }
        const int clip = layer.cells[static_cast<size_t>(column)];
        if (!isMediaClip(clip) || clipOnScreen(clip) || std::find(prepared.begin(), prepared.begin() + static_cast<std::ptrdiff_t>(count), clip) != prepared.begin() + static_cast<std::ptrdiff_t>(count)) {
            continue;
        }
        prepared[count++] = clip;
        MediaPlayer& player = *media_[static_cast<size_t>(clip)];
        player.touch();
        if (player.poll() == MediaState::Ready && player.isVideo()) {
            player.prepare(layer.playback[static_cast<size_t>(column)]);
        }
    }
}

void Engine::reloadScene(int clip) {
    ScenePlayer* player = scenePlayer(clip);
    if (player == nullptr) {
        return;
    }
    player->release();
    player->thumbnailDone = false;
    const size_t index = static_cast<size_t>(clip);
    if (std::find(deferredThumbs_.begin(), deferredThumbs_.end(), index) == deferredThumbs_.end()) {
        deferredThumbs_.push_back(index);
    }
}

int Engine::loadedSceneCount() const {
    int count = 0;
    for (const std::unique_ptr<ScenePlayer>& player : scenes_) {
        if (player && player->state() == SceneState::Ready) {
            ++count;
        }
    }
    return count;
}

bool Engine::init() {
    hardwareSync_ = assessHardwareSync(readHardwareSyncProbe());
    logLine(std::string("Hardware frame lock: ") + hardwareSyncStateName(hardwareSync_.state) + " (graphics: " + graphicsVendorName(hardwareSync_.vendor) + (hardwareSync_.names.empty() ? "" : ", driver lists " + joinExtensionNames(hardwareSync_.names)) + "); the software frame lock is the one in use");
    triangle_.create();
    videoGpu_.create();
    strip_.init();
    glGenQueries(kGpuQueries, gpuQueries_.data());
    glGenTextures(1, &audioTexture_);
    glBindTexture(GL_TEXTURE_2D, audioTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, kSpectrumBins, 2, 0, GL_RED, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    glGenSamplers(static_cast<GLsizei>(channelSamplers_.size()), channelSamplers_.data());
    for (size_t k = 0; k < channelSamplers_.size(); ++k) {
        const bool nearest = (k & 1u) != 0;
        const bool repeat = (k & 2u) != 0;
        glSamplerParameteri(channelSamplers_[k], GL_TEXTURE_MIN_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
        glSamplerParameteri(channelSamplers_[k], GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
        glSamplerParameteri(channelSamplers_[k], GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glSamplerParameteri(channelSamplers_[k], GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    }
    glGenTextures(1, &blackTexture_);
    glBindTexture(GL_TEXTURE_2D, blackTexture_);
    const unsigned char black[4] = {0, 0, 0, 0};
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, black);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    audio_ = virtualAudio(0.0, 0.0);
    if (!buildPrograms()) {
        return false;
    }

    comp = Composition{};
    const Resolution& initial = kResolutions[kDefaultResolution];
    if (!createTargets(initial.width, initial.height)) {
        return false;
    }
    currentResolution_ = kDefaultResolution;
    comp.resolution = kDefaultResolution;

    clipThumbs_.assign(clips_.size(), RenderTarget{});
    for (RenderTarget& thumb : clipThumbs_) {
        thumb.create(kThumbWidth, kThumbHeight);
    }
    for (RenderTarget& preview : previews_) {
        preview.create(kPreviewWidth, kPreviewHeight);
        clearTarget(preview);
    }
    nextThumb_ = 0;
    renderClipThumbnails(4);
    return true;
}

bool Engine::ensureScene(size_t index, bool urgent) {
    if (index >= scenes_.size() || !scenes_[index] || !sceneRenderer_.ready()) {
        return false;
    }
    ScenePlayer& player = *scenes_[index];
    player.touch();
    if (player.poll(urgent) != SceneState::Ready) {
        return false;
    }
    if (!player.materialsBuilt) {
        if (!sceneRenderer_.materialsReady(player)) {
            return false;
        }
        player.materialsBuilt = true;
    }
    if (!player.thumbnailDone && !offline_) {
        renderSceneThumbnail(index);
    }
    return true;
}

void Engine::renderSceneThumbnail(size_t index) {
    ScenePlayer& player = *scenes_[index];
    player.thumbnailDone = true;
    if (index >= clipThumbs_.size() || !clipThumbs_[index].fbo) {
        return;
    }
    const AudioFeatures sample = virtualAudio(2.3, 2.6);
    const Layer defaults;
    SceneFrame frame;
    frame.time = 2.6f;
    frame.setAudio(sample, 2.3);
    frame.materialBindings = sceneMaterialBindings_;
    frame.cameraMoves = sceneCameraMoves_;
    frame.colorA = defaults.colorA;
    frame.colorB = defaults.colorB;
    frame.solidBackground = true;
    sceneRenderer_.draw(player, frame, clipThumbs_[index]);
}

void Engine::serviceScenes() {
    constexpr double kUnloadAfterSeconds = 120.0;
    static IdleClock clock;
    clock.tick();
    std::vector<char> referenced(scenes_.size(), 0);
    const bool trimming = memoryTrimming();
    const std::vector<char> wanted = trimming ? activeAndNextCells(scenes_.size(), true) : std::vector<char>();
    for (const Layer& layer : comp.layers) {
        for (const int cell : layer.cells) {
            if (cell >= 0 && static_cast<size_t>(cell) < scenes_.size() && scenes_[static_cast<size_t>(cell)]) {
                if (trimming && !wanted[static_cast<size_t>(cell)]) {
                    continue;
                }
                referenced[static_cast<size_t>(cell)] = 1;
                scenes_[static_cast<size_t>(cell)]->touch();
                ensureScene(static_cast<size_t>(cell), false);
            }
        }
    }
    for (size_t k = 0; k < deferredThumbs_.size();) {
        const size_t i = deferredThumbs_[k];
        const bool done = ensureScene(i, false) || scenes_[i]->state() == SceneState::Failed;
        if (done) {
            deferredThumbs_.erase(deferredThumbs_.begin() + static_cast<long>(k));
        } else {
            referenced[i] = 1;
            ++k;
        }
    }
    for (size_t i = 0; i < scenes_.size(); ++i) {
        if (!scenes_[i] || referenced[i]) {
            continue;
        }
        const double idle = clock.since(scenes_[i]->idleSeconds());
        if (scenes_[i]->state() == SceneState::Loading && idle > kAbandonedLoadSeconds) {
            scenes_[i]->release();
        } else if (scenes_[i]->state() == SceneState::Ready && idle > kUnloadAfterSeconds) {
            scenes_[i]->release();
            logLine("3D scene '" + scenes_[i]->label() + "' was unloaded because it was not used for two minutes");
        }
    }
}

void Engine::setMemoryPolicy(const MemoryPolicy& policy) {
    MemoryPolicy next = policy;
    next.budgetBytes = gpudiag::clampBudgetBytes(policy.budgetBytes);
    next.reserveBytes = gpudiag::clampReserveBytes(policy.reserveBytes);
    const bool changed = next.budgetBytes != memoryPolicy_.budgetBytes || next.reserveBytes != memoryPolicy_.reserveBytes || next.trim != memoryPolicy_.trim;
    memoryPolicy_ = next;
    if (changed) {
        pressure_.reset();
        appliedPressure_ = 0;
        memoryCheckAt_ = -1.0e9;
    }
}

std::vector<char> Engine::activeAndNextCells(size_t count, bool includeNext) const {
    std::vector<char> wanted(count, 0);
    const auto mark = [&](const std::array<Layer, kLayerCount>& layers) {
        for (const Layer& layer : layers) {
            if (layer.activeColumn < 0 || layer.activeColumn >= kColumnCount) {
                continue;
            }
            const int active = layer.cells[static_cast<size_t>(layer.activeColumn)];
            if (active >= 0 && static_cast<size_t>(active) < count) {
                wanted[static_cast<size_t>(active)] = 1;
            }
            if (!includeNext) {
                continue;
            }
            for (int step = 1; step < kColumnCount; ++step) {
                const int clip = layer.cells[static_cast<size_t>((layer.activeColumn + step) % kColumnCount)];
                if (clip >= 0) {
                    if (static_cast<size_t>(clip) < count) {
                        wanted[static_cast<size_t>(clip)] = 1;
                    }
                    break;
                }
            }
        }
    };
    mark(comp.layers);
    if (transition_.active) {
        mark(outLayers_);
    }
    return wanted;
}

void Engine::sampleDriverMemory() {
    if (driverMemoryDisabled_) {
        return;
    }
    if (softwareRendererInUse()) {
        driverMemoryDisabled_ = true;
        return;
    }
    gpudiag::DriverMemory reading;
    if (GLAD_GL_NVX_gpu_memory_info) {
        glGetError();
        const auto query = [](GLenum name) {
            GLint value = -1;
            glGetIntegerv(name, &value);
            return static_cast<long long>(value);
        };
        gpudiag::NvxRaw raw;
        raw.dedicatedKb = query(GL_GPU_MEMORY_INFO_DEDICATED_VIDMEM_NVX);
        raw.availableKb = query(GL_GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX);
        raw.evictedKb = query(GL_GPU_MEMORY_INFO_EVICTED_MEMORY_NVX);
        raw.evictionCount = query(GL_GPU_MEMORY_INFO_EVICTION_COUNT_NVX);
        reading = gpudiag::fromNvx(raw);
    } else if (GLAD_GL_ATI_meminfo) {
        glGetError();
        GLint values[4] = {-1, -1, -1, -1};
        glGetIntegerv(GL_TEXTURE_FREE_MEMORY_ATI, values);
        reading = gpudiag::fromAti({values[0], values[1], values[2], values[3]});
    } else {
        driverMemoryDisabled_ = true;
        return;
    }
    if (glGetError() != GL_NO_ERROR) {
        driverMemoryDisabled_ = true;
        driverMemory_ = gpudiag::DriverMemory{};
        logLine("The graphics driver refused the video memory query; driver memory numbers are switched off");
        return;
    }
    driverMemory_ = reading;
}

gpudiag::DriverMemory Engine::measureDriverMemory() {
    sampleDriverMemory();
    return driverMemory_;
}

void Engine::refreshDiagnostics() {
    const GpuMemory memory = gpuMemory();
    const std::vector<char> activeMedia = activeAndNextCells(media_.size(), false);
    const std::vector<char> activeScenes = activeAndNextCells(scenes_.size(), false);
    std::uint64_t evictable = 0;
    for (size_t i = 0; i < media_.size(); ++i) {
        if (media_[i] && media_[i]->state() == MediaState::Ready && !activeMedia[i]) {
            evictable += media_[i]->gpuBytes();
        }
    }
    for (size_t i = 0; i < scenes_.size(); ++i) {
        if (scenes_[i] && scenes_[i]->state() == SceneState::Ready && !activeScenes[i]) {
            evictable += scenes_[i]->stats().gpuBytes;
        }
    }
    Diagnostics& d = diagnostics_;
    d.driver = driverMemory_;
    d.estimateBytes = memory.total();
    d.budgetBytes = memoryPolicy_.budgetBytes;
    d.evictableBytes = std::min<std::uint64_t>(evictable, d.estimateBytes);
    d.residentBytes = d.estimateBytes - d.evictableBytes;
    d.releasedBytes = releasedBytes_;
    d.releasedCount = releasedCount_;
    d.pressureLevel = pressure_.level();
    d.trimming = memoryTrimming();
    d.uploadBytesPerSecond = traffic_.bytesPerSecond();
    d.uploadPeakBytesPerSecond = traffic_.peakBytesPerSecond();
    d.uploadTotalBytes = traffic_.total();
}

void Engine::trimMemory(std::uint64_t estimate, std::uint64_t target) {
    struct Ref {
        bool scene = false;
        size_t index = 0;
    };
    const std::vector<char> activeMedia = activeAndNextCells(media_.size(), false);
    const std::vector<char> activeScenes = activeAndNextCells(scenes_.size(), false);
    std::vector<gpudiag::Candidate> candidates;
    std::vector<Ref> refs;
    for (size_t i = 0; i < media_.size(); ++i) {
        const std::unique_ptr<MediaPlayer>& player = media_[i];
        if (!player || player->state() != MediaState::Ready) {
            continue;
        }
        gpudiag::Candidate candidate;
        candidate.kind = player->isVideo() ? gpudiag::ResourceClass::PreparedVideo : gpudiag::ResourceClass::IdleImage;
        candidate.bytes = player->gpuBytes();
        candidate.idleSeconds = player->idleSeconds();
        candidate.inUse = activeMedia[i] != 0;
        candidates.push_back(candidate);
        refs.push_back({false, i});
    }
    for (size_t i = 0; i < scenes_.size(); ++i) {
        const std::unique_ptr<ScenePlayer>& player = scenes_[i];
        if (!player || player->state() != SceneState::Ready) {
            continue;
        }
        gpudiag::Candidate candidate;
        candidate.kind = gpudiag::ResourceClass::Scene3d;
        candidate.bytes = player->stats().gpuBytes;
        candidate.idleSeconds = player->idleSeconds();
        candidate.inUse = activeScenes[i] != 0;
        candidates.push_back(candidate);
        refs.push_back({true, i});
    }
    gpudiag::EvictionRequest request;
    request.currentBytes = estimate;
    request.targetBytes = target;
    request.minIdleSeconds = gpudiag::minIdleSecondsFor(pressure_.level());
    request.maxCount = 8;
    for (const size_t pick : gpudiag::planEviction(candidates, request)) {
        const Ref& ref = refs[pick];
        const std::uint64_t bytes = candidates[pick].bytes;
        std::string label;
        if (ref.scene) {
            label = scenes_[ref.index]->label();
            scenes_[ref.index]->release();
        } else {
            label = media_[ref.index]->label();
            media_[ref.index]->release();
        }
        releasedBytes_ += bytes;
        ++releasedCount_;
        logLine("Released " + std::string(gpudiag::resourceClassName(candidates[pick].kind)) + " '" + label + "' (" + std::to_string(bytes / gpudiag::kMiB) + " MB) because the graphics memory is over the budget");
    }
}

void Engine::serviceMemory() {
    const unsigned long long streamed = streamedUploadBytes();
    if (streamed >= lastStreamedBytes_) {
        traffic_.add(streamed - lastStreamedBytes_);
    }
    lastStreamedBytes_ = streamed;
    traffic_.advance(clock_);
    if (clock_ - driverSampledAt_ >= 1.0) {
        driverSampledAt_ = clock_;
        sampleDriverMemory();
    }
    if (clock_ - memoryCheckAt_ < 0.25) {
        return;
    }
    const double elapsed = std::min(clock_ - memoryCheckAt_, 1.0);
    memoryCheckAt_ = clock_;
    refreshDiagnostics();
    const int before = appliedPressure_;
    effectiveBudget_ = gpudiag::effectiveBudget(memoryPolicy_.budgetBytes, memoryPolicy_.reserveBytes, diagnostics_.estimateBytes, driverMemory_);
    const int level = pressure_.update(elapsed, diagnostics_.estimateBytes, effectiveBudget_);
    if (level != before) {
        appliedPressure_ = level;
        diagnostics_.pressureLevel = level;
        logLine("Graphics memory pressure step " + std::to_string(level) + " of " + std::to_string(gpudiag::kMaxPressureLevel));
    }
    if (memoryTrimming() && !transition_.active) {
        const std::uint64_t estimate = diagnostics_.estimateBytes;
        if (estimate > effectiveBudget_) {
            trimMemory(estimate, gpudiag::lowWater(effectiveBudget_));
        } else if (level > 0 && estimate > gpudiag::recoveryWater(effectiveBudget_)) {
            trimMemory(estimate, gpudiag::recoveryWater(effectiveBudget_));
        }
    }
}

GpuMemory Engine::gpuMemory() const {
    GpuMemory memory;
    for (const RenderTarget* target : {&layerA_, &layerB_, &compA_, &compB_, &out_, &deckTex_[0], &deckTex_[1], &layerLoA_, &layerLoB_, &mixA_, &mixB_, &groupTarget_[0], &groupTarget_[1], &alphaScratch_, &previewA_, &previewB_, &generatorPreview_, &chainPreviewA_, &chainPreviewB_, &transitionPreview_}) {
        memory.targets += target->bytes();
    }
    for (const RenderTarget& preview : mixPreviews_) {
        memory.targets += preview.bytes();
    }
    memory.targets += static_cast<size_t>(layerFadeBytes()) + spareBytes();
    memory.feedback = feedbackBytes();
    memory.targets += static_cast<size_t>(colorStageBytes());
    memory.targets += static_cast<size_t>(linearBytes());
    for (const RenderTarget& target : clipThumbs_) {
        memory.thumbnails += target.bytes();
    }
    for (const RenderTarget& target : previews_) {
        memory.thumbnails += target.bytes();
    }
    memory.routing = routeBytes();
    memory.sceneDepth = sceneRenderer_.depthBytes();
    memory.shaderBuffers = shaderBufferBytes();
    for (const std::unique_ptr<LiveInput>& input : liveInputs_) {
        if (input) {
            memory.live += static_cast<size_t>(input->info().memory.total());
        }
    }
    if (person_) {
        memory.live += static_cast<size_t>(person_->gpuBytes());
    }
    for (const std::unique_ptr<MediaPlayer>& player : media_) {
        if (player) {
            memory.media += static_cast<size_t>(player->gpuBytes());
            if (player->isVideo()) {
                const VideoMemory video = player->videoMemory();
                memory.video.output += video.output;
                memory.video.planes += video.planes;
                memory.video.compressed += video.compressed;
                memory.video.staging += video.staging;
            }
        }
    }
    for (const std::unique_ptr<ScenePlayer>& player : scenes_) {
        if (player && player->state() == SceneState::Ready) {
            memory.sceneGeometry += player->stats().gpuBytes;
        }
    }
    for (const std::unique_ptr<GeneratorPlayer>& player : generators_) {
        if (player) {
            memory.generators += static_cast<size_t>(player->gpuBytes());
        }
    }
    if (textEditor_) {
        memory.generators += static_cast<size_t>(textEditor_->gpuBytes());
    }
    if (particleEditor_) {
        memory.generators += static_cast<size_t>(particleEditor_->gpuBytes());
    }
    return memory;
}

bool Engine::isSceneClip(int clip) const {
    return clip >= 0 && static_cast<size_t>(clip) < scenes_.size() && scenes_[static_cast<size_t>(clip)];
}

ScenePlayer* Engine::scenePlayer(int clip) {
    return isSceneClip(clip) ? scenes_[static_cast<size_t>(clip)].get() : nullptr;
}

bool Engine::ensureClip(size_t index) {
    if (index >= clips_.size()) {
        return false;
    }
    if (offline_) {
        const ClipDef& def = clipLibrary()[index];
        if (def.isLive() || def.kind == ClipKind::SpoutSource) {
            ++offlineSkippedLive_;
            return false;
        }
    }
    if (index < scenes_.size() && scenes_[index]) {
        if (!offline_) {
            return ensureScene(index);
        }
        return offlineAwait([&]() { return ensureScene(index); }, [&]() { return scenes_[index]->state() == SceneState::Failed; });
    }
    if (index < media_.size() && media_[index]) {
        if (!offline_) {
            return ensureMedia(index);
        }
        return offlineAwait([&]() { return ensureMedia(index); }, [&]() { return media_[index]->state() == MediaState::Failed; });
    }
    if (index < generators_.size() && generators_[index]) {
        if (!offline_) {
            return ensureGenerator(index);
        }
        return offlineAwait([&]() { return ensureGenerator(index); }, [&]() { return generators_[index]->state() == GeneratorState::Failed; });
    }
    if (clipLibrary()[index].isRoute() || clipLibrary()[index].isClipList()) {
        return true;
    }
    ClipProgram& clip = clips_[index];
    if (clip.tried) {
        return clip.ready();
    }
    if (!clipPrepared(index)) {
        return false;
    }
    forgetPrepared(ProgramKind::Clip, std::to_string(index));
    clip.tried = true;
    clip.error.clear();
    const ClipDef& def = clipLibrary()[index];
    if (!def.error.empty()) {
        clip.error = def.error;
        return false;
    }
    if (def.isAdvancedShader()) {
        return buildAdvancedClip(index, def, clip);
    }
    std::string error;
    GLuint program = buildProgram(clipVertexSource(), clipFragmentSource(def), &error);
    if (!program) {
        logLine("Clip shader '" + def.name + "' failed: " + error);
        clip.error = error.size() > 4000 ? utf::cut(error, 4000) : error;
        return false;
    }
    clip.id = program;
    clip.time = glGetUniformLocation(program, "uTime");
    clip.beat = glGetUniformLocation(program, "uBeat");
    clip.bpm = glGetUniformLocation(program, "uBpm");
    clip.res = glGetUniformLocation(program, "uRes");
    clip.colorA = glGetUniformLocation(program, "uColorA");
    clip.colorB = glGetUniformLocation(program, "uColorB");
    clip.rainbow = glGetUniformLocation(program, "uRainbow");
    clip.scale = glGetUniformLocation(program, "uScale");
    clip.audio = glGetUniformLocation(program, "uAudio");
    clip.kick = glGetUniformLocation(program, "uKick");
    clip.audioTex = glGetUniformLocation(program, "uAudioTex");
    return true;
}

void Engine::releaseClipProgram(ClipProgram& clip) {
    if (clip.id) {
        glDeleteProgram(clip.id);
        clip.id = 0;
    }
    for (PassProgram& pass : clip.passes) {
        if (pass.id) {
            glDeleteProgram(pass.id);
        }
    }
    clip.passes.clear();
}

Engine::PassProgram Engine::passProgramFor(GLuint program, const ShaderPlan& plan) const {
    PassProgram pass;
    pass.id = program;
    pass.time = glGetUniformLocation(program, "uTime");
    pass.beat = glGetUniformLocation(program, "uBeat");
    pass.bpm = glGetUniformLocation(program, "uBpm");
    pass.res = glGetUniformLocation(program, "uRes");
    pass.colorA = glGetUniformLocation(program, "uColorA");
    pass.colorB = glGetUniformLocation(program, "uColorB");
    pass.rainbow = glGetUniformLocation(program, "uRainbow");
    pass.scale = glGetUniformLocation(program, "uScale");
    pass.audio = glGetUniformLocation(program, "uAudio");
    pass.kick = glGetUniformLocation(program, "uKick");
    pass.audioTex = glGetUniformLocation(program, "uAudioTex");
    pass.frame = glGetUniformLocation(program, "uFrame");
    pass.delta = glGetUniformLocation(program, "uDelta");
    pass.mix = glGetUniformLocation(program, "uMix");
    pass.fxBlend = glGetUniformLocation(program, "uFxBlend");
    pass.picture = glGetUniformLocation(program, "uPicture");
    pass.progress = glGetUniformLocation(program, "uProgress");
    pass.wallClock = glGetUniformLocation(program, "uWallClock");
    for (size_t k = 0; k < plan.params.size() && k < pass.param.size(); ++k) {
        pass.param[k] = glGetUniformLocation(program, plan.params[k].name.c_str());
    }
    for (int c = 0; c < kShaderChannels; ++c) {
        const std::string index = std::to_string(c);
        pass.channel[static_cast<size_t>(c)] = glGetUniformLocation(program, ("uChannel" + index).c_str());
        pass.channelRes[static_cast<size_t>(c)] = glGetUniformLocation(program, ("uChannelRes[" + index + "]").c_str());
        pass.channelTime[static_cast<size_t>(c)] = glGetUniformLocation(program, ("uChannelTime[" + index + "]").c_str());
    }
    return pass;
}

bool Engine::buildPlanPasses(const ShaderPlan& plan, bool shadertoy, const std::string& name, std::vector<PassProgram>& out, std::string& errors) {
    std::vector<PassProgram> passes;
    for (int p = 0; p < static_cast<int>(plan.passes.size()); ++p) {
        std::string error;
        const GLuint program = buildProgram(clipVertexSource(), planPassFragmentSource(plan, shadertoy, p), &error);
        if (!program) {
            errors += plan.passes[static_cast<size_t>(p)].label() + ":\n" + error + "\n";
            continue;
        }
        PassProgram pass = passProgramFor(program, plan);
        passes.push_back(pass);
    }
    if (!errors.empty()) {
        for (const PassProgram& pass : passes) {
            glDeleteProgram(pass.id);
        }
        logLine("Shader '" + name + "' failed: " + errors);
        return false;
    }
    out = std::move(passes);
    return true;
}

bool Engine::buildAdvancedClip(size_t index, const ClipDef& def, ClipProgram& clip) {
    (void)index;
    std::string errors;
    std::vector<PassProgram> passes;
    if (!buildPlanPasses(*def.plan, def.shadertoy, def.name, passes, errors)) {
        clip.error = errors.size() > 4000 ? utf::cut(errors, 4000) : errors;
        return false;
    }
    clip.passes = std::move(passes);
    return true;
}

bool Engine::ensureEffect(size_t index) {
    if (index >= effects_.size()) {
        return false;
    }
    EffectProgram& effect = effects_[index];
    if (effect.tried) {
        return effect.id != 0 || !effect.passes.empty();
    }
    if (!effectPrepared(index)) {
        return false;
    }
    forgetPrepared(ProgramKind::Effect, std::to_string(index));
    effect.tried = true;
    const EffectDef& def = effectLibrary()[index];
    if (def.isGraph && !def.error.empty()) {
        logLine("Node effect '" + def.name + "' has an error: " + def.error);
        return false;
    }
    if (def.isPlugin && !def.error.empty()) {
        effect.error = def.error;
        return false;
    }
    const bool builtInPlan = def.plan && !def.isIsf && !def.isGraph && !def.isPlugin;
    if (def.isIsf || (def.isGraph && def.plan) || builtInPlan) {
        if (!def.error.empty() || !def.plan || def.plan->passes.empty()) {
            effect.error = def.error;
            return false;
        }
        std::string errors;
        std::vector<PassProgram> passes;
        if (!buildPlanPasses(*def.plan, builtInPlan, def.name, passes, errors)) {
            effect.error = errors.size() > 4000 ? utf::cut(errors, 4000) : errors;
            return false;
        }
        effect.passes = std::move(passes);
        effect.plan = def.plan;
        return true;
    }
    std::string error;
    GLuint program = buildProgram(clipVertexSource(), effectFragmentSource(static_cast<int>(index), feedbackRateIndependent_), &error);
    if (!program) {
        logLine("Effect shader '" + def.name + "' failed: " + error);
        return false;
    }
    effect.id = program;
    effect.tex = glGetUniformLocation(program, "uTex");
    effect.prev = glGetUniformLocation(program, "uPrev");
    effect.params = glGetUniformLocation(program, "uParams");
    effect.paramsX = glGetUniformLocation(program, "uParamsX");
    effect.time = glGetUniformLocation(program, "uTime");
    effect.beat = glGetUniformLocation(program, "uBeat");
    effect.aspect = glGetUniformLocation(program, "uAspect");
    effect.res = glGetUniformLocation(program, "uRes");
    effect.audio = glGetUniformLocation(program, "uAudio");
    effect.kick = glGetUniformLocation(program, "uKick");
    effect.audioTex = glGetUniformLocation(program, "uAudioTex");
    effect.mix = glGetUniformLocation(program, "uMix");
    effect.fxBlend = glGetUniformLocation(program, "uFxBlend");
    effect.delta = glGetUniformLocation(program, "uDelta");
    effect.clock = glGetUniformLocation(program, "uClock");
    effect.fadeExact = glGetUniformLocation(program, "uFadeExact");
    effect.macros = def.usesMacros ? glGetUniformLocation(program, "uMacros") : -1;
    effect.person = glGetUniformLocation(program, "uPerson");
    effect.personOn = glGetUniformLocation(program, "uPersonOn");
    effect.personFit = glGetUniformLocation(program, "uPersonFit");
    effect.pluginTex = def.isPlugin ? glGetUniformLocation(program, "uPlugin") : -1;
    effect.pluginReady = def.isPlugin ? glGetUniformLocation(program, "uPluginReady") : -1;
    effect.alphaMode = glGetUniformLocation(program, "uAlphaMode");
    effect.alphaSource = glGetUniformLocation(program, "uAlphaSource");
    effect.usesPrevious = def.usesPrevious;
    return true;
}

int Engine::prepareAll(std::string& report) {
    int failed = 0;
    for (size_t i = 0; i < clips_.size(); ++i) {
        if (i < scenes_.size() && scenes_[i] && sceneRenderer_.ready() && !scenes_[i]->wait()) {
            ++failed;
            report += "scene " + clipLibrary()[i].name + ": " + scenes_[i]->error() + "\n";
            continue;
        }
        if (i < generators_.size() && generators_[i]) {
            std::string generatorError;
            if (!generatorGl_.ensure(generatorError)) {
                ++failed;
                report += "generator " + clipLibrary()[i].name + ": " + generatorError + "\n";
                continue;
            }
            GeneratorPlayer& player = *generators_[i];
            for (int attempt = 0; attempt < 600; ++attempt) {
                const GeneratorState state = player.poll(out_.height);
                if (state != GeneratorState::Idle && state != GeneratorState::Loading) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            if (player.state() != GeneratorState::Ready) {
                ++failed;
                report += "generator " + clipLibrary()[i].name + ": " + player.error() + "\n";
            }
            continue;
        }
        if (!ensureClip(i)) {
            ++failed;
            report += "clip " + clipLibrary()[i].name + "\n";
        }
    }
    for (size_t i = 0; i < effects_.size(); ++i) {
        if (effectLibrary()[i].isGraph || effectLibrary()[i].isIsf || effectLibrary()[i].isPlugin) {
            continue;
        }
        if (!ensureEffect(i)) {
            ++failed;
            report += "effect " + effectLibrary()[i].name + "\n";
        }
    }
    for (size_t i = 0; i < effects_.size(); ++i) {
        if (effectLibrary()[i].rateBody.empty()) {
            continue;
        }
        std::string variantError;
        const GLuint program = buildProgram(clipVertexSource(), effectFragmentSource(static_cast<int>(i), !feedbackRateIndependent_), &variantError);
        if (program == 0) {
            ++failed;
            report += "effect " + effectLibrary()[i].name + " (frame rate independent variant): " + variantError + "\n";
        } else {
            glDeleteProgram(program);
        }
    }
    failed += checkNodeCatalogue(report);
    renderClipThumbnails(static_cast<int>(clips_.size()));
    return failed;
}

void Engine::shutdown() {
    releaseShaderPlayground();
    releaseDepthGpu();
    preparing_.clear();
    programs::dropAll();
    for (auto& entry : effectLuts()) {
        entry.second.load.drop(mediajobs::closing());
        if (entry.second.texture != 0) {
            glDeleteTextures(1, &entry.second.texture);
        }
    }
    effectLuts().clear();
    if (drawingProgram_ != 0) {
        glDeleteProgram(drawingProgram_);
        drawingProgram_ = 0;
    }
    drawingOverlay_ = 0;
    profiler_.destroy();
    if (gpuQueries_[0]) {
        glDeleteQueries(kGpuQueries, gpuQueries_.data());
        gpuQueries_.fill(0);
        gpuPending_.fill(false);
    }
    previewA_.destroy();
    previewB_.destroy();
    for (RenderTarget& target : previewFeedback_) {
        target.destroy();
    }
    generatorPreview_.destroy();
    chainPreviewA_.destroy();
    chainPreviewB_.destroy();
    for (RenderTarget& target : chainPreviewFeedback_) {
        target.destroy();
    }
    alphaScratch_.destroy();
    if (unpremultiplyProgram_) {
        glDeleteProgram(unpremultiplyProgram_);
        unpremultiplyProgram_ = 0;
    }
    for (SpoutInput& slot : spoutSlots_) {
        slot.release();
    }
    for (std::unique_ptr<LiveInput>& input : liveInputs_) {
        input.reset();
    }
    if (spoutProgram_.id) {
        glDeleteProgram(spoutProgram_.id);
        spoutProgram_ = SpoutProgram{};
    }
    if (mediaProgram_.id) {
        glDeleteProgram(mediaProgram_.id);
        mediaProgram_ = MediaProgram{};
    }
    for (ClipProgram& clip : clips_) {
        releaseClipProgram(clip);
    }
    clips_.clear();
    for (auto& entry : shaderStates_) {
        entry.second.destroy();
    }
    shaderStates_.clear();
    releasePluginEffects(true);
    if (blackTexture_) {
        glDeleteTextures(1, &blackTexture_);
        blackTexture_ = 0;
    }
    if (channelSamplers_[0]) {
        glDeleteSamplers(static_cast<GLsizei>(channelSamplers_.size()), channelSamplers_.data());
        channelSamplers_.fill(0);
    }
    deferredThumbs_.clear();
    scenes_.clear();
    media_.clear();
    loopTwins_.clear();
    if (!mediajobs::finish(5.0)) {
        logLine("A video, picture or 3D file did not answer while closing, NyrexVJ ends without waiting for it");
    }
    freshMedia_.clear();
    generators_.clear();
    deferredGeneratorThumbs_.clear();
    textEditor_.reset();
    particleEditor_.reset();
    generatorGl_.release();
    videoGpu_.destroy();
    colorStage_.destroy();
    colorScratch_.destroy();
    destroyLinear();
    deferredMediaThumbs_.clear();
    sceneRenderer_.shutdown();
    for (EffectProgram& effect : effects_) {
        if (effect.id) {
            glDeleteProgram(effect.id);
        }
    }
    effects_.clear();
    releaseSliceMasks(true);
    for (GLuint program : {composite_.id, blend_.id, rack_.id, mix_.id, transform_.id, final_.id, thumb_.id, transition_program_.id}) {
        if (program) {
            glDeleteProgram(program);
        }
    }
    releaseIdleSpares(true);
    clipLists_.clear();
    composite_ = CompositeProgram{};
    blend_ = BlendProgram{};
    rack_ = BlendProgram{};
    mix_ = MixProgram{};
    transform_ = TransformProgram{};
    final_ = FinalProgram{};
    thumb_ = ThumbProgram{};
    transition_program_ = TransitionProgram{};
    destroyCustomTransitions();
    transitionPreview_.destroy();
    for (RenderTarget& thumb : clipThumbs_) {
        thumb.destroy();
    }
    clipThumbs_.clear();
    for (RenderTarget& preview : previews_) {
        preview.destroy();
    }
    destroyFeedback();
    destroyTargets();
    if (audioTexture_) {
        glDeleteTextures(1, &audioTexture_);
        audioTexture_ = 0;
    }
    strip_.shutdown();
    triangle_.destroy();
}

std::pair<RenderTarget*, RenderTarget*> Engine::layerTargetsFor(const Layer& layer, RenderTarget* source, RenderTarget* scratch) {
    if (layer.resolution <= 0 || layer.resolution > 5 || out_.width <= 0 || out_.height <= 0) {
        return {source, scratch};
    }
    static const float kScales[] = {1.0f, 1.0f, 0.75f, 0.5f, 0.25f};
    int width = out_.width;
    int height = out_.height;
    if (layer.resolution == 5) {
        width = std::clamp(layer.customWidth, 16, 8192);
        height = std::clamp(layer.customHeight, 16, 8192);
    } else {
        width = scaledDimension(out_.width, kScales[layer.resolution]);
        height = scaledDimension(out_.height, kScales[layer.resolution]);
    }
    if (source != nullptr && width == source->width && height == source->height) {
        return {source, scratch};
    }
    if (ownLayerTargets_.size() > 8 && ownLayerTargets_.find({width, height}) == ownLayerTargets_.end()) {
        for (auto& entry : ownLayerTargets_) {
            spareUse_.erase(&entry.second.first);
            entry.second.first.destroy();
            entry.second.second.destroy();
        }
        ownLayerTargets_.clear();
    }
    std::pair<RenderTarget, RenderTarget>& pair = ownLayerTargets_[{width, height}];
    const bool ready = pair.first.fbo && pair.second.fbo && pair.first.width == width && pair.first.height == height;
    if (!ready && !(makeTarget(pair.first, width, height) && makeTarget(pair.second, width, height))) {
        pair.first.destroy();
        pair.second.destroy();
        return {source, scratch};
    }
    noteSpareUse(pair.first);
    return {&pair.first, &pair.second};
}

void Engine::noteSpareUse(const RenderTarget& target) {
    spareUse_[&target] = frameId_;
}

void Engine::releaseIdleSpares(bool everything) {
    const auto idle = [this, everything](const RenderTarget& target) {
        const auto used = spareUse_.find(&target);
        return everything || used == spareUse_.end() || frameId_ - used->second > kSpareIdleFrames;
    };
    const auto sweep = [&](std::map<std::pair<int, int>, RenderTarget>& targets) {
        for (auto it = targets.begin(); it != targets.end();) {
            if (idle(it->second)) {
                spareUse_.erase(&it->second);
                it->second.destroy();
                it = targets.erase(it);
            } else {
                ++it;
            }
        }
    };
    sweep(rackTargets_);
    sweep(clipListTargets_);
    for (auto it = ownLayerTargets_.begin(); it != ownLayerTargets_.end();) {
        if (idle(it->second.first)) {
            spareUse_.erase(&it->second.first);
            it->second.first.destroy();
            it->second.second.destroy();
            it = ownLayerTargets_.erase(it);
        } else {
            ++it;
        }
    }
    MaskBelowPass& below = maskBelowPass();
    if (below.heldTarget.fbo != 0 && (everything || frameId_ - below.usedFrame > kSpareIdleFrames)) {
        below.heldTarget.destroy();
        below.outTarget.destroy();
    }
}

std::size_t Engine::spareBytes() const {
    std::size_t total = maskBelowPass().heldTarget.bytes() + maskBelowPass().outTarget.bytes();
    for (const auto* targets : {&rackTargets_, &clipListTargets_}) {
        for (const auto& entry : *targets) {
            total += entry.second.bytes();
        }
    }
    for (const auto& entry : ownLayerTargets_) {
        total += entry.second.first.bytes() + entry.second.second.bytes();
    }
    return total;
}

bool Engine::makeTarget(RenderTarget& target, int width, int height) {
    if (deepCompose_ && target.createFloat(width, height)) {
        return true;
    }
    return target.create(width, height);
}

void Engine::setDeepCompose(bool on) {
    if (on == deepCompose_) {
        return;
    }
    deepCompose_ = on;
    if (!out_.fbo) {
        return;
    }
    const int width = out_.width;
    const int height = out_.height;
    layerLoA_.destroy();
    layerLoB_.destroy();
    layerScale_ = 1.0f;
    if (!createTargets(width, height)) {
        deepCompose_ = false;
        createTargets(width, height);
        logLine("16 bit composition could not be allocated, back to 8 bit");
        return;
    }
    logLine(on ? "Composition with 16 bit per channel" : "Composition with 8 bit per channel");
}

bool Engine::createTargets(int width, int height) {
    destroyTransitionTargets();
    destroyFadeTargets();
    linA_.destroy();
    linB_.destroy();
    destroyMixTargets();
    releaseRouting();
    return makeTarget(layerA_, width, height) && makeTarget(layerB_, width, height) && makeTarget(compA_, width, height) && makeTarget(compB_, width, height) && makeTarget(out_, width, height);
}

void Engine::destroyTransitionTargets() {
    for (RenderTarget& target : deckTex_) {
        target.destroy();
    }
    transitionTargetsReady_ = false;
    transition_ = Transition{};
}

std::uint64_t Engine::layerFadeBytes() const {
    std::uint64_t total = 0;
    for (size_t i = 0; i < fadeLast_.size(); ++i) {
        total += static_cast<std::uint64_t>(fadeLast_[i].bytes()) + static_cast<std::uint64_t>(fadeFrom_[i].bytes());
    }
    return total;
}

void Engine::destroyFadeTargets() {
    for (size_t i = 0; i < fadeLast_.size(); ++i) {
        fadeLast_[i].destroy();
        fadeFrom_[i].destroy();
        layerFade_[i] = LayerFade{};
    }
}

bool Engine::ensureFadeTargets(int layer, int width, int height) {
    const size_t li = static_cast<size_t>(layer);
    if (fadeLast_[li].fbo && fadeFrom_[li].fbo && fadeLast_[li].width == width && fadeLast_[li].height == height) {
        return true;
    }
    fadeLast_[li].destroy();
    fadeFrom_[li].destroy();
    layerFade_[li] = LayerFade{};
    if (makeTarget(fadeLast_[li], width, height) && makeTarget(fadeFrom_[li], width, height)) {
        return true;
    }
    fadeLast_[li].destroy();
    fadeFrom_[li].destroy();
    return false;
}

RenderTarget* Engine::applyLayerFade(int layer, int clipIndex, const Layer& source, RenderTarget* result, RenderTarget* spare) {
    const size_t li = static_cast<size_t>(layer);
    float seconds = source.transitionSeconds;
    int type = source.transitionRandom ? -1 : source.transitionType;
    if (source.activeColumn >= 0 && source.activeColumn < kColumnCount) {
        const ClipTransport& own = source.transport[static_cast<size_t>(source.activeColumn)];
        if (own.transitionSeconds >= 0.0f) {
            seconds = own.transitionSeconds;
        }
        if (own.transition >= 0) {
            type = own.transition;
        }
    }
    const bool anyOwn = std::any_of(source.transport.begin(), source.transport.end(), [](const ClipTransport& item) { return item.transitionSeconds > 0.0f; });
    const bool wanted = seconds > 0.0f || anyOwn || layerFade_[li].running || layerFade_[li].haveLast;
    if (!wanted || result == nullptr) {
        return result;
    }
    if (seconds <= 0.0f && !anyOwn) {
        layerFade_[li] = LayerFade{};
        return result;
    }
    if (!ensureFadeTargets(layer, result->width, result->height)) {
        return result;
    }
    const LayerFadeStep step = stepLayerFade(layerFade_[li], clipIndex, source.activeColumn, std::max(seconds, 1.0e-4f), type, clock_);
    RenderTarget* shown = result;
    if (step.swapToFrom) {
        std::swap(fadeLast_[li], fadeFrom_[li]);
    }
    if (step.blend && spare != nullptr && spare != result) {
        transitionPass(fadeFrom_[li], *result, step.progress, step.type, *spare);
        shown = spare;
    }
    if (step.capture) {
        blit(*shown, fadeLast_[li]);
        fadeUsed_ = true;
    }
    return shown;
}

bool Engine::ensureTransitionTargets() {
    if (transitionTargetsReady_) {
        return true;
    }
    if (!out_.fbo) {
        return false;
    }
    if (makeTarget(deckTex_[0], out_.width, out_.height) && makeTarget(deckTex_[1], out_.width, out_.height)) {
        transitionTargetsReady_ = true;
        transitionIdle_.reset();
        return true;
    }
    for (RenderTarget& target : deckTex_) {
        target.destroy();
    }
    return false;
}

void Engine::destroyTargets() {
    destroyTransitionTargets();
    destroyMixTargets();
    releaseRouting();
    layerLoA_.destroy();
    layerLoB_.destroy();
    layerA_.destroy();
    layerB_.destroy();
    compA_.destroy();
    compB_.destroy();
    out_.destroy();
}

void Engine::setQuality(int mode, double budgetMs) {
    const int clamped = clampQualityMode(mode);
    if (clamped != qualityMode_) {
        qualityMode_ = clamped;
        qualityController_.reset();
    }
    if (budgetMs > 0.0) {
        qualityBudgetMs_ = budgetMs;
    }
}

void Engine::updateQuality() {
    float scale = fixedQualityScale(qualityMode_);
    if (qualityMode_ == QualityAuto) {
        scale = qualityController_.update(gpuMs_, qualityBudgetMs_);
    }
    if (effectiveBudget_ > 0 && memoryPolicy_.lowerQuality) {
        scale = std::min(scale, gpudiag::layerScaleCap(pressure_.level()));
    }
    if (!out_.fbo) {
        return;
    }
    const bool wantScaled = scale >= 0.001f && scale < 0.999f;
    if (!wantScaled) {
        const bool fullReady = layerA_.fbo && layerB_.fbo && layerA_.width == out_.width && layerA_.height == out_.height;
        if (!fullReady && !(makeTarget(layerA_, out_.width, out_.height) && makeTarget(layerB_, out_.width, out_.height))) {
            layerA_.destroy();
            layerB_.destroy();
            return;
        }
        layerLoA_.destroy();
        layerLoB_.destroy();
        if (layerScale_ < 0.999f) {
            logLine("Layer resolution 100 %");
        }
        layerScale_ = 1.0f;
        return;
    }
    const int width = scaledDimension(out_.width, scale);
    const int height = scaledDimension(out_.height, scale);
    const bool loReady = layerLoA_.fbo && layerLoB_.fbo && layerLoA_.width == width && layerLoA_.height == height;
    if (!loReady && !(makeTarget(layerLoA_, width, height) && makeTarget(layerLoB_, width, height))) {
        layerLoA_.destroy();
        layerLoB_.destroy();
        return;
    }
    layerA_.destroy();
    layerB_.destroy();
    if (std::fabs(scale - layerScale_) > 0.001f) {
        logLine("Layer resolution " + std::to_string(static_cast<int>(scale * 100.0f + 0.5f)) + " %");
    }
    layerScale_ = scale;
}

void Engine::destroyFeedback() {
    for (FeedbackTarget& target : feedback_) {
        target.destroy();
        target.sourceWidth = 0;
        target.sourceHeight = 0;
    }
    trimFeedbackPool(true);
}

size_t Engine::feedbackBytes() const {
    size_t total = 0;
    for (const FeedbackTarget& target : feedback_) {
        total += target.bytes();
    }
    for (const FeedbackTarget& target : previewFeedback_) {
        total += target.bytes();
    }
    for (const FeedbackTarget& target : chainPreviewFeedback_) {
        total += target.bytes();
    }
    for (const FeedbackTarget& target : feedbackPool_) {
        total += target.bytes();
    }
    return total;
}

FeedbackStats Engine::feedbackStats() const {
    FeedbackStats stats;
    const auto count = [&stats](const FeedbackTarget& target) {
        if (!target.fbo) {
            return;
        }
        ++stats.live;
        stats.liveBytes += target.bytes();
        if (target.width != target.sourceWidth || target.height != target.sourceHeight) {
            ++stats.reduced;
        }
    };
    for (const FeedbackTarget& target : feedback_) {
        count(target);
    }
    for (const FeedbackTarget& target : previewFeedback_) {
        count(target);
    }
    for (const FeedbackTarget& target : chainPreviewFeedback_) {
        count(target);
    }
    for (const FeedbackTarget& target : feedbackPool_) {
        ++stats.pooled;
        stats.pooledBytes += target.bytes();
    }
    stats.budget = feedbackBudget_;
    stats.created = feedbackCreated_;
    stats.reused = feedbackReused_;
    stats.denied = feedbackDenied_;
    stats.frozen = feedbackFrozen_;
    stats.reuse = feedbackReuse_;
    return stats;
}

void Engine::setFeedbackBudget(unsigned long long bytes) {
    if (bytes == feedbackBudget_) {
        return;
    }
    feedbackBudget_ = bytes;
    trimFeedbackPool(true);
    const FeedbackStats stats = feedbackStats();
    if (stats.reduced > 0 || (feedbackBudget_ > 0 && stats.liveBytes > feedbackBudget_)) {
        destroyFeedback();
        for (FeedbackTarget& target : previewFeedback_) {
            target.destroy();
            target.sourceWidth = 0;
            target.sourceHeight = 0;
        }
        for (FeedbackTarget& target : chainPreviewFeedback_) {
            target.destroy();
            target.sourceWidth = 0;
            target.sourceHeight = 0;
        }
    }
    feedbackReduceLogged_ = false;
    feedbackDenyLogged_ = false;
}

void Engine::setFeedbackReuse(bool on) {
    feedbackReuse_ = on;
    if (!on) {
        trimFeedbackPool(true);
    }
}

void Engine::setFeedbackRateIndependent(bool on) {
    if (on == feedbackRateIndependent_) {
        return;
    }
    feedbackRateIndependent_ = on;
    std::vector<size_t> changed;
    const std::vector<EffectDef>& library = effectLibrary();
    for (size_t i = 0; i < library.size(); ++i) {
        if (!library[i].rateBody.empty()) {
            changed.push_back(i);
        }
    }
    reloadNodeEffects(changed);
}

void Engine::trimFeedbackPool(bool everything) {
    for (auto it = feedbackPool_.begin(); it != feedbackPool_.end();) {
        const bool idle = frameId_ > it->idleSince && frameId_ - it->idleSince > kFeedbackPoolIdleFrames;
        if (everything || idle) {
            it->destroy();
            it = feedbackPool_.erase(it);
        } else {
            ++it;
        }
    }
}


namespace {

struct PluginGlLedger {
    std::atomic<long long> buffers{0};
    std::atomic<long long> textures{0};
    std::atomic<long long> fences{0};
    std::atomic<unsigned long long> created{0};
    std::atomic<unsigned long long> deleted{0};
};

PluginGlLedger& pluginGlLedger() {
    static PluginGlLedger ledger;
    return ledger;
}

void ledgerCreated(std::atomic<long long>& live) {
    ++live;
    ++pluginGlLedger().created;
}

void ledgerDeleted(std::atomic<long long>& live) {
    --live;
    ++pluginGlLedger().deleted;
}

double pluginEffectClock() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}

struct Engine::PluginFx {
    static constexpr size_t kRing = 3;
    static constexpr size_t kHanded = 8;
    struct Handed {
        unsigned long long sequence = 0;
        unsigned long long frame = 0;
        double at = 0.0;
    };
    std::unique_ptr<PluginEffect> effect;
    std::string key;
    std::array<GLuint, kRing> buffers{};
    std::array<GLsync, kRing> fences{};
    std::array<int, kRing> widths{};
    std::array<int, kRing> heights{};
    std::array<unsigned long long, kRing> readFrames{};
    std::array<double, kRing> readTimes{};
    std::array<Handed, kHanded> handed{};
    unsigned long long submitted = 0;
    unsigned long long reads = 0;
    unsigned long long readsSkipped = 0;
    unsigned long long handedCount = 0;
    unsigned long long refused = 0;
    unsigned long long shown = 0;
    unsigned long long repeated = 0;
    unsigned long long measured = 0;
    unsigned long long delaySum = 0;
    unsigned delayFrames = 0;
    unsigned delayFramesMax = 0;
    double delayMs = 0.0;
    double delayMsMax = 0.0;
    size_t next = 0;
    size_t oldest = 0;
    size_t busy = 0;
    size_t bufferBytes = 0;
    GLuint upload = 0;
    GLuint texture = 0;
    int textureWidth = 0;
    int textureHeight = 0;
    bool valid = false;
    unsigned long long lastUsed = 0;
    unsigned long long delivered = 0;
    double retryAt = 0.0;
    std::string error;
    std::string loggedError;
    PluginEffectResult result;
    struct GpuPass {
        GLuint program = 0;
        RenderTarget target;
        GLint input = -1;
        GLint previous = -1;
        GLint feedback = -1;
        GLint param = -1;
        GLint time = -1;
        GLint delta = -1;
        GLint resolution = -1;
        GLint audio = -1;
        GLint kick = -1;
        GLint beat = -1;
    };
    std::vector<GpuPass> gpu;
    RenderTarget gpuFeedback;
    bool gpuBuilt = false;
    bool gpuFailed = false;
    bool gpuNeedsFeedback = false;
    std::string gpuError;
    std::array<GLuint, 2> gpuQuery{};
    bool gpuQueryPending = false;
    int gpuOverBudget = 0;
    double gpuMs = 0.0;
    double gpuMsMax = 0.0;
    bool gpuTimed = false;
    unsigned long long gpuFrames = 0;

    void destroyGpu() {
        for (GpuPass& pass : gpu) {
            if (pass.program) {
                glDeleteProgram(pass.program);
                pass.program = 0;
            }
            if (pass.target.fbo) {
                pass.target.destroy();
                ledgerDeleted(pluginGlLedger().textures);
            }
        }
        gpu.clear();
        if (gpuFeedback.fbo) {
            gpuFeedback.destroy();
            ledgerDeleted(pluginGlLedger().textures);
        }
        if (gpuQuery[0]) {
            glDeleteQueries(2, gpuQuery.data());
            gpuQuery = {};
        }
        gpuQueryPending = false;
        gpuBuilt = false;
    }

    void dropReadbacks() {
        for (size_t i = 0; i < kRing; ++i) {
            if (fences[i]) {
                glDeleteSync(fences[i]);
                fences[i] = nullptr;
                ledgerDeleted(pluginGlLedger().fences);
            }
        }
        next = 0;
        oldest = 0;
        busy = 0;
    }

    void destroyGl() {
        dropReadbacks();
        for (GLuint& buffer : buffers) {
            if (buffer) {
                glDeleteBuffers(1, &buffer);
                buffer = 0;
                ledgerDeleted(pluginGlLedger().buffers);
            }
        }
        bufferBytes = 0;
        if (upload) {
            glDeleteBuffers(1, &upload);
            upload = 0;
            ledgerDeleted(pluginGlLedger().buffers);
        }
        if (texture) {
            glDeleteTextures(1, &texture);
            texture = 0;
            ledgerDeleted(pluginGlLedger().textures);
        }
        textureWidth = 0;
        textureHeight = 0;
        valid = false;
    }

    void reset() {
        if (effect) {
            effect->stop();
            effect.reset();
        }
        destroyGl();
        destroyGpu();
        gpuFailed = false;
        gpuError.clear();
        gpuOverBudget = 0;
        submitted = 0;
        handed.fill(Handed{});
    }
};

namespace {

constexpr unsigned long long kPluginEffectIdleFrames = 240;
constexpr double kPluginEffectRetrySeconds = 2.0;
constexpr double kPluginGpuBudgetMs = 6.0;
constexpr int kPluginGpuOverBudgetFrames = 3;

const char* kPluginGpuHeader = R"glsl(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uInput;
uniform sampler2D uPrevious;
uniform sampler2D uFeedback;
uniform vec4 uParam;
uniform float uTime;
uniform float uDelta;
uniform vec2 uResolution;
uniform vec4 uAudio;
uniform float uKick;
uniform float uBeat;
#line 1
)glsl";

const char* kPluginGpuFooter = R"glsl(
void main() {
    vec4 o = clamp(pass(vUv), 0.0, 1.0);
    fragColor = vec4(min(o.rgb, vec3(o.a)), o.a);
}
)glsl";

}

PluginGlObjects Engine::pluginGlObjects() {
    const PluginGlLedger& ledger = pluginGlLedger();
    PluginGlObjects objects;
    objects.buffers = ledger.buffers.load();
    objects.textures = ledger.textures.load();
    objects.fences = ledger.fences.load();
    objects.created = ledger.created.load();
    objects.deleted = ledger.deleted.load();
    return objects;
}

void Engine::setPluginHost(PluginHost* host) {
    if (host != plugins_) {
        releasePluginEffects(true);
    }
    plugins_ = host;
}

void Engine::releasePluginEffects(bool everything) {
    for (auto it = pluginFx_.begin(); it != pluginFx_.end();) {
        PluginFx& fx = *it->second;
        const bool idle = frameId_ > fx.lastUsed && frameId_ - fx.lastUsed > kPluginEffectIdleFrames;
        if (everything || idle) {
            fx.reset();
            it = pluginFx_.erase(it);
        } else {
            ++it;
        }
    }
}

PluginEffectUse Engine::pluginEffectUse(const std::string& key) const {
    PluginEffectUse use;
    unsigned long long delaySum = 0;
    for (const auto& entry : pluginFx_) {
        const PluginFx& fx = *entry.second;
        if (fx.key != key) {
            continue;
        }
        ++use.instances;
        use.frames += fx.delivered;
        use.reads += fx.reads;
        use.readsSkipped += fx.readsSkipped;
        use.handed += fx.handedCount;
        use.refused += fx.refused;
        use.shown += fx.shown;
        use.repeated += fx.repeated;
        use.measured += fx.measured;
        use.delayFrames = std::max(use.delayFrames, fx.delayFrames);
        use.delayFramesMax = std::max(use.delayFramesMax, fx.delayFramesMax);
        use.delayMs = std::max(use.delayMs, fx.delayMs);
        use.delayMsMax = std::max(use.delayMsMax, fx.delayMsMax);
        delaySum += fx.delaySum;
        if (fx.effect) {
            const PluginRunStats stats = fx.effect->stats();
            use.latencyMs = std::max(use.latencyMs, stats.lastLatencyMs);
            use.isolated = use.isolated || stats.isolated;
            use.restarts += stats.restarts;
        }
        if (!fx.error.empty()) {
            ++use.failed;
            if (use.error.empty()) {
                use.error = fx.error;
            }
        }
        if (fx.gpuBuilt && !fx.gpuFailed) {
            ++use.gpuRunning;
        }
        use.gpuFrames += fx.gpuFrames;
        use.gpuMs = std::max(use.gpuMs, fx.gpuMs);
        use.gpuMsMax = std::max(use.gpuMsMax, fx.gpuMsMax);
        use.gpuTimed = use.gpuTimed || fx.gpuTimed;
        if (!fx.gpuError.empty() && use.gpuError.empty()) {
            use.gpuError = fx.gpuError;
        }
    }
    if (plugins_ != nullptr) {
        const PluginSourceDesc* source = plugins_->findSource(key);
        use.gpuOffered = source != nullptr && !source->gpuPasses.empty();
        if (use.gpuError.empty() && source != nullptr && source->gpuPasses.empty()) {
            use.gpuError = source->gpuNote;
        }
    }
    use.delayFramesMean = use.measured > 0 ? static_cast<double>(delaySum) / static_cast<double>(use.measured) : 0.0;
    return use;
}

bool Engine::stepPluginGpu(PluginFx& fx, const PluginSourceDesc& source, const RenderTarget& in, const std::array<float, kParamCount>& params, GLuint& texture) {
    const auto fail = [&fx](const std::string& why) {
        fx.gpuFailed = true;
        fx.gpuError = why;
        fx.destroyGpu();
        logLine("Plugin effect " + fx.key + " leaves the graphics card: " + why);
        return false;
    };
    if (!fx.gpuBuilt) {
        fx.destroyGpu();
        fx.gpuNeedsFeedback = false;
        for (size_t p = 0; p < source.gpuPasses.size(); ++p) {
            const PluginGpuPass& pass = source.gpuPasses[p];
            std::string error;
            PluginFx::GpuPass built;
            built.program = buildProgram(clipVertexSource(), std::string(kPluginGpuHeader) + pass.fragment + kPluginGpuFooter, &error);
            if (built.program == 0) {
                fx.gpu.push_back(built);
                return fail("pass " + std::to_string(p + 1) + " does not compile: " + utf::cut(error, 400));
            }
            built.input = glGetUniformLocation(built.program, "uInput");
            built.previous = glGetUniformLocation(built.program, "uPrevious");
            built.feedback = glGetUniformLocation(built.program, "uFeedback");
            built.param = glGetUniformLocation(built.program, "uParam");
            built.time = glGetUniformLocation(built.program, "uTime");
            built.delta = glGetUniformLocation(built.program, "uDelta");
            built.resolution = glGetUniformLocation(built.program, "uResolution");
            built.audio = glGetUniformLocation(built.program, "uAudio");
            built.kick = glGetUniformLocation(built.program, "uKick");
            built.beat = glGetUniformLocation(built.program, "uBeat");
            fx.gpuNeedsFeedback = fx.gpuNeedsFeedback || pass.feedback;
            fx.gpu.push_back(built);
        }
        glGenQueries(2, fx.gpuQuery.data());
        fx.gpuBuilt = true;
        fx.gpuError.clear();
    }
    if (fx.gpuQueryPending) {
        GLint available = 0;
        glGetQueryObjectiv(fx.gpuQuery[1], GL_QUERY_RESULT_AVAILABLE, &available);
        if (available) {
            GLuint64 begin = 0;
            GLuint64 end = 0;
            glGetQueryObjectui64v(fx.gpuQuery[0], GL_QUERY_RESULT, &begin);
            glGetQueryObjectui64v(fx.gpuQuery[1], GL_QUERY_RESULT, &end);
            fx.gpuQueryPending = false;
            fx.gpuMs = end > begin ? static_cast<double>(end - begin) / 1.0e6 : 0.0;
            fx.gpuMsMax = std::max(fx.gpuMsMax, fx.gpuMs);
            fx.gpuTimed = true;
            if (!softwareRendererInUse()) {
                fx.gpuOverBudget = fx.gpuMs > kPluginGpuBudgetMs ? fx.gpuOverBudget + 1 : 0;
                if (fx.gpuOverBudget >= kPluginGpuOverBudgetFrames) {
                    char text[160];
                    std::snprintf(text, sizeof(text), "the passes took %.1f ms on the graphics card %d frames in a row, more than %.0f ms", fx.gpuMs, kPluginGpuOverBudgetFrames, kPluginGpuBudgetMs);
                    return fail(text);
                }
            }
        }
    }
    GLint previousFramebuffer = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFramebuffer);
    const bool timing = !fx.gpuQueryPending && fx.gpuQuery[0] != 0;
    if (timing) {
        glQueryCounter(fx.gpuQuery[0], GL_TIMESTAMP);
    }
    glDisable(GL_BLEND);
    const RenderTarget* previous = &in;
    for (size_t p = 0; p < fx.gpu.size(); ++p) {
        PluginFx::GpuPass& pass = fx.gpu[p];
        const float scale = source.gpuPasses[p].scale;
        const int width = std::max(1, static_cast<int>(std::lround(static_cast<double>(in.width) * scale)));
        const int height = std::max(1, static_cast<int>(std::lround(static_cast<double>(in.height) * scale)));
        if (pass.target.width != width || pass.target.height != height) {
            if (pass.target.fbo) {
                pass.target.destroy();
                ledgerDeleted(pluginGlLedger().textures);
            }
            if (!pass.target.create(width, height)) {
                glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previousFramebuffer));
                return fail("a texture of " + std::to_string(width) + " x " + std::to_string(height) + " could not be made");
            }
            ledgerCreated(pluginGlLedger().textures);
        }
        pass.target.bind();
        glUseProgram(pass.program);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, in.texture);
        glUniform1i(pass.input, 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, previous->texture);
        glUniform1i(pass.previous, 1);
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, fx.gpuFeedback.fbo ? fx.gpuFeedback.texture : blackTexture_);
        glUniform1i(pass.feedback, 5);
        glActiveTexture(GL_TEXTURE0);
        glUniform4f(pass.param, params[0], params[1], params[2], params[3]);
        glUniform1f(pass.time, static_cast<float>(std::fmod(time_, 1024.0)));
        glUniform1f(pass.delta, static_cast<float>(frameDelta_));
        glUniform2f(pass.resolution, static_cast<float>(width), static_cast<float>(height));
        glUniform4f(pass.audio, audio_.bass, audio_.mid, audio_.high, audio_.level);
        glUniform1f(pass.kick, audio_.kick);
        glUniform1f(pass.beat, static_cast<float>(beat_));
        triangle_.draw();
        previous = &pass.target;
    }
    const RenderTarget& last = fx.gpu.back().target;
    if (fx.gpuNeedsFeedback) {
        if (fx.gpuFeedback.width != last.width || fx.gpuFeedback.height != last.height) {
            if (fx.gpuFeedback.fbo) {
                fx.gpuFeedback.destroy();
                ledgerDeleted(pluginGlLedger().textures);
            }
            if (fx.gpuFeedback.create(last.width, last.height)) {
                ledgerCreated(pluginGlLedger().textures);
                fx.gpuFeedback.bind();
                glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
                glClear(GL_COLOR_BUFFER_BIT);
            }
        }
        if (fx.gpuFeedback.fbo) {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, last.fbo);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fx.gpuFeedback.fbo);
            glBlitFramebuffer(0, 0, last.width, last.height, 0, 0, last.width, last.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        }
    }
    if (timing) {
        glQueryCounter(fx.gpuQuery[1], GL_TIMESTAMP);
        fx.gpuQueryPending = true;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previousFramebuffer));
    ++fx.gpuFrames;
    ++fx.delivered;
    ++fx.shown;
    texture = last.texture;
    return true;
}

bool Engine::stepPluginEffect(size_t effectIndex, const void* slotKey, const RenderTarget& in, const std::array<float, kParamCount>& params, GLuint& texture) {
    texture = 0;
    if (plugins_ == nullptr || in.width <= 0 || in.height <= 0 || effectIndex >= effectLibrary().size()) {
        return false;
    }
    const std::string& key = effectLibrary()[effectIndex].pluginKey;
    std::shared_ptr<PluginFx>& entry = pluginFx_[slotKey];
    if (!entry) {
        entry = std::make_shared<PluginFx>();
    }
    PluginFx& fx = *entry;
    fx.lastUsed = frameId_;
    if (fx.key != key) {
        fx.reset();
        fx.key = key;
        fx.error.clear();
        fx.retryAt = 0.0;
    }
    const PluginSourceDesc* source = plugins_->findSource(key);
    if (source != nullptr && !source->gpuPasses.empty() && !fx.gpuFailed) {
        if (fx.effect) {
            fx.effect->stop();
            fx.effect.reset();
            fx.destroyGl();
        }
        if (stepPluginGpu(fx, *source, in, params, texture)) {
            fx.error.clear();
            return true;
        }
        if (!fx.gpuFailed) {
            return false;
        }
    }
    if (offline_) {
        return false;
    }
    if (in.width > kPluginEffectMaxWidth || in.height > kPluginEffectMaxHeight) {
        fx.error = "The picture is larger than 1920 x 1080. The effect is skipped";
        if (fx.effect) {
            fx.reset();
        }
        return false;
    }
    if (fx.effect && fx.effect->failed()) {
        fx.error = fx.effect->error();
        if (fx.loggedError != fx.error) {
            fx.loggedError = fx.error;
            logLine("Plugin effect " + key + " stopped: " + fx.error);
        }
        fx.reset();
        fx.retryAt = pluginEffectClock() + kPluginEffectRetrySeconds;
    }
    if (!fx.effect) {
        const double now = pluginEffectClock();
        if (now < fx.retryAt) {
            return false;
        }
        fx.retryAt = now + kPluginEffectRetrySeconds;
        std::string error;
        fx.effect = plugins_->openEffect(key, error);
        if (!fx.effect) {
            fx.error = error;
            if (fx.loggedError != error) {
                fx.loggedError = error;
                logLine("Plugin effect " + key + " cannot start: " + error);
            }
            return false;
        }
        fx.error.clear();
        fx.loggedError.clear();
    }
    fx.error.clear();

    GLint previousPack = 0;
    GLint previousUnpack = 0;
    GLint previousRead = 0;
    GLint previousTexture = 0;
    GLint previousPackAlignment = 4;
    GLint previousUnpackAlignment = 4;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &previousPack);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &previousUnpack);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    glGetIntegerv(GL_PACK_ALIGNMENT, &previousPackAlignment);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousUnpackAlignment);

    std::array<float, kPluginParameters> pluginParams{};
    std::copy(params.begin(), params.begin() + kPluginParameters, pluginParams.begin());
    fx.effect->setParameters(pluginParams);

    while (fx.busy > 0) {
        const size_t slot = fx.oldest;
        const GLenum waited = glClientWaitSync(fx.fences[slot], 0, 0);
        if (waited == GL_TIMEOUT_EXPIRED) {
            break;
        }
        glDeleteSync(fx.fences[slot]);
        fx.fences[slot] = nullptr;
        ledgerDeleted(pluginGlLedger().fences);
        const bool pluginReady = waited != GL_WAIT_FAILED && fx.effect->wantsInput();
        if (waited != GL_WAIT_FAILED && !pluginReady) {
            ++fx.refused;
        }
        if (pluginReady) {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, fx.buffers[slot]);
            const size_t bytes = static_cast<size_t>(fx.widths[slot]) * static_cast<size_t>(fx.heights[slot]) * 4u;
            const void* mapped = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(bytes), GL_MAP_READ_BIT);
            if (mapped != nullptr) {
                if (fx.effect->submit(static_cast<const std::uint8_t*>(mapped), fx.widths[slot], fx.heights[slot])) {
                    ++fx.submitted;
                    ++fx.handedCount;
                    PluginFx::Handed& entry = fx.handed[fx.submitted % PluginFx::kHanded];
                    entry.sequence = fx.submitted;
                    entry.frame = fx.readFrames[slot];
                    entry.at = fx.readTimes[slot];
                }
                glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            }
        }
        fx.oldest = (fx.oldest + 1) % PluginFx::kRing;
        --fx.busy;
    }

    bool freshResult = false;
    if (fx.effect->take(fx.result) && fx.result.width > 0 && fx.result.height > 0 && fx.result.pixels.size() == static_cast<size_t>(fx.result.width) * static_cast<size_t>(fx.result.height) * 4u) {
        if (fx.texture == 0 || fx.textureWidth != fx.result.width || fx.textureHeight != fx.result.height) {
            if (fx.texture == 0) {
                glGenTextures(1, &fx.texture);
                ledgerCreated(pluginGlLedger().textures);
            }
            glBindTexture(GL_TEXTURE_2D, fx.texture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, fx.result.width, fx.result.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            fx.textureWidth = fx.result.width;
            fx.textureHeight = fx.result.height;
        }
        if (fx.upload == 0) {
            glGenBuffers(1, &fx.upload);
            ledgerCreated(pluginGlLedger().buffers);
        }
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, fx.upload);
        glBufferData(GL_PIXEL_UNPACK_BUFFER, static_cast<GLsizeiptr>(fx.result.pixels.size()), fx.result.pixels.data(), GL_STREAM_DRAW);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glBindTexture(GL_TEXTURE_2D, fx.texture);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, fx.result.width, fx.result.height, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        fx.valid = true;
        ++fx.delivered;
        freshResult = true;
        const PluginFx::Handed& origin = fx.handed[fx.result.sequence % PluginFx::kHanded];
        if (origin.sequence != 0 && origin.sequence == fx.result.sequence && frameId_ >= origin.frame) {
            const unsigned long long frames = frameId_ - origin.frame;
            fx.delayFrames = static_cast<unsigned>(std::min<unsigned long long>(frames, 1000000ull));
            fx.delayFramesMax = std::max(fx.delayFramesMax, fx.delayFrames);
            fx.delayMs = std::max(0.0, pluginEffectClock() - origin.at) * 1000.0;
            fx.delayMsMax = std::max(fx.delayMsMax, fx.delayMs);
            fx.delaySum += frames;
            ++fx.measured;
        }
    }

    const size_t bytes = static_cast<size_t>(in.width) * static_cast<size_t>(in.height) * 4u;
    if (fx.busy + 1 < PluginFx::kRing) {
        if (fx.bufferBytes != bytes) {
            fx.dropReadbacks();
            for (GLuint& buffer : fx.buffers) {
                if (buffer == 0) {
                    glGenBuffers(1, &buffer);
                    ledgerCreated(pluginGlLedger().buffers);
                }
                glBindBuffer(GL_PIXEL_PACK_BUFFER, buffer);
                glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(bytes), nullptr, GL_STREAM_READ);
            }
            fx.bufferBytes = bytes;
        }
        const size_t slot = fx.next;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, in.fbo);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, fx.buffers[slot]);
        glReadPixels(0, 0, in.width, in.height, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        fx.fences[slot] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        if (fx.fences[slot]) {
            ledgerCreated(pluginGlLedger().fences);
        }
        fx.widths[slot] = in.width;
        fx.heights[slot] = in.height;
        fx.readFrames[slot] = frameId_;
        fx.readTimes[slot] = pluginEffectClock();
        fx.next = (fx.next + 1) % PluginFx::kRing;
        ++fx.busy;
        ++fx.reads;
    } else {
        ++fx.readsSkipped;
    }

    glPixelStorei(GL_PACK_ALIGNMENT, previousPackAlignment);
    glPixelStorei(GL_UNPACK_ALIGNMENT, previousUnpackAlignment);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(previousPack));
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, static_cast<GLuint>(previousUnpack));
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousRead));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));

    if (fx.valid && fx.textureWidth == in.width && fx.textureHeight == in.height) {
        ++fx.shown;
        if (!freshResult) {
            ++fx.repeated;
        }
        texture = fx.texture;
        return true;
    }
    return false;
}

bool Engine::acquireFeedback(FeedbackTarget& slot, int width, int height) {
    size_t pooledBytes = 0;
    for (const FeedbackTarget& target : feedbackPool_) {
        pooledBytes += target.bytes();
    }
    const size_t liveBytes = feedbackBytes() - pooledBytes;
    float scale = 1.0f;
    if (feedbackBudget_ > 0) {
        const unsigned long long remaining = liveBytes < feedbackBudget_ ? feedbackBudget_ - liveBytes : 0;
        scale = fitShaderScale(1.0f, width, height, 4, 1, remaining);
        if (scale <= 0.0f) {
            ++feedbackDenied_;
            if (!feedbackDenyLogged_) {
                feedbackDenyLogged_ = true;
                logLine("Feedback buffer refused: the feedback memory budget is used up");
            }
            return false;
        }
    }
    const int w = std::max(1, static_cast<int>(std::lround(static_cast<float>(width) * scale)));
    const int h = std::max(1, static_cast<int>(std::lround(static_cast<float>(height) * scale)));
    if (scale < 0.999f && !feedbackReduceLogged_) {
        feedbackReduceLogged_ = true;
        logLine("Feedback buffers run at " + std::to_string(static_cast<int>(scale * 100.0f + 0.5f)) + " % of the size because of the feedback memory budget");
    }
    if (feedbackReuse_) {
        for (auto it = feedbackPool_.begin(); it != feedbackPool_.end(); ++it) {
            if (it->width == w && it->height == h) {
                slot = *it;
                feedbackPool_.erase(it);
                slot.sourceWidth = width;
                slot.sourceHeight = height;
                clearTarget(slot);
                ++feedbackReused_;
                return true;
            }
        }
    }
    if (feedbackBudget_ > 0) {
        const size_t wanted = static_cast<size_t>(w) * static_cast<size_t>(h) * 4u;
        while (!feedbackPool_.empty() && liveBytes + pooledBytes + wanted > feedbackBudget_) {
            pooledBytes -= std::min(pooledBytes, feedbackPool_.back().bytes());
            feedbackPool_.back().destroy();
            feedbackPool_.pop_back();
        }
    }
    if (!slot.create(w, h)) {
        slot.destroy();
        return false;
    }
    slot.sourceWidth = width;
    slot.sourceHeight = height;
    clearTarget(slot);
    ++feedbackCreated_;
    return true;
}

void Engine::releaseFeedback(FeedbackTarget& slot) {
    if (!slot.fbo) {
        return;
    }
    if (feedbackReuse_ && feedbackPool_.size() < kFeedbackPoolMax) {
        FeedbackTarget kept = slot;
        kept.idleSince = frameId_;
        feedbackPool_.push_back(kept);
        slot = FeedbackTarget{};
        return;
    }
    slot.destroy();
    slot.sourceWidth = 0;
    slot.sourceHeight = 0;
}

void Engine::resetFeedback() {
    for (FeedbackTarget& target : feedback_) {
        if (target.fbo) {
            clearTarget(target);
        }
    }
    for (FeedbackTarget& target : previewFeedback_) {
        if (target.fbo) {
            clearTarget(target);
        }
    }
    for (FeedbackTarget& target : chainPreviewFeedback_) {
        if (target.fbo) {
            clearTarget(target);
        }
    }
    for (auto& entry : shaderStates_) {
        entry.second.clear();
    }
    playground_.state.clear();
    smoothStates_.clear();
}

bool Engine::setResolutionIndex(int index) {
    if (index < 0 || index >= kResolutionCount) {
        return false;
    }
    if (index == currentResolution_ && out_.fbo) {
        comp.resolution = index;
        return true;
    }
    const Resolution& wanted = kResolutions[index];
    destroyFeedback();
    if (createTargets(wanted.width, wanted.height)) {
        currentResolution_ = index;
        comp.resolution = index;
        return true;
    }
    logLine(std::string("Resolution change to ") + wanted.label + " failed");
    if (currentResolution_ >= 0) {
        const Resolution& previous = kResolutions[currentResolution_];
        createTargets(previous.width, previous.height);
    }
    comp.resolution = currentResolution_;
    return false;
}

void Engine::resetPlayState() {
    quantizer_.cancelAll();
    autopilot_.reset();
    beatLoop_.fill(BeatLoop{});
    awayKnown_ = {};
    guestStarted_ = {};
    crossfadeActive_ = false;
    columnIndex_ = -1;
    columnTime_ = -1.0;
    pilotBag_ = 0;
    groupColumn_.fill(-1);
    groupTime_.fill(0.0);
    groupBag_.fill(0);
}

void Engine::followShape(const ShapeChange& change) {
    const auto place = [](int index, const std::vector<int>& map) {
        return index >= 0 && index < static_cast<int>(map.size()) ? map[static_cast<size_t>(index)] : index;
    };
    if (!change.layers.empty()) {
        const auto move = [&change](auto& items) {
            const auto before = items;
            for (size_t i = 0; i < items.size() && i < change.layers.size(); ++i) {
                if (change.layers[i] >= 0) {
                    items[static_cast<size_t>(change.layers[i])] = before[i];
                }
            }
        };
        move(layerClock_);
        move(layerStartBeat_);
        move(beatLoop_);
        move(awayClock_);
        move(awayAt_);
        move(awayKnown_);
        move(guestPlaced_);
        move(guestStarted_);
        move(faderOpacity_);
        move(triggerCounts_);
        autopilot_.moveLayers(change.layers);
    }
    if (!change.columns.empty()) {
        const auto move = [&change](auto& rows) {
            for (auto& row : rows) {
                const auto before = row;
                for (size_t c = 0; c < row.size() && c < change.columns.size(); ++c) {
                    if (change.columns[c] >= 0) {
                        row[static_cast<size_t>(change.columns[c])] = before[c];
                    }
                }
            }
        };
        move(awayClock_);
        move(awayAt_);
        move(awayKnown_);
        move(guestPlaced_);
        move(guestStarted_);
        autopilot_.moveColumns(change.columns);
        columnIndex_ = place(columnIndex_, change.columns);
        for (int& column : groupColumn_) {
            column = place(column, change.columns);
        }
    }
}

void Engine::applyComposition(const Composition& source) {
    int wanted = std::clamp(source.resolution, 0, kResolutionCount - 1);
    transition_ = Transition{};
    cycleSlot_ = -1;
    destroyFeedback();
    const bool followsSync = beatClock_.active() != SyncSource::Manual;
    comp = source;
    normalizeDecks(comp);
    numberCells(comp);
    restartShapeOrder(comp.order);
    resetPlayState();
    comp.bpm = std::clamp(followsSync ? static_cast<float>(beatClock_.bpm()) : comp.bpm, 40.0f, 240.0f);
    if (followsSync) {
        lastCompBpm_ = static_cast<double>(comp.bpm);
        lastClockBpm_ = beatClock_.bpm();
        clockStarted_ = true;
    }
    comp.resolution = currentResolution_ >= 0 ? currentResolution_ : wanted;
    setResolutionIndex(wanted);
    for (int l = 0; l < kLayerCount; ++l) {
        Layer& layer = comp.layers[static_cast<size_t>(l)];
        if (layer.activeColumn < 0 || layer.activeColumn >= kColumnCount || layer.cells[static_cast<size_t>(layer.activeColumn)] < 0) {
            layer.activeColumn = -1;
        }
        layerClock_[static_cast<size_t>(l)] = 0.0;
        layerStartBeat_[static_cast<size_t>(l)] = beat_;
    }
    loadTime_ = time_;
    loadBeat_ = beat_;
    restartShaders(false);
}

void Engine::setAudio(const AudioFeatures& features) {
    audioInput_ = features;
}

float Engine::sourceValue(int source) const {
    if (source == BandCrossfader) {
        return std::clamp(comp.crossfader.position, 0.0f, 1.0f);
    }
    if (source >= BandRemote1 && source <= BandRemote8) {
        return std::clamp(remoteInputs_[static_cast<size_t>(source - BandRemote1)], 0.0f, 1.0f);
    }
    if (source >= BandGroupSound1 && source <= BandGroupSound8) {
        return std::clamp(groupSound_[static_cast<size_t>(source - BandGroupSound1)], 0.0f, 1.0f);
    }
    if (source >= BandMixxxCrossfader && source <= BandMixxxCue) {
        if (!mixxx_.valid) {
            return 0.0f;
        }
        return std::clamp(source == BandMixxxCrossfader ? mixxx_.crossfader : source == BandMixxxPlaying ? mixxx_.playing : mixxx_.cue, 0.0f, 1.0f);
    }
    if (source >= BandPersonPresent && source <= BandPersonCount) {
        return person_ ? person::signalValue(person_->signals(), source - BandPersonPresent) : 0.0f;
    }
    if (source >= BandBodyTopX && source <= BandBodyRightY) {
        return person_ ? person::bodySignalValue(person_->signals(), source - BandBodyTopX) : 0.0f;
    }
    if (source >= BandPlugin1 && source <= BandPlugin8) {
        return plugins_ != nullptr ? std::clamp(plugins_->modulation(source - BandPlugin1), 0.0f, 1.0f) : 0.0f;
    }
    return modulationSource(source, audio_, comp.modulators, beat_, comp.beatsPerBar, timecodeValid_ ? timecodeSeconds_ : -1.0, &audioInputs_);
}

void Engine::shiftBeat(double beats) {
    if (std::isfinite(beats)) {
        pushCompTempo();
        beatClock_.shift(beats);
        beat_ = beatClock_.beat();
    }
}

void Engine::setTimecode(bool valid, double seconds) {
    timecodeValid_ = valid && std::isfinite(seconds) && seconds >= 0.0;
    timecodeSeconds_ = timecodeValid_ ? seconds : 0.0;
}

void Engine::pushCompTempo() {
    if (!clockStarted_ || static_cast<double>(comp.bpm) != lastCompBpm_) {
        beatClock_.setTempo(static_cast<double>(comp.bpm));
        clockStarted_ = true;
        lastCompBpm_ = static_cast<double>(comp.bpm);
        lastClockBpm_ = beatClock_.bpm();
    }
}

void Engine::pullClockTempo() {
    if (beatClock_.bpm() != lastClockBpm_) {
        lastClockBpm_ = beatClock_.bpm();
        comp.bpm = static_cast<float>(std::clamp(lastClockBpm_, 40.0, 240.0));
        lastCompBpm_ = static_cast<double>(comp.bpm);
    }
}

void Engine::computeEffective() {
    audio_ = audioInput_.active ? audioInput_ : virtualAudio(beat_, time_);
    computeEffectiveFor(comp.layers, comp.master, effective_, effectiveLevel_, effectiveMasterGrade_);
    if (transition_.active && !transition_.frozen) {
        outMaster_.level = comp.master.level;
        computeEffectiveFor(outLayers_, outMaster_, outEffective_, outLevel_, outGrade_);
    }
}

void Engine::computeEffectiveFor(const std::array<Layer, kLayerCount>& layers, const Master& master, std::array<Effective, kLayerCount>& effective, float& level, ColorGrade& grade) const {
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = layers[static_cast<size_t>(l)];
        Effective& eff = effective[static_cast<size_t>(l)];
        eff.opacity = layer.opacity;
        eff.scale = layer.scale;
        eff.speed = layer.speed;
        eff.grade = layer.grade;
        for (const AudioMod& mod : layer.mods) {
            const float v = (mod.delay > 0.0f && mod.band >= BandLfo1 && mod.band <= BandLfo4 ? delayedLfoValue(mod.band, comp.modulators, beat_, mod.delay) : sourceValue(mod.band)) * mod.amount;
            if (v <= 0.0f) {
                continue;
            }
            switch (mod.target) {
            case TargetOpacity:
                eff.opacity += v;
                break;
            case TargetScale:
                eff.scale += v * 1.5f;
                break;
            case TargetSpeed:
                eff.speed += v * 3.0f;
                break;
            case TargetHue:
                eff.grade.hue += v * 0.5f;
                break;
            case TargetBrightness:
                eff.grade.brightness += v * 0.4f;
                break;
            case TargetSaturation:
                eff.grade.saturation += v;
                break;
            default:
                break;
            }
        }
        eff.opacity = std::clamp(eff.opacity, 0.0f, 1.0f) * std::clamp(layer.mix, 0.0f, 1.0f);
        if (layer.activeColumn >= 0 && layer.activeColumn < kColumnCount) {
            eff.opacity *= std::clamp(layer.clipOpacity[static_cast<size_t>(layer.activeColumn)], 0.0f, 1.0f);
        }
        eff.scale = std::clamp(eff.scale, 0.25f, 4.0f);
        if (layer.group >= 1 && layer.group <= kGroupCount) {
            eff.speed *= std::clamp(comp.groups[static_cast<size_t>(layer.group - 1)].speed, 0.1f, 4.0f);
        }
        eff.speed = std::clamp(eff.speed, 0.1f, 6.0f);
        eff.grade.hue = std::clamp(eff.grade.hue, -0.5f, 0.5f);
        eff.grade.brightness = std::clamp(eff.grade.brightness, -0.5f, 0.5f);
        eff.grade.saturation = std::clamp(eff.grade.saturation, 0.0f, 2.0f);
    }
    level = master.level;
    grade = master.grade;
    for (const AudioMod& mod : master.mods) {
        const float v = (mod.delay > 0.0f && mod.band >= BandLfo1 && mod.band <= BandLfo4 ? delayedLfoValue(mod.band, comp.modulators, beat_, mod.delay) : sourceValue(mod.band)) * mod.amount;
        if (v <= 0.0f) {
            continue;
        }
        switch (mod.target) {
        case TargetOpacity:
            level += v;
            break;
        case TargetHue:
            grade.hue += v * 0.5f;
            break;
        case TargetBrightness:
            grade.brightness += v * 0.4f;
            break;
        case TargetSaturation:
            grade.saturation += v;
            break;
        default:
            break;
        }
    }
    level = std::clamp(level, 0.0f, 1.0f) * std::clamp(master.mix, 0.0f, 1.0f);
    grade.hue = std::clamp(grade.hue, -0.5f, 0.5f);
    grade.brightness = std::clamp(grade.brightness, -0.5f, 0.5f);
    grade.saturation = std::clamp(grade.saturation, 0.0f, 2.0f);
}

void Engine::configureSpout(const std::array<std::string, kSpoutInputSlots>& names, const std::string& excluded, bool flip) {
    spoutNames_ = names;
    spoutExcluded_ = excluded;
    spoutFlip_ = flip;
}

const SpoutReceiveStatus& Engine::spoutStatus(int slot) const {
    static const SpoutReceiveStatus none;
    return slot >= 0 && slot < kSpoutInputSlots ? spoutSlots_[static_cast<size_t>(slot)].status() : none;
}

const std::vector<std::string>& Engine::spoutSenders() {
    if (clock_ - spoutListedAt_ >= 1.0) {
        spoutListedAt_ = clock_;
        spoutSenderList_ = spoutSlots_[0].senders();
    }
    return spoutSenderList_;
}

void Engine::prepareSpout(int slot) {
    const size_t index = static_cast<size_t>(slot);
    spoutLastUse_[index] = clock_;
    if (spoutFrame_[index] == frameId_) {
        return;
    }
    spoutFrame_[index] = frameId_;
    spoutSlots_[index].receive(spoutNames_[index], spoutExcluded_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

bool Engine::drawSpout(int slot, float scale, FitMode fit) {
    const SpoutInput& input = spoutSlots_[static_cast<size_t>(slot)];
    if (!input.status().hasFrame || input.texture() == 0 || input.width() <= 0 || input.height() <= 0) {
        return false;
    }
    const float zoom = std::max(scale, 0.05f);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(spoutProgram_.id);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, input.texture());
    glUniform1i(spoutProgram_.tex, 0);
    const std::array<float, 2> fitted = fitVector(fit, static_cast<float>(input.width()), static_cast<float>(input.height()), static_cast<float>(out_.width), static_cast<float>(out_.height));
    glUniform2f(spoutProgram_.fit, fitted[0] / zoom, fitted[1] / zoom);
    glUniform1f(spoutProgram_.flip, spoutFlip_ ? 1.0f : 0.0f);
    triangle_.draw();
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void Engine::configureLive(const std::array<std::string, kLiveInputSlots>& ndi, const std::array<std::string, kLiveInputSlots>& camera, const std::string& excludedNdi, const CameraMode& mode, const std::array<std::string, kLiveInputSlots>& streams, stream::Profile streamProfile) {
    liveNdi_ = ndi;
    liveCamera_ = camera;
    liveStream_ = streams;
    liveStreamProfile_ = streamProfile;
    liveExcluded_ = excludedNdi;
    liveMode_ = mode;
}

void Engine::setLivePicture(const std::array<int, kLiveInputSlots>& bits) {
    for (size_t i = 0; i < bits.size(); ++i) {
        livePicture_[i] = livePictureFromBits(bits[i]);
    }
}

LiveInput* Engine::liveSlot(LiveKind kind, int slot) {
    if (slot < 0 || slot >= kLiveInputSlots) {
        return nullptr;
    }
    std::unique_ptr<LiveInput>& input = liveInputs_[liveIndex(kind, slot)];
    if (!input) {
        input = std::make_unique<LiveInput>(videoGpu_, kind);
    }
    return input.get();
}

const LiveInput* Engine::liveInput(LiveKind kind, int slot) const {
    if (slot < 0 || slot >= kLiveInputSlots) {
        return nullptr;
    }
    return liveInputs_[liveIndex(kind, slot)].get();
}

bool Engine::livePtz(LiveKind kind, int slot, const PtzCommand& command) {
    if (slot < 0 || slot >= kLiveInputSlots) {
        return false;
    }
    LiveInput* input = liveInputs_[liveIndex(kind, slot)].get();
    return input != nullptr && input->ptz(command);
}

LiveInputInfo Engine::liveInfo(LiveKind kind, int slot) const {
    const LiveInput* input = liveInput(kind, slot);
    return input != nullptr ? input->info() : LiveInputInfo{};
}

void Engine::resetLiveLatency() {
    for (std::unique_ptr<LiveInput>& input : liveInputs_) {
        if (input) {
            input->resetLatencyWindow();
        }
    }
}

namespace {

static_assert(kPluginFrameSlots == kLiveInputSlots, "plugin frame slots must match live input slots");

LiveKind liveKindOf(ClipKind kind) {
    if (kind == ClipKind::NdiSource) {
        return LiveKind::Ndi;
    }
    if (kind == ClipKind::StreamSource) {
        return LiveKind::Stream;
    }
    return kind == ClipKind::PluginSource ? LiveKind::Plugin : LiveKind::Camera;
}

}

void Engine::prepareLive(const ClipDef& def) {
    prepareLiveSlot(liveKindOf(def.kind), def.sceneIndex);
}

void Engine::prepareLiveSlot(LiveKind kind, int slot) {
    const size_t index = liveIndex(kind, slot);
    LiveInput* input = liveSlot(kind, slot);
    if (input == nullptr) {
        return;
    }
    liveLastUse_[index] = clock_;
    if (liveFrame_[index] == frameId_) {
        return;
    }
    liveFrame_[index] = frameId_;
    LiveInputConfig config;
    config.maxDimension = videoOptions().maxDimension;
    if (kind == LiveKind::Ndi) {
        config.source = liveNdi_[static_cast<size_t>(slot)];
        config.excluded = liveExcluded_;
    } else if (kind == LiveKind::Plugin) {
        config.plugins = plugins_;
        if (plugins_ != nullptr && slot >= 0 && slot < kPluginFrameSlots) {
            config.source = plugins_->config().frames[static_cast<size_t>(slot)];
        }
    } else if (kind == LiveKind::Stream) {
        config.source = liveStream_[static_cast<size_t>(slot)];
        config.streamProfile = liveStreamProfile_;
        config.streamAnyAddress = streamListenAnyAddress;
    } else {
        config.source = liveCamera_[static_cast<size_t>(slot)];
        config.camera = liveMode_;
        config.picture = livePicture_[static_cast<size_t>(slot)];
    }
    input->update(config, clock_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

bool Engine::drawLive(const ClipDef& def, float scale, FitMode fit) {
    const LiveKind kind = liveKindOf(def.kind);
    const LiveInput* input = liveInput(kind, def.sceneIndex);
    if (input == nullptr || !input->hasPicture() || input->texture() == 0 || input->width() <= 0 || input->height() <= 0) {
        return false;
    }
    const float zoom = std::max(scale, 0.05f);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(mediaProgram_.id);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, input->texture());
    glUniform1i(mediaProgram_.tex, 0);
    const std::array<float, 2> fitted = fitVector(fit, static_cast<float>(input->width()), static_cast<float>(input->height()), static_cast<float>(out_.width), static_cast<float>(out_.height));
    glUniform2f(mediaProgram_.fit, fitted[0] / zoom, fitted[1] / zoom);
    glUniform1f(mediaProgram_.premult, input->premultiplied() ? 1.0f : 0.0f);
    glUniform1f(mediaProgram_.backdrop, 0.0f);
    glUniform2f(mediaProgram_.texScale, input->scaleX(), input->scaleY());
    glUniform1f(mediaProgram_.ycocg, 0.0f);
    triangle_.draw();
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void Engine::setPersonSettings(const person::Settings& wanted) {
    const person::Settings settings = person::sanitised(wanted);
    personSettings_ = settings;
    if (settings.mode == person::Mode::Off) {
        if (personInput_ != nullptr) {
            personInput_->setObserver(nullptr);
            personInput_ = nullptr;
        }
        person_.reset();
        personNote_.clear();
        return;
    }
    if (!person_) {
        person_ = std::make_unique<PersonSession>();
    }
    person_->configure(settings);
}

void Engine::servicePerson() {
    if (!person_) {
        return;
    }
    if (personExternal_) {
        person_->update(true);
        return;
    }
    const LiveKind kind = personSettings_.input == person::Input::Ndi ? LiveKind::Ndi : (personSettings_.input == person::Input::Stream ? LiveKind::Stream : LiveKind::Camera);
    const size_t slot = static_cast<size_t>(personSettings_.slot);
    const std::string& source = kind == LiveKind::Ndi ? liveNdi_[slot] : (kind == LiveKind::Stream ? liveStream_[slot] : liveCamera_[slot]);
    LiveInput* input = source.empty() ? nullptr : liveSlot(kind, personSettings_.slot);
    if (personInput_ != input) {
        if (personInput_ != nullptr) {
            personInput_->setObserver(nullptr);
        }
        personInput_ = input;
        if (input != nullptr) {
            input->setObserver(person_.get());
        }
    }
    if (input == nullptr) {
        personNote_ = "no source is set for this input";
        person_->update(false);
        return;
    }
    personNote_.clear();
    prepareLiveSlot(kind, personSettings_.slot);
    person_->update(input->info().status.state == LiveState::Live);
}

void Engine::serviceLive() {
    for (size_t i = 0; i < liveInputs_.size(); ++i) {
        if (liveInputs_[i] && (liveInputs_[i]->active() || liveInputs_[i]->hasPicture()) && clock_ - liveLastUse_[i] > kLiveIdleSeconds) {
            liveInputs_[i]->releaseAsync();
        }
    }
}

void Engine::serviceSpout() {
    constexpr double kReleaseAfterSeconds = 3.0;
    for (size_t i = 0; i < spoutSlots_.size(); ++i) {
        if (spoutSlots_[i].active() && clock_ - spoutLastUse_[i] > kReleaseAfterSeconds) {
            spoutSlots_[i].release();
        }
    }
}

void Engine::update(double dt) {
    clock_ += std::max(dt, 0.0);
    tidyGuests();
    followClipTimecode();
    followLeadLayer();
    const double step = paused ? 0.0 : dt;
    time_ += step;
    frameDelta_ = static_cast<float>(std::clamp(step, 0.0, 0.1));
    fadeDelta_ = static_cast<float>(std::clamp(step, 0.0, 0.5));
    if (crossfadeActive_) {
        const float rate = static_cast<float>(std::clamp(dt, 0.0, 0.5)) / std::max(comp.crossfader.fadeSeconds, 0.05f);
        const float difference = crossfadeTarget_ - comp.crossfader.position;
        if (std::fabs(difference) <= rate || !std::isfinite(difference)) {
            comp.crossfader.position = std::clamp(crossfadeTarget_, 0.0f, 1.0f);
            crossfadeActive_ = false;
        } else {
            comp.crossfader.position += difference > 0.0f ? rate : -rate;
        }
    }
    pushCompTempo();
    beatClock_.advance(dt, !paused);
    beat_ = beatClock_.beat();
    pullClockTempo();
    if (quantizer_.pending() > 0) {
        std::vector<LaunchRequest> due;
        quantizer_.update(quantizeClock(), clock_, due);
        for (const LaunchRequest& request : due) {
            runLaunch(request);
        }
    }
    if (!comp.deckSettings.customTransition.empty() && !transition_.active) {
        ensureCustomTransition(comp.deckSettings.customTransition);
    }
    serviceAutopilot();
    serviceColumnPilots();
    if (transition_.active) {
        transition_.elapsed += static_cast<float>(dt);
        if (transition_.elapsed >= transition_.duration) {
            endTransition();
        }
    }
    if (comp.deckSettings.autoCycle && usedDeckCount(comp) > 1) {
        const long long slot = static_cast<long long>(std::floor(beat_ / static_cast<double>(comp.deckSettings.cycleBeats)));
        if (cycleSlot_ < 0) {
            cycleSlot_ = slot;
        } else if (slot != cycleSlot_ && !transition_.active) {
            cycleSlot_ = slot;
            switchDeck(nextUsedDeck(comp, comp.activeDeck, 1));
        } else if (slot != cycleSlot_) {
            cycleSlot_ = slot;
        }
    } else {
        cycleSlot_ = -1;
    }
    computeEffective();
    const double globalRate = std::fabs(static_cast<double>(globalClipRate(comp)));
    for (int l = 0; l < kLayerCount; ++l) {
        const size_t i = static_cast<size_t>(l);
        Layer& faderLayer = comp.layers[i];
        const bool raised = faderOpacity_[i] >= 0.0f && faderOpacity_[i] <= 0.001f && faderLayer.opacity > 0.001f;
        faderOpacity_[i] = faderLayer.opacity;
        if (raised && faderLayer.faderStart && faderLayer.activeColumn >= 0 && faderLayer.activeColumn < kColumnCount && faderLayer.cells[static_cast<size_t>(faderLayer.activeColumn)] >= 0) {
            ++triggerCounts_[i];
            layerClock_[i] = 0.0;
            layerStartBeat_[i] = beat_;
            restartShaderLayer(l);
            armAutopilot(l, false);
        }
        if (!(faderLayer.faderStop && faderLayer.opacity <= 0.001f)) {
            layerClock_[i] += step * static_cast<double>(effective_[i].speed) * globalRate;
        }
        if (transition_.active && !transition_.frozen) {
            outClocks_[i] += step * static_cast<double>(outEffective_[i].speed);
        }
    }
}

float Engine::transitionProgress() const {
    if (!transition_.active || transition_.duration <= 0.0f) {
        return 0.0f;
    }
    return std::clamp(transition_.elapsed / transition_.duration, 0.0f, 1.0f);
}

void Engine::endTransition() {
    transition_.active = false;
    transition_.frozen = false;
    transition_.elapsed = 0.0f;
}

bool Engine::switchDeck(int index) {
    if (index < 0 || index >= kDeckCount || index == comp.activeDeck) {
        return false;
    }
    const float duration = transitionSeconds(comp.deckSettings, comp.bpm);
    const int previousDeck = comp.activeDeck;
    const bool smooth = duration >= 0.05f && out_.fbo && ensureTransitionTargets();
    const bool carryShaders = smooth && !transition_.active;
    if (smooth) {
        if (transition_.active) {
            blit(out_, deckTex_[0]);
            transition_.frozen = true;
        } else {
            outLayers_ = comp.layers;
            outGroups_ = comp.groups;
            outMaster_ = comp.master;
            outClocks_ = layerClock_;
            transition_.frozen = false;
            for (Layer& outLayer : outLayers_) {
                if (outLayer.keepOnDeckSwitch) {
                    outLayer.activeColumn = -1;
                }
            }
        }
    }
    feedbackSet_ ^= 1;
    for (int c = 0; c < kChainsPerSet * kMaxEffectSlots; ++c) {
        releaseFeedback(feedback_[static_cast<size_t>(feedbackSet_ * kChainsPerSet * kMaxEffectSlots + c)]);
    }
    struct Carry {
        bool on = false;
        int column = -1;
        int clip = -1;
        ClipPlayback playback;
        ClipTransport transport;
        Transform transform;
        ClipChain fx;
        float opacity = 1.0f;
        std::uint8_t color = 0;
        double clock = 0.0;
    };
    std::array<Carry, kLayerCount> carry{};
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        const int column = layer.activeColumn;
        if (layer.keepOnDeckSwitch || column < 0 || column >= kColumnCount || layer.cells[static_cast<size_t>(column)] < 0 || !layer.transport[static_cast<size_t>(column)].persistent) {
            continue;
        }
        Carry& item = carry[static_cast<size_t>(l)];
        const size_t c = static_cast<size_t>(column);
        item.on = true;
        item.column = column;
        item.clip = layer.cells[c];
        item.playback = layer.playback[c];
        item.transport = layer.transport[c];
        item.transform = layer.clipTransform[c];
        item.fx = layer.clipFx[c];
        item.opacity = layer.clipOpacity[c];
        item.color = layer.cellColors[c];
        item.clock = layerClock_[static_cast<size_t>(l)];
    }
    struct Pinned {
        int layer = 0;
        int column = 0;
        int clip = -1;
        ClipPlayback playback;
        ClipTransport transport;
        Transform transform;
        ClipChain fx;
        float opacity = 1.0f;
        std::uint8_t color = 0;
    };
    std::vector<Pinned> pinned;
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        for (int c = 0; c < kColumnCount; ++c) {
            const size_t ci = static_cast<size_t>(c);
            if (!layer.keepOnDeckSwitch && c != layer.activeColumn && layer.cells[ci] >= 0 && layer.transport[ci].persistent) {
                pinned.push_back({l, c, layer.cells[ci], layer.playback[ci], layer.transport[ci], layer.clipTransform[ci], layer.clipFx[ci], layer.clipOpacity[ci], layer.cellColors[ci]});
            }
        }
    }
    std::vector<std::pair<int, double>> keptClocks;
    for (int l = 0; l < kLayerCount; ++l) {
        if (comp.layers[static_cast<size_t>(l)].keepOnDeckSwitch) {
            keptClocks.emplace_back(l, layerClock_[static_cast<size_t>(l)]);
        }
    }
    selectDeck(comp, index);
    for (const Pinned& item : pinned) {
        Layer& layer = comp.layers[static_cast<size_t>(item.layer)];
        const size_t c = static_cast<size_t>(item.column);
        if (layer.cells[c] >= 0 || layer.locked) {
            continue;
        }
        layer.setCell(c, item.clip);
        layer.playback[c] = item.playback;
        layer.transport[c] = item.transport;
        layer.clipTransform[c] = item.transform;
        layer.clipFx[c] = item.fx;
        layer.clipOpacity[c] = item.opacity;
        layer.cellColors[c] = item.color;
    }
    autopilot_.reset();
    layerClock_.fill(0.0);
    for (const auto& [keptLayer, keptClock] : keptClocks) {
        layerClock_[static_cast<size_t>(keptLayer)] = keptClock;
    }
    beatLoop_.fill(BeatLoop{});
    awayKnown_ = {};
    layerStartBeat_.fill(beat_);
    loadTime_ = time_;
    loadBeat_ = beat_;
    restartShaders(carryShaders);
    startFirstClips();
    for (int l = 0; l < kLayerCount; ++l) {
        const Carry& item = carry[static_cast<size_t>(l)];
        if (!item.on) {
            continue;
        }
        Layer& layer = comp.layers[static_cast<size_t>(l)];
        int column = layer.cells[static_cast<size_t>(item.column)] == item.clip ? item.column : -1;
        if (column < 0) {
            if (layer.locked) {
                continue;
            }
            column = guestColumn(layer.cells.data(), std::clamp(comp.columnCount, 1, kColumnCount), item.column);
            if (column < 0) {
                continue;
            }
            const size_t c = static_cast<size_t>(column);
            layer.setCell(c, item.clip);
            layer.playback[c] = item.playback;
            layer.transport[c] = item.transport;
            layer.transport[c].target = ClipTarget::Own;
            layer.clipTransform[c] = item.transform;
            layer.clipFx[c] = item.fx;
            layer.clipOpacity[c] = item.opacity;
            layer.cellColors[c] = item.color;
            layer.guestOf[c] = -1;
            guestPlaced_[static_cast<size_t>(l)][c] = clock_;
            guestStarted_[static_cast<size_t>(l)][c] = true;
        }
        layer.activeColumn = column;
        layerClock_[static_cast<size_t>(l)] = item.clock;
        ++triggerCounts_[static_cast<size_t>(l)];
        armAutopilot(l, false);
    }
    if (smooth) {
        transition_.active = true;
        transition_.elapsed = 0.0f;
        transition_.duration = duration;
        transition_.type = comp.deckSettings.transition;
        transition_.target = index;
        transition_.from = previousDeck;
        transition_.custom.clear();
        if (!comp.deckSettings.customTransition.empty() && ensureCustomTransition(comp.deckSettings.customTransition)) {
            transition_.custom = comp.deckSettings.customTransition;
            const CustomTransitionProgram& program = customTransitions_[transition_.custom];
            transition_.values = resolveShaderValues(*program.plan, comp.deckSettings.transitionValues);
        }
        audio_ = audioInput_.active ? audioInput_ : virtualAudio(beat_, time_);
        if (!transition_.frozen) {
            outMaster_.level = comp.master.level;
            computeEffectiveFor(outLayers_, outMaster_, outEffective_, outLevel_, outGrade_);
        }
    } else {
        endTransition();
    }
    computeEffective();
    return true;
}

void Engine::duplicateActiveDeckTo(int index) {
    if (index < 0 || index >= kDeckCount || index == comp.activeDeck) {
        return;
    }
    const size_t to = static_cast<size_t>(index);
    dropKeptLayers(comp, index);
    comp.decks[to] = captureDeck(comp);
    comp.deckUsed[to] = true;
    comp.deckNames[to] = comp.deckNames[static_cast<size_t>(comp.activeDeck)];
}

void Engine::clearDeck(int index) {
    if (index < 0 || index >= kDeckCount) {
        return;
    }
    if (index == comp.activeDeck) {
        releaseKeptLayers(comp);
        restoreDeck(comp, emptyDeck());
        autopilot_.reset();
        layerClock_.fill(0.0);
        beatLoop_.fill(BeatLoop{});
        awayKnown_ = {};
        layerStartBeat_.fill(beat_);
        loadTime_ = time_;
        loadBeat_ = beat_;
        restartShaders(false);
        transition_ = Transition{};
        for (int c = 0; c < kChainsPerSet * kMaxEffectSlots; ++c) {
            releaseFeedback(feedback_[static_cast<size_t>(feedbackSet_ * kChainsPerSet * kMaxEffectSlots + c)]);
        }
        return;
    }
    dropKeptLayers(comp, index);
    comp.decks[static_cast<size_t>(index)] = emptyDeck();
    comp.deckUsed[static_cast<size_t>(index)] = true;
}

void Engine::removeDeck(int index) {
    if (index < 0 || index >= kDeckCount || usedDeckCount(comp) <= 1) {
        return;
    }
    if (index == comp.activeDeck) {
        const int next = nextUsedDeck(comp, index, 1);
        if (next == index) {
            return;
        }
        switchDeck(next);
    }
    const size_t slot = static_cast<size_t>(index);
    dropKeptLayers(comp, index);
    comp.deckUsed[slot] = false;
    comp.deckNames[slot].clear();
    comp.decks[slot] = emptyDeck();
}

void Engine::loadLook(const Composition& look) {
    const DeckData deck = captureDeck(look);
    releaseKeptLayers(comp);
    restoreDeck(comp, deck);
    numberCells(comp);
    autopilot_.reset();
    for (int l = 0; l < kLayerCount; ++l) {
        Layer& layer = comp.layers[static_cast<size_t>(l)];
        if (layer.activeColumn < 0 || layer.activeColumn >= kColumnCount || layer.cells[static_cast<size_t>(layer.activeColumn)] < 0) {
            layer.activeColumn = -1;
        }
    }
    layerClock_.fill(0.0);
    beatLoop_.fill(BeatLoop{});
    awayKnown_ = {};
    layerStartBeat_.fill(beat_);
    loadTime_ = time_;
    loadBeat_ = beat_;
    restartShaders(false);
    for (int c = 0; c < kChainsPerSet * kMaxEffectSlots; ++c) {
        releaseFeedback(feedback_[static_cast<size_t>(feedbackSet_ * kChainsPerSet * kMaxEffectSlots + c)]);
    }
    if (look.bpm > 0.0f && look.bpm != comp.bpm && beatClock_.active() == SyncSource::Manual) {
        comp.bpm = std::clamp(look.bpm, 40.0f, 240.0f);
    }
    startFirstClips();
    computeEffective();
}

void Engine::nudgeBeat(float amount) {
    pushCompTempo();
    beatClock_.nudge(static_cast<double>(amount));
    beat_ = beatClock_.beat();
}

void Engine::setMixer(const std::string& name, const std::string& body, const std::array<float, 4>& controls, const std::string& error) {
    MixerProgram& mixer = mixers_[name];
    if (mixer.body == body && mixer.error == error && mixer.controls == controls) {
        return;
    }
    if (mixer.id) {
        glDeleteProgram(mixer.id);
    }
    forgetPrepared(ProgramKind::Mixer, name);
    mixer = MixerProgram{};
    mixer.body = body;
    mixer.controls = controls;
    mixer.error = error;
    mixer.failed = !error.empty();
}

void Engine::removeMixer(const std::string& name) {
    auto found = mixers_.find(name);
    if (found == mixers_.end()) {
        return;
    }
    if (found->second.id) {
        glDeleteProgram(found->second.id);
    }
    mixers_.erase(found);
}

std::vector<std::string> Engine::mixerNames() const {
    std::vector<std::string> names;
    for (const auto& entry : mixers_) {
        names.push_back(entry.first);
    }
    return names;
}

std::string Engine::mixerError(const std::string& name) const {
    const auto found = mixers_.find(name);
    if (found == mixers_.end()) {
        return "The mixer file is gone";
    }
    return found->second.error;
}

const Engine::MixerProgram* Engine::readyMixer(const std::string& name) {
    auto found = mixers_.find(name);
    if (found == mixers_.end()) {
        return nullptr;
    }
    MixerProgram& mixer = found->second;
    if (mixer.failed) {
        return nullptr;
    }
    if (!mixer.id) {
        if (!mixerPrepared(name, mixer.body)) {
            return nullptr;
        }
        forgetPrepared(ProgramKind::Mixer, name);
        std::string error;
        mixer.id = buildProgram(clipVertexSource(), assembleMixerSource(mixer.body), &error);
        if (!mixer.id) {
            mixer.failed = true;
            mixer.error = error.size() > 2000 ? utf::cut(error, 2000) : error;
            logLine("Mixer '" + name + "' failed: " + mixer.error);
            return nullptr;
        }
    }
    return &mixer;
}

void Engine::prepareNodeLive(int live) {
    if (nodeLiveFrame_ == frameId_ && nodeLiveId_ == live) {
        return;
    }
    nodeLiveFrame_ = frameId_;
    nodeLiveId_ = live;
    nodeLiveOk_ = false;
    if ((!nodeLive_.fbo || nodeLive_.width != out_.width || nodeLive_.height != out_.height) && !makeTarget(nodeLive_, out_.width, out_.height)) {
        return;
    }
    const int slot = live & 15;
    nodeLive_.bind();
    if (live >= kNodeLiveVideo) {
        const int clip = live - kNodeLiveVideo;
        MediaPlayer* player = clip >= 0 ? mediaPlayer(clip) : nullptr;
        if (player != nullptr && ensureMedia(static_cast<size_t>(clip))) {
            nodeLive_.bind();
            nodeLiveOk_ = drawMedia(*player, 1.0f, false, time_, nullptr, FitMode::Fill);
        }
    } else if (live == kNodeLiveText) {
        nodeLiveOk_ = drawNodeText(nodeLiveText_);
    } else if (live >= kNodeLiveCamera && live < kNodeLiveCamera + 16) {
        prepareLiveSlot(LiveKind::Camera, slot);
        ClipDef def;
        def.kind = ClipKind::CameraSource;
        def.sceneIndex = slot;
        nodeLive_.bind();
        nodeLiveOk_ = drawLive(def, 1.0f, FitMode::Fill);
    } else if (live >= 16) {
        prepareSpout(slot);
        nodeLiveOk_ = drawSpout(slot, 1.0f, FitMode::Fill);
    } else {
        prepareLiveSlot(LiveKind::Ndi, slot);
        ClipDef def;
        def.kind = ClipKind::NdiSource;
        def.sceneIndex = slot;
        nodeLiveOk_ = drawLive(def, 1.0f, FitMode::Fill);
    }
    if (!nodeLiveOk_) {
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);
    }
}

bool Engine::drawNodeText(const std::string& text) {
    std::string error;
    if (!generatorGl_.ensure(error) || !nodeLive_.fbo) {
        return false;
    }
    if (!nodeTextPlayer_) {
        nodeTextPlayer_ = std::make_unique<TextPlayer>("nodetext", std::string());
    }
    text::TextDoc doc;
    doc.text = text.empty() ? std::string("NyrexVJ") : utf::cut(text, 240);
    doc.color = text::ColorMode::White;
    doc.size = 0.22f;
    const std::string key = text::textDocToJson(doc);
    if (key != nodeTextKey_) {
        nodeTextKey_ = key;
        nodeTextPlayer_->setDocument(doc);
    }
    nodeTextPlayer_->touch();
    nodeLive_.bind();
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    if (nodeTextPlayer_->poll(out_.height) != GeneratorState::Ready) {
        return false;
    }
    const Layer defaults;
    GeneratorFrame frame = generatorFrame(defaults, 1.0f, time_, nodeLive_.width, nodeLive_.height);
    const bool drawn = nodeTextPlayer_->draw(generatorGl_, frame, 0);
    nodeLive_.bind();
    return drawn;
}

void Engine::bindNodeResources(GLuint program, const EffectDef& def) {
    if (def.nodeDepth) {
        bindEffectDepth(program);
    }
    if (glGetUniformLocation(program, "uLut") >= 0) {
        bindEffectLut(program, def.nodeLut, offline_ || !asyncPrograms_);
    }
    const GLint flux = glGetUniformLocation(program, "uFlux");
    if (flux >= 0) {
        glUniform1f(flux, flux_);
    }
    const GLint image = glGetUniformLocation(program, "uNodeImage");
    if (image >= 0) {
        GLuint texture = 0;
        if (!def.nodeImage.empty()) {
            auto found = nodeImages_.find(def.nodeImage);
            if (found == nodeImages_.end()) {
                GLuint made = 0;
                std::ifstream file(pathFromUtf8(def.nodeImage), std::ios::binary);
                const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
                SceneImage picture;
                std::string error;
                if (!bytes.empty() && bytes.size() < 64u * 1024u * 1024u && decodeMediaImage(bytes.data(), bytes.size(), 4096, 256u * 1024u * 1024u, picture, error) && picture.width > 0 && picture.height > 0) {
                    glGenTextures(1, &made);
                    glBindTexture(GL_TEXTURE_2D, made);
                    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, picture.width, picture.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, picture.rgba.data());
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                    glBindTexture(GL_TEXTURE_2D, 0);
                } else {
                    logLine("Image File node: could not read '" + def.nodeImage + "'" + (error.empty() ? std::string() : ": " + error));
                }
                if (nodeImages_.size() > 32) {
                    for (auto& entry : nodeImages_) {
                        if (entry.second) {
                            glDeleteTextures(1, &entry.second);
                        }
                    }
                    nodeImages_.clear();
                }
                found = nodeImages_.emplace(def.nodeImage, made).first;
            }
            texture = found->second;
        }
        glActiveTexture(GL_TEXTURE8);
        glBindTexture(GL_TEXTURE_2D, texture);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(image, 8);
        glUniform1f(glGetUniformLocation(program, "uNodeImageOn"), texture != 0 ? 1.0f : 0.0f);
    }
    const GLint live = glGetUniformLocation(program, "uNodeLive");
    if (live >= 0) {
        const bool ready = nodeLiveOk_ && nodeLiveId_ == def.nodeLive && nodeLive_.texture != 0;
        glActiveTexture(GL_TEXTURE9);
        glBindTexture(GL_TEXTURE_2D, ready ? nodeLive_.texture : 0);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(live, 9);
        glUniform1f(glGetUniformLocation(program, "uNodeLiveOn"), ready ? 1.0f : 0.0f);
    }
}

void Engine::uploadAudio() {
    std::array<float, kSpectrumBins * 2> data{};
    for (int i = 0; i < kSpectrumBins; ++i) {
        data[static_cast<size_t>(i)] = audio_.spectrum[static_cast<size_t>(i)];
        data[static_cast<size_t>(kSpectrumBins + i)] = audio_.wave[static_cast<size_t>(i)];
    }
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, audioTexture_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kSpectrumBins, 2, GL_RED, GL_FLOAT, data.data());
    glActiveTexture(GL_TEXTURE0);
}

void Engine::setAudioUniforms(GLint audio, GLint kick, GLint audioTex) {
    glUniform4f(audio, audio_.bass, audio_.mid, audio_.high, audio_.level);
    glUniform1f(kick, audio_.kick);
    glUniform1i(audioTex, 2);
}

void Engine::trigger(int layer, int column) {
    if (layer < 0 || layer >= kLayerCount || column < 0 || column >= kColumnCount) {
        return;
    }
    Layer& l = comp.layers[static_cast<size_t>(layer)];
    if (l.locked && l.activeColumn >= 0 && l.activeColumn != column) {
        return;
    }
    if (l.cells[static_cast<size_t>(column)] < 0) {
        if (l.locked) {
            return;
        }
        l.activeColumn = -1;
        autopilot_.disarm(layer);
        return;
    }
    const bool automatic = launchAutomatic_;
    const StartMode start = l.transport[static_cast<size_t>(column)].start;
    if (l.activeColumn == column && start != StartMode::Restart) {
        if (automatic) {
            armAutopilot(layer, true);
        }
        return;
    }
    rememberAway(layer);
    beatLoop_[static_cast<size_t>(layer)] = BeatLoop{};
    l.activeColumn = column;
    if (l.guestOf[static_cast<size_t>(column)] != 0) {
        guestStarted_[static_cast<size_t>(layer)][static_cast<size_t>(column)] = true;
    }
    ++triggerCounts_[static_cast<size_t>(layer)];
    double clock = 0.0;
    const size_t li = static_cast<size_t>(layer);
    const size_t ci = static_cast<size_t>(column);
    if ((start == StartMode::PickUp || start == StartMode::Relative) && awayKnown_[li][ci]) {
        clock = awayClock_[li][ci];
        if (start == StartMode::Relative) {
            clock += std::max(clock_ - awayAt_[li][ci], 0.0) * static_cast<double>(std::max(effective_[li].speed, 0.0f)) * std::fabs(static_cast<double>(globalClipRate(comp)));
        }
    }
    if (clock == 0.0 && clipStartDelay_ > 0.0) {
        clock = clipStartDelay_ * static_cast<double>(std::max(effective_[li].speed, 0.0f)) * std::fabs(static_cast<double>(globalClipRate(comp)));
    }
    layerClock_[li] = clock;
    layerStartBeat_[li] = beat_;
    restartShaderLayer(layer);
    armAutopilot(layer, automatic);
}

int Engine::playLooseClip(int layer, int clip) {
    if (layer < 0 || layer >= kLayerCount || clip < 0 || clip >= static_cast<int>(clips_.size())) {
        return -1;
    }
    Layer& l = comp.layers[static_cast<size_t>(layer)];
    if (l.locked) {
        return -1;
    }
    const int shown = std::clamp(comp.columnCount, 1, kColumnCount);
    int column = -1;
    for (int c = kColumnCount - 1; c >= shown; --c) {
        if (l.cells[static_cast<size_t>(c)] < 0 || l.guestOf[static_cast<size_t>(c)] == kLooseGuest) {
            column = c;
            break;
        }
    }
    if (column < 0) {
        column = guestColumn(l.cells.data(), shown, -1);
    }
    if (column < 0) {
        return -1;
    }
    const size_t ci = static_cast<size_t>(column);
    l.setCell(ci, clip);
    l.playback[ci] = ClipPlayback{};
    l.transport[ci] = ClipTransport{};
    l.clipTransform[ci] = Transform{};
    l.guestOf[ci] = kLooseGuest;
    guestPlaced_[static_cast<size_t>(layer)][ci] = clock_;
    guestStarted_[static_cast<size_t>(layer)][ci] = false;
    trigger(layer, column);
    return l.activeColumn == column ? column : -1;
}

void Engine::setNodeExternal(const std::array<float, 128>& midi, const std::array<float, 16>& osc) {
    std::copy(midi.begin(), midi.end(), nodeInputs_.begin() + kShaderMacroCount);
    std::copy(osc.begin(), osc.end(), nodeInputs_.begin() + kShaderMacroCount + 128);
}

void Engine::setLayerClock(int layer, double clock) {
    if (layer < 0 || layer >= kLayerCount || !std::isfinite(clock)) {
        return;
    }
    const size_t li = static_cast<size_t>(layer);
    layerClock_[li] = std::max(clock, 0.0);
    const Layer& l = comp.layers[li];
    if (l.activeColumn < 0 || l.activeColumn >= kColumnCount) {
        return;
    }
    const int clip = l.cells[static_cast<size_t>(l.activeColumn)];
    MediaPlayer* player = clip >= 0 ? mediaPlayer(clip) : nullptr;
    if (player != nullptr && player->controllable()) {
        player->scrubTo(player->playhead().in() + std::max(clock, 0.0));
    }
}

void Engine::stopLooseClip(int layer, int column) {
    if (layer < 0 || layer >= kLayerCount || column < 0 || column >= kColumnCount) {
        return;
    }
    Layer& l = comp.layers[static_cast<size_t>(layer)];
    const size_t ci = static_cast<size_t>(column);
    if (l.guestOf[ci] != kLooseGuest) {
        return;
    }
    if (l.activeColumn == column) {
        clearLayer(layer);
    }
    l.setCell(ci, -1);
    guestStarted_[static_cast<size_t>(layer)][ci] = false;
}

void Engine::rememberAway(int layer) {
    if (layer < 0 || layer >= kLayerCount) {
        return;
    }
    const size_t li = static_cast<size_t>(layer);
    const int column = comp.layers[li].activeColumn;
    if (column < 0 || column >= kColumnCount) {
        return;
    }
    awayClock_[li][static_cast<size_t>(column)] = shownLayerClock(layer);
    awayAt_[li][static_cast<size_t>(column)] = clock_;
    awayKnown_[li][static_cast<size_t>(column)] = true;
}

void Engine::startBeatLoop(int layer, float beats, bool catchUp) {
    if (layer < 0 || layer >= kLayerCount) {
        return;
    }
    const size_t li = static_cast<size_t>(layer);
    if (!(beats > 0.0f) || !std::isfinite(beats) || comp.layers[li].activeColumn < 0) {
        stopBeatLoop(layer);
        return;
    }
    const double bpm = std::max(static_cast<double>(comp.bpm), 1.0);
    const double rate = static_cast<double>(std::max(effective_[li].speed, 0.01f)) * std::max(std::fabs(static_cast<double>(globalClipRate(comp))), 0.01);
    BeatLoop& loop = beatLoop_[li];
    const double start = loop.active ? shownLayerClock(layer) : layerClock_[li];
    loop = BeatLoop{};
    loop.active = true;
    loop.beats = std::clamp(beats, 1.0f / 16.0f, 64.0f);
    loop.catchUp = catchUp;
    loop.start = start;
    loop.length = static_cast<double>(loop.beats) * 60.0 / bpm * rate;
    if (!catchUp) {
        layerClock_[li] = start;
    }
}

void Engine::stopBeatLoop(int layer) {
    if (layer < 0 || layer >= kLayerCount) {
        return;
    }
    const size_t li = static_cast<size_t>(layer);
    if (beatLoop_[li].active && !beatLoop_[li].catchUp) {
        layerClock_[li] = shownLayerClock(layer);
    }
    beatLoop_[li] = BeatLoop{};
}

float Engine::beatLoopBeats(int layer) const {
    return layer >= 0 && layer < kLayerCount && beatLoop_[static_cast<size_t>(layer)].active ? beatLoop_[static_cast<size_t>(layer)].beats : 0.0f;
}

bool Engine::beatLoopCatchUp(int layer) const {
    return layer >= 0 && layer < kLayerCount && beatLoop_[static_cast<size_t>(layer)].catchUp;
}

double Engine::shownLayerClock(int layer) const {
    if (layer < 0 || layer >= kLayerCount) {
        return 0.0;
    }
    const size_t li = static_cast<size_t>(layer);
    const BeatLoop& loop = beatLoop_[li];
    const double clock = layerClock_[li];
    if (!loop.active || !(loop.length > 0.0) || clock < loop.start) {
        return clock;
    }
    return loop.start + std::fmod(clock - loop.start, loop.length);
}

std::array<double, kLayerCount> Engine::shownClocks() const {
    std::array<double, kLayerCount> clocks{};
    for (int l = 0; l < kLayerCount; ++l) {
        clocks[static_cast<size_t>(l)] = shownLayerClock(l);
    }
    if (leadActive_) {
        for (int l = 0; l < kLayerCount; ++l) {
            if (l != comp.leadLayer && comp.layers[static_cast<size_t>(l)].activeColumn >= 0) {
                clocks[static_cast<size_t>(l)] = leadSeconds_;
            }
        }
    }
    return clocks;
}

void Engine::followLeadLayer() {
    leadActive_ = false;
    const int lead = comp.leadLayer;
    if (lead < 0 || lead >= kLayerCount) {
        return;
    }
    const Layer& layer = comp.layers[static_cast<size_t>(lead)];
    if (layer.activeColumn < 0 || layer.activeColumn >= kColumnCount) {
        return;
    }
    const int clip = layer.cells[static_cast<size_t>(layer.activeColumn)];
    const MediaPlayer* player = clip >= 0 && static_cast<size_t>(clip) < media_.size() ? media_[static_cast<size_t>(clip)].get() : nullptr;
    if (player != nullptr && player->controllable()) {
        leadSeconds_ = std::max(player->position() - player->playhead().in(), 0.0);
    } else {
        leadSeconds_ = shownLayerClock(lead);
    }
    leadActive_ = std::isfinite(leadSeconds_);
}

void Engine::triggerColumn(int column) {
    if (column < 0 || column >= kColumnCount) {
        return;
    }
    columnTime_ = time_;
    columnBeat_ = beat_;
    columnIndex_ = column;
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        const bool groupIgnores = layer.group > 0 && layer.group <= kGroupCount && comp.groups[static_cast<size_t>(layer.group - 1)].ignoreColumn;
        if (layer.cells[static_cast<size_t>(column)] >= 0 && !layer.transport[static_cast<size_t>(column)].ignoreColumn && !layer.ignoreColumn && !groupIgnores) {
            trigger(l, column);
        }
    }
}

double Engine::columnClipSeconds(int column, int group) {
    std::array<double, kLayerCount> seconds{};
    seconds.fill(-1.0);
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        if (group >= 0 && layer.group != group + 1) {
            continue;
        }
        const int clip = layer.cells[static_cast<size_t>(column)];
        MediaPlayer* player = clip >= 0 ? mediaPlayer(clip) : nullptr;
        if (player == nullptr || !player->controllable()) {
            continue;
        }
        const ClipPlayback& playback = layer.playback[static_cast<size_t>(column)];
        const PlayRange range = resolveRange(playback, player->videoInfo().duration, player->framePeriod());
        const double rate = std::fabs(static_cast<double>(playback.speed) * static_cast<double>(std::max(effective_[static_cast<size_t>(l)].speed, 0.0f)) * static_cast<double>(globalClipRate(comp)));
        if (range.length() > 0.0 && rate > 0.01) {
            seconds[static_cast<size_t>(l)] = range.length() / rate;
        }
    }
    const ColumnPilot& pilot = group >= 0 ? comp.groups[static_cast<size_t>(group)].pilot : comp.columnPilot;
    return pilotDuration(pilot, beatClock_.bpm(), seconds.data(), kLayerCount, column);
}

void Engine::triggerGroupColumn(int group, int column) {
    groupColumn_[static_cast<size_t>(group)] = column;
    groupTime_[static_cast<size_t>(group)] = time_;
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        if (layer.group == group + 1 && layer.cells[static_cast<size_t>(column)] >= 0 && !layer.transport[static_cast<size_t>(column)].ignoreColumn) {
            requestTrigger(l, column);
        }
    }
}

void Engine::serviceColumnPilots() {
    if (autopilotSuspended || paused) {
        return;
    }
    const auto randomStep = [&](int salt) {
        ++pilotSteps_;
        return followRandom(comp.autopilotSeed, salt, static_cast<long long>(pilotSteps_));
    };
    if (comp.columnPilot.on) {
        std::array<bool, kColumnCount> filled{};
        for (int c = 0; c < kColumnCount; ++c) {
            for (const Layer& layer : comp.layers) {
                filled[static_cast<size_t>(c)] = filled[static_cast<size_t>(c)] || (layer.cells[static_cast<size_t>(c)] >= 0 && !layer.transport[static_cast<size_t>(c)].ignoreColumn);
            }
        }
        int current = columnIndex_;
        if (current < 0 || columnTime_ < 0.0) {
            const int first = pilotNextColumn(ColumnPilot{true, PilotOrder::Next, PilotTiming::Beats, 8.0f, 16.0f, true}, -1, filled.data(), kColumnCount, 0, nullptr);
            if (first >= 0) {
                triggerColumn(first);
            }
        } else if (time_ - columnTime_ >= columnClipSeconds(current, -1)) {
            const int next = pilotNextColumn(comp.columnPilot, current, filled.data(), kColumnCount, randomStep(kLayerCount), &pilotBag_);
            columnTime_ = time_;
            if (next >= 0) {
                columnIndex_ = next;
                requestTriggerColumn(next);
            }
        }
    }
    for (int g = 0; g < kGroupCount; ++g) {
        const ColumnPilot& pilot = comp.groups[static_cast<size_t>(g)].pilot;
        if (!pilot.on) {
            groupColumn_[static_cast<size_t>(g)] = -1;
            continue;
        }
        std::array<bool, kColumnCount> filled{};
        for (int c = 0; c < kColumnCount; ++c) {
            for (const Layer& layer : comp.layers) {
                if (layer.group == g + 1) {
                    filled[static_cast<size_t>(c)] = filled[static_cast<size_t>(c)] || (layer.cells[static_cast<size_t>(c)] >= 0 && !layer.transport[static_cast<size_t>(c)].ignoreColumn);
                }
            }
        }
        const int current = groupColumn_[static_cast<size_t>(g)];
        if (current < 0) {
            const int first = pilotNextColumn(ColumnPilot{true, PilotOrder::Next, PilotTiming::Beats, 8.0f, 16.0f, true}, -1, filled.data(), kColumnCount, 0, nullptr);
            if (first >= 0) {
                triggerGroupColumn(g, first);
            }
        } else if (time_ - groupTime_[static_cast<size_t>(g)] >= columnClipSeconds(current, g)) {
            const int next = pilotNextColumn(pilot, current, filled.data(), kColumnCount, randomStep(kLayerCount + 1 + g), &groupBag_[static_cast<size_t>(g)]);
            groupTime_[static_cast<size_t>(g)] = time_;
            if (next >= 0) {
                triggerGroupColumn(g, next);
            }
        }
    }
}

void Engine::serviceAutopilot() {
    if (autopilotSuspended) {
        autopilot_.reset();
        return;
    }
    autopilot_.setSeed(comp.autopilotSeed);
    std::array<AutopilotLayer, kLayerCount> views{};
    for (int l = 0; l < kLayerCount; ++l) {
        const size_t i = static_cast<size_t>(l);
        const Layer& layer = comp.layers[i];
        AutopilotLayer& view = views[i];
        const int column = layer.activeColumn;
        view.playing = column >= 0 && column < kColumnCount && layer.cells[static_cast<size_t>(column)] >= 0;
        view.column = view.playing ? column : -1;
        view.triggers = triggerCounts_[i];
        view.clock = layerClock_[i];
        view.cells = layer.cells.data();
        view.columns = comp.columnCount;
        if (!view.playing) {
            continue;
        }
        view.action = resolveFollow(layer, column);
        if (layer.pilotEarly && layer.transitionSeconds > 0.0f) {
            view.lead = static_cast<double>(layer.transitionSeconds);
            view.leadBeats = view.lead * std::max(beatClock_.bpm(), 1.0) / 60.0;
        }
        if (const MediaPlayer* player = mediaPlayer(layer.cells[static_cast<size_t>(column)])) {
            if (player->controllable()) {
                view.hasEnd = true;
                view.passes = player->playhead().passes();
                view.framePeriod = player->framePeriod();
                if (view.lead > 0.0) {
                    const Playhead& head = player->playhead();
                    const ClipPlayback& playback = layer.playback[static_cast<size_t>(column)];
                    const double rate = std::fabs(static_cast<double>(playback.speed) * static_cast<double>(std::max(effective_[i].speed, 0.0f)) * static_cast<double>(globalClipRate(comp)));
                    const double distance = playback.speed >= 0.0f ? head.out() - head.position() : head.position() - head.in();
                    view.secondsLeft = rate > 0.01 ? std::max(distance, 0.0) / rate : -1.0;
                    view.passSeconds = rate > 0.01 ? std::max(head.out() - head.in(), 0.0) / rate : -1.0;
                }
            }
        }
    }
    std::vector<AutopilotDue> due;
    autopilot_.update(beat_, quantizeClock().usable, clock_, views, due);
    for (const AutopilotDue& item : due) {
        const ClipTransport& transport = comp.layers[static_cast<size_t>(item.layer)].transport[static_cast<size_t>(item.column)];
        LaunchRequest request{LaunchKind::Clip, item.layer, item.column};
        request.automatic = true;
        request.stamp = triggerCounts_[static_cast<size_t>(item.layer)];
        if (exactLaunch_) {
            runLaunch(request);
            continue;
        }
        std::vector<LaunchRequest> now;
        quantizer_.request(request, quantizeClock(), clock_, now, transport.quantize);
        for (const LaunchRequest& ready : now) {
            runLaunch(ready);
        }
    }
}

void Engine::armAutopilot(int layer, bool automatic) {
    const Layer& l = comp.layers[static_cast<size_t>(layer)];
    long long passes = 0;
    if (l.activeColumn >= 0) {
        const int clip = l.cells[static_cast<size_t>(l.activeColumn)];
        if (clip >= 0) {
            if (const MediaPlayer* player = mediaPlayer(clip)) {
                passes = player->playhead().passes();
            }
        }
    }
    autopilot_.arm(layer, l.activeColumn, triggerCounts_[static_cast<size_t>(layer)], beat_, layerClock_[static_cast<size_t>(layer)], passes, automatic);
}

QuantizeClock Engine::quantizeClock() const {
    QuantizeClock clock;
    clock.beat = beat_;
    clock.bpm = beatClock_.bpm();
    clock.beatsPerBar = comp.beatsPerBar;
    clock.usable = !paused && beatClock_.launchReady();
    return clock;
}

void Engine::setQuantizeGrid(QuantizeGrid grid) {
    quantizer_.setGrid(grid);
}

void Engine::runLaunch(const LaunchRequest& request) {
    switch (request.kind) {
    case LaunchKind::Clip:
        if (request.automatic && request.a >= 0 && request.a < kLayerCount && triggerCounts_[static_cast<size_t>(request.a)] != request.stamp) {
            break;
        }
        launchAutomatic_ = request.automatic;
        trigger(request.a, request.b);
        launchAutomatic_ = false;
        break;
    case LaunchKind::Column:
        triggerColumn(request.a);
        break;
    case LaunchKind::Deck:
        switchDeck(request.a);
        break;
    }
}

int Engine::findGuest(int code, int* column) const {
    for (int l = 0; l < kLayerCount; ++l) {
        for (int c = 0; c < kColumnCount; ++c) {
            if (comp.layers[static_cast<size_t>(l)].guestOf[static_cast<size_t>(c)] == code) {
                if (column != nullptr) {
                    *column = c;
                }
                return l;
            }
        }
    }
    return -1;
}

bool Engine::routeClipTarget(int& layer, int& column) {
    const Layer& source = comp.layers[static_cast<size_t>(layer)];
    const size_t sc = static_cast<size_t>(column);
    const ClipTransport& transport = source.transport[sc];
    if (transport.target == ClipTarget::Own || source.cells[sc] < 0 || source.guestOf[sc] != 0) {
        return false;
    }
    const int code = layer * kColumnCount + column + 1;
    int hostColumn = -1;
    const int host = findGuest(code, &hostColumn);
    if (host >= 0 && transport.mode == TriggerMode::Toggle && comp.layers[static_cast<size_t>(host)].activeColumn == hostColumn) {
        layer = host;
        column = hostColumn;
        return true;
    }
    std::array<bool, kLayerCount> playing{};
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& other = comp.layers[static_cast<size_t>(l)];
        playing[static_cast<size_t>(l)] = other.activeColumn >= 0 && other.activeColumn < kColumnCount && other.cells[static_cast<size_t>(other.activeColumn)] >= 0;
    }
    if (host >= 0) {
        playing[static_cast<size_t>(host)] = false;
    }
    const int dest = clipTargetLayer(transport.target, layer, selectedLayer, playing.data(), std::clamp(comp.layerCount, 1, kLayerCount));
    if (dest == layer) {
        return false;
    }
    Layer& target = comp.layers[static_cast<size_t>(dest)];
    int col = -1;
    for (int c = 0; c < kColumnCount; ++c) {
        if (target.guestOf[static_cast<size_t>(c)] == code) {
            col = c;
        }
    }
    if (col < 0) {
        if (target.locked) {
            return false;
        }
        col = guestColumn(target.cells.data(), std::clamp(comp.columnCount, 1, kColumnCount), column);
        if (col < 0) {
            return false;
        }
        const size_t dc = static_cast<size_t>(col);
        target.setCell(dc, source.cells[sc]);
        target.playback[dc] = source.playback[sc];
        target.transport[dc] = source.transport[sc];
        target.transport[dc].target = ClipTarget::Own;
        target.clipTransform[dc] = source.clipTransform[sc];
        target.clipFx[dc] = source.clipFx[sc];
        target.clipOpacity[dc] = source.clipOpacity[sc];
        target.cellColors[dc] = source.cellColors[sc];
        target.guestOf[dc] = code;
    }
    guestPlaced_[static_cast<size_t>(dest)][static_cast<size_t>(col)] = clock_;
    guestStarted_[static_cast<size_t>(dest)][static_cast<size_t>(col)] = false;
    layer = dest;
    column = col;
    return true;
}

void Engine::addAnimExtras(const ParamAnimation& anim, AnimInput& input) {
    input.mouseX = mouseX;
    input.mouseY = mouseY;
    if (anim.source != AnimMusicSpeed) {
        return;
    }
    if (musicTime_.size() > 4096) {
        musicTime_.clear();
    }
    MusicClock& clock = musicTime_[&anim];
    if (clock.stamp != time_) {
        const float level = anim.useRange ? spectrumRangeLevel(audio_.spectrum.data(), kSpectrumBins, anim.rangeLow, anim.rangeHigh) : sourceValue(anim.band);
        const double rate = std::clamp(static_cast<double>(level) * static_cast<double>(std::clamp(anim.gain, 0.0f, kMaxAnimGain)), 0.0, 8.0);
        if (clock.stamp >= 0.0) {
            clock.seconds += std::clamp(time_ - clock.stamp, 0.0, 0.25) * rate;
        }
        clock.stamp = time_;
    }
    input.musicTime = clock.seconds;
}

AnimInput Engine::targetAnimInput(const ParamAnimation& anim, int layer) {
    AnimInput input;
    input.seconds = time_;
    input.beats = beat_;
    input.crossfader = comp.crossfader.position;
    input.transition = transitionProgress();
    input.loadSeconds = std::max(time_ - loadTime_, 0.0);
    input.loadBeats = std::max(beat_ - loadBeat_, 0.0);
    input.columnSeconds = columnTime_ >= 0.0 ? std::max(time_ - columnTime_, 0.0) : -1.0;
    input.columnBeats = columnTime_ >= 0.0 ? std::max(beat_ - columnBeat_, 0.0) : -1.0;
    input.beatPhase = beat_;
    if (layer >= 0 && layer < kLayerCount) {
        const Layer& l = comp.layers[static_cast<size_t>(layer)];
        if (l.activeColumn >= 0 && l.activeColumn < kColumnCount) {
            input.clipSeconds = std::max(layerClock_[static_cast<size_t>(layer)], 0.0);
            input.clipBeats = std::max(beat_ - layerStartBeat_[static_cast<size_t>(layer)], 0.0);
            if (const MediaPlayer* player = mediaPlayer(l.cells[static_cast<size_t>(l.activeColumn)])) {
                if (player->controllable()) {
                    const Playhead& head = player->playhead();
                    const double span = head.out() - head.in();
                    if (span > 1e-6) {
                        input.clipPosition = static_cast<float>(std::clamp((head.position() - head.in()) / span, 0.0, 1.0));
                    }
                }
            }
        }
    }
    if (anim.source == AnimMusic) {
        const float raw = anim.useRange ? spectrumRangeLevel(audio_.spectrum.data(), kSpectrumBins, anim.rangeLow, anim.rangeHigh) : sourceValue(anim.band);
        if (anim.fall > 0.0f) {
            if (musicFall_.size() > 4096) {
                musicFall_.clear();
            }
            float& held = musicFall_[&anim];
            held = fallOff(held, raw, anim.fall, frameDelta_);
            input.music = held;
        } else {
            input.music = raw;
        }
    }
    addAnimExtras(anim, input);
    return input;
}

float Engine::routeSourceFactor(const Layer& layer) const {
    if (layer.activeColumn < 0 || layer.activeColumn >= kColumnCount) {
        return 1.0f;
    }
    const size_t column = static_cast<size_t>(layer.activeColumn);
    const int clip = layer.cells[column];
    const std::vector<ClipDef>& library = clipLibrary();
    if (!layer.transport[column].routeFollow || clip < 0 || clip >= static_cast<int>(library.size()) || !library[static_cast<size_t>(clip)].isRoute()) {
        return 1.0f;
    }
    const std::vector<routing::Source>& sources = routing::clipSources();
    const int index = library[static_cast<size_t>(clip)].sceneIndex;
    if (index < 0 || index >= static_cast<int>(sources.size())) {
        return 1.0f;
    }
    const routing::Source& source = sources[static_cast<size_t>(index)];
    if (source.kind == routing::SourceKind::Layer && source.index >= 0 && source.index < kLayerCount) {
        const Layer& from = comp.layers[static_cast<size_t>(source.index)];
        return from.bypass ? 0.0f : std::clamp(effective_[static_cast<size_t>(source.index)].opacity, 0.0f, 1.0f);
    }
    if (source.kind == routing::SourceKind::LayerGroup && source.index >= 0 && source.index < kGroupCount) {
        const LayerGroup& group = comp.groups[static_cast<size_t>(source.index)];
        return group.bypass ? 0.0f : std::clamp(group.opacity, 0.0f, 1.0f);
    }
    return 1.0f;
}

bool Engine::jumpToCue(int layer, int cue) {
    if (layer < 0 || layer >= kLayerCount || cue < 0 || cue >= kCuePoints) {
        return false;
    }
    const Layer& l = comp.layers[static_cast<size_t>(layer)];
    if (l.activeColumn < 0 || l.activeColumn >= kColumnCount) {
        return false;
    }
    const double at = l.playback[static_cast<size_t>(l.activeColumn)].cues[static_cast<size_t>(cue)];
    MediaPlayer* player = mediaPlayer(l.cells[static_cast<size_t>(l.activeColumn)]);
    if (at < 0.0 || player == nullptr || !player->controllable()) {
        return false;
    }
    player->scrubTo(std::min(at, player->videoInfo().duration));
    return true;
}

bool Engine::continueLayer(int layer) {
    if (layer < 0 || layer >= kLayerCount) {
        return false;
    }
    const Layer& l = comp.layers[static_cast<size_t>(layer)];
    if (l.activeColumn < 0 || l.activeColumn >= kColumnCount) {
        return false;
    }
    MediaPlayer* player = mediaPlayer(l.cells[static_cast<size_t>(l.activeColumn)]);
    if (player == nullptr || !player->heldAtPause()) {
        return false;
    }
    player->resumeFromPause();
    return true;
}

bool Engine::layerHeldAtPause(int layer) {
    if (layer < 0 || layer >= kLayerCount) {
        return false;
    }
    const Layer& l = comp.layers[static_cast<size_t>(layer)];
    if (l.activeColumn < 0 || l.activeColumn >= kColumnCount) {
        return false;
    }
    MediaPlayer* player = mediaPlayer(l.cells[static_cast<size_t>(l.activeColumn)]);
    return player != nullptr && player->heldAtPause();
}

std::array<float, 3> Engine::liveLayerValues(int layer) const {
    if (layer < 0 || layer >= kLayerCount) {
        return {-1.0f, -1.0f, -1.0f};
    }
    const Effective& e = effective_[static_cast<size_t>(layer)];
    return {std::clamp(e.opacity, 0.0f, 1.0f), e.scale, e.speed};
}

bool Engine::jumpRandom(int layer, bool onBeat) {
    if (layer < 0 || layer >= kLayerCount) {
        return false;
    }
    const Layer& l = comp.layers[static_cast<size_t>(layer)];
    if (l.activeColumn < 0 || l.activeColumn >= kColumnCount) {
        return false;
    }
    MediaPlayer* player = mediaPlayer(l.cells[static_cast<size_t>(l.activeColumn)]);
    if (player == nullptr || !player->controllable()) {
        return false;
    }
    const ClipPlayback& playback = l.playback[static_cast<size_t>(l.activeColumn)];
    const double duration = player->videoInfo().duration;
    if (!(duration > 0.0)) {
        return false;
    }
    const PlayRange range = resolveRange(playback, duration, 1.0 / 60.0);
    const double low = std::clamp(std::min(range.in, range.out), 0.0, duration);
    const double high = std::clamp(std::max(range.in, range.out), 0.0, duration);
    randomJumpSeed_ = randomJumpSeed_ * 6364136223846793005ull + 1442695040888963407ull;
    const double unit = static_cast<double>(randomJumpSeed_ >> 11) / 9007199254740992.0;
    double at = low + (high - low) * unit;
    if (onBeat && comp.bpm > 1.0f) {
        const double beatSeconds = 60.0 / static_cast<double>(comp.bpm);
        at = low + std::floor((at - low) / beatSeconds) * beatSeconds;
    }
    player->scrubTo(std::clamp(at, 0.0, duration));
    return true;
}

void Engine::setClipTimecode(int input, bool running, double seconds, double fps) {
    if (input < 0 || input >= kClipTimecodeInputs) {
        return;
    }
    const size_t i = static_cast<size_t>(input);
    clipTimecodeRunning_[i] = running && std::isfinite(seconds);
    clipTimecodeSeconds_[i] = std::isfinite(seconds) ? seconds : 0.0;
    clipTimecodeFps_[i] = std::isfinite(fps) && fps > 1.0 ? fps : 25.0;
}

void Engine::followClipTimecode() {
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        if (layer.activeColumn < 0 || layer.activeColumn >= kColumnCount) {
            continue;
        }
        const ClipPlayback& playback = layer.playback[static_cast<size_t>(layer.activeColumn)];
        if (playback.timecode <= 0) {
            continue;
        }
        const size_t input = static_cast<size_t>(playback.timecode - 1);
        if (!clipTimecodeRunning_[input]) {
            continue;
        }
        MediaPlayer* player = mediaPlayer(layer.cells[static_cast<size_t>(layer.activeColumn)]);
        if (player == nullptr || !player->controllable()) {
            continue;
        }
        const double fps = clipTimecodeFps_[input];
        const double target = timecodeClipPosition(playback, clipTimecodeSeconds_[input], fps, player->videoInfo().duration);
        if (target >= 0.0 && std::fabs(player->position() - target) > 1.5 / fps) {
            player->scrubTo(target);
        }
    }
}

void Engine::tidyGuests() {
    for (int l = 0; l < kLayerCount; ++l) {
        Layer& layer = comp.layers[static_cast<size_t>(l)];
        for (int c = 0; c < kColumnCount; ++c) {
            const size_t ci = static_cast<size_t>(c);
            if (layer.guestOf[ci] == 0) {
                continue;
            }
            bool& started = guestStarted_[static_cast<size_t>(l)][ci];
            if (layer.activeColumn == c) {
                started = true;
                continue;
            }
            const bool waiting = !started && (quantizer_.hasClip(l, c) || clock_ - guestPlaced_[static_cast<size_t>(l)][ci] < 0.25);
            if (waiting) {
                continue;
            }
            layer.setCell(ci, -1);
            awayKnown_[static_cast<size_t>(l)][ci] = false;
            started = false;
        }
    }
}

void Engine::requestTrigger(int layer, int column) {
    if (layer < 0 || layer >= kLayerCount || column < 0 || column >= kColumnCount) {
        return;
    }
    routeClipTarget(layer, column);
    const Layer& l = comp.layers[static_cast<size_t>(layer)];
    const ClipTransport& transport = l.transport[static_cast<size_t>(column)];
    if (transport.mode == TriggerMode::Toggle && l.activeColumn == column) {
        quantizer_.cancelClip(layer);
        clearLayer(layer);
        return;
    }
    if (exactLaunch_) {
        quantizer_.cancelClip(layer);
        runLaunch({LaunchKind::Clip, layer, column});
        return;
    }
    std::vector<LaunchRequest> now;
    quantizer_.request({LaunchKind::Clip, layer, column}, quantizeClock(), clock_, now, transport.quantize);
    for (const LaunchRequest& request : now) {
        quantizer_.cancelClip(layer);
        runLaunch(request);
    }
}

void Engine::requestRelease(int layer, int column) {
    if (layer < 0 || layer >= kLayerCount || column < 0 || column >= kColumnCount) {
        return;
    }
    if (comp.layers[static_cast<size_t>(layer)].transport[static_cast<size_t>(column)].target != ClipTarget::Own) {
        int hostColumn = -1;
        const int host = findGuest(layer * kColumnCount + column + 1, &hostColumn);
        if (host >= 0) {
            layer = host;
            column = hostColumn;
        }
    }
    const Layer& l = comp.layers[static_cast<size_t>(layer)];
    if (l.transport[static_cast<size_t>(column)].mode != TriggerMode::Piano) {
        return;
    }
    quantizer_.cancelClip(layer, column);
    if (l.activeColumn == column) {
        clearLayer(layer);
    }
}

void Engine::requestTriggerColumn(int column) {
    if (exactLaunch_) {
        runLaunch({LaunchKind::Column, column, 0});
        return;
    }
    std::vector<LaunchRequest> now;
    const int own = column >= 0 && column < kColumnCount ? static_cast<int>(comp.master.columnQuantize[static_cast<size_t>(column)]) - 1 : kTransportGridInherit;
    quantizer_.request({LaunchKind::Column, column, 0}, quantizeClock(), clock_, now, own);
    for (const LaunchRequest& request : now) {
        runLaunch(request);
    }
}

bool Engine::requestSwitchDeck(int index) {
    if (index < 0 || index >= kDeckCount || index == comp.activeDeck) {
        return false;
    }
    if (exactLaunch_) {
        runLaunch({LaunchKind::Deck, index, 0});
        return true;
    }
    std::vector<LaunchRequest> now;
    const bool queued = quantizer_.request({LaunchKind::Deck, index, 0}, quantizeClock(), clock_, now);
    if (queued) {
        return true;
    }
    bool switched = false;
    for (const LaunchRequest& request : now) {
        runLaunch(request);
        switched = true;
    }
    return switched;
}

void Engine::clearLayer(int layer) {
    if (layer < 0 || layer >= kLayerCount || comp.layers[static_cast<size_t>(layer)].locked) {
        return;
    }
    comp.layers[static_cast<size_t>(layer)].activeColumn = -1;
    quantizer_.cancelClip(layer);
    autopilot_.disarm(layer);
}

void Engine::fadeCrossfaderTo(float target) {
    crossfadeTarget_ = std::clamp(std::isfinite(target) ? target : 0.5f, 0.0f, 1.0f);
    crossfadeActive_ = true;
}

int Engine::startFirstClips() {
    int started = 0;
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = comp.layers[static_cast<size_t>(l)];
        if (!layer.triggerFirst || layer.activeColumn >= 0) {
            continue;
        }
        const int column = firstFilledColumn(layer);
        if (column >= 0) {
            trigger(l, column);
            ++started;
        }
    }
    return started;
}

void Engine::stepClip(int layer, int direction) {
    if (layer < 0 || layer >= kLayerCount || direction == 0) {
        return;
    }
    const Layer& l = comp.layers[static_cast<size_t>(layer)];
    const int column = stepClipTarget(l.cells.data(), kColumnCount, l.activeColumn, direction);
    if (column >= 0) {
        requestTrigger(layer, column);
    }
}

void Engine::tap() {
    pushCompTempo();
    beatClock_.tap();
    beat_ = beatClock_.beat();
    pullClockTempo();
}

void Engine::resync() {
    pushCompTempo();
    beatClock_.resync();
    beat_ = beatClock_.beat();
}

GLuint Engine::clipThumbnail(int clip) const {
    if (clip < 0 || clip >= static_cast<int>(clipThumbs_.size())) {
        return 0;
    }
    return clipThumbs_[static_cast<size_t>(clip)].texture;
}

GLuint Engine::layerPreview(int layer) const {
    if (layer < 0 || layer >= kLayerCount) {
        return 0;
    }
    return previews_[static_cast<size_t>(layer)].texture;
}

bool Engine::layerLive(int layer) const {
    if (layer < 0 || layer >= kLayerCount) {
        return false;
    }
    return live_[static_cast<size_t>(layer)];
}

bool Engine::readOutput(std::vector<unsigned char>& rgba, int& width, int& height) {
    if (!out_.fbo) {
        return false;
    }
    width = out_.width;
    height = out_.height;
    rgba.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, out_.fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

void Engine::setDmxStrip(bool enabled, const StripShape& shape, const std::uint8_t* pixels) {
    stripEnabled_ = enabled;
    stripShape_ = shape;
    if (enabled && pixels) {
        strip_.upload(pixels);
    }
}

void Engine::drawClip(const ClipProgram& clip, float time, float beat, float bpm, float width, float height, const std::array<float, 3>& colorA, const std::array<float, 3>& colorB, bool rainbow, float scale) {
    glUseProgram(clip.id);
    glUniform1f(clip.time, time);
    glUniform1f(clip.beat, beat);
    glUniform1f(clip.bpm, bpm);
    glUniform2f(clip.res, width, height);
    glUniform3f(clip.colorA, colorA[0], colorA[1], colorA[2]);
    glUniform3f(clip.colorB, colorB[0], colorB[1], colorB[2]);
    glUniform1f(clip.rainbow, rainbow ? 1.0f : 0.0f);
    glUniform1f(clip.scale, scale);
    setAudioUniforms(clip.audio, clip.kick, clip.audioTex);
    triangle_.draw();
}

int Engine::resolveMediaClip(const std::string& name) const {
    const int direct = clipIndexByName(name);
    const int candidates[3] = {direct, clipIndexByName(imageClipName(name)), clipIndexByName(videoClipName(name))};
    for (const int index : candidates) {
        if (index >= 0 && isMediaClip(index)) {
            return index;
        }
    }
    return -1;
}

void Engine::clearShaderStates(int clipIndex) {
    for (auto it = shaderStates_.begin(); it != shaderStates_.end();) {
        if (it->second.clipIndex == clipIndex) {
            it->second.destroy();
            it = shaderStates_.erase(it);
        } else {
            ++it;
        }
    }
}

void Engine::restartShaderLayer(int layer) {
    const auto it = shaderStates_.find(layer);
    if (it != shaderStates_.end()) {
        it->second.restart = true;
    }
}

void Engine::restartShaders(bool carryOver) {
    for (int l = 0; l < kLayerCount; ++l) {
        auto current = shaderStates_.extract(l);
        auto previous = shaderStates_.extract(kLayerCount + l);
        if (previous) {
            previous.mapped().destroy();
        }
        if (current) {
            if (carryOver) {
                current.key() = kLayerCount + l;
                shaderStates_.insert(std::move(current));
            } else {
                current.mapped().restart = true;
                shaderStates_.insert(std::move(current));
            }
        }
    }
}

void Engine::releaseIdleShaderStates() {
    for (auto it = shaderStates_.begin(); it != shaderStates_.end();) {
        if (frameId_ > it->second.lastDrawn && frameId_ - it->second.lastDrawn > kShaderIdleReleaseFrames) {
            it->second.destroy();
            it = shaderStates_.erase(it);
        } else {
            ++it;
        }
    }
}

bool Engine::allocateShaderState(ShaderPassState& state, size_t clipIndex, const ShaderPlan& plan, int width, int height, std::string& error, std::string& note) {
    state.destroy();
    note.clear();
    const unsigned long long used = shaderBufferBytes();
    unsigned long long remaining = used < shaderBudget_ ? shaderBudget_ - used : 0;
    state.clipIndex = static_cast<int>(clipIndex);
    state.width = width;
    state.height = height;
    while (glGetError() != GL_NO_ERROR) {
    }
    const auto scaled = [](int size, float factor) { return std::max(1, static_cast<int>(std::lround(static_cast<float>(size) * factor))); };
    for (const ShaderPassSource& pass : plan.passes) {
        if (pass.image) {
            continue;
        }
        const size_t b = static_cast<size_t>(pass.buffer);
        const float fit = fitShaderScale(pass.scale, width, height, 8, 2, remaining);
        if (fit <= 0.0f) {
            error = "There is not enough video memory budget for the shader buffers";
            state.destroy();
            return false;
        }
        const int w = scaled(width, fit);
        const int h = scaled(height, fit);
        if (!state.buffers[b][0].createFloat(w, h) || !state.buffers[b][1].createFloat(w, h)) {
            error = "The graphics card could not create the shader buffers";
            state.destroy();
            return false;
        }
        remaining -= std::min<unsigned long long>(remaining, static_cast<unsigned long long>(state.buffers[b][0].bytes() + state.buffers[b][1].bytes()));
        state.scale[b] = fit;
        state.used[b] = true;
        if (fit + 0.001f < pass.scale) {
            note = "A shader buffer runs at a lower resolution because of the video memory budget";
        }
    }
    const std::vector<std::string> names = plan.mediaNames();
    for (size_t m = 0; m < names.size() && m < state.media.size(); ++m) {
        const float fit = fitShaderScale(1.0f, width, height, 4, 1, remaining);
        if (fit <= 0.0f) {
            error = "There is not enough video memory budget for the shader buffers";
            state.destroy();
            return false;
        }
        if (!state.media[m].create(scaled(width, fit), scaled(height, fit))) {
            error = "The graphics card could not create the shader buffers";
            state.destroy();
            return false;
        }
        remaining -= std::min<unsigned long long>(remaining, static_cast<unsigned long long>(state.media[m].bytes()));
    }
    if (glGetError() == GL_OUT_OF_MEMORY) {
        error = "The graphics card ran out of video memory for the shader buffers";
        state.destroy();
        return false;
    }
    state.allocated = true;
    state.clear();
    return true;
}

void Engine::drawShaderInstance(size_t clipIndex, int instance, const std::array<float, 3>& colorA, const std::array<float, 3>& colorB, bool rainbow, float scale, double clock, const RenderTarget& target, const ShaderValues& stored) {
    ClipProgram& clip = clips_[clipIndex];
    const ClipDef& def = clipLibrary()[clipIndex];
    ShaderPassState& state = shaderStates_[instance];
    if (!state.matches(clipIndex, target.width, target.height)) {
        std::string error;
        std::string note;
        if (!allocateShaderState(state, clipIndex, *def.plan, target.width, target.height, error, note)) {
            if (clip.runtimeError != error) {
                logLine("Shader '" + def.name + "': " + error);
            }
            clip.runtimeError = error;
            state.destroy();
            target.bind();
            glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            return;
        }
        clip.note = note;
        if (!note.empty()) {
            logLine("Shader '" + def.name + "': " + note);
        }
        state.lastDrawn = frameId_;
        state.lastClock = clock;
    } else if (state.restart || frameId_ - state.lastDrawn > kShaderRestartGapFrames || clock < state.lastClock - kShaderRestartBackSeconds) {
        state.clear();
    }
    clip.runtimeError.clear();
    runShaderPasses(*def.plan, clip.passes, state, colorA, colorB, rainbow, scale, clock, static_cast<float>(beat_), comp.bpm, target, false, resolveShaderValues(*def.plan, stored), nullptr, 1.0f);
    state.lastDrawn = frameId_;
    state.lastClock = clock;
}

void Engine::renderShaderThumbnail(size_t clipIndex, const RenderTarget& target) {
    const ClipDef& def = clipLibrary()[clipIndex];
    ClipProgram& clip = clips_[clipIndex];
    ShaderPassState state;
    std::string error;
    std::string note;
    if (!allocateShaderState(state, clipIndex, *def.plan, target.width, target.height, error, note)) {
        return;
    }
    const Layer defaults;
    constexpr int kWarmFrames = 8;
    for (int k = 0; k < kWarmFrames; ++k) {
        const double clock = 2.6 - static_cast<double>(kWarmFrames - 1 - k) / 30.0;
        runShaderPasses(*def.plan, clip.passes, state, defaults.colorA, defaults.colorB, false, 1.0f, clock, 2.3f, 128.0f, target, true, resolveShaderValues(*def.plan, unsetShaderValues()), nullptr, 1.0f);
    }
    state.destroy();
}

void Engine::runShaderPasses(const ShaderPlan& plan, const std::vector<PassProgram>& programs, ShaderPassState& state, const std::array<float, 3>& colorA, const std::array<float, 3>& colorB, bool rainbow, float scale, double clock, float beat, float bpm, const RenderTarget& target, bool thumbnail, const ShaderValues& values, const RenderTarget* picture, float mixAmount, const RenderTarget* second, float progress) {
    const std::vector<std::string> mediaNames = plan.mediaNames();
    glDisable(GL_BLEND);
    for (size_t m = 0; m < mediaNames.size() && m < state.media.size(); ++m) {
        if (!state.media[m].fbo) {
            continue;
        }
        if (!thumbnail && (state.mediaClip[m] < 0 || !isMediaClip(state.mediaClip[m])) && (state.frame % 60 == 0)) {
            state.mediaClip[m] = resolveMediaClip(mediaNames[m]);
        }
        state.media[m].bind();
        bool drawn = false;
        if (!thumbnail && state.mediaClip[m] >= 0 && isMediaClip(state.mediaClip[m])) {
            const size_t mediaIndex = static_cast<size_t>(state.mediaClip[m]);
            if (ensureMedia(mediaIndex)) {
                media_[mediaIndex]->touch();
                drawn = drawMedia(*media_[mediaIndex], 1.0f, false, clock, nullptr);
            }
        }
        if (!drawn) {
            glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
    }

    const float delta = state.frame == 0 ? 0.0f : static_cast<float>(std::clamp(std::abs(clock - state.lastClock), 0.0, 0.25));
    for (size_t p = 0; p < plan.passes.size() && p < programs.size(); ++p) {
        const ShaderPassSource& source = plan.passes[p];
        const PassProgram& program = programs[p];
        const RenderTarget* destination = &target;
        if (!source.image) {
            const size_t b = static_cast<size_t>(source.buffer);
            destination = &state.buffers[b][static_cast<size_t>(1 - state.latest[b])];
        }
        destination->bind();
        glUseProgram(program.id);
        glUniform1f(program.time, static_cast<float>(clock));
        glUniform1f(program.beat, beat);
        glUniform1f(program.bpm, bpm);
        glUniform2f(program.res, static_cast<float>(destination->width), static_cast<float>(destination->height));
        glUniform3f(program.colorA, colorA[0], colorA[1], colorA[2]);
        glUniform3f(program.colorB, colorB[0], colorB[1], colorB[2]);
        glUniform1f(program.rainbow, rainbow ? 1.0f : 0.0f);
        glUniform1f(program.scale, source.image ? scale : 1.0f);
        glUniform1i(program.frame, static_cast<GLint>(std::min<unsigned long long>(state.frame, 2147483647ull)));
        glUniform1f(program.delta, delta);
        if (program.progress >= 0) {
            glUniform1f(program.progress, progress);
        }
        if (program.wallClock >= 0) {
            const std::array<float, 4> wall = wallClockNow();
            glUniform4f(program.wallClock, wall[0], wall[1], wall[2], wall[3]);
        }
        for (size_t k = 0; k < plan.params.size() && k < program.param.size(); ++k) {
            const ShaderParam& param = plan.params[k];
            const GLint location = program.param[k];
            if (location < 0) {
                continue;
            }
            const size_t slot = static_cast<size_t>(param.slot);
            switch (param.kind) {
            case ShaderParamKind::Float:
                glUniform1f(location, values[slot]);
                break;
            case ShaderParamKind::Int:
            case ShaderParamKind::Bool:
                glUniform1i(location, static_cast<GLint>(std::lround(values[slot])));
                break;
            case ShaderParamKind::List: {
                const size_t index = static_cast<size_t>(std::clamp(static_cast<int>(std::lround(values[slot])), 0, std::max(0, static_cast<int>(param.values.size()) - 1)));
                glUniform1i(location, param.values.empty() ? 0 : static_cast<GLint>(std::lround(param.values[index])));
                break;
            }
            case ShaderParamKind::Point:
                glUniform2f(location, values[slot], values[slot + 1]);
                break;
            case ShaderParamKind::Color:
                glUniform4f(location, values[slot], values[slot + 1], values[slot + 2], values[slot + 3]);
                break;
            }
        }
        if (plan.filter && picture) {
            glUniform1f(program.mix, mixAmount);
            if (program.fxBlend >= 0) {
                glUniform1i(program.fxBlend, fxBlend_);
            }
            glActiveTexture(GL_TEXTURE0 + 7);
            glBindTexture(GL_TEXTURE_2D, picture->texture);
            glUniform1i(program.picture, 7);
        }
        setAudioUniforms(program.audio, program.kick, program.audioTex);
        for (int c = 0; c < kShaderChannels; ++c) {
            const ShaderInput& input = source.inputs[static_cast<size_t>(c)];
            GLuint texture = blackTexture_;
            float width = 1.0f;
            float height = 1.0f;
            if (input.kind == ShaderInputKind::Audio) {
                texture = audioTexture_;
                width = static_cast<float>(kSpectrumBins);
                height = 2.0f;
            } else if (input.kind == ShaderInputKind::Picture) {
                if (picture && picture->texture) {
                    texture = picture->texture;
                    width = static_cast<float>(picture->width);
                    height = static_cast<float>(picture->height);
                }
            } else if (input.kind == ShaderInputKind::From || input.kind == ShaderInputKind::To) {
                const RenderTarget* source = input.kind == ShaderInputKind::From ? picture : second;
                if (source && source->texture) {
                    texture = source->texture;
                    width = static_cast<float>(source->width);
                    height = static_cast<float>(source->height);
                }
            } else if (input.kind == ShaderInputKind::Buffer) {
                const size_t b = static_cast<size_t>(input.buffer);
                const RenderTarget& buffer = state.buffers[b][static_cast<size_t>(state.latest[b])];
                if (buffer.texture) {
                    texture = buffer.texture;
                    width = static_cast<float>(buffer.width);
                    height = static_cast<float>(buffer.height);
                }
            } else if (input.kind == ShaderInputKind::Media) {
                for (size_t m = 0; m < mediaNames.size() && m < state.media.size(); ++m) {
                    if (mediaNames[m] == input.media && state.media[m].texture) {
                        texture = state.media[m].texture;
                        width = static_cast<float>(state.media[m].width);
                        height = static_cast<float>(state.media[m].height);
                    }
                }
            }
            const GLuint unit = static_cast<GLuint>(3 + c);
            glActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(GL_TEXTURE_2D, texture);
            glBindSampler(unit, channelSamplers_[(input.nearest ? 1u : 0u) + (input.repeat ? 2u : 0u)]);
            glUniform1i(program.channel[static_cast<size_t>(c)], static_cast<GLint>(unit));
            glUniform3f(program.channelRes[static_cast<size_t>(c)], width, height, 1.0f);
            glUniform1f(program.channelTime[static_cast<size_t>(c)], static_cast<float>(clock));
        }
        glActiveTexture(GL_TEXTURE0);
        triangle_.draw();
        if (!source.image) {
            const size_t b = static_cast<size_t>(source.buffer);
            state.latest[b] = 1 - state.latest[b];
        }
    }
    for (int c = 0; c < kShaderChannels; ++c) {
        const GLuint unit = static_cast<GLuint>(3 + c);
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindSampler(unit, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    if (plan.filter) {
        glActiveTexture(GL_TEXTURE0 + 7);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glActiveTexture(GL_TEXTURE0);
    ++state.frame;
}

void Engine::renderClipThumbnails(int maxCount) {
    if ((nextThumb_ >= clips_.size() && reloadThumbs_.empty()) || maxCount <= 0) {
        return;
    }
    const Layer defaults;
    const AudioFeatures saved = audio_;
    audio_ = virtualAudio(2.3, 2.6);
    uploadAudio();
    glDisable(GL_BLEND);
    int done = 0;
    while (!reloadThumbs_.empty() && done < maxCount) {
        const size_t i = reloadThumbs_.back();
        if (i < clips_.size() && !thumbnailPrograms(i)) {
            break;
        }
        reloadThumbs_.pop_back();
        ++done;
        if (i < clips_.size() && i < clipThumbs_.size() && clipThumbs_[i].fbo) {
            clipThumbs_[i].bind();
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            if (ensureClip(i) && !clipLibrary()[i].isRoute()) {
                if (clipLibrary()[i].isAdvancedShader()) {
                    renderShaderThumbnail(i, clipThumbs_[i]);
                } else {
                    drawClip(clips_[i], 2.6f, 2.3f, 128.0f, static_cast<float>(kThumbWidth), static_cast<float>(kThumbHeight), defaults.colorA, defaults.colorB, false, 1.0f);
                }
            }
        }
    }
    while (nextThumb_ < clips_.size() && done < maxCount && thumbnailPrograms(nextThumb_)) {
        const size_t i = nextThumb_++;
        ++done;
        if (i < media_.size() && media_[i]) {
            deferredMediaThumbs_.push_back(i);
            continue;
        }
        if (i < generators_.size() && generators_[i]) {
            deferredGeneratorThumbs_.push_back(i);
            continue;
        }
        if (i < scenes_.size() && scenes_[i]) {
            if ((clipLibrary()[i].kind == ClipKind::BuiltinScene || clipLibrary()[i].kind == ClipKind::ScenePack) && !ensureScene(i) && scenes_[i]->state() == SceneState::Loading) {
                deferredThumbs_.push_back(i);
            }
            continue;
        }
        if (!ensureClip(i) || !clipThumbs_[i].fbo) {
            continue;
        }
        clipThumbs_[i].bind();
        if (clipLibrary()[i].isRoute()) {
            glClearColor(0.05f, 0.07f, 0.10f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            continue;
        }
        if (clipLibrary()[i].isAdvancedShader()) {
            renderShaderThumbnail(i, clipThumbs_[i]);
        } else {
            drawClip(clips_[i], 2.6f, 2.3f, 128.0f, static_cast<float>(kThumbWidth), static_cast<float>(kThumbHeight), defaults.colorA, defaults.colorB, false, 1.0f);
        }
    }
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    audio_ = saved;
    uploadAudio();
}

void Engine::downsample(const RenderTarget& source, const RenderTarget& target) {
    target.bind();
    glDisable(GL_BLEND);
    glUseProgram(thumb_.id);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source.texture);
    glUniform1i(thumb_.tex, 0);
    glUniform2f(thumb_.texel, 1.0f / static_cast<float>(source.width), 1.0f / static_cast<float>(source.height));
    triangle_.draw();
}

void Engine::blit(const RenderTarget& source, const RenderTarget& target) {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, source.fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target.fbo);
    glBlitFramebuffer(0, 0, source.width, source.height, 0, 0, target.width, target.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Engine::drawLayerSource(int clipIndex, int instance, const Layer& source, const ClipPlayback& playback, float scale, double clock, const RenderTarget& target, bool worldOwner, bool inWorld, FitMode fit) {
    const Layer& layer = source.paletteBeats > 0.0f ? paletteLayer_ = coloured(source) : source;
    const ClipDef& clipDef = clipLibrary()[static_cast<size_t>(clipIndex)];
    if (clipDef.isRoute()) {
        drawRouted(clipDef.sceneIndex, instance, target);
        return;
    }
    if (clipDef.kind == ClipKind::Sequence || clipDef.kind == ClipKind::Stack) {
        drawClipList(clipIndex, clipDef, instance, source, scale, clock, target, fit);
        return;
    }
    const bool spoutClip = clipDef.kind == ClipKind::SpoutSource;
    const bool liveClip = clipDef.isLive();
    if (spoutClip) {
        prepareSpout(clipDef.sceneIndex);
    } else if (liveClip) {
        prepareLive(clipDef);
    }
    target.bind();
    glDisable(GL_BLEND);
    if (scenes_[static_cast<size_t>(clipIndex)]) {
        SceneFrame frame;
        frame.time = static_cast<float>(clock);
        frame.setAudio(audio_, beat_);
        frame.materialBindings = sceneMaterialBindings_;
        frame.cameraMoves = sceneCameraMoves_;
        frame.cameraOrbit = layer.cameraOrbit;
        frame.cameraTilt = layer.cameraTilt;
        frame.cameraFov = layer.cameraFov;
        frame.scale = scale;
        frame.colorA = layer.colorA;
        frame.colorB = layer.colorB;
        frame.rainbow = layer.rainbow;
        frame.backdrop = sceneBackdrop_.texture;
        frame.backdropWidth = sceneBackdrop_.width;
        frame.backdropHeight = sceneBackdrop_.height;
        frame.backdropLinear = sceneBackdrop_.linear;
        frame.glassRefraction = layer.glassRefraction;
        frame.glassDispersion = layer.glassDispersion;
        frame.bpm = static_cast<float>(comp.bpm);
        if (inWorld) {
            frame.world = layer.world;
            frame.worldOwner = worldOwner;
            frame.placement = {layer.worldX, layer.worldY, layer.worldZ, layer.worldYaw, layer.worldScale};
        }
        sceneRenderer_.draw(*scenes_[static_cast<size_t>(clipIndex)], frame, target);
    } else if (media_[static_cast<size_t>(clipIndex)]) {
        const float rate = globalClipRate(comp);
        const std::ptrdiff_t layerIndex = &source - comp.layers.data();
        const float stretch = layerIndex >= 0 && layerIndex < kLayerCount ? mediaStretch_[static_cast<size_t>(layerIndex)] : 1.0f;
        if (rate < 0.0f || rate == 0.0f || stretch != 1.0f) {
            ClipPlayback adjusted = playback;
            adjusted.speed = rate == 0.0f ? 0.0f : (rate < 0.0f ? -adjusted.speed : adjusted.speed) * stretch;
            drawMedia(*media_[static_cast<size_t>(clipIndex)], scale, false, clock, &adjusted, fit);
            if (loopFadeApplies(adjusted)) {
                drawLoopFade(clipIndex, clipDef, adjusted, scale, clock, fit);
            }
        } else {
            drawMedia(*media_[static_cast<size_t>(clipIndex)], scale, false, clock, &playback, fit);
            if (loopFadeApplies(playback)) {
                drawLoopFade(clipIndex, clipDef, playback, scale, clock, fit);
            }
        }
    } else if (static_cast<size_t>(clipIndex) < generators_.size() && generators_[static_cast<size_t>(clipIndex)]) {
        drawGenerator(static_cast<size_t>(clipIndex), instance, layer, scale, clock, target);
    } else if (liveClip && drawLive(clipDef, scale, fit)) {
    } else if (clipDef.isAdvancedShader()) {
        drawShaderInstance(static_cast<size_t>(clipIndex), instance, layer.colorA, layer.colorB, layer.rainbow, scale, clock, target, playback.values);
    } else if (liveClip || !spoutClip || !drawSpout(clipDef.sceneIndex, scale, fit)) {
        drawClip(clips_[static_cast<size_t>(clipIndex)], static_cast<float>(clock), static_cast<float>(beat_), comp.bpm, static_cast<float>(target.width), static_cast<float>(target.height), layer.colorA, layer.colorB, layer.rainbow, scale);
    }
}

bool Engine::layerSourceHasAlpha(int clipIndex) const {
    if (clipIndex < 0 || static_cast<size_t>(clipIndex) >= scenes_.size()) {
        return false;
    }
    if (scenes_[static_cast<size_t>(clipIndex)]) {
        return sceneRenderer_.lastDrawAlpha();
    }
    if (static_cast<size_t>(clipIndex) < media_.size() && media_[static_cast<size_t>(clipIndex)]) {
        return media_[static_cast<size_t>(clipIndex)]->videoInfo().hasAlpha;
    }
    return false;
}

void Engine::requestPreview(int layer, int column) {
    previewLayer_ = std::clamp(layer, 0, kLayerCount - 1);
    previewColumn_ = std::clamp(column, 0, kColumnCount - 1);
    previewRequested_ = true;
}

void Engine::drawOverlay() {
    if (!out_.fbo) {
        return;
    }
    if (drawingProgram_ == 0) {
        static const char* kOverlayFragment = R"glsl(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uOverlay;
void main() {
    fragColor = texture(uOverlay, vec2(vUv.x, 1.0 - vUv.y));
}
)glsl";
        drawingProgram_ = buildProgram(clipVertexSource(), kOverlayFragment);
        if (drawingProgram_ == 0) {
            drawingOverlay_ = 0;
            return;
        }
        glUseProgram(drawingProgram_);
        glUniform1i(glGetUniformLocation(drawingProgram_, "uOverlay"), 0);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, out_.fbo);
    glViewport(0, 0, out_.width, out_.height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(drawingProgram_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, drawingOverlay_);
    triangle_.draw();
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Engine::requestClipPreview(int clip) {
    previewLibraryClip_ = clip;
    previewRequested_ = true;
}

void Engine::renderPreview() {
    previewResult_ = nullptr;
    if (previewEffect_ >= 0 && previewEffect_ < static_cast<int>(effectLibrary().size()) && out_.fbo) {
        previewRequested_ = false;
        if (!previewA_.fbo && !(previewA_.create(kPreviewBusWidth, kPreviewBusHeight) && previewB_.create(kPreviewBusWidth, kPreviewBusHeight))) {
            previewA_.destroy();
            previewB_.destroy();
            return;
        }
        if (previewEffectSlots_[0].effect != previewEffect_) {
            previewEffectSlots_ = {};
            setEffect(previewEffectSlots_[0], previewEffect_);
        }
        blit(out_, previewA_);
        previewFeedbackUsed_.fill(false);
        previewResult_ = runChain(previewEffectSlots_, previewFeedback_.data(), previewFeedbackUsed_.data(), &previewA_, &previewB_, 0, -1);
        for (size_t k = 0; k < previewFeedback_.size(); ++k) {
            if (previewFeedback_[k].fbo && !previewFeedbackUsed_[k]) {
                releaseFeedback(previewFeedback_[k]);
            }
        }
        return;
    }
    if (!previewRequested_) {
        if (previewA_.fbo) {
            previewA_.destroy();
            previewB_.destroy();
            for (RenderTarget& target : previewFeedback_) {
                target.destroy();
            }
            previewClip_ = -1;
        }
        return;
    }
    previewRequested_ = false;
    if (previewLibraryClip_ >= 0) {
        const int clipIndex = previewLibraryClip_;
        previewLibraryClip_ = -1;
        if (clipIndex >= static_cast<int>(clips_.size()) || !ensureClip(static_cast<size_t>(clipIndex))) {
            return;
        }
        if (!previewA_.fbo && !(previewA_.create(kPreviewBusWidth, kPreviewBusHeight) && previewB_.create(kPreviewBusWidth, kPreviewBusHeight))) {
            previewA_.destroy();
            previewB_.destroy();
            return;
        }
        if (clipIndex != previewClip_) {
            previewClip_ = clipIndex;
            previewClock_ = 0.0;
            previewLastTime_ = time_;
        }
        previewClock_ += std::clamp(time_ - previewLastTime_, 0.0, 0.25);
        previewLastTime_ = time_;
        static const Layer plain;
        drawLayerSource(clipIndex, kLayerCount * 2, plain, plain.playback[0], 1.0f, previewClock_, previewA_, false, false, plain.clipTransform[0].fit);
        previewResult_ = &previewA_;
        return;
    }
    const size_t layerIndex = static_cast<size_t>(previewLayer_);
    const Layer& layer = comp.layers[layerIndex];
    if (layer.activeColumn == previewColumn_ && live_[layerIndex]) {
        return;
    }
    const int clipIndex = layer.cells[static_cast<size_t>(previewColumn_)];
    if (clipIndex < 0 || clipIndex >= static_cast<int>(clips_.size()) || !ensureClip(static_cast<size_t>(clipIndex))) {
        return;
    }
    if (!previewA_.fbo && !(previewA_.create(kPreviewBusWidth, kPreviewBusHeight) && previewB_.create(kPreviewBusWidth, kPreviewBusHeight))) {
        previewA_.destroy();
        previewB_.destroy();
        return;
    }
    if (clipIndex != previewClip_) {
        previewClip_ = clipIndex;
        previewClock_ = 0.0;
        previewLastTime_ = time_;
    }
    const double delta = std::clamp(time_ - previewLastTime_, 0.0, 0.25);
    previewLastTime_ = time_;
    previewClock_ += delta * static_cast<double>(effective_[layerIndex].speed);

    previewFeedbackUsed_.fill(false);
    if (profiler_.enabled()) {
        profiler_.mark(PassKind::Preview, 0, -1, 0, clipLibrary()[static_cast<size_t>(clipIndex)].name);
    }
    const size_t previewCell = static_cast<size_t>(previewColumn_);
    drawLayerSource(clipIndex, kLayerCount * 2, layer, layer.playback[previewCell], effective_[layerIndex].scale, previewClock_, previewA_, false, false, layer.clipTransform[previewCell].fit);
    RenderTarget* previewIn = &previewA_;
    RenderTarget* previewOut = &previewB_;
    applyTransform(layer.clipTransform[previewCell], previewIn, previewOut);
    chainAlphaAware_ = layerSourceHasAlpha(clipIndex);
    previewClipFeedbackUsed_.fill(false);
    if (!layer.clipFx[previewCell].empty()) {
        RenderTarget* clipped = runChain(layer.clipFx[previewCell], previewClipFeedback_.data(), previewClipFeedbackUsed_.data(), previewIn, previewOut, 0, -1);
        if (clipped == previewOut) {
            std::swap(previewIn, previewOut);
        }
    }
    for (size_t k = 0; k < previewClipFeedback_.size(); ++k) {
        if (previewClipFeedback_[k].fbo && !previewClipFeedbackUsed_[k]) {
            releaseFeedback(previewClipFeedback_[k]);
        }
    }
    applyTransform(layer.transform, previewIn, previewOut);
    previewResult_ = runChain(layer.fx, previewFeedback_.data(), previewFeedbackUsed_.data(), previewIn, previewOut, 0, -1);
    chainAlphaAware_ = false;
    for (size_t k = 0; k < previewFeedback_.size(); ++k) {
        if (previewFeedback_[k].fbo && !previewFeedbackUsed_[k]) {
            releaseFeedback(previewFeedback_[k]);
        }
    }
}

RenderTarget* Engine::runChain(const EffectChain& slots, FeedbackTarget* feedback, bool* feedbackUsed, RenderTarget* source, RenderTarget* scratch, int deck, int owner) {
    RenderTarget* in = source;
    RenderTarget* out = scratch;
    const float width = static_cast<float>(source->width);
    const float height = static_cast<float>(source->height);

    const int slotLimit = static_cast<int>(std::min(slots.size(), static_cast<size_t>(kMaxEffectSlots)));
    int rackStop = -1;
    float rackOpacity = 1.0f;
    int rackBlend = BlendNormal;
    RenderTarget* rackInput = nullptr;
    const auto finishRack = [&]() {
        if (rackInput == nullptr) {
            rackStop = -1;
            return;
        }
        out->bind();
        glDisable(GL_BLEND);
        glUseProgram(rack_.id);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, in->texture);
        glUniform1i(rack_.tex, 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, rackInput->texture);
        glUniform1i(rack_.back, 1);
        glUniform1f(rack_.opacity, rackOpacity);
        glUniform1i(rack_.mode, std::clamp(rackBlend, 0, BlendModeCount - 1));
        glUniform1f(glGetUniformLocation(rack_.id, "uTopAlpha"), 0.0f);
        triangle_.draw();
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
        std::swap(in, out);
        rackInput = nullptr;
        rackStop = -1;
        --rackDepth_;
    };
    for (int s = 0; s < slotLimit; ++s) {
        if (rackStop >= 0 && s >= rackStop) {
            finishRack();
        }
        {
            const EffectSlot& head = slots[static_cast<size_t>(s)];
            if (head.rackSize > 0 && rackStop < 0) {
                const int stop = std::min(s + static_cast<int>(head.rackSize), slotLimit);
                if (head.rackBypass || head.rackOpacity <= 0.002f) {
                    s = stop - 1;
                    continue;
                }
                if (rack_.id && (head.rackOpacity < 0.998f || head.rackBlend != BlendNormal)) {
                    RenderTarget& saved = rackTargets_[{rackDepth_, in->bytesPerPixel > 4 ? -in->width : in->width}];
                    if (saved.fbo && (saved.width != in->width || saved.height != in->height)) {
                        saved.destroy();
                    }
                    if (!saved.fbo) {
                        if (in->bytesPerPixel > 4) {
                            saved.createFloat(in->width, in->height);
                        } else {
                            saved.create(in->width, in->height);
                        }
                    }
                    noteSpareUse(saved);
                    if (saved.fbo) {
                        blit(*in, saved);
                        rackInput = &saved;
                        rackOpacity = head.rackOpacity;
                        rackBlend = head.rackBlend;
                        ++rackDepth_;
                    }
                }
                rackStop = stop;
            }
        }
        const EffectSlot& slot = slots[static_cast<size_t>(s)];
        if (!slot.enabled || slot.effect < 0 || slot.effect >= static_cast<int>(effects_.size())) {
            continue;
        }
        const int transformKind = effectLibrary()[static_cast<size_t>(slot.effect)].transformKind;
        if (transformKind != 0) {
            if (profiler_.enabled()) {
                profiler_.mark(PassKind::Effect, deck, owner, s + 1, effectLibrary()[static_cast<size_t>(slot.effect)].name);
            }
            if (transformKind == kSliceTransformEffect) {
                applySliceTransform(slot, in, out);
            } else if (transformKind == kSmoothTransformEffect) {
                applyTransform(smoothedTransform(feedback, s, slot), in, out);
            } else {
                applyTransform(slot.transform, in, out);
            }
            continue;
        }
        if (effectLibrary()[static_cast<size_t>(slot.effect)].isPlugin && !effectLibrary()[static_cast<size_t>(slot.effect)].error.empty()) {
            continue;
        }
        if (!ensureEffect(static_cast<size_t>(slot.effect))) {
            continue;
        }
        const EffectProgram& effect = effects_[static_cast<size_t>(slot.effect)];
        if (profiler_.enabled()) {
            profiler_.mark(PassKind::Effect, deck, owner, s + 1, effectLibrary()[static_cast<size_t>(slot.effect)].name);
        }
        if (effect.usesPrevious && feedback[s].fbo && (feedback[s].sourceWidth != source->width || feedback[s].sourceHeight != source->height || feedback[s].effect != slot.effect)) {
            releaseFeedback(feedback[s]);
        }

        std::array<float, kParamCount> params = slot.params;
        float mixAmount = 1.0f;
        if (slot.reactBand != BandOff) {
            const float level = sourceValue(slot.reactBand);
            if (slot.reactMode == ReactGate) {
                mixAmount = std::clamp(std::pow(std::max(level, 0.0f), 0.8f) * (0.4f + slot.reactAmount * 2.6f), 0.0f, 1.0f);
            } else {
                const size_t target = static_cast<size_t>(std::clamp(slot.reactParam, 0, kParamCount - 1));
                params[target] = std::clamp(params[target] + level * slot.reactAmount, 0.0f, 1.0f);
            }
        }
        for (size_t p = 0; p < params.size(); ++p) {
            const ParamAnimation& anim = slot.animations[p];
            if (!anim.active()) {
                continue;
            }
            AnimInput input;
            input.seconds = chainSeconds_ >= 0.0 ? chainSeconds_ : time_;
            input.beats = beat_;
            input.clipPosition = chainClipPosition_;
            input.crossfader = comp.crossfader.position;
            input.transition = transitionProgress();
            input.clipSeconds = chainSeconds_;
            input.clipBeats = chainStartBeat_ >= 0.0 ? std::max(beat_ - chainStartBeat_, 0.0) : -1.0;
            input.loadSeconds = std::max(time_ - loadTime_, 0.0);
            input.loadBeats = std::max(beat_ - loadBeat_, 0.0);
            input.columnSeconds = columnTime_ >= 0.0 ? std::max(time_ - columnTime_, 0.0) : -1.0;
            input.columnBeats = columnTime_ >= 0.0 ? std::max(beat_ - columnBeat_, 0.0) : -1.0;
            input.beatPhase = beat_;
            if (anim.source == AnimMusic) {
                const float raw = anim.useRange ? spectrumRangeLevel(audio_.spectrum.data(), kSpectrumBins, anim.rangeLow, anim.rangeHigh) : sourceValue(anim.band);
                if (anim.fall > 0.0f) {
                    if (musicFall_.size() > 4096) {
                        musicFall_.clear();
                    }
                    float& held = musicFall_[&anim];
                    held = fallOff(held, raw, anim.fall, frameDelta_);
                    input.music = held;
                } else {
                    input.music = raw;
                }
            }
            addAnimExtras(anim, input);
            params[p] = evaluateAnimation(anim, input);
        }
        mixAmount *= std::clamp(slot.opacity, 0.0f, 1.0f);
        if (mixAmount <= 0.002f) {
            if (effect.usesPrevious && feedback[s].fbo) {
                if (!feedbackFrozen_) {
                    blit(*in, feedback[s]);
                }
                feedbackUsed[s] = true;
            }
            continue;
        }

        if (!effect.passes.empty()) {
            const FeedbackTarget* slotAddress = &feedback[s];
            const FeedbackTarget* base = feedback_.data();
            const bool inMain = !std::less<const FeedbackTarget*>{}(slotAddress, base) && std::less<const FeedbackTarget*>{}(slotAddress, base + feedback_.size());
            const int key = kEffectKeyBase + (inMain ? static_cast<int>(slotAddress - base) : static_cast<int>(feedback_.size()) + s);
            fxBlend_ = std::clamp(slot.blend, 0, BlendModeCount - 1);
            RenderTarget* planned = runPlanEffect(static_cast<size_t>(slot.effect), key, slot, params, mixAmount, in, out);
            fxBlend_ = 0;
            if (planned == out) {
                std::swap(in, out);
            }
            continue;
        }

        if (effect.usesPrevious && !feedback[s].fbo && acquireFeedback(feedback[s], source->width, source->height)) {
            feedback[s].effect = slot.effect;
            if (chainAlphaAware_ && effectLibrary()[static_cast<size_t>(slot.effect)].alphaKind != kEffectAlphaLegacy) {
                feedback[s].bind();
                glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
                glClear(GL_COLOR_BUFFER_BIT);
            }
        }

        if (isDepthEffect(effectLibrary()[static_cast<size_t>(slot.effect)].name) || effectLibrary()[static_cast<size_t>(slot.effect)].nodeDepth) {
            captureDepthInput(*in, frameId_);
        }
        if (effectLibrary()[static_cast<size_t>(slot.effect)].nodeLive >= 0) {
            nodeLiveText_ = effectLibrary()[static_cast<size_t>(slot.effect)].nodeText;
            prepareNodeLive(effectLibrary()[static_cast<size_t>(slot.effect)].nodeLive);
        }
        GLuint pluginTexture = 0;
        bool pluginReady = false;
        if (effect.pluginTex >= 0) {
            const EffectDef& pluginDef = effectLibrary()[static_cast<size_t>(slot.effect)];
            if (pluginDef.isFfgl) {
                const double bpm = beatClock_.bpm();
                const float barPhase = static_cast<float>(std::fmod(std::max(beat_, 0.0), 4.0) / 4.0);
                pluginReady = ffgl::Host::instance().process(pluginDef.ffglKey, &feedback[s], in->texture, in->width, in->height, params, chainSeconds_ >= 0.0 ? chainSeconds_ : time_, static_cast<float>(bpm), barPhase, pluginTexture);
            } else {
                pluginReady = stepPluginEffect(static_cast<size_t>(slot.effect), &feedback[s], *in, params, pluginTexture);
            }
        }

        int alphaMode = 0;
        if (chainAlphaAware_ && effect.alphaMode >= 0) {
            alphaMode = effectLibrary()[static_cast<size_t>(slot.effect)].alphaKind;
            if (alphaMode == kEffectAlphaColor && !unpremultiplyInto(*in)) {
                alphaMode = kEffectAlphaBody;
            }
        }

        out->bind();
        glDisable(GL_BLEND);
        glUseProgram(effect.id);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, alphaMode == kEffectAlphaColor ? alphaScratch_.texture : in->texture);
        glUniform1i(effect.tex, 0);
        if (effect.alphaMode >= 0) {
            glUniform1i(effect.alphaMode, alphaMode);
        }
        if (alphaMode == kEffectAlphaColor && effect.alphaSource >= 0) {
            glActiveTexture(GL_TEXTURE6);
            glBindTexture(GL_TEXTURE_2D, in->texture);
            glUniform1i(effect.alphaSource, 6);
            glActiveTexture(GL_TEXTURE0);
        }
        if (effect.usesPrevious) {
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, feedback[s].texture ? feedback[s].texture : blackTexture_);
            glUniform1i(effect.prev, 1);
            glActiveTexture(GL_TEXTURE0);
        }
        glUniform1f(effect.mix, mixAmount);
        if (effectLibrary()[static_cast<size_t>(slot.effect)].name == "LUT") {
            bindEffectLut(effect.id, slot.resource, offline_ || !asyncPrograms_);
        } else if (effectLibrary()[static_cast<size_t>(slot.effect)].name == "Text") {
            bindEffectText(effect.id, slot.resource);
        } else if (usesEffectImage(effectLibrary()[static_cast<size_t>(slot.effect)].name)) {
            bindEffectMaskImage(effect.id, slot.resource);
        } else if (isDepthEffect(effectLibrary()[static_cast<size_t>(slot.effect)].name)) {
            bindEffectDepth(effect.id);
        } else if (effectLibrary()[static_cast<size_t>(slot.effect)].isGraph) {
            bindNodeResources(effect.id, effectLibrary()[static_cast<size_t>(slot.effect)]);
        }
        if (effect.fxBlend >= 0) {
            glUniform1i(effect.fxBlend, std::clamp(slot.blend, 0, BlendModeCount - 1));
        }
        const bool exactFade = effect.fadeExact >= 0 && feedbackExactFade_;
        if (effect.delta >= 0) {
            glUniform1f(effect.delta, exactFade ? fadeDelta_ : frameDelta_);
        }
        if (effect.fadeExact >= 0) {
            glUniform1f(effect.fadeExact, exactFade ? 1.0f : 0.0f);
        }
        if (effect.clock >= 0) {
            constexpr double kEffectClockPeriod = 1024.0;
            glUniform1f(effect.clock, static_cast<float>(std::fmod(time_, kEffectClockPeriod)));
        }
        glUniform4f(effect.params, params[0], params[1], params[2], params[3]);
        if (effect.paramsX >= 0) {
            glUniform4fv(effect.paramsX, 3, params.data() + kBaseParamCount);
        }
        if (effect.macros >= 0) {
            std::copy(comp.modulators.macros.begin(), comp.modulators.macros.end(), nodeInputs_.begin());
            glUniform1fv(effect.macros, kNodeInputCount, nodeInputs_.data());
        }
        setAudioUniforms(effect.audio, effect.kick, effect.audioTex);
        glUniform1f(effect.time, static_cast<float>(time_));
        glUniform1f(effect.beat, static_cast<float>(beat_));
        glUniform1f(effect.aspect, width / height);
        glUniform2f(effect.res, width, height);
        if (effect.pluginTex >= 0) {
            glActiveTexture(GL_TEXTURE4);
            glBindTexture(GL_TEXTURE_2D, pluginReady ? pluginTexture : blackTexture_);
            glUniform1i(effect.pluginTex, 4);
            glUniform1f(effect.pluginReady, pluginReady ? 1.0f : 0.0f);
            glActiveTexture(GL_TEXTURE0);
        }
        const bool personBound = effect.personOn >= 0 && person_ && person_->maskReady();
        if (effect.personOn >= 0) {
            glUniform1f(effect.personOn, personBound ? 1.0f : 0.0f);
        }
        if (personBound) {
            const float shown = std::max(person_->sourceAspect(), 0.01f);
            const float target = width / height;
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, person_->texture());
            glUniform1i(effect.person, 3);
            glUniform2f(effect.personFit, std::max(target / shown, 1.0f), std::max(shown / target, 1.0f));
            glActiveTexture(GL_TEXTURE0);
        }
        triangle_.draw();
        if (alphaMode == kEffectAlphaColor) {
            glActiveTexture(GL_TEXTURE6);
            glBindTexture(GL_TEXTURE_2D, 0);
            glActiveTexture(GL_TEXTURE0);
        }
        if (personBound) {
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, 0);
            glActiveTexture(GL_TEXTURE0);
        }
        if (effect.pluginTex >= 0) {
            glActiveTexture(GL_TEXTURE4);
            glBindTexture(GL_TEXTURE_2D, 0);
            glActiveTexture(GL_TEXTURE0);
        }

        if (effect.usesPrevious) {
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, 0);
            glActiveTexture(GL_TEXTURE0);
            if (feedback[s].fbo) {
                if (!feedbackFrozen_) {
                    blit(*out, feedback[s]);
                }
                feedbackUsed[s] = true;
            }
        }

        std::swap(in, out);
    }
    if (rackStop >= 0) {
        finishRack();
    }
    return in;
}

bool Engine::unpremultiplyInto(const RenderTarget& source) {
    if (!unpremultiplyProgram_) {
        static const char* kUnpremultiplyBody = R"glsl(
uniform sampler2D uTex;
void main() {
    vec4 c = texture(uTex, vUv);
    fragColor = c.a > 0.0 ? vec4(clamp(c.rgb / c.a, 0.0, 1.0), c.a) : vec4(0.0);
}
)glsl";
        std::string error;
        unpremultiplyProgram_ = buildProgram(clipVertexSource(), std::string(kPassHeader) + kUnpremultiplyBody, &error);
        if (!unpremultiplyProgram_) {
            logLine("Unpremultiply shader failed: " + error);
            return false;
        }
        unpremultiplyTex_ = glGetUniformLocation(unpremultiplyProgram_, "uTex");
    }
    if (alphaScratch_.width != source.width || alphaScratch_.height != source.height || !alphaScratch_.fbo) {
        alphaScratch_.destroy();
        if (!alphaScratch_.create(source.width, source.height)) {
            return false;
        }
    }
    alphaScratch_.bind();
    glDisable(GL_BLEND);
    glUseProgram(unpremultiplyProgram_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source.texture);
    glUniform1i(unpremultiplyTex_, 0);
    triangle_.draw();
    return true;
}

RenderTarget* Engine::runPlanEffect(size_t effectIndex, int stateKey, const EffectSlot& slot, const std::array<float, kParamCount>& params, float mixAmount, RenderTarget* in, RenderTarget* out) {
    (void)slot;
    EffectProgram& effect = effects_[effectIndex];
    if (!effect.plan) {
        return in;
    }
    const ShaderPlan& plan = *effect.plan;
    const size_t owner = static_cast<size_t>(kEffectStateBase) + effectIndex;
    ShaderPassState& state = shaderStates_[stateKey];
    if (!state.matches(owner, in->width, in->height)) {
        std::string error;
        std::string note;
        if (!allocateShaderState(state, owner, plan, in->width, in->height, error, note)) {
            if (effect.runtimeError != error) {
                logLine("Effect '" + effectLibrary()[effectIndex].name + "': " + error);
            }
            effect.runtimeError = error;
            state.destroy();
            return in;
        }
        state.lastDrawn = frameId_;
        state.lastClock = time_;
    } else if (state.restart || frameId_ - state.lastDrawn > kShaderRestartGapFrames) {
        state.clear();
    }
    effect.runtimeError.clear();
    ShaderValues values = resolveShaderValues(plan, unsetShaderValues());
    const std::vector<int> controls = shaderFilterParams(plan);
    for (size_t k = 0; k < controls.size() && k < params.size(); ++k) {
        const ShaderParam& param = plan.params[static_cast<size_t>(controls[k])];
        values[static_cast<size_t>(param.slot)] = shaderParamFromControl(param, params[k]);
    }
    const std::array<float, 3> white{1.0f, 1.0f, 1.0f};
    runShaderPasses(plan, effect.passes, state, white, white, false, 1.0f, time_, static_cast<float>(beat_), comp.bpm, *out, false, values, in, mixAmount);
    state.lastDrawn = frameId_;
    state.lastClock = time_;
    return out;
}

RenderTarget* Engine::renderDeck(const std::array<Layer, kLayerCount>& layers, const std::array<LayerGroup, kGroupCount>& groups, const Master& master, const std::array<Effective, kLayerCount>& effective, const std::array<double, kLayerCount>& clocks, int feedbackSet, bool updatePreviews, RenderTarget* landing) {
    const int chainBase = feedbackSet * kChainsPerSet;
    const int deck = updatePreviews ? 0 : 1;

    RenderTarget* accum = &compA_;
    RenderTarget* spare = &compB_;
    const bool scaledChains = layerScale_ < 0.999f && layerLoA_.fbo && layerLoB_.fbo;
    RenderTarget* chainSource = scaledChains ? &layerLoA_ : &layerA_;
    RenderTarget* chainScratch = scaledChains ? &layerLoB_ : &layerB_;

    bool anySolo = false;
    for (const Layer& layer : layers) {
        anySolo = anySolo || layer.solo;
    }
    bool anyGroupSolo = false;
    for (const LayerGroup& group : groups) {
        anyGroupSolo = anyGroupSolo || group.solo;
    }
    const auto groupHidden = [&](const Layer& layer) {
        return anyGroupSolo && !(layer.group >= 1 && layer.group <= kGroupCount && groups[static_cast<size_t>(layer.group - 1)].solo);
    };

    std::array<int, kLayerCount> clipOf{};
    for (int l = 0; l < kLayerCount; ++l) {
        const Layer& layer = layers[static_cast<size_t>(l)];
        int clipIndex = -1;
        if (!layer.bypass && !(anySolo && !layer.solo) && !groupHidden(layer) && layer.activeColumn >= 0) {
            clipIndex = layer.cells[static_cast<size_t>(layer.activeColumn)];
        }
        if (clipIndex < 0 || clipIndex >= static_cast<int>(clips_.size()) || !ensureClip(static_cast<size_t>(clipIndex))) {
            clipIndex = -1;
        }
        clipOf[static_cast<size_t>(l)] = clipIndex;
    }
    const routing::Plan plan = planRouting(clipOf, deck);
    sceneRenderer_.resetWorlds();
    std::array<bool, kWorldCount> worldOpen{};

    auto renderLayer = [&](int l) -> RenderTarget* {
        const Layer& layer = layers[static_cast<size_t>(l)];
        const size_t li = static_cast<size_t>(l);
        const int clipIndex = clipOf[li];
        if (clipIndex < 0) {
            if (updatePreviews) {
                if (live_[li]) {
                    clearTarget(previews_[li]);
                }
                live_[li] = false;
            }
            return nullptr;
        }
        if (updatePreviews) {
            live_[li] = true;
        }
        const std::pair<RenderTarget*, RenderTarget*> ownTargets = layerTargetsFor(layer, chainSource, chainScratch);
        RenderTarget* const layerSource = ownTargets.first;
        RenderTarget* const layerScratch = ownTargets.second;

        const bool hidden = !layerVisible(effective[li].opacity) && !chainHasFeedback(layer.fx);
        if (hidden && !plan.forceRender[li] && (!updatePreviews || frameId_ - hiddenPreviewFrame_[li] < kHiddenPreviewInterval)) {
            return nullptr;
        }

        if (profiler_.enabled()) {
            profiler_.mark(PassKind::Source, deck, l + 1, 0, clipLibrary()[static_cast<size_t>(clipIndex)].name);
        }
        bool inWorld = false;
        bool worldOwner = false;
        if (sceneWorlds_ && !hidden && layer.world >= 1 && layer.world <= kWorldCount) {
            const std::unique_ptr<ScenePlayer>& scenePlayer = scenes_[static_cast<size_t>(clipIndex)];
            if (scenePlayer && scenePlayer->state() == SceneState::Ready) {
                inWorld = true;
                const size_t slotIndex = static_cast<size_t>(layer.world - 1);
                worldOwner = !worldOpen[slotIndex];
                worldOpen[slotIndex] = true;
                ++worldLayers_;
            }
        }
        const size_t activeColumn = static_cast<size_t>(layer.activeColumn);
        drawLayerSource(clipIndex, deck * kLayerCount + l, layer, layer.playback[activeColumn], effective[li].scale, clocks[li], *layerSource, worldOwner, inWorld, layer.clipTransform[activeColumn].fit);
        RenderTarget* scopeIn = layerSource;
        RenderTarget* scopeOut = layerScratch;
        applyTransform(layer.clipTransform[activeColumn], scopeIn, scopeOut);

        chainAlphaAware_ = layerSourceHasAlpha(clipIndex);
        chainSeconds_ = clocks[li];
        chainStartBeat_ = layerStartBeat_[li];
        chainClipPosition_ = -1.0f;
        if (const MediaPlayer* player = mediaPlayer(clipIndex)) {
            if (player->controllable()) {
                const Playhead& head = player->playhead();
                const double span = head.out() - head.in();
                if (span > 1e-6) {
                    chainClipPosition_ = static_cast<float>(std::clamp((head.position() - head.in()) / span, 0.0, 1.0));
                }
            }
        }
        const ClipChain& clipChain = layer.clipFx[activeColumn];
        if (!clipChain.empty()) {
            const int chainClip = static_cast<int>(activeColumn) * 100000 + clipIndex;
            if (clipChainClip_[li] != chainClip) {
                clipChainClip_[li] = chainClip;
                FeedbackTarget* stale = chainFeedback(chainBase + kClipChainBase + l);
                for (int k = 0; k < kMaxEffectSlots; ++k) {
                    if (stale[k].fbo) {
                        releaseFeedback(stale[k]);
                    }
                }
            }
            RenderTarget* clipped = runChain(clipChain, chainFeedback(chainBase + kClipChainBase + l), chainUsed(chainBase + kClipChainBase + l), scopeIn, scopeOut, deck, l + 1);
            if (clipped == scopeOut) {
                std::swap(scopeIn, scopeOut);
            }
        }
        applyTransform(layer.transform, scopeIn, scopeOut);
        const bool skipLayerFx = layer.activeColumn >= 0 && layer.activeColumn < kColumnCount && layer.transport[static_cast<size_t>(layer.activeColumn)].skipLayerFx;
        RenderTarget* result = skipLayerFx ? scopeIn : runChain(layer.fx, chainFeedback(chainBase + l), chainUsed(chainBase + l), scopeIn, scopeOut, deck, l + 1);
        chainAlphaAware_ = false;
        chainSeconds_ = -1.0;
        chainStartBeat_ = -1.0;
        chainClipPosition_ = -1.0f;
        if (updatePreviews && !hidden) {
            result = applyLayerFade(l, clipIndex, layer, result, result == layerSource ? layerScratch : layerSource);
        }
        routeCapture(deck, l, *result, plan);
        if (updatePreviews) {
            profiler_.mark(PassKind::Preview, deck, l + 1, 0, "");
            downsample(*result, previews_[li]);
            hiddenPreviewFrame_[li] = frameId_;
        }
        if (hidden) {
            return nullptr;
        }
        return result;
    };

    std::array<bool, kLayerCount> maskBelowDone{};
    auto renderLayerMasked = [&](int l) -> RenderTarget* {
        const Layer& layer = layers[static_cast<size_t>(l)];
        if (layer.maskMode == MaskOneBelow) {
            if (!maskBelowDone[static_cast<size_t>(l)]) {
                maskBelowDone[static_cast<size_t>(l)] = true;
                renderLayer(l);
            }
            return nullptr;
        }
        RenderTarget* result = renderLayer(l);
        const int above = l + 1;
        if (above >= kLayerCount || layers[static_cast<size_t>(above)].maskMode != MaskOneBelow) {
            return result;
        }
        if (!result) {
            return nullptr;
        }
        MaskBelowPass& pass = maskBelowPass();
        pass.usedFrame = frameId_;
        if (!ensureMaskBelowTargets(pass, result->width, result->height)) {
            return result;
        }
        blit(*result, pass.heldTarget);
        maskBelowDone[static_cast<size_t>(above)] = true;
        RenderTarget* mask = renderLayer(above);
        if (!mask) {
            return &pass.heldTarget;
        }
        pass.outTarget.bind();
        glDisable(GL_BLEND);
        glUseProgram(pass.program);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, mask->texture);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, pass.heldTarget.texture);
        glUniform1i(pass.held, 0);
        glUniform1i(pass.mask, 1);
        glUniform1f(pass.opacity, effective[static_cast<size_t>(above)].opacity);
        triangle_.draw();
        return &pass.outTarget;
    };
    auto renderLayerOver = [&](int l, const RenderTarget* below, bool linear) -> RenderTarget* {
        sceneBackdrop_ = SceneBackdrop{};
        if (below != nullptr && below->texture) {
            sceneBackdrop_ = SceneBackdrop{below->texture, below->width, below->height, linear};
        }
        RenderTarget* result = renderLayerMasked(l);
        sceneBackdrop_ = SceneBackdrop{};
        return result;
    };
    int sourceFit = 0;
    const auto setSourceFit = [&](GLuint program, const RenderTarget& source, const RenderTarget& target) {
        float sx = 0.0f;
        float sy = 0.0f;
        if (sourceFit > 0 && source.width > 0 && source.height > 0 && target.width > 0 && target.height > 0) {
            const float la = static_cast<float>(source.width) / static_cast<float>(source.height);
            const float ta = static_cast<float>(target.width) / static_cast<float>(target.height);
            if (std::fabs(la - ta) > 0.001f) {
                const bool wider = la > ta;
                if (sourceFit == 1) {
                    sx = wider ? 1.0f : ta / la;
                    sy = wider ? la / ta : 1.0f;
                } else {
                    sx = wider ? ta / la : 1.0f;
                    sy = wider ? 1.0f : la / ta;
                }
            }
        }
        glUniform4f(glGetUniformLocation(program, "uSrcFit"), sx, sy, 0.0f, 0.0f);
    };
    const std::string* mixerName = nullptr;
    auto compositeLayer = [&](RenderTarget*& into, RenderTarget*& other, const RenderTarget& result, float opacity, int blendMode, const ColorGrade& layerGrade, const std::array<float, 4>& off = {0.0f, 0.0f, 0.0f, 0.0f}) {
        const MixerProgram* mixer = mixerName != nullptr && !mixerName->empty() ? readyMixer(*mixerName) : nullptr;
        mixerName = nullptr;
        if (mixer != nullptr) {
            other->bind();
            glDisable(GL_BLEND);
            glUseProgram(mixer->id);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, result.texture);
            glUniform1i(glGetUniformLocation(mixer->id, "uTex"), 0);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, into->texture);
            glUniform1i(glGetUniformLocation(mixer->id, "uBack"), 1);
            glActiveTexture(GL_TEXTURE0);
            glUniform1f(glGetUniformLocation(mixer->id, "uOpacity"), opacity);
            glUniform4f(glGetUniformLocation(mixer->id, "uGrade"), layerGrade.hue, layerGrade.saturation, layerGrade.brightness, layerGrade.contrast);
            glUniform4f(glGetUniformLocation(mixer->id, "uParams"), mixer->controls[0], mixer->controls[1], mixer->controls[2], mixer->controls[3]);
            glUniform1f(glGetUniformLocation(mixer->id, "uTime"), static_cast<float>(time_));
            glUniform1f(glGetUniformLocation(mixer->id, "uBeat"), static_cast<float>(beat_));
            glUniform1f(glGetUniformLocation(mixer->id, "uAspect"), static_cast<float>(into->width) / static_cast<float>(std::max(into->height, 1)));
            glUniform2f(glGetUniformLocation(mixer->id, "uRes"), static_cast<float>(into->width), static_cast<float>(into->height));
            setAudioUniforms(glGetUniformLocation(mixer->id, "uAudio"), glGetUniformLocation(mixer->id, "uKick"), glGetUniformLocation(mixer->id, "uAudioTex"));
            triangle_.draw();
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, 0);
            glActiveTexture(GL_TEXTURE0);
            std::swap(into, other);
            return;
        }
        if (blendMode >= BlendSubtract) {
            other->bind();
            glDisable(GL_BLEND);
            glUseProgram(blend_.id);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, result.texture);
            glUniform1i(blend_.tex, 0);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, into->texture);
            glUniform1i(blend_.back, 1);
            glUniform1f(blend_.opacity, opacity);
            glUniform1i(blend_.mode, blendMode);
            glUniform4f(blend_.grade, layerGrade.hue, layerGrade.saturation, layerGrade.brightness, layerGrade.contrast);
            glUniform4f(glGetUniformLocation(blend_.id, "uChannelsOff"), off[0], off[1], off[2], off[3]);
            setSourceFit(blend_.id, result, *into);
            triangle_.draw();
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, 0);
            glActiveTexture(GL_TEXTURE0);
            std::swap(into, other);
            return;
        }
        into->bind();
        glEnable(GL_BLEND);
        applyBlend(blendMode);
        glUseProgram(composite_.id);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, result.texture);
        glUniform1i(composite_.tex, 0);
        glUniform1f(composite_.opacity, opacity);
        glUniform1i(composite_.mode, blendMode);
        glUniform4f(composite_.grade, layerGrade.hue, layerGrade.saturation, layerGrade.brightness, layerGrade.contrast);
            glUniform4f(glGetUniformLocation(composite_.id, "uChannelsOff"), off[0], off[1], off[2], off[3]);
            setSourceFit(composite_.id, result, *into);
        triangle_.draw();
    };

    auto compositeLayerLinear = [&](RenderTarget*& into, RenderTarget*& other, const RenderTarget& result, float opacity, int blendMode, const ColorGrade& layerGrade, const std::array<float, 4>& off = {0.0f, 0.0f, 0.0f, 0.0f}) {
        if (blendMode >= BlendSubtract) {
            other->bind();
            glDisable(GL_BLEND);
            glUseProgram(blendLin_.id);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, result.texture);
            glUniform1i(blendLin_.tex, 0);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, into->texture);
            glUniform1i(blendLin_.back, 1);
            glUniform1f(blendLin_.opacity, opacity);
            glUniform1i(blendLin_.mode, blendMode);
            glUniform4f(blendLin_.grade, layerGrade.hue, layerGrade.saturation, layerGrade.brightness, layerGrade.contrast);
            glUniform4f(glGetUniformLocation(blendLin_.id, "uChannelsOff"), off[0], off[1], off[2], off[3]);
            setSourceFit(blendLin_.id, result, *into);
            triangle_.draw();
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, 0);
            glActiveTexture(GL_TEXTURE0);
            std::swap(into, other);
            return;
        }
        into->bind();
        glEnable(GL_BLEND);
        applyBlend(blendMode);
        glUseProgram(compositeLin_.id);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, result.texture);
        glUniform1i(compositeLin_.tex, 0);
        glUniform1f(compositeLin_.opacity, opacity);
        glUniform1i(compositeLin_.mode, blendMode);
        glUniform4f(compositeLin_.grade, layerGrade.hue, layerGrade.saturation, layerGrade.brightness, layerGrade.contrast);
            glUniform4f(glGetUniformLocation(compositeLin_.id, "uChannelsOff"), off[0], off[1], off[2], off[3]);
            setSourceFit(compositeLin_.id, result, *into);
        triangle_.draw();
    };

    bool groupsUsed = false;
    for (const Layer& layer : layers) {
        groupsUsed = groupsUsed || layerInGroup(layer);
    }
    const bool mixed = mixIsActive(layers) && ensureMixTargets(groupsUsed);
    if (updatePreviews) {
        mixActive_ = mixed;
    }
    if (mixed) {
        if (linearSettings_.enabled) {
            ++linearStatus_.framesFallback;
        }
        mixIdle_.reset();
        mixActiveSeen_ = true;
        const Crossfader fader = clampedCrossfader(comp.crossfader);
        const float backgroundAlpha = offlineAlpha_ ? 0.0f : 1.0f;
        std::array<RenderTarget*, kMixBusCount> bus{&compA_, &mixA_, &mixB_};
        RenderTarget* scratch = &compB_;
        glDisable(GL_BLEND);
        for (RenderTarget* target : bus) {
            target->bind();
            glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        const CrossGains gains = crossfaderGains(fader.position, fader.curve);
        crossMode_ = fader.blend;
        crossPos_ = fader.position;
        auto currentMix = [&](const RenderTarget& destination) {
            mixPass(bus[0], bus[1], bus[2], gains, fader.neutralBelow, backgroundAlpha, destination);
        };
        auto wantsCapture = [&](int slot) {
            return slot >= 0 && slot < routing::kSlotCount && (plan.capture[static_cast<size_t>(slot)] || (deck == 0 && routePreviewsWanted_));
        };
        std::array<MixUnit, kLayerCount> units{};
        const int unitCount = mixUnits(layers, units);
        for (int u = 0; u < unitCount; ++u) {
            const MixUnit& unit = units[static_cast<size_t>(u)];
            const int first = unit.layers[0];
            if (first >= 2) {
                const int slot = routing::slotOf(routing::Source{routing::SourceKind::Group, first, false});
                if (wantsCapture(slot)) {
                    currentMix(*scratch);
                    routeCapture(deck, slot, *scratch, plan);
                }
            }
            if (unit.group == 0) {
                const Layer& layer = layers[static_cast<size_t>(first)];
                RenderTarget* result = renderLayerOver(first, bus[static_cast<size_t>(layer.bus)], false);
                if (!result) {
                    continue;
                }
                profiler_.mark(PassKind::Composite, deck, first + 1, 0, "");
                sourceFit = layer.resolution == 5 ? layer.sizeFit : 0;
                mixerName = &layer.mixer;
                compositeLayer(bus[static_cast<size_t>(layer.bus)], scratch, *result, videoOpacity(layer, effective[static_cast<size_t>(first)].opacity) * routeSourceFactor(layer), effectiveBlend(layer), effective[static_cast<size_t>(first)].grade, channelsOff(layer));
                continue;
            }
            const size_t g = static_cast<size_t>(unit.group - 1);
            const LayerGroup& group = groups[g];
            RenderTarget* inside = &groupTarget_[0];
            RenderTarget* other = &groupTarget_[1];
            inside->bind();
            glDisable(GL_BLEND);
            glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            bool any = false;
            for (int k = 0; k < unit.count; ++k) {
                const int l = unit.layers[static_cast<size_t>(k)];
                const Layer& layer = layers[static_cast<size_t>(l)];
                RenderTarget* result = renderLayerOver(l, inside, false);
                if (!result) {
                    continue;
                }
                profiler_.mark(PassKind::Composite, deck, l + 1, 0, "");
                sourceFit = layer.resolution == 5 ? layer.sizeFit : 0;
                mixerName = &layer.mixer;
                compositeLayer(inside, other, *result, videoOpacity(layer, effective[static_cast<size_t>(l)].opacity) * routeSourceFactor(layer), effectiveBlend(layer), effective[static_cast<size_t>(l)].grade, channelsOff(layer));
                any = true;
            }
            if (!any || group.bypass || !layerVisible(group.opacity)) {
                continue;
            }
            const int chain = chainBase + kLayerCount + 1 + static_cast<int>(g);
            applyTransform(group.transform, inside, other);
            RenderTarget* grouped = runChain(group.fx, chainFeedback(chain), chainUsed(chain), inside, other, deck, kLayerCount + 1 + static_cast<int>(g));
            {
                const int groupSlot = routing::slotOf(routing::Source{routing::SourceKind::LayerGroup, static_cast<int>(g), false});
                if (wantsCapture(groupSlot)) {
                    routeCapture(deck, groupSlot, *grouped, plan);
                }
            }
            profiler_.mark(PassKind::Composite, deck, kLayerCount + 1 + static_cast<int>(g), 0, "");
            sourceFit = 0;
            compositeLayer(bus[static_cast<size_t>(group.bus)], scratch, *grouped, group.opacity, group.blend, ColorGrade{});
        }

        RenderTarget* mixDestination = (landing && chainIsEmpty(master.fx, static_cast<int>(effects_.size())) && transformIsIdentity(master.transform)) ? landing : scratch;
        currentMix(*mixDestination);
        if (updatePreviews && mixPreviewsWanted_) {
            for (RenderTarget& preview : mixPreviews_) {
                if (!preview.fbo) {
                    preview.create(kMixPreviewWidth, kMixPreviewHeight);
                }
            }
            if (mixPreviews_[0].fbo && mixPreviews_[1].fbo && mixPreviews_[2].fbo) {
                mixPass(nullptr, bus[1], bus[2], CrossGains{1.0f, 0.0f}, false, 1.0f, mixPreviews_[0]);
                mixPass(nullptr, bus[1], bus[2], CrossGains{0.0f, 1.0f}, false, 1.0f, mixPreviews_[1]);
                mixPass(nullptr, mixDestination, mixDestination, CrossGains{1.0f, 0.0f}, false, 1.0f, mixPreviews_[2]);
            }
        }
        glDisable(GL_BLEND);
        routeCapture(deck, routing::slotOf(routing::Source{routing::SourceKind::Group, kLayerCount, false}), *mixDestination, plan);
        RenderTarget* masterSource = mixDestination;
        RenderTarget* masterSpare = mixDestination == scratch ? bus[1] : scratch;
        applyTransform(master.transform, masterSource, masterSpare);
        RenderTarget* masterMixed = runChain(master.fx, chainFeedback(chainBase + kLayerCount), chainUsed(chainBase + kLayerCount), masterSource, masterSpare, deck, 0);
        routeCapture(deck, routing::slotOf(routing::Source{routing::SourceKind::Master, 0, false}), *masterMixed, plan);
        return masterMixed;
    }

    bool linear = false;
    if (linearSettings_.enabled && !linearFailed_ && encodeLin_.id != 0) {
        bool partialNeeded = false;
        for (int l = 2; l < kLayerCount; ++l) {
            const int slot = routing::slotOf(routing::Source{routing::SourceKind::Group, l, false});
            partialNeeded = partialNeeded || (slot >= 0 && slot < routing::kSlotCount && (plan.capture[static_cast<size_t>(slot)] || (deck == 0 && routePreviewsWanted_)));
        }
        linear = !partialNeeded && ensureLinearTargets();
        if (linear) {
            ++linearStatus_.framesLinear;
        } else {
            ++linearStatus_.framesFallback;
        }
    }
    if (landing) {
        int blendSwaps = 0;
        for (int l = 0; l < kLayerCount && !linear; ++l) {
            const Layer& layer = layers[static_cast<size_t>(l)];
            const bool hiddenLayer = !layerVisible(effective[static_cast<size_t>(l)].opacity) && !chainHasFeedback(layer.fx);
            if (clipOf[static_cast<size_t>(l)] >= 0 && !hiddenLayer && effectiveBlend(layer) >= BlendSubtract) {
                ++blendSwaps;
            }
        }
        RenderTarget* other = landing == &compA_ ? &compB_ : &compA_;
        accum = resultStaysInFirst(blendSwaps) ? landing : other;
        spare = resultStaysInFirst(blendSwaps) ? other : landing;
    }
    if (linear) {
        RenderTarget* linAccum = &linA_;
        RenderTarget* linSpare = &linB_;
        linAccum->bind();
        glDisable(GL_BLEND);
        glClearColor(0.0f, 0.0f, 0.0f, offlineAlpha_ ? 0.0f : 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        for (int l = 0; l < kLayerCount; ++l) {
            const Layer& layer = layers[static_cast<size_t>(l)];
            const size_t li = static_cast<size_t>(l);
            RenderTarget* result = renderLayerOver(l, linAccum, true);
            if (!result) {
                continue;
            }
            profiler_.mark(PassKind::Composite, deck, l + 1, 0, "");
            sourceFit = layer.resolution == 5 ? layer.sizeFit : 0;
                compositeLayerLinear(linAccum, linSpare, *result, videoOpacity(layer, effective[li].opacity) * routeSourceFactor(layer), effectiveBlend(layer), effective[li].grade, channelsOff(layer));
        }
        glDisable(GL_BLEND);
        linearEncodePass(*linAccum, *accum);
    } else {
        accum->bind();
        glDisable(GL_BLEND);
        glClearColor(0.0f, 0.0f, 0.0f, offlineAlpha_ ? 0.0f : 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        for (int l = 0; l < kLayerCount; ++l) {
            const Layer& layer = layers[static_cast<size_t>(l)];
            const size_t li = static_cast<size_t>(l);
            if (l >= 2) {
                routeCapture(deck, routing::slotOf(routing::Source{routing::SourceKind::Group, l, false}), *accum, plan);
            }
            RenderTarget* result = renderLayerOver(l, accum, false);
            if (!result) {
                continue;
            }
            profiler_.mark(PassKind::Composite, deck, l + 1, 0, "");
            sourceFit = layer.resolution == 5 ? layer.sizeFit : 0;
            mixerName = &layer.mixer;
                compositeLayer(accum, spare, *result, videoOpacity(layer, effective[li].opacity) * routeSourceFactor(layer), effectiveBlend(layer), effective[li].grade, channelsOff(layer));
        }
    }

    glDisable(GL_BLEND);
    routeCapture(deck, routing::slotOf(routing::Source{routing::SourceKind::Group, kLayerCount, false}), *accum, plan);
    applyTransform(master.transform, accum, spare);
    RenderTarget* masterResult = runChain(master.fx, chainFeedback(chainBase + kLayerCount), chainUsed(chainBase + kLayerCount), accum, spare, deck, 0);
    routeCapture(deck, routing::slotOf(routing::Source{routing::SourceKind::Master, 0, false}), *masterResult, plan);
    return masterResult;
}

void Engine::transformPass(const RenderTarget& source, const RenderTarget& destination, const Transform& transform, const TransformFrame& frame, GLuint maskTexture, int mirror, int sliceMode, int blendStep) {
    profiler_.mark(PassKind::Effect, 0, 0, 0, "transform");
    ++transformPassCount_;
    const TransformMap map = buildTransformMap(transform, frame);
    destination.bind();
    if (blendStep == 1) {
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    } else if (blendStep == 2) {
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_ZERO, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glDisable(GL_BLEND);
    }
    glUseProgram(transform_.id);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source.texture);
    glUniform1i(transform_.tex, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, maskTexture);
    glUniform1i(transform_.mask, 1);
    glUniform1i(transform_.maskOn, maskTexture ? 1 : 0);
    glUniform2f(transform_.canvas, frame.targetWidth, frame.targetHeight);
    glUniformMatrix3fv(transform_.inverse, 1, GL_TRUE, map.homography.data());
    glUniform2f(transform_.anchor, map.anchor[0], map.anchor[1]);
    glUniform2f(transform_.origin, map.origin[0], map.origin[1]);
    glUniform4f(transform_.rect, map.rect[0], map.rect[1], map.rect[2], map.rect[3]);
    glUniform2f(transform_.extent, map.extent[0], map.extent[1]);
    glUniform1i(transform_.mirror, mirror);
    glUniform1i(transform_.sliceMode, sliceMode);
    triangle_.draw();
    if (blendStep != 0) {
        glDisable(GL_BLEND);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Engine::applyTransform(const Transform& transform, RenderTarget*& in, RenderTarget*& out) {
    if (!transform_.id || in == nullptr || out == nullptr || transformIsIdentity(transform)) {
        return;
    }
    TransformFrame frame = canvasFrame(static_cast<float>(in->width), static_cast<float>(in->height));
    frame.targetWidth = static_cast<float>(out->width);
    frame.targetHeight = static_cast<float>(out->height);
    frame.rectWidth = frame.targetWidth;
    frame.rectHeight = frame.targetHeight;
    transformPass(*in, *out, transform, frame, 0);
    std::swap(in, out);
}

void Engine::applySliceTransform(const EffectSlot& slot, RenderTarget*& in, RenderTarget*& out) {
    if (!transform_.id || in == nullptr || out == nullptr) {
        return;
    }
    std::vector<const SliceInfo*> chosen;
    if (slot.sliceTarget == 0) {
        for (const SliceInfo& info : slices_) {
            if (info.output == slot.sliceOutput && info.id == slot.sliceId) {
                chosen.push_back(&info);
                break;
            }
        }
    } else {
        int index = 0;
        for (const SliceInfo& info : slices_) {
            if (info.output != slot.sliceOutput) {
                continue;
            }
            const bool skipped = slot.sliceTarget == 3 ? (info.groups & (1u << static_cast<unsigned>(std::clamp(slot.sliceGroup, 0, 31)))) == 0 : index < 32 && (slot.sliceSkip & (1u << static_cast<unsigned>(index))) != 0;
            ++index;
            if (info.enabled && !skipped) {
                chosen.push_back(&info);
            }
        }
    }
    if (chosen.empty()) {
        return;
    }
    const float width = static_cast<float>(out->width);
    const float height = static_cast<float>(out->height);
    const auto frameFor = [&](const std::array<float, 4>& rect) {
        TransformFrame frame;
        frame.sourceWidth = static_cast<float>(in->width);
        frame.sourceHeight = static_cast<float>(in->height);
        frame.targetWidth = width;
        frame.targetHeight = height;
        frame.rectX = rect[0] * width;
        frame.rectWidth = rect[2] * width;
        frame.rectHeight = rect[3] * height;
        frame.rectY = (1.0f - rect[1] - rect[3]) * height;
        return frame;
    };
    const int mirror = std::clamp(slot.sliceMirror, 0, 3);
    const int mode = std::clamp(slot.sliceMode, 0, 2);
    if (slot.sliceTarget == 2 && mode == 0) {
        std::array<float, 4> box{1.0f, 1.0f, 0.0f, 0.0f};
        float right = 0.0f;
        float bottom = 0.0f;
        for (const SliceInfo* info : chosen) {
            box[0] = std::min(box[0], info->rect[0]);
            box[1] = std::min(box[1], info->rect[1]);
            right = std::max(right, info->rect[0] + info->rect[2]);
            bottom = std::max(bottom, info->rect[1] + info->rect[3]);
        }
        box[2] = std::max(right - box[0], 1e-4f);
        box[3] = std::max(bottom - box[1], 1e-4f);
        transformPass(*in, *out, slot.transform, frameFor(box), 0, mirror, 0, 0);
        std::swap(in, out);
        return;
    }
    for (size_t i = 0; i < chosen.size(); ++i) {
        const SliceInfo& info = *chosen[i];
        int passMode = mode;
        int blendStep = i == 0 ? 0 : 1;
        if (mode == 2 && i > 0) {
            passMode = 3;
            blendStep = 2;
        }
        transformPass(*in, *out, slot.transform, frameFor(info.rect), sliceMaskTexture(info), mirror, passMode, blendStep);
    }
    std::swap(in, out);
}

int Engine::chainSlotKey(const FeedbackTarget* feedback, int slot) const {
    const FeedbackTarget* address = feedback + slot;
    const auto within = [address](const FeedbackTarget* first, size_t count) {
        return !std::less<const FeedbackTarget*>{}(address, first) && std::less<const FeedbackTarget*>{}(address, first + count);
    };
    if (within(feedback_.data(), feedback_.size())) {
        return static_cast<int>(address - feedback_.data());
    }
    const int mainCount = static_cast<int>(feedback_.size());
    if (within(previewFeedback_.data(), previewFeedback_.size())) {
        return mainCount + static_cast<int>(address - previewFeedback_.data());
    }
    if (within(chainPreviewFeedback_.data(), chainPreviewFeedback_.size())) {
        return mainCount + static_cast<int>(previewFeedback_.size()) + static_cast<int>(address - chainPreviewFeedback_.data());
    }
    return mainCount + static_cast<int>(previewFeedback_.size() + chainPreviewFeedback_.size()) + slot;
}

Transform Engine::smoothedTransform(const FeedbackTarget* feedback, int slot, const EffectSlot& effect) {
    SmoothTransformState& state = smoothStates_[chainSlotKey(feedback, slot)];
    return smoothTransformStep(state, effect.transform, effect.params[0], frameDelta_, frameId_);
}

void Engine::setSlices(std::vector<SliceInfo> slices) {
    slices_ = std::move(slices);
}

bool Engine::sliceKnown(int output, std::uint32_t id) const {
    for (const SliceInfo& info : slices_) {
        if (info.output == output && info.id == id) {
            return true;
        }
    }
    return false;
}

GLuint Engine::sliceMaskTexture(const SliceInfo& info) {
    if (!maskUsable(info.mask)) {
        return 0;
    }
    SliceMaskTexture& entry = sliceMasks_[{info.output, info.id}];
    entry.lastUsed = frameId_;
    std::shared_ptr<const MaskBitmap> bitmap;
    if (maskIsImage(info.mask)) {
        bitmap = MaskImages::instance().get(info.mask.image);
    }
    if (entry.texture && entry.valid && entry.mask == info.mask && entry.bitmap == bitmap) {
        return entry.texture;
    }
    const bool soft = info.mask.feather > 0.0f;
    const int width = soft ? kMaskWidth / 2 : kMaskWidth;
    const int height = soft ? kMaskHeight / 2 : kMaskHeight;
    const std::vector<std::uint8_t> image = buildMaskImage(info.mask, width, height, bitmap.get());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (!entry.texture || entry.width != width || entry.height != height) {
        if (!entry.texture) {
            glGenTextures(1, &entry.texture);
        }
        glBindTexture(GL_TEXTURE_2D, entry.texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, image.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        entry.width = width;
        entry.height = height;
    } else {
        glBindTexture(GL_TEXTURE_2D, entry.texture);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RED, GL_UNSIGNED_BYTE, image.data());
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    entry.mask = info.mask;
    entry.bitmap = bitmap;
    entry.valid = true;
    return entry.texture;
}

void Engine::releaseSliceMasks(bool all) {
    for (auto it = sliceMasks_.begin(); it != sliceMasks_.end();) {
        if (all || frameId_ - it->second.lastUsed > 300) {
            if (it->second.texture) {
                glDeleteTextures(1, &it->second.texture);
            }
            it = sliceMasks_.erase(it);
        } else {
            ++it;
        }
    }
}

GLuint Engine::busTexture(int which) const {
    if (which < 0 || which > 1) {
        return 0;
    }
    const RenderTarget& target = busCapture_[static_cast<size_t>(which)];
    return target.fbo && busCaptureFrame_[static_cast<size_t>(which)] + 2 >= frameId_ ? target.texture : 0;
}

void Engine::mixPass(const RenderTarget* neutral, const RenderTarget* a, const RenderTarget* b, const CrossGains& gains, bool neutralBelow, float backgroundAlpha, const RenderTarget& destination) {
    if (busCaptureWanted_) {
        const RenderTarget* sides[2] = {a, b};
        for (size_t k = 0; k < 2; ++k) {
            const RenderTarget* side = sides[k];
            if (side == nullptr || !side->fbo) {
                continue;
            }
            RenderTarget& keep = busCapture_[k];
            if ((!keep.fbo || keep.width != side->width || keep.height != side->height) && !makeTarget(keep, side->width, side->height)) {
                continue;
            }
            blit(*side, keep);
            busCaptureFrame_[k] = frameId_;
        }
    }
    profiler_.mark(PassKind::Composite, 0, 0, 0, "mix");
    ++mixPassCount_;
    destination.bind();
    glDisable(GL_BLEND);
    glUseProgram(mix_.id);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, (neutral ? neutral : a)->texture);
    glUniform1i(mix_.neutral, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, a->texture);
    glUniform1i(mix_.a, 1);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, b->texture);
    glUniform1i(mix_.b, 2);
    glUniform2f(mix_.gains, gains.a, gains.b);
    glUniform1i(mix_.neutralOn, neutral ? 1 : 0);
    glUniform1i(mix_.neutralBelow, neutralBelow ? 1 : 0);
    glUniform1f(mix_.background, backgroundAlpha);
    glUniform1i(mix_.crossMode, crossMode_);
    glUniform1f(mix_.crossPos, crossPos_);
    triangle_.draw();
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
}

bool Engine::ensureMixTargets(bool groups) {
    if (!out_.fbo || mixTargetsFailed_) {
        return false;
    }
    if (!mixTargetsReady_) {
        if (!makeTarget(mixA_, out_.width, out_.height) || !makeTarget(mixB_, out_.width, out_.height)) {
            mixA_.destroy();
            mixB_.destroy();
            mixTargetsFailed_ = true;
            logLine("The A/B buses could not be allocated, the crossfader is off");
            return false;
        }
        mixTargetsReady_ = true;
    }
    if (groups && !groupTargetsReady_) {
        if (!makeTarget(groupTarget_[0], out_.width, out_.height) || !makeTarget(groupTarget_[1], out_.width, out_.height)) {
            groupTarget_[0].destroy();
            groupTarget_[1].destroy();
            mixTargetsFailed_ = true;
            logLine("The group targets could not be allocated, groups and the crossfader are off");
            return false;
        }
        groupTargetsReady_ = true;
    }
    return true;
}

void Engine::destroyMixTargets() {
    mixA_.destroy();
    mixB_.destroy();
    groupTarget_[0].destroy();
    groupTarget_[1].destroy();
    for (RenderTarget& preview : mixPreviews_) {
        preview.destroy();
    }
    mixTargetsReady_ = false;
    groupTargetsReady_ = false;
    mixTargetsFailed_ = false;
    mixActive_ = false;
}

GLuint Engine::mixPreviewTexture(int which) const {
    if (which < 0 || which >= static_cast<int>(mixPreviews_.size())) {
        return 0;
    }
    return mixPreviews_[static_cast<size_t>(which)].texture;
}

void Engine::finalPass(const RenderTarget& source, const ColorGrade& grade, float level, const RenderTarget& destination) {
    profiler_.mark(PassKind::Final, 0, 0, 0, "");
    destination.bind();
    glDisable(GL_BLEND);
    glUseProgram(final_.id);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source.texture);
    glUniform1i(final_.tex, 0);
    glUniform1f(final_.level, (blackout || holdOutput) ? 0.0f : level);
    glUniform4f(final_.grade, grade.hue, grade.saturation, grade.brightness, grade.contrast);
    glUniform1f(final_.keepAlpha, offlineAlpha_ ? 1.0f : 0.0f);
    triangle_.draw();
}

void Engine::settleDeck(RenderTarget* result, const ColorGrade& grade, float level, RenderTarget& destination) {
    if (result == &destination) {
        ++graphStats_.finalSkipped;
        return;
    }
    finalPass(*result, grade, level, destination);
}

void Engine::transitionPass(const RenderTarget& a, const RenderTarget& b, float progress, int type, const RenderTarget& destination) {
    profiler_.mark(PassKind::Transition, 0, 0, 0, "");
    destination.bind();
    glDisable(GL_BLEND);
    glUseProgram(transition_program_.id);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, a.texture);
    glUniform1i(transition_program_.a, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, b.texture);
    glUniform1i(transition_program_.b, 1);
    glUniform1f(transition_program_.progress, progress);
    glUniform1i(transition_program_.type, type);
    glUniform1f(transition_program_.aspect, static_cast<float>(destination.width) / static_cast<float>(destination.height));
    glUniform1f(transition_program_.time, static_cast<float>(time_));
    triangle_.draw();
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
}

bool Engine::ensureCustomTransition(const std::string& name) {
    const int index = customTransitionIndex(name);
    CustomTransitionProgram& program = customTransitions_[name];
    if (index < 0) {
        if (!program.passes.empty()) {
            for (const PassProgram& pass : program.passes) {
                glDeleteProgram(pass.id);
            }
            program.passes.clear();
        }
        program.plan.reset();
        program.error = "The transition file is not in the shaders folder";
        program.tried = true;
        return false;
    }
    const TransitionDef& def = transitionLibrary()[static_cast<size_t>(index)];
    if (program.tried && program.version == def.version) {
        return !program.passes.empty() && program.error.empty();
    }
    if (!transitionPrepared(name)) {
        return false;
    }
    forgetPrepared(ProgramKind::Transition, name);
    for (const PassProgram& pass : program.passes) {
        glDeleteProgram(pass.id);
    }
    program.passes.clear();
    program.plan.reset();
    program.error.clear();
    program.tried = true;
    program.version = def.version;
    if (!def.usable()) {
        program.error = def.error.empty() ? "The transition cannot be used" : def.error;
        return false;
    }
    std::string errors;
    std::vector<PassProgram> passes;
    const auto began = std::chrono::steady_clock::now();
    if (!buildPlanPasses(*def.plan, def.shadertoy, def.name, passes, errors)) {
        program.error = errors;
        logLine("Transition '" + def.name + "' did not compile: " + utf::cut(errors, 300));
        return false;
    }
    program.passes = std::move(passes);
    program.plan = def.plan;
    logLine("Transition '" + def.name + "' compiled in " + std::to_string(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count()) + " ms");
    return true;
}

std::string Engine::customTransitionError(const std::string& name) {
    const auto found = customTransitions_.find(name);
    if (found != customTransitions_.end() && found->second.tried && !found->second.error.empty()) {
        return found->second.error;
    }
    const int index = customTransitionIndex(name);
    if (index >= 0 && !transitionLibrary()[static_cast<size_t>(index)].error.empty()) {
        return transitionLibrary()[static_cast<size_t>(index)].error;
    }
    return std::string();
}

void Engine::destroyCustomTransitions() {
    for (auto& entry : customTransitions_) {
        for (const PassProgram& pass : entry.second.passes) {
            glDeleteProgram(pass.id);
        }
    }
    customTransitions_.clear();
    customTransitionState_ = ShaderPassState{};
}

void Engine::customTransitionPass(const CustomTransitionProgram& program, const RenderTarget& a, const RenderTarget& b, float progress, const ShaderValues& values, const RenderTarget& destination) {
    profiler_.mark(PassKind::Transition, 0, 0, 0, "");
    runShaderPasses(*program.plan, program.passes, customTransitionState_, {0.9f, 0.4f, 0.2f}, {0.2f, 0.5f, 0.9f}, false, 1.0f, time_, static_cast<float>(beat_), comp.bpm, destination, false, values, &a, 0.0f, &b, progress);
}

void Engine::requestTransitionPreview(const std::string& custom, int builtin, float progress, const ShaderValues& values) {
    previewWanted_ = true;
    previewCustom_ = custom;
    previewBuiltin_ = builtin;
    previewProgress_ = std::clamp(progress, 0.0f, 1.0f);
    previewValues_ = values;
}

void Engine::renderTransitionPreview() {
    if (!previewWanted_) {
        return;
    }
    previewWanted_ = false;
    if (!transition_program_.id) {
        return;
    }
    const int first = clipIndexByName("Plasma");
    const int second = clipIndexByName("Tunnel");
    if (first < 0 || second < 0 || static_cast<size_t>(first) >= clipThumbs_.size() || static_cast<size_t>(second) >= clipThumbs_.size()) {
        return;
    }
    const RenderTarget& a = clipThumbs_[static_cast<size_t>(first)];
    const RenderTarget& b = clipThumbs_[static_cast<size_t>(second)];
    if (!a.fbo || !b.fbo) {
        return;
    }
    if (!transitionPreview_.fbo && !transitionPreview_.create(a.width, a.height)) {
        return;
    }
    if (!previewCustom_.empty() && ensureCustomTransition(previewCustom_)) {
        customTransitionPass(customTransitions_[previewCustom_], a, b, previewProgress_, previewValues_, transitionPreview_);
    } else {
        transitionPass(a, b, previewProgress_, previewBuiltin_, transitionPreview_);
    }
}

void Engine::render() {
    if (!out_.fbo) {
        return;
    }

    ++frameId_;
    UploadBudget::instance().setUnlimited(offline_);
    UploadBudget::instance().beginFrame();
    if (!loopTwins_.empty() && frameId_ % 60 == 0) {
        releaseIdleLoopTwins();
    }
    if (frameId_ % 60 == 0) {
        releaseIdleSpares(false);
    }
    if (ffgl::Host::instance().enabled()) {
        ffgl::Host::instance().collect(frameId_);
    }
    updateQuality();
    const bool profiling = profiler_.enabled();
    profiler_.beginFrame();
    profiler_.mark(PassKind::Housekeeping, 0, 0, 0, "");
    pollGpuQueries();
    gpuActive_ = false;
    const size_t slot = static_cast<size_t>(gpuSlot_);
    if (!profiling && gpuTiming_ && gpuQueries_[slot] && !gpuPending_[slot]) {
        glBeginQuery(GL_TIME_ELAPSED, gpuQueries_[slot]);
        gpuActive_ = true;
    }
    sceneRenderer_.setBackgroundPrograms(asyncPrograms_ && !offline_);
    sceneRenderer_.beginFrame();
    worldLayers_ = 0;
    renderClipThumbnails(2);
    serviceScenes();
    serviceMedia();
    serviceGenerators();
    prewarmMedia();
    serviceMemory();
    serviceSpout();
    servicePerson();
    serviceLive();
    serviceDepth();
    syncEffects();
    warmPrograms();
    releaseIdleShaderStates();
    releasePluginEffects(false);

    feedbackUsed_.fill(false);
    {
        if (lastSpectrum_.size() != static_cast<size_t>(kSpectrumBins)) {
            lastSpectrum_.assign(static_cast<size_t>(kSpectrumBins), 0.0f);
        }
        float rise = 0.0f;
        for (int i = 0; i < kSpectrumBins; ++i) {
            const float now = audio_.spectrum[static_cast<size_t>(i)];
            rise += std::max(now - lastSpectrum_[static_cast<size_t>(i)], 0.0f);
            lastSpectrum_[static_cast<size_t>(i)] = now;
        }
        flux_ = std::clamp(rise / static_cast<float>(kSpectrumBins) * 8.0f, 0.0f, 1.0f);
    }
    uploadAudio();

    if (transitionTargetsReady_ && transitionIdle_.update(transition_.active)) {
        destroyTransitionTargets();
    }
    if (fadeIdle_.update(fadeUsed_)) {
        destroyFadeTargets();
    }
    fadeUsed_ = false;
    mixActiveSeen_ = false;

    ++graphStats_.frames;
    const bool colour = colorActive_ && colorStage_.hasLut();
    const int effectCount = static_cast<int>(effects_.size());
    if (!transition_.active) {
        const DeckRoute route = planDeckRoute(graphOptimizer_ && !offlineAlpha_, finalIsNeutral(effectiveMasterGrade_, effectiveLevel_, blackout, holdOutput), chainIsEmpty(comp.master.fx, effectCount), colour);
        RenderTarget* master = renderDeck(comp.layers, comp.groups, comp.master, effective_, shownClocks(), feedbackSet_, true, route == DeckRoute::Land ? &out_ : nullptr);
        if (route == DeckRoute::Direct) {
            ++graphStats_.finalSkipped;
            applyColorStageFrom(*master);
        } else if (route == DeckRoute::ViaScratch) {
            RenderTarget* scratch = master == &compA_ ? &compB_ : &compA_;
            finalPass(*master, effectiveMasterGrade_, effectiveLevel_, *scratch);
            applyColorStageFrom(*scratch);
        } else {
            settleDeck(master, effectiveMasterGrade_, effectiveLevel_, out_);
        }
    } else {
        if (!transition_.frozen) {
            const DeckRoute route = planDeckRoute(graphOptimizer_, finalIsNeutral(outGrade_, outLevel_, blackout, holdOutput), chainIsEmpty(outMaster_.fx, effectCount), false);
            RenderTarget* previous = renderDeck(outLayers_, outGroups_, outMaster_, outEffective_, outClocks_, feedbackSet_ ^ 1, false, route == DeckRoute::Land ? &deckTex_[0] : nullptr);
            settleDeck(previous, outGrade_, outLevel_, deckTex_[0]);
        }
        const DeckRoute route = planDeckRoute(graphOptimizer_, finalIsNeutral(effectiveMasterGrade_, effectiveLevel_, blackout, holdOutput), chainIsEmpty(comp.master.fx, effectCount), false);
        RenderTarget* master = renderDeck(comp.layers, comp.groups, comp.master, effective_, shownClocks(), feedbackSet_, true, route == DeckRoute::Land ? &deckTex_[1] : nullptr);
        settleDeck(master, effectiveMasterGrade_, effectiveLevel_, deckTex_[1]);
        RenderTarget* mixed = colour && graphOptimizer_ ? &compA_ : &out_;
        bool custom = false;
        if (!transition_.custom.empty() && ensureCustomTransition(transition_.custom)) {
            customTransitionPass(customTransitions_[transition_.custom], deckTex_[0], deckTex_[1], transitionProgress(), transition_.values, *mixed);
            custom = true;
        }
        if (!custom) {
            transition_.custom.clear();
            transitionPass(deckTex_[0], deckTex_[1], transitionProgress(), transition_.type, *mixed);
        }
        if (mixed != &out_) {
            applyColorStageFrom(*mixed);
        }
    }
    if (mixTargetsReady_ && mixIdle_.update(mixActiveSeen_)) {
        destroyMixTargets();
    }
    if (!sliceMasks_.empty() && frameId_ % 60 == 0) {
        releaseSliceMasks(false);
    }
    renderTransitionPreview();

    if (colour && !graphOptimizer_) {
        applyColorStage();
    }

    for (size_t k = 0; k < feedback_.size(); ++k) {
        if (feedback_[k].fbo && !feedbackUsed_[k]) {
            releaseFeedback(feedback_[k]);
        }
    }
    trimFeedbackPool(false);

    serviceRouting();

    if (drawingOverlay_ != 0) {
        drawOverlay();
    }

    if (stripEnabled_ && stripOnPicture_) {
        profiler_.mark(PassKind::Other, 0, 0, 0, "strip");
        strip_.draw(out_, stripShape_, triangle_);
    }

    renderPreview();
    renderEditorPreviews();

    if (profiling) {
        profiler_.endFrame();
        if (profiler_.lastFrameMs() > 0.0) {
            gpuMs_ = profiler_.lastFrameMs();
        }
    }
    if (gpuActive_) {
        glEndQuery(GL_TIME_ELAPSED);
        gpuPending_[slot] = true;
        gpuSlot_ = (gpuSlot_ + 1) % kGpuQueries;
        gpuActive_ = false;
    }

    servicePlayground();

    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Engine::pollGpuQueries() {
    for (size_t i = 0; i < gpuQueries_.size(); ++i) {
        if (!gpuPending_[i]) {
            continue;
        }
        GLint available = 0;
        glGetQueryObjectiv(gpuQueries_[i], GL_QUERY_RESULT_AVAILABLE, &available);
        if (available) {
            GLuint64 nanoseconds = 0;
            glGetQueryObjectui64v(gpuQueries_[i], GL_QUERY_RESULT, &nanoseconds);
            gpuMs_ = static_cast<double>(nanoseconds) / 1.0e6;
            gpuPending_[i] = false;
        }
    }
}

}
