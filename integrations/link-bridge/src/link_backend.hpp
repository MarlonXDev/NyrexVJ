#pragma once

#include <cstddef>

namespace linkbridge {

struct BackendSample {
    bool enabled = false;
    std::size_t peers = 0;
    double tempo = 0.0;
    double beat = 0.0;
    bool playing = false;
};

class LinkBackend {
public:
    virtual ~LinkBackend() = default;
    virtual BackendSample sample(double quantum) = 0;
    virtual void requestTempo(double bpm) = 0;
    virtual void requestPlaying(bool playing) = 0;
};

}
