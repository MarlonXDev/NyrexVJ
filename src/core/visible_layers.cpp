#include "core/visible_layers.hpp"

#include "core/mixer.hpp"

#include <algorithm>

namespace nvj {

namespace {

template <typename Parts>
bool anySolo(const Parts& parts) {
    return std::any_of(parts.begin(), parts.end(), [](const auto& part) { return part.solo; });
}

}

bool layerReachesOutput(const Composition& comp, int layer, float opacity) {
    const Layer& own = comp.layers[static_cast<size_t>(layer)];
    const int column = own.activeColumn;
    if (own.bypass || column < 0 || column >= kColumnCount || own.transport[static_cast<size_t>(column)].hideVideo || (anySolo(comp.layers) && !own.solo)) {
        return false;
    }
    const LayerGroup* group = layerInGroup(own) ? &comp.groups[static_cast<size_t>(own.group - 1)] : nullptr;
    if (anySolo(comp.groups) && (group == nullptr || !group->solo)) {
        return false;
    }
    float share = opacity;
    if (group != nullptr) {
        share *= group->bypass ? 0.0f : group->opacity;
    }
    if (const MixBus bus = busOfLayer(own, comp.groups); bus != MixBus::Neutral) {
        const Crossfader fader = clampedCrossfader(comp.crossfader);
        const CrossGains gains = crossfaderGains(fader.position, fader.curve);
        share *= bus == MixBus::A ? gains.a : gains.b;
    }
    return share > kVisibleShare;
}

bool masterReachesOutput(const Master& master) {
    return master.level * master.mix > kVisibleShare;
}

}
