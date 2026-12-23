#pragma once

#include "audio/audio_features.hpp"
#include "core/async_load.hpp"
#include "render/gl_util.hpp"
#include "render/scene_texts.hpp"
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

struct ScenePicture {
    GLuint texture = 0;
    int width = 0;
    int height = 0;
};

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
    SceneLayerLook look;
    std::array<ScenePicture, kSceneMaxPictures> pictures{};
    float bpm = 0.0f;
    bool wantsDepth = false;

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
    SceneTexts& texts() { return texts_; }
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
    SceneTexts texts_;
};

}
