#pragma once

#include "audio/audio_features.hpp"
#include "core/async_load.hpp"
#include "render/gl_util.hpp"
#include "render/texture_upload.hpp"
#include "scene3d/gltf.hpp"
#include "scene3d/scene_model.hpp"
#include "scene3d/scene_world.hpp"

#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace nvj {

enum class SceneState { Idle, Loading, Ready, Failed };

struct SceneFrame {
    float time = 0.0f;
    double beat = 0.0;
    float scale = 1.0f;
    float bass = 0.0f;
    float mid = 0.0f;
    float high = 0.0f;
    float level = 0.0f;
    float kick = 0.0f;
    float beatPulse = 0.0f;
    std::array<float, kSceneBands> bands{};
    bool materialBindings = true;
    bool cameraMoves = true;
    float cameraOrbit = 0.0f;
    float cameraTilt = 0.0f;
    float cameraFov = 0.0f;
    bool editor = false;
    bool steady = false;
    bool solidBackground = false;
    bool editorCamera = false;
    float editYaw = 0.0f;
    float editPitch = 0.3f;
    float editDistance = 1.0f;
    Vec3 editMove{};
    bool wireframe = false;
    std::array<float, 3> colorA{0.0f, 0.8f, 1.0f};
    std::array<float, 3> colorB{1.0f, 0.2f, 0.7f};
    bool rainbow = false;
    int world = 0;
    bool worldOwner = false;
    WorldPlacement placement;
    GLuint backdrop = 0;
    int backdropWidth = 0;
    int backdropHeight = 0;
    bool backdropLinear = false;
    float glassRefraction = 1.0f;
    float glassDispersion = 1.0f;
    float bpm = 0.0f;

    void setAudio(const AudioFeatures& features, double beatPosition);
};

class ScenePlayer {
public:
    using Loader = std::function<GltfResult(const GltfLimits&)>;

    ScenePlayer(std::string label, Loader loader);
    ~ScenePlayer();
    ScenePlayer(const ScenePlayer&) = delete;
    ScenePlayer& operator=(const ScenePlayer&) = delete;

    void start();
    SceneState poll(bool urgent = true);
    bool wait();
    void release();
    void cancel();
    void retry();

    SceneState state() const { return state_; }
    const std::string& label() const { return label_; }
    const std::string& error() const { return error_; }
    const SceneStats& stats() const { return stats_; }
    const std::vector<std::string>& warnings() const { return warnings_; }
    void touch();
    double idleSeconds() const;
    const Scene& scene() const { return scene_; }
    float fitRadius() const { return radius_; }
    Vec3 fitCenter() const { return center_; }
    double loadMilliseconds() const { return loadMs_; }
    double uploadMilliseconds() const { return uploadMs_; }
    bool thumbnailDone = false;
    bool materialsBuilt = false;

private:
    friend class SceneRenderer;

    struct PreparedMesh {
        std::vector<float> vertices;
        std::vector<uint16_t> skin;
        std::vector<float> morph;
        int morphRows = 0;
        int morphTargets = 0;
        Vec3 centre;
        float radius = 1.0f;
    };

    struct LoadedScene {
        bool ok = false;
        std::string error;
        GltfResult file;
        SceneStats stats;
        SceneSphere sphere;
        std::vector<char> premultiplied;
        std::vector<PreparedMesh> meshes;
    };

    struct GpuMesh {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint ebo = 0;
        GLuint skinVbo = 0;
        GLuint morphTex = 0;
        GLsizei indexCount = 0;
        GLsizei vertexCount = 0;
        int material = -1;
        int morphTargets = 0;
        bool skinned = false;
        Vec3 centre;
        float radius = 1.0f;
    };

    enum class UploadStage { None, Images, Vertices, Indices, Skin, Morph };

    static LoadedScene load(const Loader& loader, const std::atomic<bool>& cancelled);
    static void prepareMesh(const SceneMesh& mesh, PreparedMesh& out);
    void requestLoad(bool urgent);
    void failWith(const std::string& reason, const char* what);
    bool beginUpload();
    bool stepUpload(UploadBudget& budget);
    bool beginMesh(size_t index);
    bool finishMesh(size_t index, UploadBudget& budget);
    void finishUpload();
    void freeGpu();

