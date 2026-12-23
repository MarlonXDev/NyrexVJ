#include "render/scene_renderer.hpp"

#include "core/log.hpp"
#include "render/program_builder.hpp"
#include "render/scene_shaders.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <utility>

namespace nvj {

namespace {

constexpr const char* kGlassName = "<glass>";
constexpr size_t kMaxStages = 12;
constexpr size_t kStageHoldBytes = 480u * 1024u * 1024u;
constexpr size_t kShadowMaxTriangles = 4000000;
constexpr float kBeamReach = 8.0f;
constexpr float kBeamDensity = 0.09f;
constexpr float kShadowSoftest = 0.0088f;
constexpr int kShadowUnit = 8;
constexpr int kPictureUnit = 9;

struct ShadowFilter {
    int size = kShadowMinSize;
    float spread = 1.0f;
};

ShadowFilter shadowFilter(int largest, float softness, int reach) {
    const float width = kShadowSoftest * std::pow(std::clamp(softness, 0.0f, 1.0f), 1.5f);
    const float taps = static_cast<float>(std::max(reach, 1));
    ShadowFilter filter;
    filter.size = largest;
    while (filter.size > kShadowMinSize && width * static_cast<float>(filter.size) > taps * 1.9f + 0.6f) {
        filter.size /= 2;
    }
    filter.spread = std::clamp((width * static_cast<float>(filter.size) - 0.5f) / taps, 0.6f, 2.4f);
    return filter;
}

std::string materialSlot(const std::string& name, bool look) {
    return look ? name + "\n" : name;
}

uint64_t materialKey(const std::string& slot, const std::string& text) {
    return static_cast<uint64_t>(std::hash<std::string>{}(slot + '\n' + text));
}

SceneAudio audioOf(const SceneFrame& frame) {
    SceneAudio audio;
    audio.bass = frame.bass;
    audio.mid = frame.mid;
    audio.high = frame.high;
    audio.level = frame.level;
    audio.kick = frame.kick;
    audio.beat = frame.beatPulse;
    audio.bands = frame.bands;
    audio.materials = frame.materialBindings;
    audio.beatPosition = std::isfinite(frame.beat) ? frame.beat : 0.0;
    return audio;
}

}

struct SceneRenderer::Pass {
    Pass(const ScenePlayer& shown, const SceneFrame& wanted, const RenderTarget& layerPicture) : player(shown), scene(shown.scene_), frame(wanted), target(layerPicture), chosenPrograms(shown.scene_.materialShaders.size() + 1) {}

    const ScenePlayer& player;
    const Scene& scene;
    const SceneFrame& frame;
    const RenderTarget& target;
    SceneLayerLook layer;
    SceneAudio audio;
    int worldIndex = -1;
    bool worldOwner = false;
    bool shared = false;
    bool member = false;
    bool usePbr = false;
    bool transparent = false;
    bool alphaOutput = false;
    bool wire = false;
    bool placed = false;
    Mat4 viewProj;
    SceneRays rays;
    Vec3 forward;
    Mat4 place;
    Mat4 pivot;
    Mat4 placedPivot;
    LightSetup lights;
    Look look;
    SceneSurface* surface = nullptr;
    SceneShadowMaps* maps = nullptr;
    const Program* program = nullptr;
    SceneEval eval;
    FrustumPlanes frustum;
    int cullMode = 1;
    std::vector<Special> specials;
    std::vector<std::optional<const MaterialProgram*>> chosenPrograms;
    std::vector<size_t> blendInstances;
    std::vector<TranslucentItem> blendItems;

    std::vector<std::pair<int, ScenePlayer::GpuMesh>> letters;

    Mat4 modelOf(const SceneInstance& instance) const { return placed ? place * pivot * instance.world : pivot * instance.world; }

