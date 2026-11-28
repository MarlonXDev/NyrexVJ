#include "control/event_system.hpp"

#include "core/log.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace nvj {

namespace {

constexpr double kEventSaveDelay = 0.5;

std::filesystem::path eventsPath() {
    return std::filesystem::path(userDataDir()) / "events.json";
}

}

bool ControlEventHost::read(int target, float& value) const {
    if (target < 0 || static_cast<size_t>(target) >= controlTargets().size()) {
        return false;
    }
    value = control_.router().value(target);
    return true;
}

bool ControlEventHost::write(int target, float value) {
    const WriteScope scope(control_, WriteSource::Script);
    return control_.setTarget(target, value);
}

bool ControlEventHost::timelineHolds(int target) const {
    const TimelineRunner& runner = timeline_.runner();
    if (!runner.config().enabled || !runner.engaged() || target < 0 || static_cast<size_t>(target) >= controlTargets().size()) {
        return false;
    }
    const std::string& id = controlTargets()[static_cast<size_t>(target)].id;
    const int lane = findLane(timeline_.timeline(), id);
    if (lane < 0) {
        return false;
    }
    const Lane& entry = timeline_.timeline().lanes[static_cast<size_t>(lane)];
    return !entry.muted && !entry.keys.empty();
}

EventSystem::EventSystem(ControlSystem& control, const TimelineSystem& timeline) : control_(control), timeline_(timeline) {
    control_.setWriteListener(this);
    runner_.setGraph(EventGraph());
}

EventSystem::~EventSystem() {
    control_.setWriteListener(nullptr);
    if (dirty_) {
        save();
    }
}

void EventSystem::controlWritten(int target, float value, WriteSource source) {
    runner_.noteWrite(target, value, source);
}

void EventSystem::configure(EventMode mode) {
    runner_.setMode(mode);
}

void EventSystem::setGraph(const EventGraph& graph) {
    if (graph == runner_.graph()) {
        return;
    }
    runner_.setGraph(graph);
    markDirty();
}

void EventSystem::update(const EventFrame& frame) {
    ControlEventHost host(control_, timeline_);
    runner_.update(frame, host);
    if (runner_.tripped() && !tripLogged_) {
        tripLogged_ = true;
        logLine("Event automation stopped: too many events. Use Start again in the Event automation window.");
    } else if (!runner_.tripped()) {
        tripLogged_ = false;
    }
    if (dirty_) {
        dirtyFor_ += frame.dt;
        if (dirtyFor_ >= kEventSaveDelay) {
            save();
        }
    }
}

bool EventSystem::load() {
    std::ifstream file(eventsPath(), std::ios::binary);
    if (!file) {
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    file.close();
    EventGraph parsed;
    if (!eventGraphFromJson(buffer.str(), parsed)) {
        std::error_code ec;
        std::filesystem::path damaged = eventsPath();
        damaged += ".damaged";
        std::filesystem::copy_file(eventsPath(), damaged, std::filesystem::copy_options::overwrite_existing, ec);
        logLine("The event automation file could not be read. A copy was kept as events.json.damaged");
        return false;
    }
    runner_.setGraph(parsed);
    loaded_ = true;
    return true;
}

bool EventSystem::save() {
    dirty_ = false;
    dirtyFor_ = 0.0;
    const std::filesystem::path target = eventsPath();
    std::filesystem::path temporary = target;
    temporary += ".tmp";
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (!file) {
            return false;
        }
        file << eventGraphToJson(runner_.graph());
        file.flush();
        if (!file) {
            file.close();
            std::error_code removeEc;
            std::filesystem::remove(temporary, removeEc);
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temporary, target, ec);
    if (ec) {
        std::filesystem::remove(temporary, ec);
        return false;
    }
    return true;
}

}
