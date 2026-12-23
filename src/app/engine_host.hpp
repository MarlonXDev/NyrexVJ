#pragma once

#include "control/control_targets.hpp"
#include "render/engine.hpp"

#include <functional>
#include <utility>

namespace nvj {

class EngineControlHost final : public ControlHost {
public:
    explicit EngineControlHost(Engine& engine) : engine_(engine) {}

    void triggerClip(int layer, int column) override { engine_.requestTrigger(layer, column); }
    void releaseClip(int layer, int column) override { engine_.requestRelease(layer, column); }
    void triggerColumn(int column) override { engine_.requestTriggerColumn(column); }
    void clearLayer(int layer) override { engine_.clearLayer(layer); }
    void stepClip(int layer, int direction) override { engine_.stepClip(layer, direction); }
    void switchDeck(int index) override { engine_.requestSwitchDeck(index); }
    void tap() override { engine_.tap(); }
    void resync() override { engine_.resync(); }
    bool blackout() const override { return engine_.blackout; }
    void setBlackout(bool on) override { engine_.blackout = on; }
    bool feedbackFrozen() const override { return engine_.feedbackFrozen(); }
    void setFeedbackFrozen(bool on) override { engine_.setFeedbackFrozen(on); }
    void resetFeedback() override { engine_.resetFeedback(); }
    void setExactLaunch(bool on) override { engine_.setExactLaunch(on); }
    int selectedLayer() const override { return selected_ ? *selected_ : 0; }
    void jumpToCue(int layer, int cue) override { engine_.jumpToCue(layer, cue); }
    void continueLayer(int layer) override { engine_.continueLayer(layer); }
    int controlPage(bool keys) const override { return keys ? keyPage_ : midiPage_; }
    void changeControlPage(bool keys, int how) override {
        int& page = keys ? keyPage_ : midiPage_;
        if (how == -1) {
            page = page % kControlPages + 1;
        } else if (how == -2) {
            page = (page + kControlPages - 2) % kControlPages + 1;
        } else if (how >= 1 && how <= kControlPages) {
            page = how;
        }
    }
    void jumpRandom(int layer, bool onBeat) override { engine_.jumpRandom(layer, onBeat); }
    void watchSelectedLayer(const int* layer) { selected_ = layer; }
    int selectedColumn() const override { return column_ ? *column_ : 0; }
    void watchSelectedColumn(const int* column) { column_ = column; }

    bool clipWaiting(int layer, int column) const override { return engine_.quantizer().hasClip(layer, column); }
    float liveValue(ControlItem item, int index) const override { return readLive_ ? readLive_(item, index) : 0.0f; }
    void setLive(ControlItem item, int index, float value) override {
        if (writeLive_) {
            writeLive_(item, index, value);
        }
    }
    void connectLive(std::function<float(ControlItem, int)> read, std::function<void(ControlItem, int, float)> write) {
        readLive_ = std::move(read);
        writeLive_ = std::move(write);
    }

private:
    Engine& engine_;
    std::function<float(ControlItem, int)> readLive_;
    std::function<void(ControlItem, int, float)> writeLive_;
    const int* selected_ = nullptr;
    const int* column_ = nullptr;
    int midiPage_ = 1;
    int keyPage_ = 1;
};

}
