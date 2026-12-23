#pragma once

#include "core/knob.hpp"

#include <array>
#include <string>
#include <vector>

namespace nvj {

enum class KnobStatus { Idle, Following, Overridden, Inactive, Unusable, OutOfScope, Loop, Taken, Held, Paused };

class KnobHost {
public:
    virtual ~KnobHost() = default;
    virtual bool usable(const std::string& target, bool& toggle) const = 0;
    virtual bool read(const std::string& target, float& value) const = 0;
    virtual bool write(const std::string& target, float value) = 0;
    virtual bool heldElsewhere(const std::string&) const { return false; }
    virtual float source(int band) const = 0;
};

class KnobRunner {
public:
    void update(const KnobSet& knobs, int activeDeck, bool allowed, KnobHost& host);
    void idle();
    void follow(const KnobSet& knobs, const std::vector<int>& decks);

    KnobStatus bindingStatus(int knob, size_t binding) const;
    KnobStatus sourceStatus(int knob) const;
    float lastInput(int knob) const;
    bool knobOverridden(int knob) const;
    size_t overriddenCount() const;

    void release(int knob);
    void releaseAll();

    unsigned long long writes() const { return writes_; }
    unsigned long long overrides() const { return overrides_; }

private:
    struct Channel {
        std::string target;
        bool hasWritten = false;
        float lastWanted = 0.0f;
        float lastRead = 0.0f;
        bool overridden = false;
        KnobStatus status = KnobStatus::Idle;
    };

    struct Runtime {
        Channel source;
        std::vector<Channel> bindings;
        float input = 0.0f;
    };

    bool drive(Channel& channel, const std::string& target, float wanted, bool toggle, KnobHost& host);
    static void clear(Channel& channel);

    std::array<Runtime, kKnobCount> runtime_;
    KnobSet lastKnobs_;
    KnobReach reach_{};
    std::vector<int> order_;
    bool cached_ = false;
    int lastDeck_ = -1;
    unsigned long long writes_ = 0;
    unsigned long long overrides_ = 0;
};

}
