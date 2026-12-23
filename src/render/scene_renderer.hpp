#pragma once

#include "render/scene_player.hpp"
#include "render/scene_post.hpp"
#include "render/scene_shadows.hpp"
#include "render/scene_targets.hpp"

#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

struct DrawReport {
    Vec3 eye;
    Vec3 axis{0.0f, 0.0f, -1.0f};
    float nearPlane = 0.0f;
    float farPlane = 0.0f;
    float sceneScale = 1.0f;
    TranslucentOrder requested = TranslucentOrder::Sorted;
    TranslucentOrder used = TranslucentOrder::Sorted;
    size_t translucent = 0;
    int samples = 0;
    bool sceneLight = false;
    bool extended = false;
    bool glow = false;
    bool fog = false;
    bool sky = false;
    int lights = 0;
    int shadows = 0;
    int shadowSize = 0;
    size_t shadowTriangles = 0;
    int beams = 0;
    int pictures = 0;
    int missingPictures = 0;
};

class SceneRenderer {
public:
    bool init();
    void shutdown();
    bool ready() const { return classic_.id != 0; }
    bool pbrReady() const { return pbr_.id != 0; }
    bool lookReady() const { return classicLook_.id != 0 && pbrLook_.id != 0 && post_.ready(); }
    size_t depthBytes() const;
    void draw(const ScenePlayer& player, const SceneFrame& frame, const RenderTarget& target);
    void beginFrame();
    void resetWorlds();
    void setCulling(bool on) { culling_ = on; }
    void setEffects(SceneEffects effects) { effects_ = effects; }
    SceneEffects effects() const { return effects_; }
    void setAntialias(int samples) { antialias_ = samples < 0 ? -1 : clampSamples(samples); }
    void setQualityLevel(int level) { qualityLevel_ = std::clamp(level, 0, kSceneQualityLevels - 1); }
    int qualityLevel() const { return qualityLevel_; }
    GLuint depthPicture() const { return depthPicture_; }
    bool looksInUse() const { return lookFrame_ + 2 >= frame_ && lookFrame_ != 0; }
    size_t skippedSkinned() const { return skippedSkinned_; }
    const Mat4& lastEditorViewProj() const { return lastEditorViewProj_; }
    Vec3 lastEditorCenter() const { return lastEditorCenter_; }
    float lastEditorRadius() const { return lastEditorRadius_; }
    bool lastEditorValid() const { return lastEditorValid_; }
    size_t blendedDraws() const { return blendedDraws_; }
    size_t drawnInstances() const { return drawnInstances_; }
    size_t culledInstances() const { return culledInstances_; }
    bool lastDrawShared() const { return lastShared_; }
    bool lastDrawAlpha() const { return lastAlpha_; }
    const DrawReport& lastDraw() const { return report_; }
    bool weightedAvailable() const { return resolveProgram_ != 0 && !weightedFailed_; }
    void allowWeighted(bool allowed) { weightedFailed_ = !allowed; }
    size_t weightedBytes() const;
    size_t worldDepthBytes() const;
    size_t snapshotBytes() const;
    size_t lookBytes() const;
    size_t targetBytes() const { return weightedBytes() + snapshotBytes() + lookBytes(); }
    std::string checkMaterialShader(const std::string& text);
    void setBackgroundPrograms(bool on) { backgroundPrograms_ = on; }
    bool materialsReady(const ScenePlayer& player);
    std::string materialShaderError(const std::string& name) const;
    size_t materialDraws() const { return materialDraws_; }
    size_t materialFallbacks() const { return materialFallbacks_; }
    bool lastBackdropUsed() const { return lastBackdropUsed_; }
    bool lastSnapshotTaken() const { return lastSnapshot_; }
    size_t materialProgramCount() const { return materialPrograms_.size(); }
    size_t materialBuilds() const { return materialBuilds_; }

private:
    Mat4 lastEditorViewProj_;
    Vec3 lastEditorCenter_;
    float lastEditorRadius_ = 1.0f;
    bool lastEditorValid_ = false;

    struct LookUniforms {
        GLint hdr = -1;
        FogUniforms fog;
        GLint lightAim = -1;
        GLint lightCone = -1;
        ShadowUniforms shadow;
        GLint pictureTex = -1;
        GLint pictureUse = -1;
        GLint pictureShape = -1;
        GLint pictureLight = -1;
    };

