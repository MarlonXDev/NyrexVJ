#pragma once

#include <functional>
#include <memory>

#include "render/spout_output.hpp"

#include "core/display_path.hpp"
#include "render/swap_group_link.hpp"
#include "core/monitor_id.hpp"
#include "core/mask_images.hpp"
#include "core/frame_sender.hpp"
#include "core/output_map.hpp"
#include "core/spatial_mesh.hpp"
#include "render/color_gpu.hpp"
#include "render/dmx_strip.hpp"
#include "render/readback_ring.hpp"
#include "render/slice_labels.hpp"

#include <glad/gl.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct GLFWwindow;
struct GLFWmonitor;

namespace nvj {

struct OutputCapture {
    std::vector<uint8_t> rgb;
    int width = 0;
    int height = 0;
};

struct OutputNdiStatus {
    bool wanted = false;
    bool active = false;
    bool tooLarge = false;
    bool overBudget = false;
    int connections = 0;
    std::string error;
};

class OutputWindow {
public:
    OutputWindow() = default;
    OutputWindow(const OutputWindow&) = delete;
    OutputWindow& operator=(const OutputWindow&) = delete;
    ~OutputWindow();

    bool open(GLFWwindow* share, int index, int monitorIndex, bool fullscreen, bool tenBit = false, bool hidden = false, int hiddenWidth = 1920, int hiddenHeight = 1080);
    bool hidden() const { return hidden_; }
    void setKeepFrame(bool keep) {
        frameFresh_ = frameFresh_ && keep;
        keepFrame_ = keep;
    }
    void setStrip(const DmxStrip* strip, const StripShape& shape) {
        strip_ = strip;
        stripShape_ = shape;
    }
    GLuint frameTexture() const { return (keepFrame_ && frameFresh_) || hidden_ ? frameTexture_ : 0; }
    int frameWidth() const { return frameTextureWidth_; }
    int frameHeight() const { return frameTextureHeight_; }
    bool pictureSize(int& width, int& height) const;
    bool tenBitRequested() const { return tenBitRequested_; }
    void setSwapGroup(bool wanted, bool barrier) {
        swapWanted_ = wanted;
        swapBarrier_ = barrier;
    }
    const SwapGroupStatus& swapGroupStatus() const { return swapStatus_; }
    bool tenBitRefused() const { return tenBitRefused_; }
    void close();
    bool isOpen() const { return window_ != nullptr; }
    bool isFullscreen() const { return fullscreen_; }
    const DisplayPath& displayPath() const { return displayPath_; }
    int monitorIndex() const { return monitorIndex_; }
    int refreshRate() const { return refreshHz_; }
    void updateRefreshRate();
    void setFullscreen(bool fullscreen, int monitorIndex);
    bool takeFullscreenRequest();
    int monitorIndexUnderWindow() const;
    bool displayLost() const { return displayLost_; }
    void waitForDisplay();
    void reconcileDisplay(bool wantFullscreen, int resolvedIndex);
    void render(GLuint texture, int textureWidth, int textureHeight, const OutputSpec& spec, bool testPattern, OutputCapture* capture = nullptr);
    bool draw(GLuint texture, int textureWidth, int textureHeight, const OutputSpec& spec, bool testPattern, int syncValue, OutputCapture* capture = nullptr);
    static void setSliceResolver(std::function<GLuint(const std::string&)> resolver);
    void swap(bool restoreContext);
    size_t gpuBytes() const;
    size_t ndiBytes() const;
    void setNdiBudget(size_t bytes) { ndiBudget_ = bytes; }
    void setMarkers(bool on, int selected) {
        markersOn_ = on;
        markerSelected_ = selected;
    }
    void setOverlay(int identify, int fps) {
        overlayIdentify_ = identify;
        overlayFps_ = fps;
    }
    bool depthAvailable() const { return depthBits_ > 0; }
    const OutputNdiStatus& ndiStatus() const { return ndiStatus_; }
    const OutputNdiStatus& omtStatus() const { return omtStatus_; }
    std::string omtAddress() const { return omt_.status().address; }

