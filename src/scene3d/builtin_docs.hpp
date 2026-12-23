#pragma once

#include "scene3d/scene_doc.hpp"

#include <cstdint>
#include <vector>

namespace nvj {

struct BuiltinDocInfo {
    const char* name;
    SceneDoc (*make)();
};

constexpr const char* kGlassPrismModelName = "glass_prism.glb";

const std::vector<BuiltinDocInfo>& builtinDocs();
std::vector<uint8_t> glassPrismGlb();
Scene makeGlassPrismScene();
Scene makeClubStageScene();
Scene makeChromeOrbsScene();
Scene makeNeonCubesScene();
Scene makeGoldKnotScene();
Scene makePulseColumnsScene();

}
