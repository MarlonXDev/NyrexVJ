#include "app/offline_controls.hpp"

#include "control/knob_host.hpp"
#include "control/timeline_system.hpp"

#include <algorithm>
#include <array>

namespace nvj {

bool offlineCueAllowed(const std::string& target) {
    static constexpr std::array<const char*, 8> refused{"record/", "stream/", "output/", "timeline/", "transport/", "light/", "midi-page/", "key-page/"};
    return std::none_of(refused.begin(), refused.end(), [&target](const char* prefix) { return target.rfind(prefix, 0) == 0; });
}

OfflineControls::OfflineControls(Engine& engine, int selectedLayer, int selectedColumn) : engine_(engine), selectedLayer_(std::clamp(selectedLayer, 0, kLayerCount - 1)), selectedColumn_(std::clamp(selectedColumn, 0, kColumnCount - 1)), host_(engine), router_(engine.comp, host_), blocks_(engine) {
    host_.watchSelectedLayer(&selectedLayer_);
    host_.watchSelectedColumn(&selectedColumn_);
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
