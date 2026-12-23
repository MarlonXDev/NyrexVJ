#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nvj {

class StreamBlend {
public:
    explicit StreamBlend(int sampleRate = 48000) : sampleRate_(sampleRate) {}

    void add(std::uint32_t id);
    void remove(std::uint32_t id);
    void clear();
    bool contains(std::uint32_t id) const;
    size_t count() const { return streams_.size(); }

    void feed(std::uint32_t id, const float* stereo, size_t frames, double now);
    void take(double now, std::vector<float>& stereo);

private:
    struct Stream {
        std::uint32_t id = 0;
        double lastData = -1000.0;
        std::vector<float> queue;
    };

    Stream* find(std::uint32_t id);

    int sampleRate_ = 48000;
    std::uint32_t leader_ = 0;
    bool haveLeader_ = false;
    std::vector<Stream> streams_;
};

}
