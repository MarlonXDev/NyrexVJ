#include "audio/stream_blend.hpp"

#include <algorithm>

namespace nvj {

namespace {

constexpr double kLeaderPatience = 0.08;
constexpr double kMostQueued = 0.15;

}

StreamBlend::Stream* StreamBlend::find(std::uint32_t id) {
    for (Stream& stream : streams_) {
        if (stream.id == id) {
            return &stream;
        }
    }
    return nullptr;
}

bool StreamBlend::contains(std::uint32_t id) const {
    return std::any_of(streams_.begin(), streams_.end(), [&](const Stream& stream) { return stream.id == id; });
}

void StreamBlend::add(std::uint32_t id) {
    if (!contains(id)) {
        Stream stream;
        stream.id = id;
        streams_.push_back(std::move(stream));
    }
}

void StreamBlend::remove(std::uint32_t id) {
    std::erase_if(streams_, [&](const Stream& stream) { return stream.id == id; });
    haveLeader_ = haveLeader_ && leader_ != id;
}

void StreamBlend::clear() {
    streams_.clear();
    haveLeader_ = false;
}

void StreamBlend::feed(std::uint32_t id, const float* stereo, size_t frames, double now) {
    Stream* stream = find(id);
    if (stream == nullptr || frames == 0) {
        return;
    }
    if (stereo != nullptr) {
        stream->queue.insert(stream->queue.end(), stereo, stereo + frames * 2);
    } else {
        stream->queue.insert(stream->queue.end(), std::min(frames, static_cast<size_t>(sampleRate_)) * 2, 0.0f);
    }
    stream->lastData = now;
}

void StreamBlend::take(double now, std::vector<float>& stereo) {
    Stream* leader = haveLeader_ ? find(leader_) : nullptr;
    if (leader == nullptr || (leader->queue.empty() && now - leader->lastData > kLeaderPatience)) {
        leader = nullptr;
        for (Stream& stream : streams_) {
            if (!stream.queue.empty() && (leader == nullptr || stream.queue.size() > leader->queue.size())) {
                leader = &stream;
            }
        }
        haveLeader_ = leader != nullptr;
        leader_ = leader != nullptr ? leader->id : 0;
    }
    if (leader == nullptr || leader->queue.empty()) {
        return;
    }
    const size_t start = stereo.size();
    const size_t samples = leader->queue.size();
    stereo.insert(stereo.end(), leader->queue.begin(), leader->queue.end());
    leader->queue.clear();
    const size_t most = static_cast<size_t>(kMostQueued * static_cast<double>(sampleRate_)) * 2;
    for (Stream& stream : streams_) {
        if (&stream == leader || stream.queue.empty()) {
            continue;
        }
        if (stream.queue.size() > samples + most) {
            stream.queue.erase(stream.queue.begin(), stream.queue.end() - static_cast<std::ptrdiff_t>(samples));
        }
        const size_t used = std::min(samples, stream.queue.size());
        for (size_t i = 0; i < used; ++i) {
            stereo[start + i] += stream.queue[i];
        }
        stream.queue.erase(stream.queue.begin(), stream.queue.begin() + static_cast<std::ptrdiff_t>(used));
    }
}

}
