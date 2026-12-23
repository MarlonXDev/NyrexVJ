#include "core/deck_handover.hpp"

namespace nvj {

std::array<InstanceRange, 4> layerInstances(int layer) {
    const int listed = kClipListInstanceBase + layer * kClipListInstanceStride;
    const int listedShift = kLayerCount * kClipListInstanceStride;
    return {InstanceRange{layer, 1, kLayerCount},
            InstanceRange{listed, kClipListInstanceStride, listedShift},
            InstanceRange{kLineUpInstanceBase + layer * kLineUpInstanceStride, kLineUpInstanceStride, kLayerCount * kLineUpInstanceStride},
            InstanceRange{kLineUpInstanceBase + listed * kLineUpInstanceStride, kClipListInstanceStride * kLineUpInstanceStride, listedShift * kLineUpInstanceStride}};
}

int outgoingInstance(int instance) {
    for (int l = 0; l < kLayerCount; ++l) {
        for (const InstanceRange& range : layerInstances(l)) {
            if (instance >= range.first && instance - range.first < range.count) {
                return instance + range.shift;
            }
        }
    }
    return instance;
}

MediaTurnStep takeMediaTurn(MediaTurn& turn, int instance, double clock, std::uint64_t frame, double justStarted) {
    const bool other = turn.frame != 0 && turn.instance != instance;
    const bool newer = clock < justStarted && clock + 1.0e-3 < turn.clock;
    const bool stillDrawn = turn.frame == frame || (turn.frame + 1 == frame && turn.instance > instance);
    if (other && !newer && stillDrawn) {
        return MediaTurnStep::Share;
    }
    turn = MediaTurn{frame, instance, clock};
    return other && newer ? MediaTurnStep::Start : MediaTurnStep::Drive;
}

bool videoRunsOn(const ClipPlayback& before, const ClipPlayback& after) {
    const auto endless = [](const ClipPlayback& playback) { return playback.loop != LoopMode::OnceHold && playback.loop != LoopMode::OnceStop && playback.pauseCues == 0; };
    return endless(before) && endless(after) && before.loop == after.loop && before.in == after.in && before.out == after.out && before.timecode == after.timecode;
}

}