    struct Program {
        GLuint id = 0;
        GLint viewProj = -1;
        GLint model = -1;
        GLint normalMat = -1;
        GLint base = -1;
        GLint hasTex = -1;
        GLint tex = -1;
        GLint camera = -1;
        GLint palette = -1;
        GLint colorA = -1;
        GLint colorB = -1;
        GLint rainbow = -1;
        GLint time = -1;
        GLint kick = -1;
        GLint hue = -1;
        GLint roughAdd = -1;
        GLint uvShift = -1;
        GLint inflate = -1;
        GLint ripple = -1;
        GLint deformRadius = -1;
        GLint metal = -1;
        GLint rough = -1;
        GLint emissive = -1;
        GLint boost = -1;
        GLint flags = -1;
        GLint cutoff = -1;
        GLint normalScale = -1;
        GLint texMr = -1;
        GLint texNormal = -1;
        GLint texEmissive = -1;
        GLint follow = -1;
        GLint lightCount = -1;
        GLint lightPos = -1;
        GLint lightColor = -1;
        GLint skyTop = -1;
        GLint skyHorizon = -1;
        GLint skyGround = -1;
        GLint skyIntensity = -1;
        GLint sunDir = -1;
        GLint sunColor = -1;
        GLint exposure = -1;
        GLint blend = -1;
        GLint split = -1;
        GLint oit = -1;
        GLint oitRange = -1;
        GLint skinned = -1;
        GLint jointTex = -1;
        GLint jointBase = -1;
        GLint morphCount = -1;
        GLint morphVerts = -1;
        GLint morphTex = -1;
        GLint morphIndex = -1;
        GLint morphWeight = -1;
        LookUniforms look;
    };

    struct MaterialProgram {
        Program base;
        GLint params = -1;
        GLint beat = -1;
        GLint bpm = -1;
        GLint bass = -1;
        GLint mid = -1;
        GLint high = -1;
        GLint level = -1;
        GLint beatPulse = -1;
        GLint screenSize = -1;
        GLint pixelSize = -1;
        GLint objectRadius = -1;
        GLint objectCenter = -1;
        GLint baseColor = -1;
        GLint hasBaseTex = -1;
        GLint hasNormalTex = -1;
        GLint emissiveColor = -1;
        GLint hasEmissiveTex = -1;
        GLint backdrop = -1;
        GLint hasBackdrop = -1;
        GLint backdropLinear = -1;
        GLint own = -1;
        GLint hasOwn = -1;
        GLint blendMode = -1;
        std::string name;
        MaterialBlend blend = MaterialBlend::Opaque;
        bool background = false;
        uint64_t used = 0;
    };

    struct SkyProgram {
        GLuint id = 0;
        GLint camera = -1;
        GLint forward = -1;
        GLint right = -1;
        GLint up = -1;
        GLint pixelSize = -1;
        GLint skyTop = -1;
        GLint skyHorizon = -1;
        GLint skyGround = -1;
        GLint skyIntensity = -1;
        GLint sunDir = -1;
        GLint sunColor = -1;
        GLint exposure = -1;
        GLint shown = -1;
        GLint plain = -1;
        GLint hdr = -1;
        FogUniforms fog;
    };

    struct ResolveLook {
        GLuint id = 0;
        GLint accum = -1;
        GLint reveal = -1;
        GLint samples = -1;
    };

    struct LightSetup {
        std::array<float, kSceneMaxLights * 4> positions{};
        std::array<float, kSceneMaxLights * 3> colors{};
        std::array<float, kSceneMaxLights * 4> aims{};
        std::array<float, kSceneMaxLights * 2> cones{};
        int count = 0;
        int spots = 0;
        Vec3 sunDir{0.5f, 0.8f, 0.6f};
        std::array<float, 3> sunColor{1.0f, 0.95f, 0.9f};
        std::array<float, 3> skyTop{};
        std::array<float, 3> skyHorizon{};
        std::array<float, 3> skyGround{};
        float skyIntensity = 1.0f;
        float exposure = 1.0f;
    };

    struct Look {
        int samples = 0;
        bool light = false;
        bool extended = false;
        bool weights = false;
        bool glow = false;
        float sky = 0.0f;
        float glowThreshold = 1.0f;
        float glowStrength = 0.0f;
        float glowRadius = 0.6f;
        int beamSteps = 24;
        SceneFogState fog;
        std::vector<SceneBeam> beams;
        ShadowSetup shadows;
    };

    struct StageSlot {
        SceneSurface surface;
        uint64_t used = 0;
        int world = 0;
    };

    struct WorldState {
        bool valid = false;
        int width = 0;
        int height = 0;
        Mat4 viewProj;
        Vec3 forward;
        SceneRays rays;
        Vec3 ownerCenter;
        float ownerRadius = 1.0f;
        LightSetup lights;
        Look look;
        SceneSurface* surface = nullptr;
    };

    struct Special {
        size_t instance = 0;
        const MaterialProgram* program = nullptr;
        float depth = 0.0f;
    };

    struct Pass;

