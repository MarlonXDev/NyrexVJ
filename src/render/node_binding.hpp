#pragma once

#include "core/node_inputs.hpp"
#include "core/stoppable_thread.hpp"
#include "render/gl_util.hpp"
#include "scene3d/scene_model.hpp"

#include <array>
#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

class TextPlayer;

constexpr GLuint kNodePictureUnit = 16;
constexpr GLuint kNodeLutUnit = 22;
constexpr GLuint kNodeMemoryUnit = 24;
constexpr GLuint kNodePersonUnit = 25;
constexpr GLuint kNodeDepthUnit = 26;
constexpr GLuint kNodePreviousUnit = 27;
constexpr GLuint kNodeUnitEnd = 28;
constexpr unsigned long long kNodePictureIdleFrames = 300;
constexpr unsigned long long kNodePictureShortIdle = 30;
constexpr size_t kManyNodePictures = 8;
constexpr size_t kMaxOpenNodePictures = 24;

struct NodeLocations {
    bool any = false;
    bool textures = false;
    GLint signals = -1;
    GLint macros = -1;
    GLint flux = -1;
    GLint memory = -1;
    GLint start = -1;
    GLint previous = -1;
    GLint person = -1;
    GLint personOn = -1;
    GLint personFit = -1;
    GLint depth = -1;
    GLint depthOn = -1;
    std::array<GLint, kMaxNodePictures> picture{};
    std::array<GLint, kMaxNodePictures> pictureOn{};
    std::array<GLint, kMaxNodeLuts> lut{};
    std::array<GLint, kMaxNodeLuts> lutOn{};
    std::array<GLint, kMaxNodeLuts> lutScale{};
    std::array<GLint, kMaxNodeLuts> lutOffset{};

    NodeLocations();
};

NodeLocations nodeLocationsFor(GLuint program);

struct NodeLut {
    GLuint texture = 0;
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    std::array<float, 3> offset{};
};

struct NodeImageJob {
    std::string path;
    long long knownStamp = 0;
    long long stamp = 0;
    bool unchanged = false;
    SceneImage image;
    std::string error;
    std::atomic<bool> done{false};
};

class NodeImageLoader {
public:
    NodeImageLoader();
    ~NodeImageLoader();
    std::shared_ptr<NodeImageJob> request(const std::string& path, long long knownStamp, bool wait);
    void stop();

private:
    struct Queue;
    std::shared_ptr<Queue> queue_;
    StoppableThread thread_;
};

struct NodePictureState {
    NodePictureState();
    ~NodePictureState();
    NodePictureState(const NodePictureState&) = delete;
    NodePictureState& operator=(const NodePictureState&) = delete;

    RenderTarget target;
    GLuint image = 0;
    long long stamp = 0;
    unsigned long long checked = 0;
    std::shared_ptr<NodeImageJob> job;
    std::unique_ptr<TextPlayer> text;
    int clip = -1;
    unsigned long long clipChecked = 0;
    unsigned long long drawn = ~0ull;
    unsigned long long used = 0;
    bool ok = false;

    GLuint texture() const { return image != 0 ? image : target.texture; }
    bool loading() const;
    void release();
};

}
