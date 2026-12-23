#include "core/monitor_id.hpp"
#include "core/utf.hpp"

#include <algorithm>

namespace nvj {

namespace {

std::string sizeText(int width, int height) {
    if (width <= 0 || height <= 0) {
        return std::string();
    }
    return " (" + std::to_string(width) + "x" + std::to_string(height) + ")";
}

}

MonitorId monitorIdOf(const MonitorInfo& monitor) {
    MonitorId id;
    id.name = utf::cut(monitor.name, kMaxMonitorNameLength);
    id.width = monitor.width;
    id.height = monitor.height;
    id.x = monitor.x;
    id.y = monitor.y;
    return id;
}

MonitorResolution resolveMonitor(int index, const MonitorId& id, const std::vector<MonitorInfo>& monitors) {
    MonitorResolution result;
    const int count = static_cast<int>(monitors.size());
    if (!id.known()) {
        if (index >= 0 && index < count) {
            result.index = index;
            result.how = MonitorMatch::Index;
        }
        return result;
    }

    std::vector<int> named;
    for (int i = 0; i < count; ++i) {
        if (utf::cut(monitors[static_cast<size_t>(i)].name, kMaxMonitorNameLength) == id.name) {
            named.push_back(i);
        }
    }
    if (named.empty()) {
        return result;
    }

    const auto samePosition = [&](int i) {
        return monitors[static_cast<size_t>(i)].x == id.x && monitors[static_cast<size_t>(i)].y == id.y;
    };
    const auto sameSize = [&](int i) {
        return monitors[static_cast<size_t>(i)].width == id.width && monitors[static_cast<size_t>(i)].height == id.height;
    };

    if (named.size() == 1) {
        result.index = named.front();
        result.how = samePosition(named.front()) && sameSize(named.front()) ? MonitorMatch::Exact : MonitorMatch::Name;
        return result;
    }

    std::vector<int> exact;
    std::vector<int> placed;
    std::vector<int> sized;
    for (const int i : named) {
        if (samePosition(i) && sameSize(i)) {
            exact.push_back(i);
        }
        if (samePosition(i)) {
            placed.push_back(i);
        }
        if (sameSize(i)) {
            sized.push_back(i);
        }
    }
    const auto contains = [](const std::vector<int>& group, int value) {
        return std::find(group.begin(), group.end(), value) != group.end();
    };

    if (exact.size() == 1) {
        result.index = exact.front();
        result.how = MonitorMatch::Exact;
        return result;
    }
    result.ambiguous = true;
    if (exact.size() > 1) {
        result.index = contains(exact, index) ? index : exact.front();
        result.how = MonitorMatch::Exact;
        return result;
    }
    result.how = MonitorMatch::Name;
    if (placed.size() == 1) {
        result.index = placed.front();
    } else if (contains(named, index)) {
        result.index = index;
    } else if (!placed.empty()) {
        result.index = placed.front();
    } else if (!sized.empty()) {
        result.index = sized.front();
    } else {
        result.index = named.front();
    }
    return result;
}

std::string monitorLabel(int index, const MonitorInfo& monitor) {
    std::string label = std::to_string(index + 1) + ": " + (monitor.name.empty() ? std::string("Display") : monitor.name);
    label += sizeText(monitor.width, monitor.height);
    return label;
}

std::string describeMonitorId(const MonitorId& id) {
    return id.name + sizeText(id.width, id.height);
}

}
