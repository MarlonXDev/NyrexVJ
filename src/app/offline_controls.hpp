#pragma once

#include "app/engine_host.hpp"
#include "app/timeline_blocks.hpp"
#include "core/knob_runner.hpp"
#include "core/looks.hpp"
#include "core/show_timeline.hpp"

#include <functional>
#include <string>

namespace nvj {

bool offlineCueAllowed(const std::string& target);

class OfflineControls final : public TimelineHost, public KnobHost {
public:
    OfflineControls(Engine& engine, int selectedLayer, int selectedColumn);

    ControlRouter& router() { return router_; }
    TimelineBlocks& blocks() { return blocks_; }
    int selectedLayer() const { return selectedLayer_; }
    void setHeld(std::function<bool(const std::string&)> held) { held_ = std::move(held); }
    void beginStep(double dt) { lookTime_ = dt; }
    void finishStep();

    LaneKind laneKind(const std::string& target) const override;
    bool read(const std::string& target, float& value) const override;
    bool write(const std::string& target, float value) override;
    void fire(const Cue& cue) override;
    void fireLate(const Cue& cue, double late) override;
    int subject(const std::string& target) const override;

    bool usable(const std::string& target, bool& toggle) const override;
    bool heldElsewhere(const std::string& target) const override;
    float source(int band) const override;

private:
    void setLive(ControlItem item, int index, float value);
    void playLook(int index);
    void blendLooks(float share);
    void advanceLooks(double seconds);

    Engine& engine_;
    int selectedLayer_ = 0;
    int selectedColumn_ = 0;
    EngineControlHost host_;
    ControlRouter router_;
    TimelineBlocks blocks_;
    std::function<bool(const std::string&)> held_;
    LookPlayer looks_;
    double lookTime_ = 0.0;
    float lookBlend_ = 0.0f;
};

}
