#include "check.hpp"

#include "core/composition.hpp"
#include "core/effect_json.hpp"
#include "core/strobe.hpp"
#include "core/strobe_budget.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/strobe_look.hpp"

#include <cmath>
#include <vector>

namespace strobe = nvj::strobe;

namespace {

struct Run {
    int flashes = 0;
    int litFrames = 0;
    int mostInSecond = 0;
};

Run play(const strobe::Settings& settings, float bpm, double seconds, const std::vector<double>& kicks = {}, const std::vector<double>& snares = {}, double frame = 1.0 / 60.0) {
    strobe::State state;
    Run run;
    std::vector<double> starts;
    std::uint64_t before = 0;
    float kick = 0.0f;
    float snare = 0.0f;
    for (int f = 0; static_cast<double>(f) * frame < seconds; ++f) {
        const double now = static_cast<double>(f) * frame;
        kick *= 0.9f;
        snare *= 0.9f;
        for (const double hit : kicks) {
            kick = hit >= now - frame && hit < now ? 1.0f : kick;
        }
        for (const double hit : snares) {
            snare = hit >= now - frame && hit < now ? 1.0f : snare;
        }
        const float light = strobe::step(state, settings, {now, now * static_cast<double>(bpm) / 60.0, bpm, kick, snare});
        CHECK(light >= 0.0f && light <= 1.0f);
        run.litFrames += light > 0.5f ? 1 : 0;
        if (state.flashes != before) {
            before = state.flashes;
            starts.push_back(now);
        }
    }
    run.flashes = static_cast<int>(starts.size());
    for (size_t i = 0; i < starts.size(); ++i) {
        int within = 0;
        for (size_t k = i; k < starts.size() && starts[k] < starts[i] + 0.99 - frame; ++k) {
            ++within;
        }
        run.mostInSecond = std::max(run.mostInSecond, within);
    }
    return run;
}

void testLimit() {
    strobe::Settings settings;
    settings.perBeat = 8.0f;
    CHECK(strobe::Settings{}.limitPerSecond == 3.0f);
    const Run safe = play(settings, 128.0f, 10.0);
    CHECK(safe.mostInSecond <= 3 && safe.flashes >= 15);
    CHECK(std::fabs(strobe::ratePerBeat(settings, 128.0f) - 1.0f) < 1.0e-5f);
    settings.random = 1.0f;
    CHECK(play(settings, 170.0f, 20.0).mostInSecond <= 3);
    settings.random = 0.0f;
    for (int burst = 1; burst <= strobe::kMaxBurst; ++burst) {
        settings.burst = burst;
        const Run run = play(settings, 128.0f, 20.0);
        CHECK(run.mostInSecond <= 3 && run.flashes >= 14);
    }
    settings.burst = 0;
    settings.perBeat = 1.0f;
    CHECK(play(settings, 180.0f, 10.0).flashes == 30);
    settings.perBeat = 8.0f;
    settings.limitPerSecond = 0.0f;
    const Run free = play(settings, 128.0f, 10.0);
    CHECK(free.flashes >= 165 && free.flashes <= 172);
}

void testLimitAtEveryTempo() {
    for (const double frame : {1.0 / 30.0, 1.0 / 60.0, 1.0 / 144.0}) {
        for (const float bpm : {60.0f, 97.0f, 128.0f, 174.0f, 240.0f, 400.0f}) {
            for (const float perBeat : {0.5f, 1.0f, 4.0f, 8.0f}) {
                for (const int burst : {0, 3, 4}) {
                    strobe::Settings settings;
                    settings.perBeat = perBeat;
                    settings.burst = burst;
                    settings.triplets = burst == 3;
                    settings.random = burst == 4 ? 0.7f : 0.0f;
                    const Run run = play(settings, bpm, 12.0, {}, {}, frame);
                    CHECK(run.mostInSecond <= 3 && run.flashes > 0);
                }
            }
        }
    }
}

struct Together {
    int most = 0;
    std::vector<int> flashes;
};

Together playTogether(const std::vector<strobe::Settings>& all, float bpm, double seconds, double frame) {
    strobe::FlashBudget budget;
    std::vector<strobe::State> states(all.size());
    std::vector<std::uint64_t> before(all.size(), 0);
    std::vector<double> starts;
    for (int f = 0; static_cast<double>(f) * frame < seconds; ++f) {
        const double now = static_cast<double>(f) * frame;
        const float kick = f % 41 == 0 ? 1.0f : 0.0f;
        bool fresh = false;
        for (size_t i = 0; i < all.size(); ++i) {
            strobe::step(states[i], budget, all[i], {now, now * static_cast<double>(bpm) / 60.0, bpm, kick, 0.0f});
            fresh = fresh || states[i].flashes != before[i];
            before[i] = states[i].flashes;
        }
        if (fresh && (starts.empty() || now - starts.back() > frame * 1.5)) {
            starts.push_back(now);
        }
    }
    Together result;
    for (size_t i = 0; i < starts.size(); ++i) {
        size_t k = i;
        while (k < starts.size() && starts[k] < starts[i] + 0.99 - frame) {
            ++k;
        }
        result.most = std::max(result.most, static_cast<int>(k - i));
    }
    for (const strobe::State& state : states) {
        result.flashes.push_back(static_cast<int>(state.flashes));
    }
    return result;
}

void testSharedLimit() {
    strobe::Settings steady;
    steady.perBeat = 1.0f;
    strobe::Settings loose;
    loose.perBeat = 8.0f;
    loose.random = 1.0f;
    strobe::Settings kicked;
    kicked.onKick = true;
    kicked.burst = 4;
    for (const double frame : {1.0 / 30.0, 1.0 / 60.0, 1.0 / 144.0}) {
        for (const float bpm : {90.0f, 128.0f, 150.0f, 174.0f}) {
            CHECK(playTogether({steady, loose}, bpm, 20.0, frame).most <= 3);
            CHECK(playTogether({steady, loose, kicked}, bpm, 20.0, frame).most <= 3);
        }
    }
    const Together twins = playTogether({steady, steady}, 128.0f, 20.0, 1.0 / 60.0);
    CHECK(twins.flashes[0] == twins.flashes[1] && twins.flashes[0] == play(steady, 128.0f, 20.0).flashes);

    strobe::Settings faster = loose;
    faster.limitPerSecond = 8.0f;
    const Together mixed = playTogether({steady, faster}, 128.0f, 20.0, 1.0 / 60.0);
    CHECK(mixed.most <= 8 && mixed.most > 3 && mixed.flashes[0] > 20);
    strobe::Settings open = loose;
    open.limitPerSecond = 0.0f;
    const Together beside = playTogether({steady, open}, 128.0f, 20.0, 1.0 / 60.0);
    CHECK(beside.flashes[0] == play(steady, 128.0f, 20.0).flashes && beside.flashes[1] > 80);

    strobe::FlashBudget budget;
    budget.follow(100.0);
    CHECK(budget.take(100.0, 3.0f) && budget.take(100.2, 3.0f) && budget.take(100.4, 3.0f) && !budget.take(100.6, 3.0f));
    CHECK(budget.take(100.4, 3.0f) && budget.take(101.1, 3.0f));
    budget.follow(0.0);
    CHECK(budget.taken() == 0 && budget.take(0.1, 3.0f));
}

void testPattern() {
    strobe::Settings settings;
    settings.perBeat = 1.0f;
    settings.limitPerSecond = 0.0f;
    const Run plain = play(settings, 120.0f, 8.0);
    CHECK(plain.flashes == 16);
    CHECK(plain.litFrames > 16 * 4 && plain.litFrames < 16 * 9);
    settings.triplets = true;
    CHECK(play(settings, 120.0f, 8.0).flashes == 24);
    settings.triplets = false;
    settings.burst = 2;
    CHECK(play(settings, 120.0f, 8.0).flashes == 8);
    settings.burst = 0;
    settings.random = 1.0f;
    const Run loose = play(settings, 120.0f, 60.0);
    CHECK(loose.flashes < 100 && loose.flashes > 20);
    settings.random = 0.0f;
    settings.fade = 0.6f;
    CHECK(play(settings, 120.0f, 8.0).litFrames > plain.litFrames);
}

void testHits() {
    strobe::Settings settings;
    settings.onKick = true;
    settings.limitPerSecond = 0.0f;
    settings.perBeat = 8.0f;
    CHECK(play(settings, 120.0f, 6.0, {1.0, 2.0, 3.0}, {1.5}).flashes == 3);
    settings.onSnare = true;
    CHECK(play(settings, 120.0f, 6.0, {1.0, 2.0, 3.0}, {1.5}).flashes == 4);
    settings.onSnare = false;
    settings.burst = 3;
    CHECK(play(settings, 120.0f, 6.0, {1.0, 3.0}).flashes == 6);
    settings.limitPerSecond = 3.0f;
    CHECK(play(settings, 120.0f, 6.0, {1.0, 3.0}).flashes == 6);
    CHECK(play(settings, 120.0f, 6.0, {1.0, 1.1, 1.2, 1.3, 1.4}).mostInSecond <= 3);
}

void testEffect() {
    const int index = nvj::effectIndexByName(nvj::kStrobeName);
    CHECK(index >= 0);
    nvj::EffectSlot slot;
    nvj::setEffect(slot, index);
    CHECK(nvj::strobeEffectSettings(slot.params).limitPerSecond == 3.0f);
    CHECK(std::fabs(nvj::strobeEffectSettings(slot.params).perBeat - 2.0f) < 1.0e-5f);
    nvj::EffectChain chain;
    chain[0] = slot;
    nvj::EffectChain back;
    nvj::effectsFromJson(nvj::effectsToJson(chain), back, nullptr);
    CHECK(back[0].params == slot.params);

    nlohmann::json old = nlohmann::json::array({{{"effect", "Strobe"}, {"params", {1.0, 0.3, 0.0, 0.5}}}});
    nvj::effectsFromJson(old, back, nullptr);
    CHECK(back[0].effect == index);
    const strobe::Settings settings = nvj::strobeEffectSettings(back[0].params);
    CHECK(settings.limitPerSecond == 0.0f && std::fabs(settings.perBeat - 8.0f) < 1.0e-5f && !settings.triplets && settings.burst == 0 && settings.fade == 0.0f && !settings.onKick && !settings.onSnare);
}

void testClip() {
    const int index = nvj::clipIndexByName(nvj::kStrobeName);
    CHECK(index >= 0);
    if (index < 0) {
        return;
    }
    const nvj::ClipDef& def = nvj::clipLibrary()[static_cast<size_t>(index)];
    CHECK(def.plan && def.plan->params.size() == 8);
    if (!def.plan) {
        return;
    }
    const strobe::Settings settings = nvj::strobeClipSettings(nvj::resolveShaderValues(*def.plan, nvj::unsetShaderValues()));
    CHECK(settings.perBeat == 1.0f && settings.hold == 0.0f && std::fabs(settings.fade - 0.25f) < 1.0e-6f && settings.limitPerSecond == 3.0f && settings.burst == 0 && !settings.onKick);
    strobe::State state;
    for (int f = 0; f < 240; ++f) {
        const double now = static_cast<double>(f) / 60.0;
        const double beat = now * 2.0;
        const float light = strobe::step(state, settings, {now, beat, 120.0f, 0.0f, 0.0f});
        const double before = std::exp(-(beat - std::floor(beat)) * 8.0);
        CHECK(std::fabs(static_cast<double>(light) - before) < 0.02);
    }
}

}

int main() {
    testLimit();
    testLimitAtEveryTempo();
    testSharedLimit();
    testPattern();
    testHits();
    testEffect();
    testClip();
    return testing::finish();
}