    void locate(Program& program);
    void locateMaterial(MaterialProgram& program);
    bool buildLook();
    const MaterialProgram* materialProgram(const std::string& name, const std::string& text, const MaterialShaderInfo& info, bool look);
    GLuint compileMaterial(const MaterialShaderInfo& info, bool look, std::string& log);
    bool materialPrepared(const std::string& name, const std::string& text, const MaterialShaderInfo& info, bool look);
    void dropIdleMaterials();
    void releaseMaterials();
    void resolveWeighted(const SceneSurface& surface, bool alphaOutput, bool look);
    void scaleOutput(float factor);
    static LightSetup makeLights(const Scene& scene, const SceneAudio& audio, const SceneLayerLook& layer);

    void chooseWorld(Pass& pass);
    void setView(Pass& pass);
    void chooseLook(Pass& pass);
    void chooseShadows(Pass& pass, const SceneQuality& quality);
    bool openTarget(Pass& pass);
    SceneSurface* stageFor(const StageKey& key, int world, bool& refused);
    bool makeRoomForStage(size_t bytes);
    void evaluate(Pass& pass);
    void drawShadows(Pass& pass);
    void clearTarget(Pass& pass);
    void useProgram(Pass& pass);
    void bindGeometry(Pass& pass, const Program& program, const SceneInstance& instance, const ScenePlayer::GpuMesh& mesh, const Mat4& model);
    void drawMesh(Pass& pass, const ScenePlayer::GpuMesh& mesh, int cull);
    void drawInstance(Pass& pass, const SceneInstance& instance, int step);
    void drawSolid(Pass& pass);
    void drawSky(Pass& pass);
    void drawSpecials(Pass& pass);
    void drawTranslucent(Pass& pass);
    void closeTarget(Pass& pass);
    void drawDepthPicture(Pass& pass);
    void bindPicture(Pass& pass, const LookUniforms& uniforms, const SceneMaterial& material);
    SceneMaterial materialOf(const Pass& pass, const SceneInstance& instance, const ScenePlayer::GpuMesh& mesh) const;
    const MaterialProgram* specialProgram(Pass& pass, const SceneMaterial& material);
    bool outsideView(const Pass& pass, const FrustumPlanes& frustum, const SceneInstance& instance, const ScenePlayer::GpuMesh& mesh) const;
    template <typename Visit>
    void eachSurface(Visit visit) const {
        for (const SceneSurface* surface : {&main_, &thumb_, &editor_}) {
            visit(*surface);
        }
        for (const SceneSurface& surface : worlds_) {
            visit(surface);
        }
        for (const std::unique_ptr<StageSlot>& slot : stages_) {
            visit(slot->surface);
        }
    }

    Program classic_;
    Program pbr_;
    Program classicLook_;
    Program pbrLook_;
    Program shadow_;
    SkyProgram sky_;
    std::array<ResolveLook, 2> resolveLook_{};
    ScenePost post_;
    GLuint scaleProgram_ = 0;
    GLuint scaleVao_ = 0;
    GLuint resolveProgram_ = 0;
    GLint resolveAccum_ = -1;
    GLint resolveReveal_ = -1;
    bool weightedFailed_ = false;
    uint64_t stageRetry_ = 0;
    bool stageTold_ = false;
    GLuint depthPicture_ = 0;
    float widestLine_ = 1.0f;
    DrawReport report_;
    GLuint jointTexture_ = 0;
    size_t skippedSkinned_ = 0;
    size_t blendedDraws_ = 0;
    bool skipLogged_ = false;
    size_t drawnInstances_ = 0;
    size_t culledInstances_ = 0;
    bool lastShared_ = false;
    bool lastAlpha_ = false;
    bool culling_ = true;
    SceneEffects effects_ = SceneEffects::Automatic;
    int antialias_ = -1;
    int qualityLevel_ = 0;
    uint64_t lookFrame_ = 0;
    uint64_t frame_ = 0;
    SceneSurface main_;
    SceneSurface thumb_;
    SceneSurface editor_;
    std::array<SceneSurface, kWorldCount> worlds_{};
    std::vector<std::unique_ptr<StageSlot>> stages_;
    std::array<SceneShadowMaps, kWorldCount + 1> shadowMaps_{};
    std::array<uint64_t, kWorldCount> worldUsed_{};
    std::array<WorldState, kWorldCount> worldState_{};
    std::map<uint64_t, MaterialProgram> materialPrograms_;
    std::map<std::string, uint64_t> lastGood_;
    std::map<std::string, std::string> materialErrors_;
    std::map<uint64_t, std::string> failedHashes_;
    MaterialShaderInfo glassInfo_;
    bool backgroundPrograms_ = false;
    size_t materialBuilds_ = 0;
    size_t materialDraws_ = 0;
    size_t materialFallbacks_ = 0;
    bool lastBackdropUsed_ = false;
    bool lastSnapshot_ = false;
};

}