    const ScenePlayer::GpuMesh& meshOf(const SceneInstance& instance) const {
        for (const auto& [index, mesh] : letters) {
            if (index == instance.mesh) {
                return mesh;
            }
        }
        return player.meshes_[static_cast<size_t>(instance.mesh)];
    }
};

void SceneRenderer::locate(Program& p) {
    const auto at = [&](const char* name) { return glGetUniformLocation(p.id, name); };
    p.viewProj = at("uViewProj");
    p.model = at("uModel");
    p.normalMat = at("uNormalMat");
    p.base = at("uBase");
    p.hasTex = at("uHasTex");
    p.tex = at("uTex");
    p.camera = at("uCamera");
    p.palette = at("uPalette");
    p.colorA = at("uColorA");
    p.colorB = at("uColorB");
    p.rainbow = at("uRainbow");
    p.time = at("uTime");
    p.kick = at("uKick");
    p.hue = at("uHue");
    p.roughAdd = at("uRoughAdd");
    p.uvShift = at("uUvShift");
    p.inflate = at("uInflate");
    p.ripple = at("uRipple");
    p.deformRadius = at("uDeformRadius");
    p.metal = at("uMetal");
    p.rough = at("uRough");
    p.emissive = at("uEmissive");
    p.boost = at("uBoost");
    p.flags = at("uFlags");
    p.cutoff = at("uCutoff");
    p.normalScale = at("uNormalScale");
    p.texMr = at("uTexMr");
    p.texNormal = at("uTexNormal");
    p.texEmissive = at("uTexEmissive");
    p.follow = at("uFollow");
    p.lightCount = at("uLightCount");
    p.lightPos = at("uLightPos");
    p.lightColor = at("uLightColor");
    p.skyTop = at("uSkyTop");
    p.skyHorizon = at("uSkyHorizon");
    p.skyGround = at("uSkyGround");
    p.skyIntensity = at("uSkyIntensity");
    p.sunDir = at("uSunDir");
    p.sunColor = at("uSunColor");
    p.exposure = at("uExposure");
    p.blend = at("uBlend");
    p.split = at("uSplit");
    p.oit = at("uOit");
    p.oitRange = at("uOitRange");
    p.skinned = at("uSkinned");
    p.jointTex = at("uJointTex");
    p.jointBase = at("uJointBase");
    p.morphCount = at("uMorphCount");
    p.morphVerts = at("uMorphVerts");
    p.morphTex = at("uMorphTex");
    p.morphIndex = at("uMorphIndex");
    p.morphWeight = at("uMorphWeight");
    p.look.hdr = at("uHdr");
    p.look.fog = {at("uFogColor"), at("uFogShape"), at("uDither")};
    p.look.lightAim = at("uLightAim");
    p.look.lightCone = at("uLightCone");
    p.look.shadow = {at("uShadowMap"), at("uShadowMatrix"), at("uShadowTexel"), at("uShadowShape"), at("uShadowReach")};
    p.look.pictureTex = at("uPictureTex");
    p.look.pictureUse = at("uPictureUse");
    p.look.pictureShape = at("uPictureShape");
    p.look.pictureLight = at("uPictureLight");
}

bool SceneRenderer::buildLook() {
    std::string error;
    const auto make = [&](Program& program, const std::string& fragment, const char* what) {
        program.id = buildProgram(sceneVertexSource(), fragment, &error);
        if (!program.id) {
            logLine(std::string("3D ") + what + " shader failed: " + error);
            error.clear();
            return;
        }
        locate(program);
        glUseProgram(program.id);
        glUniform1i(program.tex, 0);
        glUniform1i(program.texMr, 1);
        glUniform1i(program.texNormal, 2);
        glUniform1i(program.texEmissive, 3);
        glUniform1i(program.jointTex, 4);
        glUniform1i(program.morphTex, 5);
        glUniform1i(program.look.shadow.map, kShadowUnit);
        glUniform1i(program.look.pictureTex, kPictureUnit);
        glUseProgram(0);
    };
    make(classicLook_, sceneClassicSource(true), "scene look");
    make(pbrLook_, scenePbrSource(true), "scene light");
    make(shadow_, sceneShadowSource(), "shadow");
    sky_.id = buildProgram(sceneFarVertexSource(), sceneSkySource(), &error);
    if (!sky_.id) {
        logLine("3D sky shader failed: " + error);
        error.clear();
    }
    const auto at = [&](const char* name) { return glGetUniformLocation(sky_.id, name); };
    sky_.camera = at("uCamera");
    sky_.forward = at("uRayForward");
    sky_.right = at("uRayRight");
    sky_.up = at("uRayUp");
    sky_.pixelSize = at("uPixelSize");
    sky_.skyTop = at("uSkyTop");
    sky_.skyHorizon = at("uSkyHorizon");
    sky_.skyGround = at("uSkyGround");
    sky_.skyIntensity = at("uSkyIntensity");
    sky_.sunDir = at("uSunDir");
    sky_.sunColor = at("uSunColor");
    sky_.exposure = at("uExposure");
    sky_.shown = at("uSkyShown");
    sky_.plain = at("uPlain");
    sky_.hdr = at("uHdr");
    sky_.fog = {at("uFogColor"), at("uFogShape"), at("uDither")};
    for (size_t k = 0; k < resolveLook_.size(); ++k) {
        ResolveLook& r = resolveLook_[k];
        r.id = buildProgram(sceneFullscreenVertexSource(), sceneWeightedResolveLookSource(k == 1), &error);
        if (!r.id) {
            logLine("3D weighted blending shader failed: " + error);
            error.clear();
        }
        r.accum = glGetUniformLocation(r.id, "uAccum");
        r.reveal = glGetUniformLocation(r.id, "uReveal");
        r.samples = glGetUniformLocation(r.id, "uSamples");
    }
    post_.init(scaleVao_);
    return lookReady();
}

bool SceneRenderer::init() {
    std::string error;
    classic_.id = buildProgram(sceneVertexSource(), sceneClassicSource(false), &error);
    if (!classic_.id) {
        logLine("3D scene shader failed: " + error);
        return false;
    }
    locate(classic_);
    pbr_.id = buildProgram(sceneVertexSource(), scenePbrSource(false), &error);
    if (!pbr_.id) {
        logLine("3D PBR shader failed: " + error);
    } else {
        locate(pbr_);
    }
    scaleProgram_ = buildProgram(sceneFullscreenVertexSource(), sceneEmptyFragmentSource(), &error);
    if (!scaleProgram_) {
        logLine("3D scene opacity shader failed: " + error);
    } else {
        glGenVertexArrays(1, &scaleVao_);
    }
    if (scaleVao_) {
        resolveProgram_ = buildProgram(sceneFullscreenVertexSource(), sceneWeightedResolveSource(), &error);
        if (!resolveProgram_) {
            logLine("3D weighted blending shader failed: " + error);
        } else {
            resolveAccum_ = glGetUniformLocation(resolveProgram_, "uAccum");
            resolveReveal_ = glGetUniformLocation(resolveProgram_, "uReveal");
        }
        buildLook();
    }
    glGenTextures(1, &jointTexture_);
    glBindTexture(GL_TEXTURE_2D, jointTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, 4, static_cast<GLsizei>(kSceneMaxJointsPerFrame), 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    GLint flags = 0;
    GLfloat widths[2] = {1.0f, 1.0f};
    glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
    glGetFloatv(GL_ALIASED_LINE_WIDTH_RANGE, widths);
    widestLine_ = (flags & GL_CONTEXT_FLAG_FORWARD_COMPATIBLE_BIT) != 0 ? 1.0f : std::max(widths[1], 1.0f);
    glassInfo_ = parseMaterialShader(glassShaderText());
    if (!glassInfo_.ok) {
        logLine("3D glass material description failed: " + glassInfo_.error);
        return true;
    }
    for (const bool look : {false, true}) {
        materialProgram(kGlassName, glassShaderText(), glassInfo_, look);
    }
    return true;
}

void SceneRenderer::resolveWeighted(const SceneSurface& surface, bool alphaOutput, bool look) {
    surface.bindScene();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    if (alphaOutput) {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    }
    const GLenum kind = surface.samples() > 0 ? GL_TEXTURE_2D_MULTISAMPLE : GL_TEXTURE_2D;
    if (look) {
        const ResolveLook& r = resolveLook_[surface.samples() > 0 ? 1 : 0];
        glUseProgram(r.id);
        glUniform1i(r.accum, 0);
        glUniform1i(r.reveal, 1);
        glUniform1i(r.samples, std::max(surface.samples(), 1));
    } else {
        glUseProgram(resolveProgram_);
        glUniform1i(resolveAccum_, 0);
        glUniform1i(resolveReveal_, 1);
    }
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(kind, surface.weightedReveal());
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(kind, surface.weightedAccum());
    glBindVertexArray(scaleVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(kind, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(kind, 0);
    glDisable(GL_BLEND);
}

size_t SceneRenderer::weightedBytes() const {
    size_t total = 0;
    eachSurface([&](const SceneSurface& surface) { total += surface.weightedBytes(); });
    return total;
}

size_t SceneRenderer::snapshotBytes() const {
    size_t total = 0;
    eachSurface([&](const SceneSurface& surface) { total += surface.copyBytes(); });
    return total;
}

size_t SceneRenderer::lookBytes() const {
    size_t total = 0;
    eachSurface([&](const SceneSurface& surface) { total += surface.extraBytes(); });
    for (const SceneShadowMaps& maps : shadowMaps_) {
        total += maps.bytes();
    }
    return total + post_.nearnessBytes();
}

size_t SceneRenderer::worldDepthBytes() const {
    size_t total = 0;
    for (const SceneSurface& surface : worlds_) {
        total += surface.depthBytes();
    }
    for (const std::unique_ptr<StageSlot>& slot : stages_) {
        total += slot->world > 0 ? slot->surface.depthBytes() : 0;
    }
    return total;
}

size_t SceneRenderer::depthBytes() const {
    size_t total = 0;
    eachSurface([&](const SceneSurface& surface) { total += surface.active() ? surface.depthBytes() : 0; });
    return total;
}

void SceneRenderer::scaleOutput(float factor) {
    if (!scaleProgram_ || !scaleVao_) {
        return;
    }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendColor(factor, factor, factor, factor);
    glBlendFunc(GL_ZERO, GL_CONSTANT_COLOR);
    glUseProgram(scaleProgram_);
    glBindVertexArray(scaleVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glDisable(GL_BLEND);
}

void SceneRenderer::shutdown() {
    if (scaleProgram_) {
        glDeleteProgram(scaleProgram_);
        scaleProgram_ = 0;
    }
    if (scaleVao_) {
        glDeleteVertexArrays(1, &scaleVao_);
        scaleVao_ = 0;
    }
    if (resolveProgram_) {
        glDeleteProgram(resolveProgram_);
        resolveProgram_ = 0;
    }
    for (ResolveLook& r : resolveLook_) {
        if (r.id) {
            glDeleteProgram(r.id);
        }
        r = ResolveLook{};
    }
    if (sky_.id) {
        glDeleteProgram(sky_.id);
    }
    sky_ = SkyProgram{};
    post_.shutdown();
    weightedFailed_ = false;
    stageRetry_ = 0;
    if (jointTexture_) {
        glDeleteTextures(1, &jointTexture_);
        jointTexture_ = 0;
    }
    resetWorlds();
    main_.destroy();
    thumb_.destroy();
    editor_.destroy();
    for (SceneSurface& surface : worlds_) {
        surface.destroy();
    }
    stages_.clear();
    for (SceneShadowMaps& maps : shadowMaps_) {
        maps.destroy();
    }
    releaseMaterials();
    for (Program* program : {&classic_, &pbr_, &classicLook_, &pbrLook_, &shadow_}) {
        if (program->id) {
            glDeleteProgram(program->id);
        }
        *program = Program{};
    }
}

void SceneRenderer::resetWorlds() {
    for (WorldState& state : worldState_) {
        state.valid = false;
        state.surface = nullptr;
    }
}

void SceneRenderer::beginFrame() {
    ++frame_;
    resetWorlds();
    for (size_t i = 0; i < worlds_.size(); ++i) {
        if (worlds_[i].active() && frame_ > worldUsed_[i] + kSceneIdleFrames) {
            worlds_[i].destroy();
        }
    }
    for (SceneSurface* surface : {&main_, &thumb_, &editor_}) {
        surface->trim(frame_);
    }
    for (SceneSurface& surface : worlds_) {
        surface.trim(frame_);
    }
    for (auto slot = stages_.begin(); slot != stages_.end();) {
        if (frame_ > (*slot)->used + kSceneIdleFrames) {
            slot = stages_.erase(slot);
        } else {
            (*slot)->surface.trim(frame_);
            ++slot;
        }
    }
    for (SceneShadowMaps& maps : shadowMaps_) {
        maps.trim(frame_);
    }
    post_.trim(frame_);
}

SceneRenderer::LightSetup SceneRenderer::makeLights(const Scene& scene, const SceneAudio& audio, const SceneLayerLook& layer) {
    LightSetup setup;
    bool sunSet = false;
    const auto addLight = [&](const SceneLight& light, float intensity) {
        if (setup.count >= static_cast<int>(kSceneMaxLights)) {
            return;
        }
        const size_t at = static_cast<size_t>(setup.count);
        setup.positions[at * 4 + 0] = light.position.x;
        setup.positions[at * 4 + 1] = light.position.y;
        setup.positions[at * 4 + 2] = light.position.z;
        setup.positions[at * 4 + 3] = static_cast<float>(static_cast<int>(light.kind));
        for (size_t c = 0; c < 3; ++c) {
            setup.colors[at * 3 + c] = light.color[c] * intensity;
        }
        setup.cones[at * 2 + 1] = -1.0f;
        if (light.kind == LightKind::Spot) {
            const Vec3 aim = normalize(light.direction);
            const SpotCone cone = spotCone(light.angle, light.softness);
            setup.aims[at * 4 + 0] = aim.x;
            setup.aims[at * 4 + 1] = aim.y;
            setup.aims[at * 4 + 2] = aim.z;
            setup.aims[at * 4 + 3] = cone.outerCosine;
            setup.cones[at * 2 + 0] = cone.slope;
            ++setup.spots;
        }
        if (light.kind == LightKind::Directional && !sunSet) {
            setup.sunDir = normalize(light.position);
            setup.sunColor = light.color;
            sunSet = true;
        }
        ++setup.count;
    };
    if (scene.lights.empty()) {
        SceneLight light;
        light.position = {0.5f, 0.8f, 0.6f};
        light.color = {1.0f, 0.96f, 0.9f};
        addLight(light, 3.2f * layer.light);
        light.position = {-0.6f, -0.2f, -0.5f};
        light.color = {0.6f, 0.7f, 1.0f};
        addLight(light, 0.8f * layer.light);
        light.position = {0.0f, 0.3f, -1.0f};
        light.color = {1.0f, 1.0f, 1.0f};
        addLight(light, 1.5f * layer.light);
    } else {
        for (const SceneLight& light : scene.lights) {
            const float reactive = std::max(1.0f + bindingSum(light.bindings, BindTarget::Light, audio), 0.0f);
            addLight(light, light.intensity * reactive * layer.light);
        }
    }
    setup.skyTop = {scene.sky.top[0], scene.sky.top[1], scene.sky.top[2]};
    setup.skyHorizon = {scene.sky.horizon[0], scene.sky.horizon[1], scene.sky.horizon[2]};
    setup.skyGround = {scene.sky.ground[0], scene.sky.ground[1], scene.sky.ground[2]};
    setup.skyIntensity = scene.sky.intensity * layer.sky;
    setup.exposure = scene.exposure;
    return setup;
}

void SceneRenderer::locateMaterial(MaterialProgram& m) {
    const auto at = [&](const char* name) { return glGetUniformLocation(m.base.id, name); };
    m.params = at("uParam");
    m.beat = at("uBeat");
    m.bpm = at("uBpm");
    m.bass = at("uBass");
    m.mid = at("uMid");
    m.high = at("uHigh");
    m.level = at("uLevel");
    m.beatPulse = at("uBeatPulse");
    m.screenSize = at("uScreenSize");
    m.pixelSize = at("uPixelSize");
    m.objectRadius = at("uObjectRadius");
    m.objectCenter = at("uObjectCenter");
    m.baseColor = at("uBaseColor");
    m.hasBaseTex = at("uHasBaseTex");
    m.hasNormalTex = at("uHasNormalTex");
    m.emissiveColor = at("uEmissiveColor");
    m.hasEmissiveTex = at("uHasEmissiveTex");
    m.backdrop = at("uBackdrop");
    m.hasBackdrop = at("uHasBackdrop");
    m.backdropLinear = at("uBackdropLinear");
    m.own = at("uOwn");
    m.hasOwn = at("uHasOwn");
    m.blendMode = at("uBlendMode");
}

GLuint SceneRenderer::compileMaterial(const MaterialShaderInfo& info, bool look, std::string& log) {
    StageLogs logs;
    const GLuint id = buildProgramStages(sceneMaterialVertexSource(info), sceneMaterialFragmentSource(info, look), logs);
    if (!id) {
        log.clear();
        if (!logs.vertex.empty()) {
            log += materialCompileLog("Vertex", logs.vertex);
        }
        if (!logs.fragment.empty()) {
            log += materialCompileLog("Fragment", logs.fragment);
        }
        if (!logs.link.empty()) {
            log += "Link:\n" + logs.link + "\n";
        }
        if (log.empty()) {
            log = "The graphics driver did not accept the material shader";
        }
        if (log.size() > 8192) {
            log.resize(8192);
        }
    }
    return id;
}

bool SceneRenderer::materialPrepared(const std::string& name, const std::string& text, const MaterialShaderInfo& info, bool look) {
    const uint64_t hash = materialKey(materialSlot(name, look), text);
    if (!backgroundPrograms_ || !info.ok || materialPrograms_.count(hash) > 0 || failedHashes_.count(hash) > 0) {
        return true;
    }
    return programs::ready(programs::prepare(sceneMaterialVertexSource(info), sceneMaterialFragmentSource(info, look)));
}

bool SceneRenderer::materialsReady(const ScenePlayer& player) {
    const Scene& scene = player.scene_;
    bool ready = true;
    const bool glass = std::any_of(scene.materials.begin(), scene.materials.end(), [](const SceneMaterial& material) { return material.shading == MaterialShading::Glass; });
    for (const bool look : {false, true}) {
        if (glass) {
            ready = materialPrepared(kGlassName, glassShaderText(), glassInfo_, look) && ready;
        }
        for (const SceneMaterialShader& shader : scene.materialShaders) {
            ready = materialPrepared(shader.name, shader.text, shader.info, look) && ready;
        }
    }
    return ready;
}

void SceneRenderer::dropIdleMaterials() {
    constexpr uint64_t kIdleMaterialFrames = 180;
    while (materialPrograms_.size() > static_cast<size_t>(kMaterialMaxPrograms)) {
        auto oldest = materialPrograms_.end();
        bool oldestIsGood = true;
        for (auto it = materialPrograms_.begin(); it != materialPrograms_.end(); ++it) {
            if (frame_ <= it->second.used + kIdleMaterialFrames) {
                continue;
            }
            const bool isGood = std::any_of(lastGood_.begin(), lastGood_.end(), [&it](const auto& good) { return good.second == it->first; });
            if (oldest == materialPrograms_.end() || (oldestIsGood && !isGood) || (oldestIsGood == isGood && it->second.used < oldest->second.used)) {
                oldest = it;
                oldestIsGood = isGood;
            }
        }
        if (oldest == materialPrograms_.end()) {
            break;
        }
        for (auto good = lastGood_.begin(); good != lastGood_.end();) {
            good = good->second == oldest->first ? lastGood_.erase(good) : std::next(good);
        }
        glDeleteProgram(oldest->second.base.id);
        materialPrograms_.erase(oldest);
    }
}

const SceneRenderer::MaterialProgram* SceneRenderer::materialProgram(const std::string& name, const std::string& text, const MaterialShaderInfo& info, bool look) {
    const std::string slot = materialSlot(name, look);
    const uint64_t hash = materialKey(slot, text);
    const auto lastGood = [&]() -> const MaterialProgram* {
        const auto good = lastGood_.find(slot);
        if (good == lastGood_.end()) {
            return nullptr;
        }
        const auto program = materialPrograms_.find(good->second);
        if (program == materialPrograms_.end()) {
            return nullptr;
        }
        program->second.used = frame_;
        return &program->second;
    };
    const auto known = materialPrograms_.find(hash);
    if (known != materialPrograms_.end()) {
        known->second.used = frame_;
        lastGood_[slot] = hash;
        materialErrors_.erase(name);
        return &known->second;
    }
    const auto failed = failedHashes_.find(hash);
    if (failed != failedHashes_.end()) {
        materialErrors_[name] = failed->second;
        return lastGood();
    }
    if (!info.ok) {
        const std::string message = "0:" + std::to_string(std::max(info.errorLine, 1)) + ": error: " + info.error + "\n";
        if (failedHashes_.size() > 64) {
            failedHashes_.clear();
        }
        failedHashes_[hash] = message;
        materialErrors_[name] = message;
        return lastGood();
    }
    if (!materialPrepared(name, text, info, look)) {
        return lastGood();
    }
    std::string log;
    ++materialBuilds_;
    const GLuint id = compileMaterial(info, look, log);
    if (!id) {
        if (failedHashes_.size() > 64) {
            failedHashes_.clear();
        }
        failedHashes_[hash] = log;
        materialErrors_[name] = log;
        logLine("3D material shader '" + name + "' does not compile" + (lastGood() ? ", the last working version keeps running" : ", the standard material is used"));
        return lastGood();
    }
    MaterialProgram program;
    program.base.id = id;
    locate(program.base);
    locateMaterial(program);
    program.name = name;
    program.blend = info.blend;
    program.background = info.background;
    program.used = frame_;
    GLint previousProgram = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    glUseProgram(id);
    glUniform1i(program.base.tex, 0);
    glUniform1i(program.base.texNormal, 2);
    glUniform1i(program.base.texEmissive, 3);
    glUniform1i(program.base.jointTex, 4);
    glUniform1i(program.base.morphTex, 5);
    glUniform1i(program.backdrop, 6);
    glUniform1i(program.own, 7);
    glUniform1i(program.base.look.pictureTex, kPictureUnit);
    glUseProgram(static_cast<GLuint>(previousProgram));
    materialPrograms_[hash] = program;
    lastGood_[slot] = hash;
    materialErrors_.erase(name);
    dropIdleMaterials();
    return &materialPrograms_[hash];
}

void SceneRenderer::releaseMaterials() {
    for (auto& [hash, program] : materialPrograms_) {
        if (program.base.id) {
            glDeleteProgram(program.base.id);
        }
    }
    materialPrograms_.clear();
    lastGood_.clear();
    failedHashes_.clear();
    materialErrors_.clear();
}

std::string SceneRenderer::checkMaterialShader(const std::string& text) {
    const MaterialShaderInfo info = parseMaterialShader(text);
    if (!info.ok) {
        return "Material:\n0:" + std::to_string(std::max(info.errorLine, 1)) + ": error: " + info.error + "\n";
    }
    std::string log;
    const GLuint id = compileMaterial(info, false, log);
    if (!id) {
        return log;
    }
    glDeleteProgram(id);
    return std::string();
}

std::string SceneRenderer::materialShaderError(const std::string& name) const {
    const auto found = materialErrors_.find(name);
    return found == materialErrors_.end() ? std::string() : found->second;
}

void SceneRenderer::chooseWorld(Pass& pass) {
    const SceneFrame& frame = pass.frame;
    if (frame.world < 1 || frame.world > kWorldCount || frame.editor) {
        return;
    }
    const size_t candidate = static_cast<size_t>(frame.world - 1);
    if (frame.worldOwner) {
        pass.worldIndex = static_cast<int>(candidate);
        pass.worldOwner = true;
        worldState_[candidate].valid = false;
    } else if (worldState_[candidate].valid && worldState_[candidate].width == pass.target.width && worldState_[candidate].height == pass.target.height) {
        pass.worldIndex = static_cast<int>(candidate);
    }
    pass.shared = pass.worldIndex >= 0;
    pass.member = pass.shared && !pass.worldOwner;
}

void SceneRenderer::setView(Pass& pass) {
    const ScenePlayer& player = pass.player;
    const SceneFrame& frame = pass.frame;
    const RenderTarget& target = pass.target;
    pass.audio = audioOf(frame);
    const SceneCamera& camera = activeSceneCamera(pass.scene, frame.beat);
    if (pass.member) {
        const WorldState& owner = worldState_[static_cast<size_t>(pass.worldIndex)];
        pass.viewProj = owner.viewProj;
        pass.rays = owner.rays;
        pass.forward = owner.forward;
        pass.lights = owner.lights;
        pass.place = worldPlacementMatrix(owner.ownerCenter, owner.ownerRadius, player.center_, player.radius_, frame.placement);
        pass.placed = true;
    } else {
        const bool moves = frame.cameraMoves;
        CameraPose pose = cameraPoseAt(pass.scene, frame.beat, frame.time, pass.audio, moves);
        if (moves) {
            if (frame.cameraOrbit != 0.0f) {
                pose.yaw += frame.cameraOrbit * kSceneRadians;
            }
            if (frame.cameraTilt != 0.0f) {
                pose.pitch = std::clamp(pose.pitch + frame.cameraTilt * kSceneRadians, -kSceneMaxPitch, kSceneMaxPitch);
            }
            if (frame.cameraFov != 0.0f) {
                pose.fov = std::clamp(pose.fov + frame.cameraFov * kSceneRadians, 15.0f * kSceneRadians, 110.0f * kSceneRadians);
            }
        }
        float zoom = std::clamp(frame.scale, 0.2f, 4.0f);
        if (frame.editorCamera) {
            pose.yaw = frame.editYaw;
            pose.pitch = std::clamp(frame.editPitch, -1.5f, 1.5f);
            pose.distance = std::clamp(frame.editDistance, 0.05f, 20.0f);
            pose.roll = 0.0f;
            pose.move = frame.editMove;
            zoom = 1.0f;
        }
        const CameraView view = cameraView(pose, player.center_, player.radius_, zoom);
        const float aspect = static_cast<float>(target.width) / static_cast<float>(std::max(target.height, 1));
        const SceneDepthPlanes planes = sceneDepthPlanes(view.distance, player.radius_, length(pose.move));
        pass.rays.eye = view.eye;
        pass.rays.nearPlane = planes.nearPlane;
        pass.rays.farPlane = planes.farPlane;
        const float slope = std::tan(view.fov * 0.5f);
        pass.rays.forward = normalize(view.target - view.eye);
        const Vec3 side = normalize(cross(pass.rays.forward, view.up));
        pass.rays.right = side * (slope * aspect);
        pass.rays.up = cross(side, pass.rays.forward) * slope;
        pass.viewProj = perspective(view.fov, aspect, planes.nearPlane, planes.farPlane) * lookAt(view.eye, view.target, view.up);
        pass.forward = normalize(player.center_ - view.eye);
        pass.lights = makeLights(pass.scene, pass.audio, pass.layer);
        if (pass.shared && !worldPlacementIsIdentity(frame.placement)) {
            pass.place = worldPlacementMatrix(player.center_, player.radius_, player.center_, player.radius_, frame.placement);
            pass.placed = true;
        }
    }
    const float pulse = camera.authored || frame.steady ? 1.0f : 1.0f + 0.07f * frame.kick + 0.04f * frame.bass;
    pass.pivot = translation(player.center_) * scaling({pulse, pulse, pulse}) * translation(player.center_ * -1.0f);
    pass.placedPivot = pass.placed ? pass.place * pass.pivot : pass.pivot;
    pass.frustum = frustumFromViewProjection(pass.viewProj);
}

void SceneRenderer::chooseShadows(Pass& pass, const SceneQuality& quality) {
    Look& look = pass.look;
    const SceneLook& wanted = pass.scene.look;
    const float radius = std::max(pass.player.radius_, 1e-4f);
    const ShadowFilter filter = shadowFilter(std::min(clampShadowSize(wanted.shadow.size), quality.shadowSize), wanted.shadow.softness, quality.shadowReach);
    look.shadows.size = filter.size;
    look.shadows.reach = quality.shadowReach;
    look.shadows.spread = filter.spread;
    int suns = 0;
    int spots = 0;
    const float beams = pass.layer.beams;
    const size_t count = std::min(pass.scene.lights.size(), kSceneMaxLights);
    for (size_t i = 0; i < count; ++i) {
        const SceneLight& light = pass.scene.lights[i];
        const float* color = &pass.lights.colors[i * 3];
        const bool lit = color[0] > 0.0f || color[1] > 0.0f || color[2] > 0.0f;
        const float range = radius * kBeamReach;
        const bool wantsShadow = light.shadow && quality.shadows && shadow_.id != 0 && lit && (light.kind == LightKind::Directional ? suns < 1 : (light.kind == LightKind::Spot && spots < kShadowSpots));
        if (wantsShadow && look.shadows.count < kShadowMaps) {
            const size_t map = static_cast<size_t>(look.shadows.count);
            if (light.kind == LightKind::Directional) {
                const float reach = radius * 1.6f;
                look.shadows.views[map] = sunShadowView(light.position, transformPoint(pass.placedPivot, pass.player.center_), reach);
                look.shadows.texels[map] = 2.0f * reach / static_cast<float>(look.shadows.size);
                ++suns;
            } else {
                look.shadows.views[map] = spotShadowView(light.position, light.direction, light.angle, radius * 0.02f, range);
                look.shadows.texels[map] = 2.0f * std::tan((light.angle + 2.0f) * 0.5f * kSceneRadians) / static_cast<float>(look.shadows.size);
                ++spots;
            }
            pass.lights.cones[i * 2 + 1] = static_cast<float>(map);
            ++look.shadows.count;
        }
        if (light.kind == LightKind::Spot && light.beam > 0.0f && beams > 0.0f && quality.beams && lit && look.beams.size() < static_cast<size_t>(kSceneMaxBeams)) {
            SceneBeam beam;
            beam.position = light.position;
            beam.direction = normalize(light.direction);
            beam.range = range;
            beam.cone = spotCone(light.angle, light.softness);
            beam.map = static_cast<int>(pass.lights.cones[i * 2 + 1]);
            for (size_t c = 0; c < 3; ++c) {
                beam.color[c] = color[c] * light.beam * beams * kBeamDensity / radius * pass.lights.exposure;
            }
            look.beams.push_back(beam);
        }
    }
    look.beamSteps = quality.beamSteps;
}

void SceneRenderer::chooseLook(Pass& pass) {
    if (!lookReady()) {
        return;
    }
    Look& look = pass.look;
    bool special = pass.scene.shading != Shading::Pbr;
    bool mask = false;
    bool pictures = false;
    for (const SceneMaterial& material : pass.scene.materials) {
        special = special || material.shading != MaterialShading::Standard;
        mask = mask || material.alphaMode == AlphaMode::Mask;
        pictures = pictures || material.picture.source >= 0;
    }
    if (pass.member) {
        look = worldState_[static_cast<size_t>(pass.worldIndex)].look;
        look.extended = look.extended || pictures;
        return;
    }
    SceneQuality quality = sceneQualityOff();
    if (effects_ != SceneEffects::Off) {
        const int reduced = effects_ == SceneEffects::Reduced ? kSceneReducedLevel : 0;
        quality = sceneQualityAt(effects_ == SceneEffects::Full ? 0 : std::max(reduced, qualityLevel_));
    }
    const SceneLook& wanted = pass.scene.look;
    look.fog.shape = fogShape(layeredFog(wanted.fog, pass.layer), pass.player.radius_, pass.scene.floor);
    for (size_t c = 0; c < 3; ++c) {
        look.fog.light[c] = sceneFromDisplay(wanted.fog.color[c] + (pass.frame.colorA[c] - wanted.fog.color[c]) * pass.layer.fogColor);
    }
    look.sky = wanted.sky ? 1.0f : pass.layer.skyShown;
    chooseShadows(pass, quality);
    if (!post_.beamsReady()) {
        look.beams.clear();
    }
    const SceneGlow glow = layeredGlow(wanted.glow, pass.layer);
    look.glowStrength = glow.strength;
    look.glow = glow.enabled && quality.glow && post_.glowReady();
    look.glowThreshold = glow.threshold;
    look.glowRadius = glow.radius;
    look.light = look.glow || !look.beams.empty();
    look.weights = look.glow && (special || pictures || pass.shared);
    StageKey key;
    key.width = pass.target.width;
    key.height = pass.target.height;
    key.light = look.light;
    key.weights = look.weights;
    const int smooth = antialias_ >= 0 ? antialias_ : wanted.antialias;
    look.samples = affordableSamples(std::min(smooth, quality.samples), key);
    const bool foggy = look.fog.shape.density > 0.0f;
    const bool lit = look.shadows.count > 0 || pass.lights.spots > 0 || pass.lights.count > static_cast<int>(kScenePlainLights);
    look.extended = look.light || foggy || look.sky > 0.0f || lit || pictures || (look.samples > 0 && mask);
    if (smooth > 0 || look.extended) {
        lookFrame_ = frame_;
    }
    const bool sun = pass.scene.lights.empty() || std::any_of(pass.scene.lights.begin(), pass.scene.lights.end(), [](const SceneLight& light) { return light.kind == LightKind::Directional; });
    if (look.extended && !sun) {
        pass.lights.sunDir = normalize(pass.lights.sunDir);
        if (pass.lights.spots > 0) {
            pass.lights.sunColor = {0.0f, 0.0f, 0.0f};
        }
    }
}

bool SceneRenderer::makeRoomForStage(size_t bytes) {
    size_t held = 0;
    for (const std::unique_ptr<StageSlot>& slot : stages_) {
        held += slot->surface.extraBytes() + slot->surface.depthBytes();
    }
    while (!stages_.empty() && (stages_.size() >= kMaxStages || held + bytes > kStageHoldBytes)) {
        const auto oldest = std::min_element(stages_.begin(), stages_.end(), [](const auto& a, const auto& b) { return a->used < b->used; });
        if ((*oldest)->used == frame_) {
            return stages_.size() < kMaxStages;
        }
        held -= (*oldest)->surface.extraBytes() + (*oldest)->surface.depthBytes();
        stages_.erase(oldest);
    }
    return true;
}

SceneSurface* SceneRenderer::stageFor(const StageKey& key, int world, bool& refused) {
    StageSlot* found = nullptr;
    for (const std::unique_ptr<StageSlot>& slot : stages_) {
        const bool free = slot->world == world || slot->used != frame_;
        if (free && slot->surface.key() == key && (found == nullptr || slot->world == world)) {
            found = slot.get();
        }
    }
    if (found == nullptr) {
        if (!makeRoomForStage(stageBytes(key))) {
            return nullptr;
        }
        auto fresh = std::make_unique<StageSlot>();
        if (!fresh->surface.allocate(key)) {
            refused = true;
            return nullptr;
        }
        stages_.push_back(std::move(fresh));
        found = stages_.back().get();
    }
    found->world = world;
    found->used = frame_;
    return &found->surface;
}

bool SceneRenderer::openTarget(Pass& pass) {
    Look& look = pass.look;
    if (pass.member) {
        SceneSurface* stage = worldState_[static_cast<size_t>(pass.worldIndex)].surface;
        if (stage != nullptr) {
            pass.surface = stage;
            pass.surface->bindScene();
            return true;
        }
    } else if (look.samples > 0 || look.light) {
        StageKey key;
        key.width = pass.target.width;
        key.height = pass.target.height;
        key.light = look.light;
        key.deep = !look.light && pass.target.bytesPerPixel == 8;
        key.weights = look.weights;
        key.samples = look.samples;
        const int world = pass.shared ? pass.worldIndex + 1 : 0;
        bool refused = false;
        SceneSurface* stage = frame_ < stageRetry_ ? nullptr : stageFor(key, world, refused);
        while (stage == nullptr && refused && key.samples > 0) {
            key.samples = clampSamples(key.samples / 2);
            refused = false;
            stage = stageFor(key, world, refused);
        }
        if (stage != nullptr) {
            look.samples = key.samples;
            pass.surface = stage;
            pass.surface->bindScene();
            return true;
        }
        if (refused) {
            stageRetry_ = frame_ + kSceneRetryFrames;
            if (!stageTold_) {
                logLine("3D scenes are drawn without smooth edges and glow: the graphics card refused the picture buffers");
            }
            stageTold_ = true;
        }
        look.samples = 0;
        look.light = false;
        look.glow = false;
        look.weights = false;
        look.beams.clear();
    }
    SceneSurface& surface = pass.shared ? worlds_[static_cast<size_t>(pass.worldIndex)] : (pass.frame.editor ? editor_ : (pass.target.width >= 512 ? main_ : thumb_));
    if (!surface.attach(pass.target)) {
        return false;
    }
    if (pass.shared) {
        worldUsed_[static_cast<size_t>(pass.worldIndex)] = frame_;
    }
    pass.surface = &surface;
    return true;
}

void SceneRenderer::evaluate(Pass& pass) {
    for (const SceneText& text : pass.scene.texts) {
        const SceneTexts::Shape* shape = pass.player.texts_.replacement(text.mesh);
        if (shape == nullptr || text.mesh < 0 || text.mesh >= static_cast<int>(pass.player.meshes_.size())) {
            continue;
        }
        ScenePlayer::GpuMesh mesh = pass.player.meshes_[static_cast<size_t>(text.mesh)];
        mesh.vao = shape->vao;
        mesh.indexCount = shape->indexCount;
        mesh.vertexCount = shape->vertexCount;
        mesh.centre = shape->centre;
        mesh.radius = shape->radius;
        pass.letters.emplace_back(text.mesh, mesh);
    }
    pass.eval = evaluateSceneFull(pass.scene, pass.player.animation_, pass.frame.time, &pass.audio);
    if (!pass.eval.joints.empty()) {
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, jointTexture_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 4, static_cast<GLsizei>(pass.eval.joints.size()), GL_RGBA, GL_FLOAT, pass.eval.joints.data());
        glActiveTexture(GL_TEXTURE0);
    }
    skippedSkinned_ = pass.eval.skippedSkinned;
    if (pass.eval.skippedSkinned > 0 && !skipLogged_) {
        skipLogged_ = true;
        logLine("3D scene '" + pass.player.label() + "': " + std::to_string(pass.eval.skippedSkinned) + " animated figures were skipped because the limit of " + std::to_string(kSceneMaxJointsPerFrame) + " joints per frame was reached");
    }
}

SceneMaterial SceneRenderer::materialOf(const Pass& pass, const SceneInstance& instance, const ScenePlayer::GpuMesh& mesh) const {
    SceneMaterial material;
    const std::vector<SceneMaterial>& all = pass.scene.materials;
    if (mesh.material >= 0 && mesh.material < static_cast<int>(all.size())) {
        material = all[static_cast<size_t>(mesh.material)];
    }
    if (instance.materialOverride >= 0 && instance.materialOverride < static_cast<int>(all.size()) && (instance.overrideSlot < 0 || instance.overrideSlot == mesh.material)) {
        const SceneMaterial& replacement = all[static_cast<size_t>(instance.materialOverride)];
        material.shading = replacement.shading;
        material.shader = replacement.shader;
        material.values = replacement.values;
        material.wire = replacement.wire;
        if (replacement.picture.source >= 0) {
            material.picture = replacement.picture;
        }
    }
    return material;
}

const SceneRenderer::MaterialProgram* SceneRenderer::specialProgram(Pass& pass, const SceneMaterial& material) {
    const std::vector<SceneMaterialShader>& shaders = pass.scene.materialShaders;
    const bool glass = material.shading == MaterialShading::Glass;
    const bool custom = material.shading == MaterialShading::Custom && material.shader >= 0 && material.shader < static_cast<int>(shaders.size());
    if (!glass && !custom) {
        return nullptr;
    }
    std::optional<const MaterialProgram*>& chosen = pass.chosenPrograms[glass ? shaders.size() : static_cast<size_t>(material.shader)];
    if (!chosen && glass) {
        chosen = materialProgram(kGlassName, glassShaderText(), glassInfo_, pass.look.extended);
    } else if (!chosen) {
        const SceneMaterialShader& shader = shaders[static_cast<size_t>(material.shader)];
        chosen = materialProgram(shader.name, shader.text, shader.info, pass.look.extended);
    }
    return *chosen;
}

bool SceneRenderer::outsideView(const Pass& pass, const FrustumPlanes& frustum, const SceneInstance& instance, const ScenePlayer::GpuMesh& mesh) const {
    if (!culling_ || instance.skin >= 0 || instance.inflate != 0.0f || instance.ripple != 0.0f || instance.weightCount > 0) {
        return false;
    }
    const Mat4 model = pass.modelOf(instance);
    return !sphereMayBeVisible(frustum, transformPoint(model, mesh.centre), mesh.radius * largestAxisScale(model) * 1.02f + 1e-4f);
}

void SceneRenderer::bindGeometry(Pass& pass, const Program& q, const SceneInstance& instance, const ScenePlayer::GpuMesh& mesh, const Mat4& model) {
    const std::array<float, 9> normal = normalMatrix(model);
    glUniformMatrix4fv(q.model, 1, GL_FALSE, model.m.data());
    glUniformMatrix3fv(q.normalMat, 1, GL_FALSE, normal.data());
    glUniform1f(q.inflate, instance.inflate);
    glUniform1f(q.ripple, instance.ripple);
    glUniform1f(q.deformRadius, mesh.radius);
    const bool skinned = instance.skin >= 0 && mesh.skinned;
    glUniform1i(q.skinned, skinned ? 1 : 0);
    if (skinned) {
        glUniform1i(q.jointBase, instance.jointOffset);
    }
    int active = 0;
    int morphIndex[kSceneMaxActiveMorphs] = {};
    float morphWeight[kSceneMaxActiveMorphs] = {};
    if (mesh.morphTex && instance.weightCount > 0) {
        const size_t count = std::min(static_cast<size_t>(instance.weightCount), static_cast<size_t>(mesh.morphTargets));
        for (size_t t = 0; t < count; ++t) {
            const float w = pass.eval.weights[static_cast<size_t>(instance.weightOffset) + t];
            if (std::fabs(w) < 1e-4f) {
                continue;
            }
            size_t slot = static_cast<size_t>(active);
            if (active < static_cast<int>(kSceneMaxActiveMorphs)) {
                ++active;
            } else {
                slot = 0;
                for (size_t k = 1; k < kSceneMaxActiveMorphs; ++k) {
                    if (std::fabs(morphWeight[k]) < std::fabs(morphWeight[slot])) {
                        slot = k;
                    }
                }
                if (std::fabs(morphWeight[slot]) >= std::fabs(w)) {
                    continue;
                }
            }
            morphIndex[slot] = static_cast<int>(t);
            morphWeight[slot] = w;
        }
    }
    glUniform1i(q.morphCount, active);
    if (active > 0) {
        glUniform1i(q.morphVerts, mesh.vertexCount);
        glUniform1iv(q.morphIndex, static_cast<GLsizei>(kSceneMaxActiveMorphs), morphIndex);
        glUniform1fv(q.morphWeight, static_cast<GLsizei>(kSceneMaxActiveMorphs), morphWeight);
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, mesh.morphTex);
        glActiveTexture(GL_TEXTURE0);
    }
    glBindVertexArray(mesh.vao);
}

void SceneRenderer::drawMesh(Pass& pass, const ScenePlayer::GpuMesh& mesh, int cull) {
    if (mesh.indexCount <= 0) {
        return;
    }
    if (cull != pass.cullMode) {
        if (cull == 0) {
            glDisable(GL_CULL_FACE);
        } else {
            glEnable(GL_CULL_FACE);
            glCullFace(cull == 1 ? GL_BACK : GL_FRONT);
        }
        pass.cullMode = cull;
    }
    glDrawElements(GL_TRIANGLES, mesh.indexCount, GL_UNSIGNED_INT, nullptr);
}

void SceneRenderer::drawShadows(Pass& pass) {
    const Look& look = pass.look;
    if (pass.member || look.shadows.count == 0) {
        return;
    }
    SceneShadowMaps& maps = *pass.maps;
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_CLAMP);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 2.0f);
    glUseProgram(shadow_.id);
    glUniform1f(shadow_.time, pass.frame.time);
    pass.cullMode = 0;
    size_t triangles = 0;
    for (int map = 0; map < look.shadows.count; ++map) {
        maps.begin(map, look.shadows.size);
        const Mat4& view = look.shadows.views[static_cast<size_t>(map)];
        const FrustumPlanes frustum = frustumFromViewProjection(view);
        glUniformMatrix4fv(shadow_.viewProj, 1, GL_FALSE, view.m.data());
        for (const SceneInstance& instance : pass.eval.instances) {
            if (instance.mesh < 0 || instance.mesh >= static_cast<int>(pass.player.meshes_.size())) {
                continue;
            }
            const ScenePlayer::GpuMesh& mesh = pass.meshOf(instance);
            const SceneMaterial material = materialOf(pass, instance, mesh);
            const bool clear = material.shading == MaterialShading::Glass || material.wire > 0.0f || (material.alphaMode == AlphaMode::Blend && material.baseColor[3] < 0.98f);
            if (clear || outsideView(pass, frustum, instance, mesh)) {
                continue;
            }
            const size_t added = static_cast<size_t>(std::max(mesh.indexCount, 0)) / 3;
            if (triangles + added > kShadowMaxTriangles) {
                continue;
            }
            triangles += added;
            const GLuint texture = material.baseTexture >= 0 && material.baseTexture < static_cast<int>(pass.player.textures_.size()) ? pass.player.textures_[static_cast<size_t>(material.baseTexture)] : 0;
            const bool cut = material.alphaMode == AlphaMode::Mask && texture != 0;
            glUniform1f(shadow_.cutoff, cut ? material.alphaCutoff : -1.0f);
            glUniform4f(shadow_.base, material.baseColor[0], material.baseColor[1], material.baseColor[2], material.baseColor[3]);
            glUniform2f(shadow_.uvShift, instance.uvX, instance.uvY);
            glBindTexture(GL_TEXTURE_2D, cut ? texture : 0);
            bindGeometry(pass, shadow_, instance, mesh, pass.modelOf(instance));
            drawMesh(pass, mesh, 0);
        }
    }
    report_.shadowTriangles = triangles;
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDisable(GL_DEPTH_CLAMP);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void SceneRenderer::clearTarget(Pass& pass) {
    const SceneBackground& background = pass.scene.background;
    pass.surface->bindScene();
    glViewport(0, 0, pass.target.width, pass.target.height);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    std::array<float, 4> color{0.0f, 0.0f, 0.0f, 0.0f};
    if (!pass.alphaOutput) {
        color = {background.color[0], background.color[1], background.color[2], 1.0f};
        if (pass.look.light) {
            for (size_t c = 0; c < 3; ++c) {
                color[c] = sceneFromDisplay(color[c]);
            }
        }
    }
    glClearDepth(1.0);
    if (pass.surface->weights() != 0) {
        const float none[4] = {1.0f / kDisplayWhite, 0.0f, 0.0f, 0.0f};
        glClearBufferfv(GL_COLOR, 0, color.data());
        glClearBufferfv(GL_COLOR, 2, none);
        if (!pass.member) {
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        return;
    }
    glClearColor(color[0], color[1], color[2], color[3]);
    glClear(pass.member ? GL_COLOR_BUFFER_BIT : (GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT));
}

void SceneRenderer::useProgram(Pass& pass) {
    const Program& p = *pass.program;
    const SceneFrame& frame = pass.frame;
    const LightSetup& lights = pass.lights;
    const Vec3 eye = pass.rays.eye;
    glUseProgram(p.id);
    glUniformMatrix4fv(p.viewProj, 1, GL_FALSE, pass.viewProj.m.data());
    glUniform3f(p.camera, eye.x, eye.y, eye.z);
    glUniform1f(p.palette, pass.scene.paletteTint ? 1.0f : 0.0f);
    glUniform3f(p.colorA, frame.colorA[0], frame.colorA[1], frame.colorA[2]);
    glUniform3f(p.colorB, frame.colorB[0], frame.colorB[1], frame.colorB[2]);
    glUniform1f(p.rainbow, frame.rainbow ? 1.0f : 0.0f);
    glUniform1f(p.time, frame.time);
    glUniform1f(p.kick, frame.kick);
    glUniform1i(p.tex, 0);
    glActiveTexture(GL_TEXTURE0);
    if (pass.usePbr) {
        const GLsizei slots = static_cast<GLsizei>(pass.look.extended ? kSceneMaxLights : kScenePlainLights);
        glUniform1i(p.lightCount, std::min(lights.count, static_cast<int>(slots)));
        glUniform4fv(p.lightPos, slots, lights.positions.data());
        glUniform3fv(p.lightColor, slots, lights.colors.data());
        glUniform3f(p.skyTop, lights.skyTop[0], lights.skyTop[1], lights.skyTop[2]);
        glUniform3f(p.skyHorizon, lights.skyHorizon[0], lights.skyHorizon[1], lights.skyHorizon[2]);
        glUniform3f(p.skyGround, lights.skyGround[0], lights.skyGround[1], lights.skyGround[2]);
        glUniform1f(p.skyIntensity, lights.skyIntensity);
        glUniform3f(p.sunDir, lights.sunDir.x, lights.sunDir.y, lights.sunDir.z);
        glUniform3f(p.sunColor, lights.sunColor[0], lights.sunColor[1], lights.sunColor[2]);
        glUniform1f(p.exposure, lights.exposure);
        glUniform1i(p.texMr, 1);
        glUniform1i(p.texNormal, 2);
        glUniform1i(p.texEmissive, 3);
        if (pass.look.extended) {
            glUniform4fv(p.look.lightAim, slots, lights.aims.data());
            glUniform2fv(p.look.lightCone, slots, lights.cones.data());
            if (pass.maps != nullptr) {
                pass.maps->apply(p.look.shadow, pass.look.shadows, kShadowUnit);
            }
        }
    }
    if (pass.look.extended) {
        glUniform1i(p.look.hdr, pass.look.light ? 1 : 0);
        applyFog(p.look.fog, pass.look.fog, pass.look.fog.shape.density > 0.0f || pass.look.sky > 0.0f);
        glUniform1i(p.look.pictureUse, 0);
    }
    glUniform1i(p.jointTex, 4);
    glUniform1i(p.morphTex, 5);
}

void SceneRenderer::bindPicture(Pass& pass, const LookUniforms& uniforms, const SceneMaterial& material) {
    const MaterialPicture& wanted = material.picture;
    if (wanted.source < 0) {
        glUniform1i(uniforms.pictureUse, 0);
        return;
    }
    const size_t index = static_cast<size_t>(wanted.source);
    const ScenePicture picture = index < pass.frame.pictures.size() ? pass.frame.pictures[index] : ScenePicture{};
    const bool there = picture.texture != 0 && picture.width > 0 && picture.height > 0;
    glUniform1i(uniforms.pictureUse, static_cast<int>(wanted.use) | (there ? 0 : 4));
    glUniform4f(uniforms.pictureShape, there ? static_cast<float>(picture.width) / static_cast<float>(picture.height) : 1.0f, wanted.aspect, static_cast<float>(wanted.flip), static_cast<float>(static_cast<int>(wanted.fit)));
    glUniform1f(uniforms.pictureLight, wanted.light);
    glActiveTexture(GL_TEXTURE0 + kPictureUnit);
    glBindTexture(GL_TEXTURE_2D, there ? picture.texture : 0);
    glActiveTexture(GL_TEXTURE0);
    ++(there ? report_.pictures : report_.missingPictures);
}

void SceneRenderer::drawInstance(Pass& pass, const SceneInstance& instance, int step) {
    const Program& p = *pass.program;
    const ScenePlayer& player = pass.player;
    const ScenePlayer::GpuMesh& mesh = pass.meshOf(instance);
    const Mat4 model = pass.modelOf(instance);
    const SceneMaterial material = materialOf(pass, instance, mesh);
    const bool blended = material.alphaMode == AlphaMode::Blend && step == 1;
    const auto textureOf = [&](int index) -> GLuint { return index >= 0 && index < static_cast<int>(player.textures_.size()) ? player.textures_[static_cast<size_t>(index)] : 0; };
    glUniform1i(p.split, step == 2 ? 1 : (step == 1 && material.alphaMode == AlphaMode::Blend ? 2 : 0));
    glUniform4f(p.base, material.baseColor[0], material.baseColor[1], material.baseColor[2], material.baseColor[3]);
    const GLuint baseTexture = textureOf(material.baseTexture);
    const bool softMask = pass.look.extended && pass.look.samples > 0 && material.alphaMode == AlphaMode::Mask;
    if (pass.usePbr) {
        const GLuint mrTexture = textureOf(material.metallicRoughnessTexture);
        const GLuint normalTexture = textureOf(material.normalTexture);
        const GLuint emissiveTexture = textureOf(material.emissiveTexture);
        int flags = 0;
        flags |= baseTexture ? 1 : 0;
        flags |= baseTexture && material.baseTexture < static_cast<int>(player.premultiplied_.size()) && player.premultiplied_[static_cast<size_t>(material.baseTexture)] ? 64 : 0;
        flags |= mrTexture ? 2 : 0;
        flags |= normalTexture ? 4 : 0;
        flags |= emissiveTexture ? 8 : 0;
        flags |= material.alphaMode == AlphaMode::Mask ? 16 : 0;
        flags |= blended ? 32 : 0;
        flags |= softMask ? 128 : 0;
        glUniform1i(p.flags, flags);
        glUniform1f(p.metal, material.metallic);
        glUniform1f(p.rough, material.roughness);
        glUniform4f(p.emissive, material.emissive[0], material.emissive[1], material.emissive[2], material.emissiveStrength);
        glUniform1f(p.boost, instance.emissive);
        glUniform1f(p.cutoff, material.alphaCutoff);
        glUniform1f(p.normalScale, material.normalScale);
        glUniform1f(p.follow, material.followPalette ? 1.0f : 0.0f);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, mrTexture);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, normalTexture);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, emissiveTexture);
        glActiveTexture(GL_TEXTURE0);
        glUniform1f(p.hue, instance.hue);
        glUniform1f(p.roughAdd, instance.roughness);
        glUniform2f(p.uvShift, instance.uvX, instance.uvY);
        if (pass.look.extended) {
            bindPicture(pass, p.look, material);
        }
    } else {
        glUniform1i(p.hasTex, baseTexture ? 1 : 0);
        glUniform1i(p.blend, blended ? 1 : 0);
    }
    glBindTexture(GL_TEXTURE_2D, baseTexture);
    bindGeometry(pass, p, instance, mesh, model);
    if (softMask) {
        glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
        glEnable(GL_SAMPLE_ALPHA_TO_ONE);
    }
    if (material.wire > 0.0f) {
        glLineWidth(std::clamp(material.wire * static_cast<float>(pass.target.height) / 1080.0f, 1.0f, widestLine_));
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        drawMesh(pass, mesh, 0);
        glPolygonMode(GL_FRONT_AND_BACK, pass.wire ? GL_LINE : GL_FILL);
        glLineWidth(1.0f);
    } else if (step != 1) {
        drawMesh(pass, mesh, material.doubleSided ? 0 : 1);
    } else {
        if (material.doubleSided) {
            drawMesh(pass, mesh, 2);
        }
        drawMesh(pass, mesh, 1);
    }
    if (softMask) {
        glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
        glDisable(GL_SAMPLE_ALPHA_TO_ONE);
    }
}