    static std::vector<MonitorInfo> monitors();
    static std::vector<MonitorDetails> monitorDetails();
    static int monitorCount();

private:
    void keepFrame(int width, int height, bool copy);
    GLuint hiddenFbo_ = 0;
    const DmxStrip* strip_ = nullptr;
    StripShape stripShape_;
    FullscreenTriangle stripTriangle_;
    SliceLabels sliceLabels_;
    bool hidden_ = false;
    bool keepFrame_ = false;
    bool frameFresh_ = false;
    GLuint frameTexture_ = 0;
    int frameTextureWidth_ = 0;
    int frameTextureHeight_ = 0;
    struct MeshProgram {
        GLuint program = 0;
        GLint texture = -1;
        GLint mask = -1;
        GLint maskOn = -1;
        GLint gain = -1;
        GLint tone = -1;
        GLint limit = -1;
        GLint black = -1;
        GLint rect = -1;
        GLint blend = -1;
        GLint shape = -1;
        GLint blendTone = -1;
        GLint brightness = -1;
        GLint pattern = -1;
        GLint sync = -1;
        GLint sliceGain = -1;
        GLint sliceTone = -1;
        GLint crop = -1;
        GLint cropOn = -1;
        GLint outline = -1;
        GLint outlineCount = -1;
        GLint feather = -1;
        GLint aspect = -1;
        DisplayUniforms display;
    };

    struct SliceGpu {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint ebo = 0;
        GLsizei indexCount = 0;
        int divisions = 0;
        size_t vboBytes = 0;
        size_t eboBytes = 0;
        OutputMapping mapping;
        bool meshValid = false;
        bool spatial = false;
        GLuint maskTexture = 0;
        int maskWidth = 0;
        int maskHeight = 0;
        SliceMask mask;
        std::vector<SliceMask> extraMasks;
        float aspect = 0.0f;
        std::shared_ptr<const MaskBitmap> maskBitmap;
        bool maskValid = false;
    };

    static void onKey(GLFWwindow* window, int key, int scancode, int action, int mods);
    void drawOverlay(int frameWidth, int frameHeight);
    int overlayIdentify_ = 0;
    int overlayFps_ = -1;
    void leaveFullscreen();
    bool createResources();
    DisplayPath displayPath_;
    SwapGroupLink swapLink_;
    SwapGroupStatus swapStatus_;
    bool swapWanted_ = false;
    bool swapBarrier_ = false;
    GLFWmonitor* swapMonitor_ = nullptr;
    unsigned long long swapLastCount_ = 0;
    int swapTicks_ = 0;
    void serviceSwapGroup();
    bool tenBitRequested_ = false;
    bool tenBitRefused_ = false;
    void destroyResources();
    bool ensureSlice(SliceGpu& slice);
    void releaseSlice(SliceGpu& slice);
    void releaseMask(SliceGpu& slice);
    bool buildMeshProgram(MeshProgram& out, const std::string& vertex, const std::string& fragment, const char* label);
    void configureAttributes(SliceGpu& slice, bool spatial);
    void uploadMesh(SliceGpu& slice, const OutputMapping& map);
    void uploadSpatialMesh(SliceGpu& slice, const OutputMapping& map);
    void drawMarkers(const OutputSpec& spec, int frameWidth, int frameHeight);
    void uploadMask(SliceGpu& slice, const SliceMask& mask, const std::vector<SliceMask>& extras = {});
    bool serviceOmt(const OutputSpec& spec);
    void updateNdi(const OutputSpec& spec, int width, int height);
    void updateSpout(const OutputSpec& spec, int width, int height);
    bool serviceNdi(const OutputSpec& spec);

    GLFWwindow* window_ = nullptr;
    MeshProgram flat_;
    MeshProgram spatial_;
    GLuint markerProgram_ = 0;
    GLuint markerVao_ = 0;
    GLuint markerVbo_ = 0;
    std::array<SliceGpu, kMaxSlices> slices_;
    GLint depthBits_ = 0;
    bool markersOn_ = false;
    int markerSelected_ = -1;
    int index_ = 0;
    FrameSender ndi_;
    std::unique_ptr<SpoutOutput> spout_;
    GLuint spoutTexture_ = 0;
    int spoutWidth_ = 0;
    float sourceAspect_ = 16.0f / 9.0f;
    int spoutHeight_ = 0;
    std::string ndiName_;
    ReadbackRing readback_;
    size_t ndiBudget_ = kOutputGpuBudgetBytes;
    OutputNdiStatus ndiStatus_;
    FrameSender omt_;
    std::string omtName_;
    int omtQuality_ = 0;
    OutputNdiStatus omtStatus_;
    std::chrono::steady_clock::time_point omtRetryAt_{};
    std::chrono::steady_clock::time_point ndiRetryAt_{};
    bool pendingSwap_ = false;
    bool fullscreen_ = false;
    bool fullscreenRequested_ = false;
    bool displayLost_ = false;
    int monitorIndex_ = 0;
    int refreshHz_ = 0;
    int windowedX_ = 100;
    int windowedY_ = 100;
    int windowedWidth_ = 1280;
    int windowedHeight_ = 720;
};

}
