#pragma once

#include "core/composition.hpp"
#include "core/edit_fields.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

enum class LookWhere : std::uint8_t { Layer, Group, Master };

struct LookEffect {
    std::uint8_t slot = 0;
    std::string name;
};

struct LookPart {
    LookWhere where = LookWhere::Layer;
    std::uint32_t id = 0;
    int row = 0;
    std::string name;
    bool used = true;
    std::vector<LiveValue> values;
    std::vector<LookEffect> effects;
};

struct LookData {
    std::vector<LookPart> parts;
};

struct LookGap {
    LookWhere where = LookWhere::Layer;
    int row = 0;
    std::string name;
    std::string effect;
    bool operator==(const LookGap&) const = default;
};

enum class LookTravel : std::uint8_t { Even, Turn, Hue, Switch };

struct LookStep {
    LookWhere where = LookWhere::Layer;
    std::uint32_t id = 0;
    LiveKey key;
    LookTravel travel = LookTravel::Even;
    int effect = -1;
    double from = 0.0;
    double to = 0.0;
    double shown = 0.0;
    bool held = false;
};

struct LookPlan {
    std::vector<LookStep> steps;
    std::vector<LookGap> gaps;
};

std::uint32_t lookShareOf(LookWhere where, LiveField field);
double clampedLiveValue(const LiveKey& key, double value);
size_t lookBytes(const LookBook& book);

std::shared_ptr<const LookData> captureLook(const Composition& comp);
std::shared_ptr<const LookData> lookWithPart(const LookData& data, size_t part, bool used);

std::uint32_t storeLook(Composition& comp, const std::string& name);
bool storeLookAgain(Composition& comp, std::uint32_t id);
bool removeLook(LookBook& book, std::uint32_t id);
bool moveLook(LookBook& book, int from, int to);
void normalizeLooks(LookBook& book);

LookPlan planLook(const Composition& comp, const Look& look);
LookPlan planLookBlend(const Composition& comp, const Look& from, const Look& to);
double lookValue(const LookStep& step, float share);
void applyLook(Composition& comp, LookPlan& plan, float share);

class LookPlayer {
public:
    static constexpr size_t kMaxFades = 8;

    void start(LookPlan plan, const Composition& comp, const Look& look);
    void advance(Composition& comp, double dt, float bpm);
    void finish(Composition& comp);
    void stop();
    void followDecks(const std::vector<int>& decks);
    bool running() const { return !fades_.empty(); }
    bool runs(std::uint32_t look) const;
    float share() const;
    std::uint32_t last() const { return last_; }

private:
    struct Fade {
        LookPlan plan;
        std::uint32_t look = 0;
        std::uint32_t epoch = 0;
        int deck = 0;
        double length = 0.0;
        double done = 0.0;
        bool beats = false;
        bool even = false;
    };

    static float shareOf(const Fade& fade);
    static void leaveDeck(Composition& comp, Fade& fade);

    std::vector<Fade> fades_;
    std::uint32_t last_ = 0;
};

}
