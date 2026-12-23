#pragma once

#include "scene3d/material.hpp"

#include <string>

namespace nvj {

std::string sceneVertexSource();
std::string sceneClassicSource(bool look);
std::string scenePbrSource(bool look);
std::string sceneMaterialVertexSource(const MaterialShaderInfo& info);
std::string sceneMaterialFragmentSource(const MaterialShaderInfo& info, bool look);
std::string sceneFullscreenVertexSource();
std::string sceneFarVertexSource();
std::string sceneEmptyFragmentSource();
std::string sceneWeightedResolveSource();
std::string sceneWeightedResolveLookSource(bool samples);
std::string sceneSkySource();
std::string sceneShadowSource();
std::string sceneComposeSource(bool samples);
std::string sceneGlowFirstSource(bool samples);
std::string sceneGlowDownSource();
std::string sceneGlowUpSource();
std::string sceneBeamsSource();
std::string sceneBeamBlurSource();
std::string sceneNearnessSource();

}
