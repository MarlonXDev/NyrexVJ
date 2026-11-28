#pragma once

#include <glad/gl.h>

#include <cstdint>
#include <string>
#include <vector>

namespace nvj {

class PixelSampler {
public:
    PixelSampler() = default;
    ~PixelSampler();
    PixelSampler(const PixelSampler&) = delete;
    PixelSampler& operator=(const PixelSampler&) = delete;

    bool capture(unsigned int texture, int width, int height, int planeWidth, double now);
    bool ready() const { return ready_; }
    const std::uint8_t* plane() const { return plane_.data(); }
    int planeWidth() const { return planeWidth_; }
    int planeHeight() const { return planeHeight_; }
    double capturedAt() const { return planeTime_; }
    std::uint64_t bytes() const;
    void release();

private:
    struct Stage {
        GLuint texture = 0;
        GLuint framebuffer = 0;
        int width = 0;
        int height = 0;
    };

    void rebuild(int width, int height, int planeWidth, int planeHeight);
    void releaseBuffers();

    std::vector<Stage> stages_;
    GLuint sourceFramebuffer_ = 0;
    GLuint buffers_[2] = {0, 0};
    double times_[2] = {0.0, 0.0};
    int index_ = 0;
    bool primed_ = false;
    int sourceWidth_ = 0;
    int sourceHeight_ = 0;
    int planeWidth_ = 0;
    int planeHeight_ = 0;
    std::vector<std::uint8_t> plane_;
    bool ready_ = false;
    double planeTime_ = 0.0;
};

}
