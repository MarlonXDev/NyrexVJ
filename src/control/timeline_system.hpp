#pragma once

#include "control/control_system.hpp"
#include "control/sync_system.hpp"
#include "core/composition_shape.hpp"
#include "core/show_timeline.hpp"

#include <memory>

namespace nvj {

class TimelineStarts {
public:
    virtual ~TimelineStarts() = default;
    virtual void beforeCue() = 0;
    virtual void afterCue(double late) = 0;
};

LaneKind controlLaneKind(const std::string& target);

class ControlTimelineHost final : public TimelineHost {
public:
    explicit ControlTimelineHost(ControlSystem& control, double soundLead = 0.0, TimelineStarts* starts = nullptr) : control_(control), soundLead_(soundLead), starts_(starts) {}

    LaneKind laneKind(const std::string& target) const override;
    bool read(const std::string& target, float& value) const override;
    bool write(const std::string& target, float value) override;
    void fire(const Cue& cue) override;
    void fireLate(const Cue& cue, double late) override;
    double leadSeconds(const std::string& target) const override;
    int subject(const std::string& target) const override;

private:
    ControlSystem& control_;
    double soundLead_ = 0.0;
    TimelineStarts* starts_ = nullptr;
};

TimelineInputs timelineInputs(const SyncSystem& sync, double clock, bool running);

class TimelineSystem {
public:
    TimelineSystem();
    ~TimelineSystem();

    void configure(const TimelineConfig& config);
    void update(double dt, const TimelineInputs& inputs, SyncSystem& sync, ControlSystem& control, double soundLead = 0.0, TimelineStarts* starts = nullptr);
    void writeAgain(ControlSystem& control, double soundLead = 0.0);

    ShowTimeline& timeline() { return timeline_; }
    const ShowTimeline& timeline() const { return timeline_; }
    TimelineRunner& runner() { return runner_; }
    const TimelineRunner& runner() const { return runner_; }
    const TimelineHistory& history() const { return history_; }

    TimelineDoc capture(const SyncSystem& sync) const;
    void apply(const TimelineDoc& doc, SyncSystem& sync);
    bool commit(const TimelineDoc& before, const SyncSystem& sync);
    bool undo(SyncSystem& sync);
    bool redo(SyncSystem& sync);
    void followShape(const ShapeChange& change, SyncSystem& sync);

    bool load();
    bool save();
    void markDirty() { dirty_ = true; dirtyFor_ = 0.0; }
    bool loaded() const { return loaded_; }

private:
    struct Saving;

    void saveInBackground();
    void repeatFailedSave();

    ShowTimeline timeline_;
    TimelineRunner runner_;
    TimelineHistory history_;
    std::unique_ptr<Saving> saving_;
    bool dirty_ = false;
    double dirtyFor_ = 0.0;
    bool saveFailed_ = false;
    bool loaded_ = false;
};

}
