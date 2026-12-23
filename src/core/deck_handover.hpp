#pragma once

#include "core/composition.hpp"
#include "core/playhead.hpp"

#include <array>
#include <cstdint>

namespace nvj {

constexpr int kClipListInstanceBase = 1 << 20;
constexpr int kClipListInstanceStride = 64;
constexpr int kLineUpInstanceBase = 1 << 24;
constexpr int kLineUpInstanceStride = 64;

struct InstanceRange {
    int first = 0;
    int count = 0;
    int shift = 0;
};

std::array<InstanceRange, 4> layerInstances(int layer);
int outgoingInstance(int instance);

struct MediaTurn {
    std::uint64_t frame = 0;
    int instance = -1;
    double clock = 0.0;
};

enum class MediaTurnStep { Share, Drive, Start };

MediaTurnStep takeMediaTurn(MediaTurn& turn, int instance, double clock, std::uint64_t frame, double justStarted);
bool videoRunsOn(const ClipPlayback& before, const ClipPlayback& after);

}