void SceneRenderer::drawSolid(Pass& pass) {
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    pass.cullMode = 1;
    if (pass.wire) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    }
    drawnInstances_ = 0;
    culledInstances_ = 0;
    const std::vector<SceneInstance>& instances = pass.eval.instances;
    for (size_t i = 0; i < instances.size(); ++i) {
        const SceneInstance& instance = instances[i];
        if (instance.mesh < 0 || instance.mesh >= static_cast<int>(pass.player.meshes_.size())) {
            continue;
        }
        const ScenePlayer::GpuMesh& mesh = pass.meshOf(instance);
        if (outsideView(pass, pass.frustum, instance, mesh)) {
            ++culledInstances_;
            continue;
        }
        ++drawnInstances_;
        const SceneMaterial material = materialOf(pass, instance, mesh);
        if (material.shading != MaterialShading::Standard) {
            const MaterialProgram* program = specialProgram(pass, material);
            if (program != nullptr) {
                const Vec3 centre = transformPoint(pass.placedPivot * instance.world, mesh.centre);
                pass.specials.push_back({i, program, dot(centre - pass.rays.eye, pass.forward)});
                continue;
            }
            ++materialFallbacks_;
        }
        if (material.alphaMode == AlphaMode::Blend) {
            const Mat4 instanceWorld = pass.placedPivot * instance.world;
            Vec3 centre = transformPoint(instanceWorld, mesh.centre);
            if (instance.skin >= 0 && instance.jointCount > 0) {
                Vec3 sum{0.0f, 0.0f, 0.0f};
                for (int k = 0; k < instance.jointCount; ++k) {
                    sum = sum + transformPoint(pass.placedPivot * pass.eval.joints[static_cast<size_t>(instance.jointOffset + k)], mesh.centre);
                }
                centre = sum * (1.0f / static_cast<float>(instance.jointCount));
            }
            if (material.baseColor[3] >= 0.98f) {
                drawInstance(pass, instance, 2);
            }
            TranslucentItem item;
            item.centre = centre;
            item.radius = mesh.radius * largestAxisScale(instanceWorld);
            item.key = translucentKey({static_cast<float>(mesh.vertexCount), static_cast<float>(mesh.indexCount), material.baseColor[0], material.baseColor[1], material.baseColor[2], material.baseColor[3], material.metallic, material.roughness, material.emissive[0], material.emissive[1], material.emissive[2], material.emissiveStrength, material.doubleSided ? 1.0f : 0.0f, material.baseTexture >= 0 ? 1.0f : 0.0f, mesh.skinned ? 1.0f : 0.0f});
            pass.blendInstances.push_back(i);
            pass.blendItems.push_back(item);
            continue;
        }
        drawInstance(pass, instance, 0);
    }
}

