#pragma once

#include "scene3d/scene_model.hpp"

#include <atomic>
#include <filesystem>
#include <string>
#include <vector>

namespace nvj {

constexpr int kMaxMediaImageDimension = 8192;
constexpr size_t kMaxMediaImageBytes = 320u * 1024u * 1024u;
constexpr int kMaxShownImageSide = 4096;
constexpr size_t kMaxGifBytes = 192u * 1024u * 1024u;
constexpr unsigned long long kMaxMediaFileBytes = 256ull * 1024ull * 1024ull;
constexpr size_t kMaxSequenceFrames = 20000;

bool isImageFileName(const std::string& name);
bool isVideoFileName(const std::string& name);
void premultiplyAlpha(std::vector<uint8_t>& rgba);
bool loadMediaImage(const std::filesystem::path& file, SceneImage& out, std::string& error);
bool loadMediaFrames(const std::filesystem::path& file, std::vector<SceneImage>& frames, std::vector<int>& delaysMs, std::string& error, const std::atomic<bool>* cancelled = nullptr);

struct ImageSequence {
    std::string pattern;
    int first = 0;
    int count = 0;
};

bool findImageSequence(const std::filesystem::path& folder, ImageSequence& out);
bool isSequencePattern(const std::string& path);
int sequenceStartFor(const std::string& pattern);
std::filesystem::path sequenceFolder(const std::string& pattern);
std::vector<std::filesystem::path> sequenceFiles(const std::string& pattern, size_t limit);

}
