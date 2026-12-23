#pragma once

#include "core/frame_lock.hpp"
#include "core/display_claim.hpp"
#include "core/output_map.hpp"
#include "render/output_window.hpp"
#include "render/texture_history.hpp"

#include <array>
#include <chrono>

struct GLFWwindow;

namespace nvj {

struct DisplayChanges {
    int lost = 0;
    int returned = 0;
    int shared = 0;
};

class OutputManager {
public:
    void setKeepFrame(int index, bool keep) {
        if (index >= 0 && index < kMaxOutputs) {
            keepFrames_[static_cast<size_t>(index)] = keep;
        }
    }
    void setStrip(int index, const DmxStrip* strip, const StripShape& shape) {
        if (index >= 0 && index < kMaxOutputs) {
            windows_[static_cast<size_t>(index)].setStrip(strip, shape);
        }
    }
    GLuint frameTexture(int index) const { return index >= 0 && index < kMaxOutputs ? windows_[static_cast<size_t>(index)].frameTexture() : 0; }
    int frameWidth(int index) const { return index >= 0 && index < kMaxOutputs ? windows_[static_cast<size_t>(index)].frameWidth() : 0; }
    int frameHeight(int index) const { return index >= 0 && index < kMaxOutputs ? windows_[static_cast<size_t>(index)].frameHeight() : 0; }
    bool pictureSize(int index, int& width, int& height) const { return index >= 0 && index < kMaxOutputs && windows_[static_cast<size_t>(index)].pictureSize(width, height); }
    static void watchDisplays();
    static void stopWatchingDisplays();
    OutputManager() { markerSelected_.fill(-1); }
    void attach(std::array<OutputSpec, kMaxOutputs>* specs) { specs_ = specs; }
    std::array<OutputSpec, kMaxOutputs>& specs() { return *specs_; }
    const std::array<OutputSpec, kMaxOutputs>& specs() const { return *specs_; }

    bool open(int index, GLFWwindow* share);
    int openEnabled(GLFWwindow* share, bool fullscreen);
    bool openWindowed(int index, GLFWwindow* share);
    int openEnabledWindowed(GLFWwindow* share);
    void close(int index);
    void closeAll();
    bool isOpen(int index) const;
    bool anyOpen() const;
    int openCount() const;
    bool isFullscreen(int index) const;
    bool anyFullscreen() const;
    void setFullscreen(int index, bool fullscreen);
    void chooseMonitor(int index, int monitorIndex);
    bool displayLost(int index) const;
    MonitorResolution displayOf(int index, const std::vector<MonitorInfo>& monitors) const;
    bool anyDisplayLost() const;
    DisplayChanges takeDisplayChanges();
    void toggleFullscreen(GLFWwindow* share);
    void setTestPattern(int index, bool on);
    void setFrozen(int index, bool on);
    bool frozen(int index) const;
    void liftFreeze(bool on) { freezeLifted_ = on; }
    bool testPattern(int index) const;
    void setMarkers(int index, bool on, int selected);
    void setOverlay(int index, int identify, int fps);
    bool markers(int index) const;
    bool depthAvailable(int index) const;
    const DisplayPath* displayPath(int index) const;
    bool tenBitRequested(int index) const;
    void setSwapGroup(bool wanted, bool barrier);
    SwapGroupStatus swapGroup() const;
    bool tenBitRefused(int index) const;
    void render(GLuint texture, int width, int height);
    bool capture(int index, GLuint texture, int width, int height, OutputCapture& out);
    size_t gpuBytes() const;
    size_t budgetBytes() const { return budget_; }
    void setBudgetBytes(size_t bytes) { budget_ = bytes; }
    const OutputNdiStatus& ndiStatus(int index) const;
    const OutputNdiStatus& omtStatus(int index) const;
    std::string omtAddress(int index) const;
    void setFrameLock(bool on);
    bool frameLock() const { return frameLock_; }
    void setSyncBars(bool on) { syncBars_ = on; }
    bool syncBars() const { return syncBars_; }
    const SkewTracker& skew() const { return skew_; }
    void resetSkew() {
        skew_.reset();
        timing_.reset();
    }
    const SwapTimingTracker& timing() const { return timing_; }
    long long frameCount() const { return frame_; }
    bool historyActive() const { return history_.active(); }
    size_t historyBytes() const { return history_.gpuBytes(); }

private:
    std::array<bool, kMaxOutputs> keepFrames_{};
    bool swapWanted_ = false;
    static bool valid(int index) { return index >= 0 && index < kMaxOutputs; }
    void reconcileDisplays();
    DisplayClaims claimsNow(const std::vector<MonitorInfo>& monitors) const;
    GLuint sourceFor(int index, GLuint texture) const;
    int syncValueFor(int index) const;

    std::array<OutputSpec, kMaxOutputs>* specs_ = nullptr;
    std::array<OutputWindow, kMaxOutputs> windows_;
    size_t budget_ = kOutputGpuBudgetBytes;
    std::array<bool, kMaxOutputs> patterns_{};
    std::array<bool, kMaxOutputs> frozen_{};
    std::array<bool, kMaxOutputs> frozenTaken_{};
    bool freezeLifted_ = false;
    std::array<TextureHistory, kMaxOutputs> frozenCopy_;
    std::array<bool, kMaxOutputs> markers_{};
    std::array<int, kMaxOutputs> markerSelected_{};
    TextureHistory history_;
    SkewTracker skew_;
    SwapTimingTracker timing_;
    std::chrono::steady_clock::time_point epoch_ = std::chrono::steady_clock::now();
    long long frame_ = 0;
    unsigned seenDisplayEvents_ = 0;
    long long lastDisplayCheck_ = 0;
    DisplayChanges pendingChanges_;
    int sharedReported_ = 0;
    bool frameLock_ = true;
    bool syncBars_ = false;
};

}