void SceneRenderer::drawSky(Pass& pass) {
    const bool foggy = pass.look.fog.shape.density > 0.0f;
    if (pass.member || pass.alphaOutput || sky_.id == 0 || !(pass.look.sky > 0.0f || foggy)) {
        return;
    }
    const LightSetup& lights = pass.lights;
    if (pass.wire) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glUseProgram(sky_.id);
    glUniform3f(sky_.camera, pass.rays.eye.x, pass.rays.eye.y, pass.rays.eye.z);
    glUniform3f(sky_.forward, pass.rays.forward.x, pass.rays.forward.y, pass.rays.forward.z);
    glUniform3f(sky_.right, pass.rays.right.x, pass.rays.right.y, pass.rays.right.z);
    glUniform3f(sky_.up, pass.rays.up.x, pass.rays.up.y, pass.rays.up.z);
    glUniform2f(sky_.pixelSize, 1.0f / static_cast<float>(std::max(pass.target.width, 1)), 1.0f / static_cast<float>(std::max(pass.target.height, 1)));
    glUniform3f(sky_.skyTop, lights.skyTop[0], lights.skyTop[1], lights.skyTop[2]);
    glUniform3f(sky_.skyHorizon, lights.skyHorizon[0], lights.skyHorizon[1], lights.skyHorizon[2]);
    glUniform3f(sky_.skyGround, lights.skyGround[0], lights.skyGround[1], lights.skyGround[2]);
    glUniform1f(sky_.skyIntensity, lights.skyIntensity);
    glUniform3f(sky_.sunDir, lights.sunDir.x, lights.sunDir.y, lights.sunDir.z);
    glUniform3f(sky_.sunColor, lights.sunColor[0], lights.sunColor[1], lights.sunColor[2]);
    glUniform1f(sky_.exposure, lights.exposure);
    glUniform1f(sky_.shown, pass.look.sky);
    const std::array<float, 3>& plain = pass.scene.background.color;
    glUniform3f(sky_.plain, sceneFromDisplay(plain[0]), sceneFromDisplay(plain[1]), sceneFromDisplay(plain[2]));
    glUniform1i(sky_.hdr, pass.look.light ? 1 : 0);
    applyFog(sky_.fog, pass.look.fog, true);
    const std::array<float, 3>& fog = pass.look.fog.light;
    glUniform4f(sky_.fog.color, fog[0], fog[1], fog[2], pass.player.radius_);
    glBindVertexArray(scaleVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    pass.cullMode = 1;
    if (pass.wire) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    }
    glUseProgram(pass.program->id);
}

