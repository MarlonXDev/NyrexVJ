#include "control/timeline_system.hpp"

#include "core/job_pool.hpp"
#include "core/log.hpp"
#include "core/shape_targets.hpp"
#include "core/recovery.hpp"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace nvj {

namespace {

constexpr double kTimelineSaveDelay = 0.5;
constexpr double kTimelineRetryDelay = 5.0;
constexpr double kTimelineClosingSeconds = 5.0;

std::filesystem::path timelinePath() {
    return std::filesystem::path(userDataDir()) / "timeline.json";
}

}

LaneKind ControlTimelineHost::laneKind(const std::string& target) const {
    return controlLaneKind(target);
}

int ControlTimelineHost::subject(const std::string& target) const {
    return control_.router().subject(controlTargetIndex(target));
}

LaneKind controlLaneKind(const std::string& target) {
    const int index = controlTargetIndex(target);
    if (index < 0) {
        return LaneKind::Refused;
    }
    const ControlTarget& entry = controlTargets()[static_cast<size_t>(index)];
    if (entry.kind == ControlKind::Trigger || entry.item == ControlItem::Bpm || entry.item == ControlItem::TimelinePlay || entry.item == ControlItem::TimelinePosition) {
        return LaneKind::Refused;
    }
    return entry.kind == ControlKind::Toggle ? LaneKind::Toggle : LaneKind::Continuous;
}

bool ControlTimelineHost::read(const std::string& target, float& value) const {
    const int index = controlTargetIndex(target);
    if (index < 0) {
        return false;
    }
    value = control_.router().value(index);
    return true;
}

bool ControlTimelineHost::write(const std::string& target, float value) {
    const WriteScope scope(control_, WriteSource::Timeline);
    return control_.fireTarget(target, value);
}

double ControlTimelineHost::leadSeconds(const std::string& target) const {
    return target.rfind("sound/", 0) == 0 && std::isfinite(soundLead_) ? std::max(0.0, soundLead_) : 0.0;
}

void ControlTimelineHost::fire(const Cue& cue) {
    const WriteScope scope(control_, WriteSource::Timeline);
    control_.fireTarget(cue.target, cue.value);
}

void ControlTimelineHost::fireLate(const Cue& cue, double late) {
    if (starts_ == nullptr) {
        fire(cue);
        return;
    }
    starts_->beforeCue();
    fire(cue);
    starts_->afterCue(late);
}

TimelineInputs timelineInputs(const SyncSystem& sync, double clock, bool running) {
    TimelineInputs inputs;
    inputs.timecodeValid = sync.timecodeActive();
    inputs.timecodeSeconds = sync.timecodeSeconds();
    inputs.clock = clock;
    inputs.running = running;
    return inputs;
}

struct TimelineSystem::Saving {
    struct State {
        std::atomic<bool> running{false};
        std::atomic<bool> failed{false};
    };

    struct AtEnd {
        std::shared_ptr<State> state;
        bool written = false;
        ~AtEnd() {
            state->failed.store(!written);
            state->running.store(false);
        }
    };

    std::shared_ptr<State> state = std::make_shared<State>();
    JobPool jobs{"Timeline", 1, 1};
};

TimelineSystem::TimelineSystem() = default;

TimelineSystem::~TimelineSystem() {
    if (saving_) {
        saving_->jobs.waitIdle(kTimelineClosingSeconds);
        repeatFailedSave();
    }
    if (dirty_) {
        save();
    }
}

void TimelineSystem::configure(const TimelineConfig& config) {
    runner_.configure(config);
}

void TimelineSystem::writeAgain(ControlSystem& control, double soundLead) {
    ControlTimelineHost host(control, soundLead);
    runner_.writeAgain(timeline_, host);
}

