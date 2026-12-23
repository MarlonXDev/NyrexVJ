#include "app/offline_controls.hpp"

#include "control/knob_host.hpp"
#include "control/timeline_system.hpp"

#include <algorithm>
#include <array>

namespace nvj {

bool offlineCueAllowed(const std::string& target) {
    static constexpr std::array<const char*, 9> refused{"record/", "stream/", "output/", "timeline/", "transport/", "light/", "midi-page/", "key-page/", "venue/"};
    return std::none_of(refused.begin(), refused.end(), [&target](const char* prefix) { return target.rfind(prefix, 0) == 0; });
}

OfflineControls::OfflineControls(Engine& engine, int selectedLayer, int selectedColumn) : engine_(engine), selectedLayer_(std::clamp(selectedLayer, 0, kLayerCount - 1)), selectedColumn_(std::clamp(selectedColumn, 0, kColumnCount - 1)), host_(engine), router_(engine.comp, host_), blocks_(engine) {
    host_.watchSelectedLayer(&selectedLayer_);
    host_.watchSelectedColumn(&selectedColumn_);
    host_.connectLive([this](ControlItem item, int) { return item == ControlItem::LookBlend ? lookBlend_ : 0.0f; }, [this](ControlItem item, int index, float value) { setLive(item, index, value); });
}

void OfflineControls::setLive(ControlItem item, int index, float value) {
    const LookBook& book = engine_.comp.looks;
    const int count = static_cast<int>(book.list.size());
    const int now = lookIndex(book, looks_.last());
    switch (item) {
    case ControlItem::LookRecall:
        playLook(index);
        break;
    case ControlItem::LookNext:
        playLook(now + 1 < count ? now + 1 : 0);
        break;
    case ControlItem::LookPrevious:
        playLook(now > 0 ? now - 1 : count - 1);
        break;
    case ControlItem::LookBlend:
        blendLooks(value);
        break;
    default:
        break;
    }
}

void OfflineControls::playLook(int index) {
    const LookBook& book = engine_.comp.looks;
    if (index < 0 || index >= static_cast<int>(book.list.size())) {
        return;
    }
    const Look look = book.list[static_cast<size_t>(index)];
    looks_.start(planLook(engine_.comp, look), engine_.comp, look);
}

void OfflineControls::blendLooks(float share) {
    const LookBook& book = engine_.comp.looks;
    lookBlend_ = std::clamp(share, 0.0f, 1.0f);
    const int from = lookIndex(book, book.from);
    const int to = lookIndex(book, book.to);
    if (from < 0 || to < 0) {
        return;
    }
    looks_.stop();
    LookPlan plan = planLookBlend(engine_.comp, book.list[static_cast<size_t>(from)], book.list[static_cast<size_t>(to)]);
    applyLook(engine_.comp, plan, lookBlend_);
}

void OfflineControls::advanceLooks(double seconds) {
    looks_.advance(engine_.comp, seconds, engine_.comp.bpm);
    lookTime_ -= seconds;
}

void OfflineControls::finishStep() {
    advanceLooks(lookTime_);
}

LaneKind OfflineControls::laneKind(const std::string& target) const {
    return offlineCueAllowed(target) ? controlLaneKind(target) : LaneKind::Refused;
}

bool OfflineControls::read(const std::string& target, float& value) const {
    const int index = controlTargetIndex(target);
    if (index < 0) {
        return false;
    }
    value = router_.value(index);
    return true;
}

bool OfflineControls::write(const std::string& target, float value) {
    const int index = controlTargetIndex(target);
    return index >= 0 && router_.set(index, value, false);
}

void OfflineControls::fire(const Cue& cue) {
    if (offlineCueAllowed(cue.target)) {
        write(cue.target, cue.value);
    }
}

void OfflineControls::fireLate(const Cue& cue, double late) {
    advanceLooks(std::clamp(lookTime_ - late, 0.0, std::max(lookTime_, 0.0)));
    blocks_.beforeCue();
    fire(cue);
    blocks_.afterCue(late);
}

int OfflineControls::subject(const std::string& target) const {
    return router_.subject(controlTargetIndex(target));
}

bool OfflineControls::usable(const std::string& target, bool& toggle) const {
    const int index = controlTargetIndex(target);
    if (index < 0 || !knobTargetUsable(target)) {
        return false;
    }
    toggle = controlTargets()[static_cast<size_t>(index)].kind == ControlKind::Toggle;
    return true;
}

bool OfflineControls::heldElsewhere(const std::string& target) const {
    return held_ && held_(target);
}

float OfflineControls::source(int band) const {
    return engine_.sourceValue(band);
}

}
