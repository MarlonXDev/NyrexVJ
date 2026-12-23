#pragma once

#include "scene3d/scene_doc.hpp"

#include <string>

namespace nvj::sceneui {

bool lookSections(SceneDoc& doc);
bool skySwitch(SceneDoc& doc);
bool pictureEditor(DocPicture& picture, const char* problem);
bool textEditor(DocText& text);
void layerLook(SceneLayerLook& look);
std::string layerControlLabel(const SceneLayerControl& control);

}
