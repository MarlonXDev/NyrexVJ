#pragma once

#include "control/control_system.hpp"
#include "control/event_runner.hpp"
#include "control/timeline_system.hpp"

namespace nvj {

class ControlEventHost final : public EventHost {
public:
    ControlEventHost(ControlSystem& control, const TimelineSystem& timeline) : control_(control), timeline_(timeline) {}

    bool read(int target, float& value) const override;
    bool write(int target, float value) override;
    bool timelineHolds(int target) const override;
    bool callUrl(const std::string& url) override;

private:
    ControlSystem& control_;
    const TimelineSystem& timeline_;
};

class EventSystem final : private ControlWriteListener {
public:
    EventSystem(ControlSystem& control, const TimelineSystem& timeline);
    ~EventSystem();
    EventSystem(const EventSystem&) = delete;
    EventSystem& operator=(const EventSystem&) = delete;

    void configure(EventMode mode);
    void update(const EventFrame& frame);

    const EventGraph& graph() const { return runner_.graph(); }
    void setGraph(const EventGraph& graph);
    EventRunner& runner() { return runner_; }
    const EventRunner& runner() const { return runner_; }

    bool load();
    bool save();
    void markDirty() { dirty_ = true; dirtyFor_ = 0.0; }
    bool loaded() const { return loaded_; }

private:
    void controlWritten(int target, float value, WriteSource source) override;

    ControlSystem& control_;
    const TimelineSystem& timeline_;
    EventRunner runner_;
    bool dirty_ = false;
    double dirtyFor_ = 0.0;
    bool loaded_ = false;
    bool tripLogged_ = false;
};

}
