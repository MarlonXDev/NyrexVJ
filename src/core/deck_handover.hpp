#pragma once

#include "core/composition.hpp"
#include "core/playhead.hpp"

#include <array>
#include <cstdint>
#include <utility>

namespace nvj {

constexpr int kClipListInstanceBase = 1 << 20;
constexpr int kClipListInstanceStride = 64;
constexpr int kLineUpInstanceBase = 1 << 24;
constexpr int kLineUpInstanceStride = 64;
constexpr int kStrobeClipKey = 1000000;

struct InstanceRange {
    int first = 0;
    int count = 0;
    int shift = 0;
};

std::array<InstanceRange, 4> layerInstances(int layer);
int outgoingInstance(int instance);

template <typename Map, typename Drop>
void moveInstances(Map& store, int layer, int base, const Drop& drop) {
    for (const InstanceRange& range : layerInstances(layer)) {
        const int from = base + range.first;
        const int to = from + range.shift;
        for (auto it = store.lower_bound(to); it != store.end() && it->first < to + range.count;) {
            drop(it->second);
            it = store.erase(it);
        }
        for (auto it = store.lower_bound(from); it != store.end() && it->first < from + range.count;) {
            auto node = store.extract(it++);
            node.key() += range.shift;
            store.insert(std::move(node));
        }
    }
}

struct MediaTurn {
    std::uint64_t frame = 0;
    int instance = -1;
    double clock = 0.0;
};

enum class MediaTurnStep { Share, Drive, Start };

MediaTurnStep takeMediaTurn(MediaTurn& turn, int instance, double clock, std::uint64_t frame, double justStarted);
bool videoRunsOn(const ClipPlayback& before, const ClipPlayback& after);

}
