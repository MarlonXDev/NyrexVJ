#pragma once

#include "core/link_tracker.hpp"

#include <memory>

namespace nvj {

class LinkSession {
public:
    virtual ~LinkSession() = default;
    virtual void setEnabled(bool enabled) = 0;
    virtual void setStartStopSync(bool enabled) = 0;
    virtual LinkSample sample(double quantum) = 0;
    virtual void requestTempo(double bpm) = 0;
    virtual void requestPlaying(bool playing) = 0;
};

bool abletonLinkBuilt();
std::unique_ptr<LinkSession> createLinkSession(double bpm);

}
