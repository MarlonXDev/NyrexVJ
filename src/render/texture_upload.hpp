#pragma once

#include "scene3d/scene_model.hpp"

#include <glad/gl.h>

#include <cstddef>
#include <string>
#include <vector>

namespace nvj {

class UploadBudget {
public:
    static constexpr std::size_t kBytesPerFrame = 8u * 1024u * 1024u;

    static UploadBudget& instance();
    void beginFrame() { left_ = kBytesPerFrame; }
    void setUnlimited(bool unlimited) { unlimited_ = unlimited; }
    std::size_t left() const { return unlimited_ ? static_cast<std::size_t>(-1) : left_; }
    void take(std::size_t bytes) { left_ -= bytes < left_ ? bytes : left_; }

private:
    std::size_t left_ = kBytesPerFrame;
    bool unlimited_ = false;
};

int maxTextureSide();
bool graphicsMemoryRanOut();

class TextureUpload {
public:
    TextureUpload() = default;
    ~TextureUpload();
    TextureUpload(const TextureUpload&) = delete;
    TextureUpload& operator=(const TextureUpload&) = delete;

    bool begin(SceneImage image, bool mipmaps, GLint wrap, std::string& error);
    bool step(UploadBudget& budget);
    bool active() const { return texture_ != 0; }
    int width() const { return image_.width; }
    int height() const { return image_.height; }
    GLuint take();
    void cancel();

private:
    SceneImage image_;
    GLuint texture_ = 0;
    int row_ = 0;
    bool mipmaps_ = false;
};

class BufferUpload {
public:
    bool begin(GLuint buffer, const void* data, std::size_t bytes);
    bool step(UploadBudget& budget);

private:
    GLuint buffer_ = 0;
    const unsigned char* data_ = nullptr;
    std::size_t bytes_ = 0;
    std::size_t done_ = 0;
};

}
