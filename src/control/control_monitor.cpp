#include "control/control_monitor.hpp"
#include "core/utf.hpp"

#include <algorithm>
#include <cstdio>

namespace nvj {

void ControlMonitor::add(MonitorKind kind, bool out, const std::string& text) {
    const size_t k = static_cast<size_t>(kind);
    ++totals_[k];
    if (!enabled_) {
        return;
    }
    std::deque<MonitorLine>& list = lines_[k];
    list.push_back(MonitorLine{now_, out, utf::cut(text, 240)});
    while (list.size() > kMonitorLines) {
        list.pop_front();
    }
}

void ControlMonitor::addDmx(int universe, const std::uint8_t* data, int length, bool out) {
    ++totals_[static_cast<size_t>(MonitorKind::Dmx)];
    if (!enabled_ || data == nullptr || universe < 0 || universe > 32767) {
        return;
    }
    if (universes_.find(universe) == universes_.end() && universes_.size() >= static_cast<size_t>(kMonitorUniverses)) {
        return;
    }
    MonitorUniverse& slot = universes_[universe];
    const int count = std::clamp(length, 0, 512);
    std::copy(data, data + count, slot.values.begin());
    slot.length = count;
    ++slot.frames;
    slot.last = now_;
    if (universe == watchUniverse_ && watchChannel_ >= 1 && watchChannel_ <= count) {
        history_.push_back(static_cast<float>(data[watchChannel_ - 1]));
        while (history_.size() > kMonitorHistory) {
            history_.pop_front();
        }
    }
    std::deque<MonitorLine>& list = lines_[static_cast<size_t>(MonitorKind::Dmx)];
    if (list.empty() || now_ - list.back().time > 0.5) {
        char text[96];
        std::snprintf(text, sizeof(text), "%s universe %d, %d channels", out ? "out" : "in", universe, count);
        list.push_back(MonitorLine{now_, out, text});
        while (list.size() > kMonitorLines) {
            list.pop_front();
        }
    }
}

void ControlMonitor::clear() {
    for (std::deque<MonitorLine>& list : lines_) {
        list.clear();
    }
    universes_.clear();
    history_.clear();
}

void ControlMonitor::watch(int universe, int channel) {
    if (universe != watchUniverse_ || channel != watchChannel_) {
        history_.clear();
    }
    watchUniverse_ = universe;
    watchChannel_ = std::clamp(channel, 1, 512);
}

}
