#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <string>

namespace nvj {

enum class MonitorKind { Midi = 0, Osc = 1, Dmx = 2 };
constexpr int kMonitorKinds = 3;
constexpr size_t kMonitorLines = 200;
constexpr size_t kMonitorHistory = 240;
constexpr int kMonitorUniverses = 64;

struct MonitorLine {
    double time = 0.0;
    bool out = false;
    std::string text;
};

struct MonitorUniverse {
    std::array<std::uint8_t, 512> values{};
    int length = 0;
    unsigned long long frames = 0;
    double last = 0.0;
};

class ControlMonitor {
public:
    void setEnabled(bool on) { enabled_ = on; }
    bool enabled() const { return enabled_; }
    void setClock(double now) { now_ = now; }
    void add(MonitorKind kind, bool out, const std::string& text);
    void addDmx(int universe, const std::uint8_t* data, int length, bool out);
    void clear();
    void watch(int universe, int channel);
    const std::deque<MonitorLine>& lines(MonitorKind kind) const { return lines_[static_cast<size_t>(kind)]; }
    const std::map<int, MonitorUniverse>& universes() const { return universes_; }
    const std::deque<float>& history() const { return history_; }
    int watchedUniverse() const { return watchUniverse_; }
    int watchedChannel() const { return watchChannel_; }
    unsigned long long total(MonitorKind kind) const { return totals_[static_cast<size_t>(kind)]; }

private:
    bool enabled_ = false;
    double now_ = 0.0;
    std::array<std::deque<MonitorLine>, kMonitorKinds> lines_;
    std::array<unsigned long long, kMonitorKinds> totals_{};
    std::map<int, MonitorUniverse> universes_;
    std::deque<float> history_;
    int watchUniverse_ = -1;
    int watchChannel_ = 1;
};

}
