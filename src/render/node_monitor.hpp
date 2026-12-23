#pragma once

#include "core/node_graph.hpp"
#include "render/gl_util.hpp"

#include <array>
#include <string>

namespace nvj {

constexpr int kNodeMonitorWidth = 480;
constexpr int kNodeMonitorHeight = 270;
constexpr unsigned long long kNodeMonitorIdleFrames = 120;

struct NodeMonitorRequest {
    int effect = -1;
    unsigned long long hash = 0;
    GraphMode mode = GraphMode::Effect;
    PortType type = PortType::Vec4;
    std::array<float, kGraphControls> controls{};
    int layer = -1;
    float progress = 0.5f;
    float probeX = 0.5f;
    float probeY = 0.5f;
    unsigned long long frame = ~0ull;
};

class NodeProbe {
public:
    void start(const RenderTarget& target, int x, int y, unsigned long long hash);
    bool collect(std::array<float, 4>& value, unsigned long long& hash);
    void release();

private:
    struct Slot {
        GLuint buffer = 0;
        GLsync fence = nullptr;
        unsigned long long hash = 0;
    };
    std::array<Slot, 3> slots_{};
    size_t next_ = 0;
    size_t oldest_ = 0;
};

struct NodeMonitorState {
    RenderTarget first;
    RenderTarget second;
    RenderTarget raw;
    RenderTarget view;
    RenderTarget source;
    int sourceLayer = -1;
    unsigned long long sourceFrame = 0;
    bool ready = false;
    bool waiting = false;
    std::string error;
    unsigned long long shownHash = 0;
    bool sampled = false;
    unsigned long long sampleHash = 0;
    std::array<float, 4> sample{};
    NodeProbe probe;
    GLuint program = 0;
    GLint programTex = -1;
    GLint programOpaque = -1;
    bool programTried = false;

    GLuint texture() const { return ready ? view.texture : 0; }
};

}
