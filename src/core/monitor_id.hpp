#pragma once

#include <string>
#include <vector>

namespace nvj {

struct MonitorInfo {
    std::string name;
    int width = 0;
    int height = 0;
    int x = 0;
    int y = 0;
    bool operator==(const MonitorInfo&) const = default;
};

struct MonitorDetails {
    std::string name;
    int width = 0;
    int height = 0;
    int refreshHz = 0;
    int redBits = 0;
    int greenBits = 0;
    int blueBits = 0;
    int widthMm = 0;
    int heightMm = 0;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    int x = 0;
    int y = 0;
    bool primary = false;
    int modeCount = 0;
    int maxRefreshHz = 0;
};

struct MonitorId {
    std::string name;
    int width = 0;
    int height = 0;
    int x = 0;
    int y = 0;
    bool known() const { return !name.empty(); }
    bool operator==(const MonitorId&) const = default;
};

enum class MonitorMatch {
    Missing,
    Index,
    Exact,
    Name,
};

struct MonitorResolution {
    int index = -1;
    MonitorMatch how = MonitorMatch::Missing;
    bool ambiguous = false;
    bool found() const { return index >= 0; }
};

constexpr size_t kMaxMonitorNameLength = 120;

MonitorId monitorIdOf(const MonitorInfo& monitor);
MonitorResolution resolveMonitor(int index, const MonitorId& id, const std::vector<MonitorInfo>& monitors);
std::string monitorLabel(int index, const MonitorInfo& monitor);
std::string describeMonitorId(const MonitorId& id);

}