    std::string label_;
    Loader loader_;
    AsyncLoad<LoadedScene> pending_;
    LoadedScene loaded_;
    UploadStage uploadStage_ = UploadStage::None;
    size_t uploadIndex_ = 0;
    int morphRow_ = 0;
    TextureUpload textureUpload_;
    BufferUpload bufferUpload_;
    double uploadStart_ = 0.0;
    SceneState state_ = SceneState::Idle;
    std::string error_;
    std::vector<std::string> warnings_;
    Scene scene_;
    SceneStats stats_;
    std::vector<GpuMesh> meshes_;
    std::vector<GLuint> textures_;
    std::vector<char> premultiplied_;
    Vec3 center_;
    float radius_ = 1.0f;
    int animation_ = -1;
    double loadMs_ = 0.0;
    double uploadMs_ = 0.0;
    double lastUse_ = 0.0;
};

struct DrawReport {
    Vec3 eye;
    Vec3 axis{0.0f, 0.0f, -1.0f};
    float nearPlane = 0.0f;
    float farPlane = 0.0f;
    float sceneScale = 1.0f;
    TranslucentOrder requested = TranslucentOrder::Sorted;
    TranslucentOrder used = TranslucentOrder::Sorted;
    size_t translucent = 0;
};

class SceneRenderer {
public:
    bool init();
    void shutdown();
    bool ready() const { return classic_.id != 0; }
    bool pbrReady() const { return pbr_.id != 0; }
    size_t depthBytes() const;
    void draw(const ScenePlayer& player, const SceneFrame& frame, const RenderTarget& target);
    void beginFrame();
    void resetWorlds();
    void setCulling(bool on) { culling_ = on; }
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
    struct Surface {
        GLuint fbo = 0;
        GLuint depth = 0;
        GLuint color = 0;
        int width = 0;
        int height = 0;
        GLuint weightedFbo = 0;
        GLuint weightedAccum = 0;
        GLuint weightedReveal = 0;
        int weightedWidth = 0;
        int weightedHeight = 0;
        uint64_t weightedUsed = 0;
        GLuint copyFbo = 0;
        GLuint copyTexture = 0;
        int copyWidth = 0;
        int copyHeight = 0;
        uint64_t copyUsed = 0;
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

    struct LightSetup {
        std::array<float, 16> positions{};
        std::array<float, 12> colors{};
        int count = 0;
        Vec3 sunDir{0.5f, 0.8f, 0.6f};
        std::array<float, 3> sunColor{1.0f, 0.95f, 0.9f};
        std::array<float, 3> skyTop{};
        std::array<float, 3> skyHorizon{};
        std::array<float, 3> skyGround{};
        float skyIntensity = 1.0f;
        float exposure = 1.0f;
    };

    struct WorldState {
        bool valid = false;
        Mat4 viewProj;
        Vec3 eye;
        Vec3 forward;
        Vec3 ownerCenter;
        float ownerRadius = 1.0f;
        float nearPlane = 0.01f;
        float farPlane = 100.0f;
        LightSetup lights;
    };

    bool prepare(Surface& surface, const RenderTarget& target);
    bool prepareCopy(Surface& surface);
    void releaseCopy(Surface& surface);
    const MaterialProgram* materialProgram(const std::string& name, const std::string& text, const MaterialShaderInfo& info);
    GLuint compileMaterial(const std::string& text, const MaterialShaderInfo& info, std::string& log);
    bool materialPrepared(const std::string& name, const std::string& text, const MaterialShaderInfo& info);
    void dropIdleMaterials();
    void locateMaterial(MaterialProgram& program);
    void releaseMaterials();
    bool prepareWeighted(Surface& surface);
    void releaseWeighted(Surface& surface);
    void resolveWeighted(const Surface& surface, bool alphaOutput);
    void scaleOutput(float factor);
    void destroy(Surface& surface);
    void locate(Program& program);
    static LightSetup makeLights(const Scene& scene, const SceneAudio& audio);

    Program classic_;
    Program pbr_;
    GLuint scaleProgram_ = 0;
    GLuint scaleVao_ = 0;
    GLuint resolveProgram_ = 0;
    GLint resolveAccum_ = -1;
    GLint resolveReveal_ = -1;
    bool weightedFailed_ = false;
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
    uint64_t frame_ = 0;
    Surface main_;
    Surface thumb_;
    Surface editor_;
    std::array<Surface, kWorldCount> worlds_{};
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
