#include "render/output_manager.hpp"

#include <GLFW/glfw3.h>

#include "core/log.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <string>
#include <vector>

namespace nvj {

namespace {

constexpr long long kRefreshReadInterval = 120;
constexpr long long kDisplayRecheckInterval = 120;

std::atomic<unsigned> gDisplayEvents{0};
GLFWmonitorfun gPreviousMonitorCallback = nullptr;
bool gWatchingDisplays = false;

void onMonitorEvent(GLFWmonitor* monitor, int action) {
    const char* name = monitor != nullptr ? glfwGetMonitorName(monitor) : nullptr;
    logLine(std::string(action == GLFW_CONNECTED ? "Display connected: " : "Display disconnected: ") + (name != nullptr ? name : "unknown"));
    gDisplayEvents.fetch_add(1);
    if (gPreviousMonitorCallback != nullptr) {
        gPreviousMonitorCallback(monitor, action);
    }
}

void adoptDisplay(int output, OutputSpec& spec, const MonitorResolution& resolution, const std::vector<MonitorInfo>& monitors, bool shared = false) {
    if (shared) {
        return;
    }
    if (spec.monitor != resolution.index) {
        logLine("Output " + std::to_string(output + 1) + " follows its display from position " + std::to_string(spec.monitor + 1) + " to " + std::to_string(resolution.index + 1));
        spec.monitor = resolution.index;
    }
    if (!resolution.ambiguous) {
        const MonitorId current = monitorIdOf(monitors[static_cast<size_t>(resolution.index)]);
        if (!(spec.monitorId == current)) {
            spec.monitorId = current;
        }
    }
}

}

void OutputManager::watchDisplays() {
    if (gWatchingDisplays) {
        return;
    }
    gPreviousMonitorCallback = glfwSetMonitorCallback(&onMonitorEvent);
    gWatchingDisplays = true;
}

void OutputManager::stopWatchingDisplays() {
    if (!gWatchingDisplays) {
        return;
    }
    GLFWmonitorfun current = glfwSetMonitorCallback(gPreviousMonitorCallback);
    if (current != &onMonitorEvent) {
        glfwSetMonitorCallback(current);
    }
    gPreviousMonitorCallback = nullptr;
    gWatchingDisplays = false;
}

static_assert(kTimingOutputs >= kMaxOutputs);

DisplayClaims OutputManager::claimsNow(const std::vector<MonitorInfo>& monitors) const {
    std::vector<DisplayWish> wishes(static_cast<size_t>(kMaxOutputs));
    if (specs_ != nullptr) {
        for (int i = 0; i < kMaxOutputs; ++i) {
            const OutputSpec& spec = (*specs_)[static_cast<size_t>(i)];
            DisplayWish& wish = wishes[static_cast<size_t>(i)];
            wish.active = spec.enabled || i == 0;
            wish.index = spec.monitor;
            wish.id = spec.monitorId;
        }
    }
    return resolveDisplayClaims(wishes, monitors);
}

bool OutputManager::open(int index, GLFWwindow* share) {
    if (!valid(index) || specs_ == nullptr) {
        return false;
    }
    OutputSpec& spec = (*specs_)[static_cast<size_t>(index)];
    if (windows_[static_cast<size_t>(index)].isOpen()) {
        return true;
    }
    const std::vector<MonitorInfo> monitors = OutputWindow::monitors();
    const DisplayClaims claims = claimsNow(monitors);
    const MonitorResolution resolution = claims.resolved[static_cast<size_t>(index)];
    if (!windows_[static_cast<size_t>(index)].open(share, index, resolution.index, spec.fullscreen && !spec.virtualScreen, spec.tenBit, spec.virtualScreen, spec.virtualWidth, spec.virtualHeight)) {
        return false;
    }
    if (resolution.found() && !spec.virtualScreen) {
        adoptDisplay(index, spec, resolution, monitors, claims.shared[static_cast<size_t>(index)]);
    }
    if (spec.fullscreen && windows_[static_cast<size_t>(index)].displayLost()) {
        ++pendingChanges_.lost;
    }
    return true;
}

int OutputManager::openEnabled(GLFWwindow* share, bool fullscreen) {
    if (specs_ == nullptr) {
        return 0;
    }
    int opened = 0;
    for (int i = 0; i < kMaxOutputs; ++i) {
        OutputSpec& spec = (*specs_)[static_cast<size_t>(i)];
        if (!spec.enabled && i != 0) {
            continue;
        }
        if (fullscreen && !spec.virtualScreen) {
            spec.fullscreen = true;
        }
        if (open(i, share)) {
            ++opened;
        }
    }
    return opened;
}

bool OutputManager::openWindowed(int index, GLFWwindow* share) {
    if (!valid(index) || specs_ == nullptr) {
        return false;
    }
    if (!windows_[static_cast<size_t>(index)].isOpen()) {
        (*specs_)[static_cast<size_t>(index)].fullscreen = false;
    }
    return open(index, share);
}

int OutputManager::openEnabledWindowed(GLFWwindow* share) {
    if (specs_ == nullptr) {
        return 0;
    }
    int opened = 0;
    for (int i = 0; i < kMaxOutputs; ++i) {
        if (!(*specs_)[static_cast<size_t>(i)].enabled && i != 0) {
            continue;
        }
        if (openWindowed(i, share)) {
            ++opened;
        }
    }
    return opened;
}

void OutputManager::close(int index) {
    if (valid(index)) {
        windows_[static_cast<size_t>(index)].close();
    }
}

void OutputManager::closeAll() {
    for (OutputWindow& window : windows_) {
        window.close();
    }
    history_.release();
}

void OutputManager::setFrameLock(bool on) {
    if (frameLock_ != on) {
        frameLock_ = on;
        skew_.reset();
        timing_.reset();
    }
}

GLuint OutputManager::sourceFor(int index, GLuint texture) const {
    if (specs_ == nullptr) {
        return texture;
    }
    const int delay = clampDelay((*specs_)[static_cast<size_t>(index)].delayFrames);
    if (delay == 0) {
        return texture;
    }
    const GLuint delayed = history_.texture(delay);
    return delayed != 0 ? delayed : texture;
}

int OutputManager::syncValueFor(int index) const {
    if (!syncBars_ || specs_ == nullptr) {
        return -1;
    }
    return syncBarValue(frame_, (*specs_)[static_cast<size_t>(index)].delayFrames);
}

bool OutputManager::isOpen(int index) const {
    return valid(index) && windows_[static_cast<size_t>(index)].isOpen();
}

bool OutputManager::anyOpen() const {
    return openCount() > 0;
}

int OutputManager::openCount() const {
    int count = 0;
    for (const OutputWindow& window : windows_) {
        if (window.isOpen()) {
            ++count;
        }
    }
    return count;
}

bool OutputManager::isFullscreen(int index) const {
    return valid(index) && windows_[static_cast<size_t>(index)].isFullscreen();
}

bool OutputManager::anyFullscreen() const {
    for (const OutputWindow& window : windows_) {
        if (window.isOpen() && window.isFullscreen()) {
            return true;
        }
    }
    return false;
}

void OutputManager::setFullscreen(int index, bool fullscreen) {
    if (!valid(index) || specs_ == nullptr) {
        return;
    }
    OutputSpec& spec = (*specs_)[static_cast<size_t>(index)];
    spec.fullscreen = fullscreen;
    OutputWindow& window = windows_[static_cast<size_t>(index)];
    if (!window.isOpen()) {
        return;
    }
    if (!fullscreen) {
        window.setFullscreen(false, spec.monitor);
        return;
    }
    const std::vector<MonitorInfo> monitors = OutputWindow::monitors();
    const DisplayClaims claims = claimsNow(monitors);
    const MonitorResolution resolution = claims.resolved[static_cast<size_t>(index)];
    if (!resolution.found()) {
        window.waitForDisplay();
        return;
    }
    adoptDisplay(index, spec, resolution, monitors, claims.shared[static_cast<size_t>(index)]);
    window.setFullscreen(true, resolution.index);
}

void OutputManager::chooseMonitor(int index, int monitorIndex) {
    if (!valid(index) || specs_ == nullptr) {
        return;
    }
    OutputSpec& spec = (*specs_)[static_cast<size_t>(index)];
    const std::vector<MonitorInfo> monitors = OutputWindow::monitors();
    spec.monitor = std::max(monitorIndex, 0);
    spec.monitorId = monitorIndex >= 0 && monitorIndex < static_cast<int>(monitors.size()) ? monitorIdOf(monitors[static_cast<size_t>(monitorIndex)]) : MonitorId{};
    OutputWindow& window = windows_[static_cast<size_t>(index)];
    if (window.isOpen() && spec.fullscreen) {
        window.setFullscreen(true, spec.monitor);
    }
}

MonitorResolution OutputManager::displayOf(int index, const std::vector<MonitorInfo>& monitors) const {
    if (!valid(index) || specs_ == nullptr) {
        return MonitorResolution{};
    }
    return claimsNow(monitors).resolved[static_cast<size_t>(index)];
}

bool OutputManager::displayLost(int index) const {
    return valid(index) && windows_[static_cast<size_t>(index)].isOpen() && windows_[static_cast<size_t>(index)].displayLost();
}

bool OutputManager::anyDisplayLost() const {
    for (const OutputWindow& window : windows_) {
        if (window.isOpen() && window.displayLost()) {
            return true;
        }
    }
    return false;
}

DisplayChanges OutputManager::takeDisplayChanges() {
    const DisplayChanges changes = pendingChanges_;
    pendingChanges_ = DisplayChanges{};
    return changes;
}

void OutputManager::reconcileDisplays() {
    const unsigned events = gDisplayEvents.load();
    const bool periodic = frame_ - lastDisplayCheck_ >= kDisplayRecheckInterval;
    if (events == seenDisplayEvents_ && !periodic) {
        return;
    }
    seenDisplayEvents_ = events;
    lastDisplayCheck_ = frame_;
    if (!anyOpen()) {
        return;
    }
    const std::vector<MonitorInfo> monitors = OutputWindow::monitors();
    const DisplayClaims claims = claimsNow(monitors);
    if (claims.sharedPairs > sharedReported_) {
        pendingChanges_.shared += claims.sharedPairs - sharedReported_;
        logLine("Two outputs resolve to the same display although they remember different displays; both keep what they remember and nothing was moved");
    }
    sharedReported_ = claims.sharedPairs;
    for (int i = 0; i < kMaxOutputs; ++i) {
        OutputWindow& window = windows_[static_cast<size_t>(i)];
        if (!window.isOpen() || window.hidden()) {
            continue;
        }
        OutputSpec& spec = (*specs_)[static_cast<size_t>(i)];
        if (!window.displayLost()) {
            spec.fullscreen = window.isFullscreen();
        }
        const bool wasLost = window.displayLost();
        const MonitorResolution resolution = claims.resolved[static_cast<size_t>(i)];
        window.reconcileDisplay(spec.fullscreen, resolution.index);
        if (resolution.found()) {
            adoptDisplay(i, spec, resolution, monitors, claims.shared[static_cast<size_t>(i)]);
        }
        if (!wasLost && window.displayLost()) {
            ++pendingChanges_.lost;
        } else if (wasLost && !window.displayLost()) {
            ++pendingChanges_.returned;
        }
    }
}

void OutputManager::toggleFullscreen(GLFWwindow* share) {
    if (!anyOpen()) {
        openEnabled(share, true);
        return;
    }
    const bool target = !anyFullscreen();
    for (int i = 0; i < kMaxOutputs; ++i) {
        if (isOpen(i) && !windows_[static_cast<size_t>(i)].hidden()) {
            setFullscreen(i, target);
        }
    }
}

void OutputManager::setFrozen(int index, bool on) {
    if (!valid(index)) {
        return;
    }
    const size_t i = static_cast<size_t>(index);
    if (!on) {
        frozenCopy_[i].release();
        frozenTaken_[i] = false;
    }
    frozen_[i] = on;
}

bool OutputManager::frozen(int index) const {
    return valid(index) && frozen_[static_cast<size_t>(index)];
}

void OutputManager::setTestPattern(int index, bool on) {
    if (valid(index)) {
        patterns_[static_cast<size_t>(index)] = on;
    }
}

bool OutputManager::testPattern(int index) const {
    return valid(index) && patterns_[static_cast<size_t>(index)];
}

void OutputManager::setMarkers(int index, bool on, int selected) {
    if (valid(index)) {
        markers_[static_cast<size_t>(index)] = on;
        markerSelected_[static_cast<size_t>(index)] = selected;
        windows_[static_cast<size_t>(index)].setMarkers(on, selected);
    }
}

void OutputManager::setOverlay(int index, int identify, int fps) {
    if (valid(index)) {
        windows_[static_cast<size_t>(index)].setOverlay(identify, fps);
    }
}

bool OutputManager::markers(int index) const {
    return valid(index) && markers_[static_cast<size_t>(index)];
}

bool OutputManager::depthAvailable(int index) const {
    return valid(index) && windows_[static_cast<size_t>(index)].isOpen() && windows_[static_cast<size_t>(index)].depthAvailable();
}

void OutputManager::setSwapGroup(bool wanted, bool barrier) {
    bool first = true;
    for (OutputWindow& window : windows_) {
        const bool chosen = wanted && first && window.isOpen();
        window.setSwapGroup(chosen, barrier);
        if (window.isOpen()) {
            first = false;
        }
    }
    swapWanted_ = wanted;
}

SwapGroupStatus OutputManager::swapGroup() const {
    for (int i = 0; i < kMaxOutputs; ++i) {
        const OutputWindow& window = windows_[static_cast<size_t>(i)];
        if (window.isOpen()) {
            SwapGroupStatus status = window.swapGroupStatus();
            status.output = i;
            if (!swapWanted_) {
                status.state = SwapGroupState::Off;
            }
            return status;
        }
    }
    SwapGroupStatus none;
    none.state = swapWanted_ ? SwapGroupState::NoWindow : SwapGroupState::Off;
    return none;
}

bool OutputManager::tenBitRequested(int index) const {
    return valid(index) && windows_[static_cast<size_t>(index)].isOpen() && windows_[static_cast<size_t>(index)].tenBitRequested();
}

bool OutputManager::tenBitRefused(int index) const {
    return valid(index) && windows_[static_cast<size_t>(index)].isOpen() && windows_[static_cast<size_t>(index)].tenBitRefused();
}

const DisplayPath* OutputManager::displayPath(int index) const {
    return valid(index) && windows_[static_cast<size_t>(index)].isOpen() ? &windows_[static_cast<size_t>(index)].displayPath() : nullptr;
}

void OutputManager::render(GLuint texture, int width, int height) {
    if (specs_ == nullptr) {
        return;
    }
    using Clock = std::chrono::steady_clock;
    reconcileDisplays();
    int maxDelay = 0;
    for (int i = 0; i < kMaxOutputs; ++i) {
        if (windows_[static_cast<size_t>(i)].isOpen()) {
            maxDelay = std::max(maxDelay, clampDelay((*specs_)[static_cast<size_t>(i)].delayFrames));
        }
    }
    history_.update(texture, width, height, maxDelay);
    ++frame_;

    GLFWwindow* previous = glfwGetCurrentContext();
    std::array<int, kMaxOutputs> drawn{};
    std::array<Clock::time_point, kMaxOutputs> stamps{};
    std::array<double, kTimingOutputs> swapSeconds{};
    unsigned swapMask = 0;
    int drawnCount = 0;
    int stampCount = 0;
    const auto recordSwap = [&](int output) {
        const Clock::time_point now = Clock::now();
        stamps[static_cast<size_t>(stampCount++)] = now;
        swapSeconds[static_cast<size_t>(output)] = std::chrono::duration<double>(now - epoch_).count();
        swapMask |= 1u << output;
    };
    std::array<int, kMaxOutputs> order{};
    int ordered = 0;
    for (int pass = 0; pass < 2; ++pass) {
        for (int k = 0; k < kMaxOutputs; ++k) {
            if (windows_[static_cast<size_t>(k)].hidden() == (pass == 0)) {
                order[static_cast<size_t>(ordered++)] = k;
            }
        }
    }
    for (int i : order) {
        OutputWindow& window = windows_[static_cast<size_t>(i)];
        if (!window.isOpen()) {
            timing_.clear(i);
            continue;
        }
        if (window.takeFullscreenRequest()) {
            if (window.isFullscreen()) {
                setFullscreen(i, false);
            } else {
                chooseMonitor(i, window.monitorIndexUnderWindow());
                setFullscreen(i, true);
            }
        }
        if (frame_ % kRefreshReadInterval == 0) {
            window.updateRefreshRate();
        }
        timing_.setNominalHz(i, window.refreshRate());
        OutputSpec& spec = (*specs_)[static_cast<size_t>(i)];
        window.setKeepFrame(keepFrames_[static_cast<size_t>(i)] || spec.virtualScreen);
        const size_t others = gpuBytes() - window.ndiBytes();
        window.setNdiBudget(others >= budget_ ? 0 : budget_ - others);
        window.setMarkers(markers_[static_cast<size_t>(i)], markerSelected_[static_cast<size_t>(i)]);
        GLuint source = sourceFor(i, texture);
        if (frozen_[static_cast<size_t>(i)] && !freezeLifted_) {
            TextureHistory& copy = frozenCopy_[static_cast<size_t>(i)];
            if (!frozenTaken_[static_cast<size_t>(i)]) {
                copy.update(source, width, height, 0);
                frozenTaken_[static_cast<size_t>(i)] = copy.texture(0) != 0;
            }
            if (copy.texture(0) != 0) {
                source = copy.texture(0);
            }
        }
        const bool ok = window.draw(source, width, height, spec, patterns_[static_cast<size_t>(i)], syncValueFor(i));
        if (window.isOpen() && !window.displayLost()) {
            spec.fullscreen = window.isFullscreen();
        }
        if (!ok) {
            continue;
        }
        if (frameLock_) {
            drawn[static_cast<size_t>(drawnCount++)] = i;
        } else {
            window.swap(true);
            recordSwap(i);
        }
    }
    if (frameLock_) {
        for (int k = 0; k < drawnCount; ++k) {
            windows_[static_cast<size_t>(drawn[static_cast<size_t>(k)])].swap(false);
            recordSwap(drawn[static_cast<size_t>(k)]);
        }
        if (drawnCount > 0) {
            glfwMakeContextCurrent(previous);
        }
    }
    if (stampCount >= 2) {
        skew_.add(std::chrono::duration<double, std::milli>(stamps[static_cast<size_t>(stampCount - 1)] - stamps[0]).count());
    }
    timing_.addFrame(swapSeconds, swapMask);
}

bool OutputManager::capture(int index, GLuint texture, int width, int height, OutputCapture& out) {
    if (!isOpen(index) || specs_ == nullptr) {
        return false;
    }
    OutputWindow& window = windows_[static_cast<size_t>(index)];
    const size_t others = gpuBytes() - window.ndiBytes();
    window.setNdiBudget(others >= budget_ ? 0 : budget_ - others);
    window.setMarkers(markers_[static_cast<size_t>(index)], markerSelected_[static_cast<size_t>(index)]);
    if (window.draw(sourceFor(index, texture), width, height, (*specs_)[static_cast<size_t>(index)], patterns_[static_cast<size_t>(index)], syncValueFor(index), &out)) {
        window.swap(true);
    }
    return out.width > 0 && out.height > 0;
}

const OutputNdiStatus& OutputManager::ndiStatus(int index) const {
    static const OutputNdiStatus none;
    return valid(index) ? windows_[static_cast<size_t>(index)].ndiStatus() : none;
}

const OutputNdiStatus& OutputManager::omtStatus(int index) const {
    static const OutputNdiStatus none;
    return valid(index) ? windows_[static_cast<size_t>(index)].omtStatus() : none;
}

std::string OutputManager::omtAddress(int index) const {
    return valid(index) ? windows_[static_cast<size_t>(index)].omtAddress() : std::string();
}

size_t OutputManager::gpuBytes() const {
    size_t total = 0;
    for (const OutputWindow& window : windows_) {
        total += window.gpuBytes();
    }
    return total + history_.gpuBytes();
}

}