void SceneRenderer::drawSpecials(Pass& pass) {
    if (pass.specials.empty()) {
        return;
    }
    const SceneFrame& frame = pass.frame;
    const RenderTarget& target = pass.target;
    const ScenePlayer& player = pass.player;
    const LightSetup& lights = pass.lights;
    SceneSurface& surface = *pass.surface;
    std::vector<Special>& specials = pass.specials;
    std::stable_sort(specials.begin(), specials.end(), [](const Special& a, const Special& b) { return a.depth > b.depth; });
    bool wantsBackground = false;
    for (const Special& special : specials) {
        wantsBackground = wantsBackground || special.program->background;
    }
    bool ownReady = false;
    if (wantsBackground && surface.prepareCopy(frame_)) {
        if (pass.look.light) {
            if (pass.wire) {
                glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            }
            ComposeSetup setup;
            setup.fbo = surface.copyFbo();
            setup.width = surface.width();
            setup.height = surface.height();
            setup.alpha = pass.alphaOutput;
            setup.dither = false;
            post_.compose(surface, setup);
            surface.bindScene();
            glEnable(GL_DEPTH_TEST);
            glEnable(GL_CULL_FACE);
            glCullFace(GL_BACK);
            pass.cullMode = 1;
            if (pass.wire) {
                glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            }
        } else {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, surface.fbo());
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, surface.copyFbo());
            glBlitFramebuffer(0, 0, surface.width(), surface.height(), 0, 0, surface.width(), surface.height(), GL_COLOR_BUFFER_BIT, GL_NEAREST);
            surface.bindScene();
        }
        ownReady = true;
    }
    lastSnapshot_ = ownReady;
    lastBackdropUsed_ = wantsBackground && frame.backdrop != 0;
    const Vec3 eye = pass.rays.eye;
    const float audioValues[] = {frame.bass, frame.mid, frame.high, frame.level, frame.kick, frame.beatPulse};
    const auto textureOf = [&](int index) -> GLuint { return index >= 0 && index < static_cast<int>(player.textures_.size()) ? player.textures_[static_cast<size_t>(index)] : 0; };
    const MaterialProgram* bound = nullptr;
    for (const Special& special : specials) {
        const SceneInstance& instance = pass.eval.instances[special.instance];
        const ScenePlayer::GpuMesh& mesh = pass.meshOf(instance);
        const MaterialProgram& m = *special.program;
        const Program& q = m.base;
        if (bound != &m) {
            glUseProgram(q.id);
            glUniformMatrix4fv(q.viewProj, 1, GL_FALSE, pass.viewProj.m.data());
            glUniform3f(q.camera, eye.x, eye.y, eye.z);
            glUniform1f(q.time, frame.time);
            glUniform1f(q.kick, frame.kick);
            glUniform1f(m.beat, static_cast<float>(std::fmod(std::isfinite(frame.beat) ? frame.beat : 0.0, 1024.0)));
            glUniform1f(m.bpm, frame.bpm);
            glUniform1f(m.bass, audioValues[0]);
            glUniform1f(m.mid, audioValues[1]);
            glUniform1f(m.high, audioValues[2]);
            glUniform1f(m.level, audioValues[3]);
            glUniform1f(m.beatPulse, audioValues[5]);
            glUniform2f(m.screenSize, static_cast<float>(target.width), static_cast<float>(target.height));
            glUniform2f(m.pixelSize, 1.0f / static_cast<float>(std::max(target.width, 1)), 1.0f / static_cast<float>(std::max(target.height, 1)));
            glUniform3f(q.skyTop, lights.skyTop[0], lights.skyTop[1], lights.skyTop[2]);
            glUniform3f(q.skyHorizon, lights.skyHorizon[0], lights.skyHorizon[1], lights.skyHorizon[2]);
            glUniform3f(q.skyGround, lights.skyGround[0], lights.skyGround[1], lights.skyGround[2]);
            glUniform1f(q.skyIntensity, lights.skyIntensity);
            glUniform3f(q.sunDir, lights.sunDir.x, lights.sunDir.y, lights.sunDir.z);
            glUniform3f(q.sunColor, lights.sunColor[0], lights.sunColor[1], lights.sunColor[2]);
            glUniform1i(m.hasBackdrop, frame.backdrop != 0 ? 1 : 0);
            glUniform1i(m.backdropLinear, frame.backdropLinear ? 1 : 0);
            glUniform1i(m.hasOwn, ownReady ? 1 : 0);
            glUniform1i(m.blendMode, static_cast<int>(m.blend));
            if (pass.look.extended) {
                glUniform1i(q.look.hdr, pass.look.light ? 1 : 0);
                applyFog(q.look.fog, pass.look.fog, pass.look.fog.shape.density > 0.0f || pass.look.sky > 0.0f);
            }
            glActiveTexture(GL_TEXTURE6);
            glBindTexture(GL_TEXTURE_2D, frame.backdrop);
            glActiveTexture(GL_TEXTURE7);
            glBindTexture(GL_TEXTURE_2D, ownReady ? surface.copyTexture() : 0);
            glActiveTexture(GL_TEXTURE0);
            if (m.blend == MaterialBlend::Alpha) {
                glEnable(GL_BLEND);
                if (pass.alphaOutput) {
                    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
                } else {
                    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
                }
                glDepthMask(GL_FALSE);
                glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            } else {
                glDisable(GL_BLEND);
                glDepthMask(GL_TRUE);
                glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, m.blend == MaterialBlend::Opaque || pass.alphaOutput ? GL_TRUE : GL_FALSE);
            }
            bound = &m;
        }
        const Mat4 model = pass.modelOf(instance);
        const SceneMaterial material = materialOf(pass, instance, mesh);
        MaterialValues values = material.values;
        if (material.shading == MaterialShading::Glass) {
            const auto slot = [&](GlassSlot s) -> float& { return values[static_cast<size_t>(s) * 4]; };
            slot(GlassSlot::Refraction) = std::clamp((slot(GlassSlot::Refraction) + instance.refraction) * std::clamp(frame.glassRefraction, 0.0f, 2.0f), 0.0f, 2.0f * kGlassMaxRefraction);
            slot(GlassSlot::Dispersion) = std::clamp((slot(GlassSlot::Dispersion) + instance.dispersion) * std::clamp(frame.glassDispersion, 0.0f, 2.0f), 0.0f, 1.0f);
            slot(GlassSlot::Fresnel) = std::clamp(slot(GlassSlot::Fresnel) + instance.fresnel, 0.0f, 1.0f);
            slot(GlassSlot::Blur) = std::clamp(slot(GlassSlot::Blur) + instance.roughness, 0.0f, 1.0f);
            const float strength = std::clamp(1.0f + instance.tint, 0.0f, 2.0f);
            for (size_t c = 0; c < 3; ++c) {
                float& tint = values[static_cast<size_t>(GlassSlot::Tint) * 4 + c];
                tint = std::clamp(1.0f + (tint - 1.0f) * strength, 0.0f, 1.0f);
            }
        } else if (material.shader >= 0 && material.shader < static_cast<int>(pass.scene.materialShaders.size())) {
            const MaterialShaderInfo& info = pass.scene.materialShaders[static_cast<size_t>(material.shader)].info;
            const float mods[2] = {instance.shaderA, instance.shaderB};
            for (size_t k = 0; k < 2 && k < info.params.size(); ++k) {
                if (mods[k] != 0.0f) {
                    const MaterialParam& param = info.params[k];
                    values[k * 4] = clampParamValue(param, values[k * 4] + mods[k] * (param.kind == MaterialParamKind::Color ? 1.0f : param.high - param.low));
                }
            }
        }
        glUniform4fv(m.params, kMaterialMaxParams, values.data());
        glUniform4f(m.baseColor, material.baseColor[0], material.baseColor[1], material.baseColor[2], material.baseColor[3]);
        const GLuint baseTexture = textureOf(material.baseTexture);
        const GLuint normalTexture = textureOf(material.normalTexture);
        const GLuint emissiveTexture = textureOf(material.emissiveTexture);
        glUniform1i(m.hasBaseTex, baseTexture ? 1 : 0);
        glUniform1i(m.hasNormalTex, normalTexture ? 1 : 0);
        glUniform1i(m.hasEmissiveTex, emissiveTexture ? 1 : 0);
        glUniform1f(q.normalScale, material.normalScale);
        glUniform3f(m.emissiveColor, material.emissive[0] * material.emissiveStrength, material.emissive[1] * material.emissiveStrength, material.emissive[2] * material.emissiveStrength);
        glUniform1f(m.objectRadius, mesh.radius * largestAxisScale(model));
        const Vec3 centre = transformPoint(model, mesh.centre);
        glUniform3f(m.objectCenter, centre.x, centre.y, centre.z);
        if (pass.look.extended) {
            bindPicture(pass, q.look, material);
        }
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, normalTexture);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, emissiveTexture);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, baseTexture);
        bindGeometry(pass, q, instance, mesh, model);
        if (material.doubleSided) {
            drawMesh(pass, mesh, 2);
        }
        drawMesh(pass, mesh, 1);
    }
    materialDraws_ = specials.size();
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    for (const GLenum unit : {GL_TEXTURE7, GL_TEXTURE6}) {
        glActiveTexture(unit);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(pass.program->id);
}

