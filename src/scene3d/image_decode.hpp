#pragma once

#include "scene3d/scene_model.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

bool decodeSceneImage(const uint8_t* data, size_t size, int maxDimension, size_t maxBytes, SceneImage& out, std::string& error);
bool decodeMediaImage(const uint8_t* data, size_t size, int maxDimension, size_t maxBytes, SceneImage& out, std::string& error);
void shrinkImage(SceneImage& image, int maxSide);
size_t gifFrameLimitEnd(const uint8_t* data, size_t size, size_t maxFrames, size_t& frames);
bool decodeGifFrames(const uint8_t* data, size_t size, int maxDimension, size_t maxBytes, std::vector<SceneImage>& frames, std::vector<int>& delaysMs, std::string& error);

}
