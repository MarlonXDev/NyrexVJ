#include "render/dmx_strip.hpp"

#include "core/stage.hpp"
#include "render/clip_library.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace nvj {

namespace {

const char* kStripFragment = R"glsl(#version 330 core
out vec4 fragColor;
uniform sampler2D uGrid;
uniform vec2 uOrigin;
uniform float uBlock;
uniform float uVertical;
void main() {
    vec2 at = floor(vec2(gl_FragCoord.x - uOrigin.x, uVertical > 0.5 ? gl_FragCoord.y - uOrigin.y : uOrigin.y - gl_FragCoord.y) / uBlock);
    ivec2 cell = ivec2(uVertical > 0.5 ? at.yx : at);
    if (cell.x < 0 || cell.y < 0 || cell.x > 119 || cell.y > 12 || (uVertical > 0.5 && cell.x > 66)) {
        discard;
    }
    fragColor = vec4(texelFetch(uGrid, cell, 0).rgb, 1.0);
}
)glsl";

}

bool DmxStrip::init() {
    if (program_) {
        return true;
    }
    program_ = buildProgram(clipVertexSource(), kStripFragment);
    if (!program_) {
        return false;
    }
    glUseProgram(program_);
    glUniform1i(glGetUniformLocation(program_, "uGrid"), 0);
    origin_ = glGetUniformLocation(program_, "uOrigin");
    block_ = glGetUniformLocation(program_, "uBlock");
    vertical_ = glGetUniformLocation(program_, "uVertical");
    glUseProgram(0);
    glGenTextures(1, &texture_);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, kVrslColumns, kVrslRows, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    return true;
}

void DmxStrip::shutdown() {
    if (program_) {
        glDeleteProgram(program_);
        program_ = 0;
    }
    if (texture_) {
        glDeleteTextures(1, &texture_);
        texture_ = 0;
    }
}

void DmxStrip::upload(const std::uint8_t* pixels) {
    if (!texture_ || !pixels) {
        return;
    }
    glBindTexture(GL_TEXTURE_2D, texture_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kVrslColumns, kVrslRows, GL_RGB, GL_UNSIGNED_BYTE, pixels);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void DmxStrip::draw(const RenderTarget& target, const StripShape& shape, const FullscreenTriangle& triangle) const {
    if (target.fbo) {
        drawOn(target.fbo, target.width, target.height, shape, triangle);
    }
}

void DmxStrip::drawOn(GLuint framebuffer, int width, int height, const StripShape& shape, const FullscreenTriangle& triangle) const {
    if (!program_ || !texture_ || width <= 0 || height <= 0) {
        return;
    }
    const StripArea area = stripArea(shape, width, height);
    if (area.block < 1.0f) {
        return;
    }
    const float bottom = static_cast<float>(height) - area.y - area.height;
    const int left = std::clamp(static_cast<int>(std::floor(area.x)), 0, width);
    const int right = std::clamp(static_cast<int>(std::ceil(area.x + area.width)), left, width);
    const int low = std::clamp(static_cast<int>(std::floor(bottom)), 0, height);
    const int high = std::clamp(static_cast<int>(std::ceil(bottom + area.height)), low, height);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(left, low, right - left, high - low);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glUseProgram(program_);
    glUniform2f(origin_, area.x, shape.vertical() ? bottom : bottom + area.height);
    glUniform1f(block_, area.block);
    glUniform1f(vertical_, shape.vertical() ? 1.0f : 0.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture_);
    triangle.draw();
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    glViewport(0, 0, width, height);
}

}