void SceneRenderer::drawTranslucent(Pass& pass) {
    const Program& p = *pass.program;
    const TranslucentOrder wanted = pass.scene.translucency;
    blendedDraws_ = pass.blendItems.size();
    report_.requested = wanted;
    report_.used = wanted;
    report_.translucent = pass.blendItems.size();
    if (pass.blendItems.empty()) {
        return;
    }
    SceneSurface& surface = *pass.surface;
    bool weighted = false;
    if (wanted == TranslucentOrder::Weighted && resolveProgram_ && !weightedFailed_) {
        weighted = surface.prepareWeighted(frame_);
        if (!weighted) {
            logLine("3D weighted blending is not available on this graphics card (float render targets are incomplete), translucent objects are sorted instead");
            weightedFailed_ = true;
        }
    }
    if (weighted) {
        glBindFramebuffer(GL_FRAMEBUFFER, surface.weightedFbo());
        const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        glClearBufferfv(GL_COLOR, 0, zero);
        glClearBufferfv(GL_COLOR, 1, zero);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glDepthMask(GL_FALSE);
        glUniform1i(p.oit, 1);
        glUniform2f(p.oitRange, pass.rays.nearPlane, pass.rays.farPlane);
        for (const size_t entry : pass.blendInstances) {
            drawInstance(pass, pass.eval.instances[entry], 1);
        }
        glUniform1i(p.oit, 0);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        if (pass.wire) {
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }
        resolveWeighted(surface, pass.alphaOutput, surface.own());
        return;
    }
    if (wanted == TranslucentOrder::Weighted) {
        report_.used = TranslucentOrder::Stable;
    }
    TranslucentView orderView;
    orderView.eye = pass.rays.eye;
    orderView.axis = pass.forward;
    orderView.scale = report_.sceneScale;
    const std::vector<size_t> drawOrder = sortTranslucent(pass.blendItems, orderView, wanted == TranslucentOrder::Sorted ? TranslucentOrder::Sorted : TranslucentOrder::Stable);
    glEnable(GL_BLEND);
    if (pass.alphaOutput) {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    }
    glDepthMask(GL_FALSE);
    for (const size_t entry : drawOrder) {
        drawInstance(pass, pass.eval.instances[pass.blendInstances[entry]], 1);
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void SceneRenderer::closeTarget(Pass& pass) {
    SceneSurface& surface = *pass.surface;
    if (pass.wire) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
    if (!surface.own()) {
        return;
    }
    const Look& look = pass.look;
    if (!look.light) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, surface.fbo());
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, pass.target.fbo);
        glBlitFramebuffer(0, 0, surface.width(), surface.height(), 0, 0, surface.width(), surface.height(), GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, pass.target.fbo);
        return;
    }
    ComposeSetup setup;
    setup.fbo = pass.target.fbo;
    setup.width = pass.target.width;
    setup.height = pass.target.height;
    setup.alpha = pass.alphaOutput;
    setup.coveredOnly = pass.member;
    setup.nearPlane = pass.rays.nearPlane;
    setup.farPlane = pass.rays.farPlane;
    if (!look.beams.empty() && pass.maps != nullptr) {
        const GLuint depth = surface.readableDepth(frame_);
        if (post_.drawBeams(surface, depth, pass.rays, look.beams, *pass.maps, look.shadows, look.fog, look.beamSteps, frame_)) {
            setup.depth = depth;
            setup.beams = surface.beam(0).texture;
            setup.beamWidth = surface.beam(0).width;
            setup.beamHeight = surface.beam(0).height;
            report_.beams = static_cast<int>(look.beams.size());
        }
    }
    if (look.glow) {
        setup.glow = post_.drawGlow(surface, look.glowThreshold, look.glowRadius, frame_);
        setup.glowStrength = look.glowStrength;
        report_.glow = setup.glow != 0;
    }
    post_.compose(surface, setup);
}

