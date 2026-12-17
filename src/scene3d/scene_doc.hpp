#pragma once

#include "scene3d/geometry_graph.hpp"
#include "scene3d/primitives.hpp"
#include "scene3d/scene_model.hpp"

#include <array>
#include <string>
#include <vector>

namespace nvj {

constexpr int kDocVersion = 6;
constexpr int kDocBaseVersion = 1;
constexpr int kDocBindingsVersion = 2;
constexpr int kDocCameraVersion = 3;
constexpr int kDocHierarchyVersion = 4;
constexpr int kDocGraphVersion = 5;
constexpr int kDocMaterialVersion = 6;
constexpr int kDocMaxMaterialSlots = 16;
constexpr size_t kDocMaxObjects = 256;
constexpr size_t kDocMaxLights = 4;
constexpr size_t kDocMaxCameras = 8;
constexpr float kDocMaxCutBeats = 64.0f;
constexpr size_t kDocMaxNameBytes = 64;
constexpr size_t kDocMaxBindings = 4;
constexpr size_t kDocMaxNotes = 16;
constexpr size_t kDocMaxAssetNameBytes = 96;
constexpr size_t kDocMaxIdBytes = 24;
constexpr int kDocMaxDepth = 8;

struct DocAnimation {
    bool enabled = false;
    MotionKind kind = MotionKind::Spin;
    float speed = 0.25f;
    float amount = 1.0f;
    int axis = 1;
    float phase = 0.0f;
};

struct DocBinding {
    bool enabled = false;
    BindSource source = BindSource::Bass;
    BindTarget target = BindTarget::Scale;
    float amount = 0.3f;
};

using DocBindings = std::array<DocBinding, kDocMaxBindings>;

struct DocShaderValue {
    std::string name;
    std::array<float, 4> value{0.0f, 0.0f, 0.0f, 0.0f};
};

struct DocMaterial {
    std::array<float, 3> color{0.8f, 0.8f, 0.8f};
    float metallic = 0.0f;
    float roughness = 0.5f;
    std::array<float, 3> emissive{0.0f, 0.0f, 0.0f};
    float emissiveStrength = 0.0f;
    std::string texture;
    std::string normalTexture;
    std::string emissiveTexture;
    bool followPalette = false;
    bool doubleSided = false;
    float opacity = 1.0f;
    MaterialShading shading = MaterialShading::Standard;
    GlassSettings glass;
    std::string shader;
    std::vector<DocShaderValue> shaderValues;
    int slot = -1;
};

struct DocObject {
    std::string id;
    std::string parent;
    std::string name = "Object";
    PrimitiveKind kind = PrimitiveKind::Sphere;
    std::string model;
    std::string graph;
    Vec3 position;
    Vec3 rotation;
    Vec3 scale{1.0f, 1.0f, 1.0f};
    NodeRepeat repeat;
    DocMaterial material;
    std::array<DocAnimation, 2> animations;
    DocBindings bindings;
    bool framing = true;
    bool visible = true;
};

struct DocLight {
    std::string name = "Light";
    bool point = false;
    Vec3 position{0.5f, 0.8f, 0.6f};
    std::array<float, 3> color{1.0f, 1.0f, 1.0f};
    float intensity = 3.0f;
    DocBindings bindings;
};

struct DocCamera {
    std::string name = "Camera 1";
    float distance = 1.0f;
    float pitchDegrees = 18.0f;
    float yawDegrees = 0.0f;
    float fovDegrees = 46.0f;
    float orbitSpeed = 0.4f;
    float pitchSway = 0.0f;
    Vec3 move{};
    float rollDegrees = 0.0f;
    float beats = 0.0f;
    DocBindings bindings;
};

struct DocSky {
    std::array<float, 3> top{0.30f, 0.45f, 0.75f};
    std::array<float, 3> horizon{0.78f, 0.80f, 0.86f};
    std::array<float, 3> ground{0.10f, 0.09f, 0.11f};
    float intensity = 1.0f;
};

struct DocBackground {
    bool transparent = false;
    std::array<float, 3> color{0.0f, 0.0f, 0.0f};
    float opacity = 1.0f;
};

struct SceneDoc {
    std::string name = "Untitled";
    std::vector<DocObject> objects;
    std::vector<DocLight> lights;
    DocCamera camera;
    std::vector<DocCamera> extraCameras;
    int activeCamera = 0;
    float cutBeats = 0.0f;
    float glide = 0.0f;
    CameraGlide glideShape = CameraGlide::Smooth;
    DocSky sky;
    DocBackground background;
    TranslucentOrder translucency = TranslucentOrder::Sorted;
    float exposure = 1.0f;
    std::vector<GeometryGraph> graphs;
    std::vector<std::string> notes;
};

bool isSafeAssetName(const std::string& name);
bool isModelAssetName(const std::string& name);
bool isTextureAssetName(const std::string& name);
DocObject makeDefaultObject(PrimitiveKind kind);
DocLight makeDefaultLight(bool point);
SceneDoc makeDefaultDoc();
int docCameraCount(const SceneDoc& doc);
DocCamera& docCameraAt(SceneDoc& doc, int index);
const DocCamera& docCameraAt(const SceneDoc& doc, int index);
int docAddCamera(SceneDoc& doc, const DocCamera& source);
bool docRemoveCamera(SceneDoc& doc, int index);
void sanitizeDoc(SceneDoc& doc);
int docRequiredVersion(const SceneDoc& doc);
bool docUsesCameraMoves(const SceneDoc& doc);
bool docUsesHierarchy(const SceneDoc& doc);
bool docUsesGraphs(const SceneDoc& doc);
bool docUsesTransparency(const SceneDoc& doc);
int docGraphIndex(const SceneDoc& doc, const std::string& name);
std::string docNewGraphName(const SceneDoc& doc);
int docAddGraph(SceneDoc& doc, GeometryGraph graph);
int docDuplicateGraph(SceneDoc& doc, int index);
bool docRemoveGraph(SceneDoc& doc, int index);
bool docRenameGraph(SceneDoc& doc, int index, const std::string& name);
bool isSafeObjectId(const std::string& id);
std::string docNewObjectId(const SceneDoc& doc);
int docObjectById(const SceneDoc& doc, const std::string& id);
int docObjectDepth(const SceneDoc& doc, int index);
bool docCanParent(const SceneDoc& doc, int child, int parent);
bool docSetParent(SceneDoc& doc, int child, int parent);
void docRemoveObject(SceneDoc& doc, int index);
std::vector<int> docObjectOrder(const SceneDoc& doc);
std::string docCopyName(const SceneDoc& doc, const std::string& name);
std::vector<int> docWithDescendants(const SceneDoc& doc, const std::vector<int>& indexes);
std::vector<GeometryGraph> docGraphsFor(const SceneDoc& doc, const std::vector<DocObject>& objects);
std::vector<int> docPasteObjects(SceneDoc& doc, const std::vector<DocObject>& objects, const std::vector<GeometryGraph>& graphs);
std::vector<int> docDuplicateObjects(SceneDoc& doc, const std::vector<int>& indexes);
void docRemoveObjects(SceneDoc& doc, std::vector<int> indexes);
DocCamera docCameraFromScene(const SceneCamera& camera, const std::string& name);
std::string docToJson(const SceneDoc& doc);
bool docFromJson(const std::string& text, SceneDoc& doc, std::string& error);
std::vector<std::string> docModelNames(const SceneDoc& doc);
std::vector<std::string> docTextureNames(const SceneDoc& doc);
std::vector<std::string> docShaderNames(const SceneDoc& doc);
bool isShaderAssetName(const std::string& name);
bool docUsesMaterials(const SceneDoc& doc);
void setShaderValue(DocMaterial& material, const std::string& name, const std::array<float, 4>& value);
const DocShaderValue* findShaderValue(const DocMaterial& material, const std::string& name);

constexpr size_t kDocMaxMaterialPresets = 64;

struct DocMaterialPreset {
    std::string name;
    DocMaterial material;
};

std::string materialPresetsToJson(const std::vector<DocMaterialPreset>& presets);
bool materialPresetsFromJson(const std::string& text, std::vector<DocMaterialPreset>& presets, std::string& error);
void applyMaterialPreset(DocMaterial& target, const DocMaterial& preset);
const char* motionKey(MotionKind kind);
const char* sourceKey(BindSource source);
const char* targetKey(BindTarget target);

}
