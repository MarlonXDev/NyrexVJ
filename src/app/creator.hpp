#pragma once

#include "render/clip_library.hpp"
#include "render/gl_util.hpp"
#include "render/scene_player.hpp"
#include "scene3d/gizmo_math.hpp"
#include "scene3d/scene_pack.hpp"

#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace nvj {

struct CanvasState;

enum class CreatorSelect { Scene, Object, Light };

enum class CreatorAction { None, New, Template, Pack };

struct CreatorState {
    CreatorState();

    SceneDoc doc;
    std::deque<SceneDoc> undo;
    std::deque<SceneDoc> redo;
    std::shared_ptr<ScenePack> pack;
    AssetSource source;
    std::filesystem::path file;
    bool dirty = false;
    bool editing = false;
    bool rebuild = true;
    CreatorSelect selectKind = CreatorSelect::Object;
    int selectIndex = 0;
    int cameraSelect = 0;
    std::unique_ptr<ScenePlayer> shown;
    std::unique_ptr<ScenePlayer> pending;
    RenderTarget target;
    std::string buildError;
    std::vector<std::string> warnings;
    double time = 0.0;
    bool playing = true;
    bool freeCamera = true;
    bool simulateAudio = true;
    float yaw = 0.6f;
    float pitch = 0.32f;
    float distance = 1.0f;
    std::vector<AssetFile> models;
    std::vector<AssetFile> textures;
    std::vector<AssetFile> packs;
    std::vector<std::string> materialShaders;
    std::vector<DocMaterialPreset> materialPresets;
    bool materialPresetsLoaded = false;
    std::string materialPresetName;
    std::string materialError;
    std::function<const char*(const PictureSource&)> pictureProblem;
    std::string requestShaderEditor;
    std::map<std::string, std::pair<long long, MaterialShaderInfo>> shaderInfos;
    std::map<std::string, double> shaderCheckedAt;
    CreatorAction action = CreatorAction::None;
    int actionIndex = -1;
    bool confirmOpen = false;
    std::string status;
    double statusUntil = 0.0;
    gizmo::Tool tool = gizmo::Tool::Move;
    gizmo::Axis hoverAxis = gizmo::Axis::None;
    gizmo::Axis dragAxis = gizmo::Axis::None;
    bool dragging = false;
    bool orbiting = false;
    bool showGrid = true;
    bool snap = false;
    bool wireframe = false;
    bool axisHot = false;
    Vec3 focus{};
    float snapStep = 0.1f;
    float angleStep = 15.0f;
    std::vector<std::string> isolated;
    bool openArray = false;
    int arrayCount = 4;
    Vec3 arrayOffset{0.3f, 0.0f, 0.0f};
    Vec3 dragStartPosition;
    Vec3 dragStartRotation;
    Vec3 dragStartScale{1.0f, 1.0f, 1.0f};
    float dragStartAngle = 0.0f;
    float dragAccumAngle = 0.0f;
    float dragPrevAngle = 0.0f;
    float dragStartMouseX = 0.0f;
    float dragStartMouseY = 0.0f;
    float pressX = 0.0f;
    float pressY = 0.0f;
    bool openAddMenu = false;
    std::vector<std::string> selectedIds;
    std::set<std::string> collapsed;
    int renameIndex = -1;
    bool renameFocus = false;
    char renameBuffer[64] = {};
};

void openGeometryCanvas(bool open);
CanvasState& geometryCanvas();

}
