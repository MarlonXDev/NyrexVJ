#pragma once

#include "core/stage.hpp"
#include "render/gl_util.hpp"

#include <cstdint>

namespace nvj {

class DmxStrip {
public:
    bool init();
    void shutdown();
    void upload(const std::uint8_t* pixels);
    void draw(const RenderTarget& target, const StripShape& shape, const FullscreenTriangle& triangle) const;
    void drawOn(GLuint framebuffer, int width, int height, const StripShape& shape, const FullscreenTriangle& triangle) const;

private:
    GLuint program_ = 0;
    GLuint texture_ = 0;
    GLint origin_ = -1;
    GLint block_ = -1;
    GLint vertical_ = -1;
};

}
