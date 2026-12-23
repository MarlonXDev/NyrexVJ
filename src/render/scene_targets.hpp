#pragma once

#include "render/gl_util.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nvj {

struct StageKey {
    int width = 0;
    int height = 0;
    int samples = 0;
    bool light = false;
    bool deep = false;
    bool weights = false;
    bool operator==(const StageKey&) const = default;
};

int sceneSampleLimit();
int affordableSamples(int wanted, const StageKey& key);
size_t stageBytes(const StageKey& key);

constexpr int kGlowMaxLevels = 7;
constexpr std::uint64_t kSceneIdleFrames = 180;
constexpr std::uint64_t kSceneRetryFrames = 600;

class SceneSurface {
public:
    SceneSurface() = default;
    ~SceneSurface() { destroy(); }
    SceneSurface(const SceneSurface&) = delete;
    SceneSurface& operator=(const SceneSurface&) = delete;

    bool attach(const RenderTarget& target);
    bool allocate(const StageKey& key);
    void destroy();
    void bindScene() const;
    bool prepareCopy(std::uint64_t frame);
    bool prepareWeighted(std::uint64_t frame);
    bool prepareGlow(std::uint64_t frame);
    bool prepareBeams(std::uint64_t frame);
    GLuint readableDepth(std::uint64_t frame);
    void trim(std::uint64_t frame);

    bool active() const { return fbo_ != 0; }
    bool own() const { return own_; }
    const StageKey& key() const { return key_; }
    int width() const { return key_.width; }
    int height() const { return key_.height; }
    int samples() const { return key_.samples; }
    GLuint fbo() const { return fbo_; }
    GLuint color() const { return color_; }
    GLuint weights() const { return weights_; }
    GLuint copyFbo() const { return copyFbo_; }
    GLuint copyTexture() const { return copyTexture_; }
    GLuint weightedFbo() const { return weightedFbo_; }
    GLuint weightedAccum() const { return weightedAccum_; }
    GLuint weightedReveal() const { return weightedReveal_; }

    struct Level {
        GLuint fbo = 0;
        GLuint texture = 0;
        int width = 0;
        int height = 0;
    };
    int glowLevels() const { return glowLevels_; }
    const Level& glowDown(int level) const { return glowDown_[static_cast<size_t>(level)]; }
    const Level& glowUp(int level) const { return glowUp_[static_cast<size_t>(level)]; }
    const Level& beam(int which) const { return beams_[static_cast<size_t>(which)]; }

    size_t depthBytes() const;
    size_t copyBytes() const;
    size_t weightedBytes() const;
    size_t extraBytes() const;

private:
    void releaseCopy();
    void releaseWeighted();
    void releaseGlow();
    void releaseBeams();
    void releaseDepthCopy();
    void attachDepth() const;
    bool refused(std::uint64_t frame);

    std::uint64_t retryFrame_ = 0;
    StageKey key_;
    bool own_ = false;
    GLuint fbo_ = 0;
    GLuint depth_ = 0;
    GLuint color_ = 0;
    GLuint weights_ = 0;
    GLuint copyFbo_ = 0;
    GLuint copyTexture_ = 0;
    int copyWidth_ = 0;
    int copyHeight_ = 0;
    std::uint64_t copyUsed_ = 0;
    GLuint weightedFbo_ = 0;
    GLuint weightedAccum_ = 0;
    GLuint weightedReveal_ = 0;
    int weightedWidth_ = 0;
    int weightedHeight_ = 0;
    std::uint64_t weightedUsed_ = 0;
    GLuint depthCopyFbo_ = 0;
    GLuint depthCopy_ = 0;
    std::uint64_t depthCopyUsed_ = 0;
    std::array<Level, kGlowMaxLevels> glowDown_{};
    std::array<Level, kGlowMaxLevels> glowUp_{};
    int glowLevels_ = 0;
    std::uint64_t glowUsed_ = 0;
    std::array<Level, 2> beams_{};
    std::uint64_t beamsUsed_ = 0;
};

}
