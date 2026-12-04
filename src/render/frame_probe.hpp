#pragma once

#include "core/frame_stats.hpp"
#include "core/frame_watch.hpp"

#include <glad/gl.h>

#include <array>
#include <string>

namespace nvj {

class FrameProbe {
public:
    static constexpr int kSlots = 3;
    static constexpr int kTapsPerAxis = 8;

    bool init();
    void release();
    bool ready() const { return ready_; }
    bool capture(GLuint texture, double stamp);
    bool collect(ProbeFrame& frame, double& stamp);

    long long captures() const { return captures_; }
    long long collected() const { return collected_; }
    long long skipped() const { return skipped_; }
    const LogHistogram& cost() const { return cost_; }
    const std::string& error() const { return error_; }

private:
    bool ready_ = false;
    GLuint program_ = 0;
    GLuint vao_ = 0;
    GLuint fbo_ = 0;
    GLuint target_ = 0;
    GLint sourceUniform_ = -1;
    std::array<GLuint, kSlots> buffers_{};
    std::array<GLsync, kSlots> fences_{};
    std::array<double, kSlots> stamps_{};
    int head_ = 0;
    int tail_ = 0;
    int pending_ = 0;
    long long captures_ = 0;
    long long collected_ = 0;
    long long skipped_ = 0;
    LogHistogram cost_;
    std::string error_;
};

}