void SceneRenderer::drawDepthPicture(Pass& pass) {
    const GLuint depth = pass.surface->readableDepth(frame_);
    const Vec3 middle = transformPoint(pass.placedPivot, pass.player.center_);
    const float distance = dot(middle - pass.rays.eye, pass.rays.forward);
    const float reach = std::max(pass.player.radius_ * largestAxisScale(pass.placedPivot), 1e-4f);
    depthPicture_ = post_.drawNearness(depth, pass.target.width, pass.target.height, pass.rays, std::max(distance - reach, pass.rays.nearPlane), distance + reach, frame_);
    glBindFramebuffer(GL_FRAMEBUFFER, pass.target.fbo);
    glViewport(0, 0, pass.target.width, pass.target.height);
}

void SceneRenderer::draw(const ScenePlayer& player, const SceneFrame& frame, const RenderTarget& target) {
    depthPicture_ = 0;
    if (!classic_.id || player.state() != SceneState::Ready || !target.texture) {
        return;
    }
    materialDraws_ = 0;
    materialFallbacks_ = 0;
    lastBackdropUsed_ = false;
    lastSnapshot_ = false;
    Pass pass(player, frame, target);
    pass.usePbr = pass.scene.shading == Shading::Pbr && pbr_.id != 0;
    pass.wire = frame.editor && frame.wireframe;
    pass.transparent = pass.scene.background.transparent && !frame.solidBackground;
    pass.layer = frame.look;
    clampLayerLook(pass.layer);
    chooseWorld(pass);
    pass.alphaOutput = pass.transparent || pass.member;
    lastShared_ = pass.shared;
    lastAlpha_ = pass.alphaOutput;
    setView(pass);
    chooseLook(pass);
    if (!openTarget(pass)) {
        return;
    }
    report_ = DrawReport{};
    report_.eye = pass.rays.eye;
    report_.axis = pass.forward;
    report_.nearPlane = pass.rays.nearPlane;
    report_.farPlane = pass.rays.farPlane;
    report_.sceneScale = player.radius_ * largestAxisScale(pass.placedPivot);
    report_.samples = pass.look.samples;
    report_.sceneLight = pass.look.light;
    report_.extended = pass.look.extended;
    report_.fog = pass.look.fog.shape.density > 0.0f;
    report_.sky = pass.look.sky > 0.0f;
    report_.lights = pass.lights.count;
    evaluate(pass);
    if (pass.look.shadows.count > 0 || !pass.look.beams.empty()) {
        pass.maps = &shadowMaps_[static_cast<size_t>(pass.worldIndex + 1)];
        if (pass.look.shadows.count > 0 && !pass.member && !pass.maps->prepare(pass.look.shadows.count, pass.look.shadows.size, frame_)) {
            pass.look.shadows.count = 0;
            for (size_t i = 0; i < kSceneMaxLights; ++i) {
                pass.lights.cones[i * 2 + 1] = -1.0f;
            }
            for (SceneBeam& beam : pass.look.beams) {
                beam.map = -1;
            }
        }
        drawShadows(pass);
        report_.shadows = pass.look.shadows.count;
        report_.shadowSize = pass.look.shadows.count > 0 ? pass.look.shadows.size : 0;
    }
    if (pass.worldOwner) {
        WorldState& state = worldState_[static_cast<size_t>(pass.worldIndex)];
        state.viewProj = pass.viewProj;
        state.rays = pass.rays;
        state.forward = pass.forward;
        state.ownerCenter = player.center_;
        state.ownerRadius = player.radius_;
        state.lights = pass.lights;
        state.look = pass.look;
        state.surface = pass.surface->own() ? pass.surface : nullptr;
        state.width = target.width;
        state.height = target.height;
        state.valid = true;
    }
    if (frame.editor && !pass.member) {
        lastEditorViewProj_ = pass.viewProj;
        lastEditorCenter_ = player.center_;
        lastEditorRadius_ = player.radius_;
        lastEditorValid_ = true;
    }
    pass.program = pass.usePbr ? (pass.look.extended ? &pbrLook_ : &pbr_) : (pass.look.extended ? &classicLook_ : &classic_);
    clearTarget(pass);
    useProgram(pass);
    drawSolid(pass);
    drawSky(pass);
    drawSpecials(pass);
    drawTranslucent(pass);
    closeTarget(pass);
    if (frame.wantsDepth) {
        drawDepthPicture(pass);
    }
    const float sceneOpacity = frame.solidBackground ? 1.0f : std::clamp(pass.scene.background.opacity, 0.0f, 1.0f);
    if (sceneOpacity < 0.999f) {
        scaleOutput(sceneOpacity);
    }
    glBindVertexArray(0);
    if (pass.look.extended) {
        glActiveTexture(GL_TEXTURE0 + kPictureUnit);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0 + kShadowUnit);
        glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    }
    for (const GLenum unit : {GL_TEXTURE5, GL_TEXTURE4}) {
        glActiveTexture(unit);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    if (pass.usePbr) {
        for (const GLenum unit : {GL_TEXTURE3, GL_TEXTURE2, GL_TEXTURE1}) {
            glActiveTexture(unit);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

}