void TimelineSystem::update(double dt, const TimelineInputs& inputs, SyncSystem& sync, ControlSystem& control, double soundLead, TimelineStarts* starts) {
    if (runner_.config().enabled) {
        ControlTimelineHost host(control, soundLead, starts);
        runner_.update(inputs, timeline_, sync.cues(), host);
    }
    repeatFailedSave();
    if (dirty_) {
        dirtyFor_ += dt;
        if (dirtyFor_ >= kTimelineSaveDelay) {
            saveInBackground();
        }
    }
}

void TimelineSystem::repeatFailedSave() {
    if (!saving_ || saving_->state->running.load()) {
        return;
    }
    if (!saving_->state->failed.exchange(false)) {
        saveFailed_ = saveFailed_ && dirty_;
        return;
    }
    if (!saveFailed_) {
        logLine("The timeline could not be saved. NyrexVJ tries again every few seconds");
    }
    saveFailed_ = true;
    if (!dirty_) {
        dirty_ = true;
        dirtyFor_ = kTimelineSaveDelay - kTimelineRetryDelay;
    }
}

void TimelineSystem::saveInBackground() {
    if (!saving_) {
        saving_ = std::make_unique<Saving>();
    }
    if (saving_->state->running.exchange(true)) {
        return;
    }
    dirty_ = false;
    dirtyFor_ = 0.0;
    saving_->jobs.post([state = saving_->state, timeline = std::make_shared<const ShowTimeline>(timeline_), target = timelinePath()]() {
        Saving::AtEnd atEnd{state};
        atEnd.written = writeFileDurable(target, timelineToJson(*timeline));
    });
}

TimelineDoc TimelineSystem::capture(const SyncSystem& sync) const {
    TimelineDoc doc;
    doc.timeline = timeline_;
    doc.cues = sync.cues();
    return doc;
}

void TimelineSystem::apply(const TimelineDoc& doc, SyncSystem& sync) {
    timeline_ = doc.timeline;
    sync.cues() = doc.cues;
    sync.markCuesDirty();
    markDirty();
    runner_.releaseAll();
}

bool TimelineSystem::commit(const TimelineDoc& before, const SyncSystem& sync) {
    markDirty();
    return history_.commit(before, capture(sync));
}

bool TimelineSystem::undo(SyncSystem& sync) {
    TimelineDoc doc = capture(sync);
    if (!history_.undo(doc)) {
        return false;
    }
    apply(doc, sync);
    return true;
}

bool TimelineSystem::redo(SyncSystem& sync) {
    TimelineDoc doc = capture(sync);
    if (!history_.redo(doc)) {
        return false;
    }
    apply(doc, sync);
    return true;
}

void TimelineSystem::followShape(const ShapeChange& change, SyncSystem& sync) {
    TimelineDoc doc = capture(sync);
    if (renumberTimeline(doc, change)) {
        apply(doc, sync);
    }
    history_.rewrite([&change](TimelineDoc& old) { renumberTimeline(old, change); });
}

bool TimelineSystem::load() {
    std::ifstream file(timelinePath(), std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    file.close();
    ShowTimeline parsed;
    if (!timelineFromJson(buffer.str(), parsed)) {
        std::error_code ec;
        std::filesystem::path damaged = timelinePath();
        damaged += ".damaged";
        std::filesystem::copy_file(timelinePath(), damaged, std::filesystem::copy_options::overwrite_existing, ec);
        logLine(jsonFileIsNewer(timelinePath(), "version", 1) ? "The timeline file was made with a newer version of NyrexVJ and is not used. A copy was kept as timeline.json.damaged" : "The timeline file could not be read. A copy was kept as timeline.json.damaged");
        return false;
    }
    timeline_ = std::move(parsed);
    loaded_ = true;
    history_.reset();
    return true;
}

bool TimelineSystem::save() {
    if (saving_ && !saving_->jobs.waitIdle(kTimelineClosingSeconds)) {
        return false;
    }
    dirty_ = !writeFileDurable(timelinePath(), timelineToJson(timeline_));
    dirtyFor_ = 0.0;
    return !dirty_;
}

}
