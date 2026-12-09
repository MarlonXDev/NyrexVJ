#include "check.hpp"
#include "core/param_animation.hpp"

#include <cmath>
#include <limits>
#include <string>

using namespace nvj;

namespace {

bool near(float a, float b, float eps = 1e-4f) {
    return std::fabs(a - b) <= eps;
}

void testNames() {
    for (int s = 0; s < AnimSourceCount; ++s) {
        CHECK(animSourceFromName(animSourceName(s)) == s);
    }
    for (int p = 0; p < AnimPlayCount; ++p) {
        CHECK(animPlayFromName(animPlayName(p)) == p);
    }
    for (int e = 0; e < EaseCount; ++e) {
        CHECK(easeFromName(easeName(e)) == e);
    }
    CHECK(animSourceFromName("nonsense") == AnimOff);
    CHECK(animPlayFromName("") == AnimLoop);
    CHECK(easeFromName("x") == EaseLinear);
    CHECK(std::string(animSourceName(99)) == "crossfader");
}

void testEase() {
    for (int e = 0; e < EaseCount; ++e) {
        if (e != EaseHold) {
            CHECK(near(applyEase(e, 0.0f), 0.0f));
        }
        CHECK(near(applyEase(e, 1.0f), 1.0f));
        CHECK(std::isfinite(applyEase(e, std::numeric_limits<float>::quiet_NaN())));
    }
    CHECK(near(applyEase(EaseLinear, 0.25f), 0.25f));
    CHECK(near(applyEase(EaseSmooth, 0.5f), 0.5f));
    CHECK(near(applyEase(EaseSine, 0.5f), 0.5f));
    CHECK(near(applyEase(EaseHold, 0.99f), 0.0f));
    CHECK(applyEase(EaseBounce, 0.5f) > 0.5f);
    CHECK(applyEase(EaseElastic, 0.3f) > 0.8f);
}

void testEnvelope() {
    std::vector<EnvelopeKey> keys;
    CHECK(near(envelopeAt(keys, 0.3f), 0.3f));
    keys.push_back({0.0f, 1.0f, EaseLinear});
    CHECK(near(envelopeAt(keys, 0.7f), 1.0f));
    keys.push_back({1.0f, 0.0f, EaseLinear});
    CHECK(near(envelopeAt(keys, 0.25f), 0.75f));
    keys.push_back({0.5f, 1.0f, EaseHold});
    sortEnvelope(keys);
    CHECK(keys[1].x == 0.5f);
    CHECK(near(envelopeAt(keys, 0.4f), 1.0f));
    CHECK(near(envelopeAt(keys, 0.75f), 0.5f));
    CHECK(near(envelopeAt(keys, -3.0f), 1.0f));
    CHECK(near(envelopeAt(keys, 7.0f), 0.0f));
}

void testPhase() {
    ParamAnimation anim;
    AnimInput input;
    CHECK(near(evaluateAnimation(anim, input), 0.0f));
    anim.source = AnimTime;
    anim.seconds = 4.0f;
    input.seconds = 1.0;
    CHECK(near(animationPhase(anim, input), 0.25f));
    input.seconds = 5.0;
    CHECK(near(animationPhase(anim, input), 0.25f));
    anim.play = AnimPingPong;
    CHECK(near(animationPhase(anim, input), 0.75f));
    anim.play = AnimOnce;
    CHECK(near(animationPhase(anim, input), 1.0f));
    input.seconds = 2.0;
    CHECK(near(animationPhase(anim, input), 0.5f));
    anim.reverse = true;
    CHECK(near(animationPhase(anim, input), 0.5f));
    input.seconds = 1.0;
    CHECK(near(animationPhase(anim, input), 0.75f));
    anim.reverse = false;
    anim.play = AnimRandom;
    input.seconds = 1.0;
    const float a = animationPhase(anim, input);
    input.seconds = 3.9;
    CHECK(near(animationPhase(anim, input), a));
    input.seconds = 4.1;
    const float b = animationPhase(anim, input);
    CHECK(a >= 0.0f && a <= 1.0f && b >= 0.0f && b <= 1.0f);
    CHECK(!near(a, b));

    anim = ParamAnimation{};
    anim.source = AnimBeats;
    anim.beats = 2.0f;
    input.beats = 3.0;
    CHECK(near(animationPhase(anim, input), 0.5f));
    input.beats = std::numeric_limits<double>::infinity();
    CHECK(near(animationPhase(anim, input), 0.0f));

    anim.source = AnimClip;
    input.clipPosition = -1.0f;
    CHECK(near(animationPhase(anim, input), 0.0f));
    input.clipPosition = 0.6f;
    CHECK(near(animationPhase(anim, input), 0.6f));

    anim.source = AnimMusic;
    anim.gain = 2.0f;
    input.music = 0.3f;
    CHECK(near(animationPhase(anim, input), 0.6f));
    input.music = 2.0f;
    CHECK(near(animationPhase(anim, input), 1.0f));

    anim.source = AnimCrossfader;
    input.crossfader = 0.2f;
    CHECK(near(animationPhase(anim, input), 0.2f));
    anim.low = 0.5f;
    anim.high = 1.0f;
    CHECK(near(evaluateAnimation(anim, input), 0.6f));
}

void testClampAndJson() {
    ParamAnimation wild;
    wild.source = 77;
    wild.play = -3;
    wild.low = -5.0f;
    wild.high = std::numeric_limits<float>::quiet_NaN();
    wild.seconds = 0.0f;
    wild.beats = 100000.0f;
    wild.gain = -1.0f;
    for (int i = 0; i < 40; ++i) {
        wild.envelope.push_back({1.0f - static_cast<float>(i) / 40.0f, 2.0f, 99});
    }
    const ParamAnimation clean = clampedAnimation(wild);
    CHECK(clean.source == AnimSourceCount - 1);
    CHECK(clean.play == AnimLoop);
    CHECK(clean.low == 0.0f && clean.high == 1.0f);
    CHECK(clean.seconds == kMinAnimSeconds && clean.beats == kMaxAnimBeats && clean.gain == 0.0f);
    CHECK(clean.envelope.size() == static_cast<size_t>(kMaxEnvelopeKeys));
    for (size_t i = 0; i + 1 < clean.envelope.size(); ++i) {
        CHECK(clean.envelope[i].x <= clean.envelope[i + 1].x);
        CHECK(clean.envelope[i].y == 1.0f && clean.envelope[i].ease == EaseCount - 1);
    }

    ParamAnimation anim;
    anim.source = AnimBeats;
    anim.low = 0.2f;
    anim.high = 0.9f;
    anim.beats = 8.0f;
    anim.play = AnimPingPong;
    anim.reverse = true;
    anim.band = 5;
    anim.gain = 3.0f;
    anim.envelope = {{0.0f, 0.0f, EaseLinear}, {0.5f, 1.0f, EaseBounce}, {1.0f, 0.25f, EaseSine}};
    ParamAnimation back;
    CHECK(animationFromJson(animationToJson(anim), back));
    CHECK(back.source == anim.source && back.play == anim.play && back.reverse == anim.reverse && back.band == anim.band);
    CHECK(near(back.low, anim.low) && near(back.high, anim.high) && near(back.beats, anim.beats) && near(back.gain, anim.gain));
    CHECK(back.envelope.size() == 3 && back.envelope[1].ease == EaseBounce && near(back.envelope[2].y, 0.25f));
    ParamAnimation untouched = anim;
    CHECK(!animationFromJson("", untouched));
    CHECK(!animationFromJson("[1,2]", untouched));
    CHECK(!animationFromJson("{broken", untouched));
    CHECK(!animationFromJson(std::string(kMaxAnimPresetBytes + 1, ' '), untouched));
    CHECK(untouched == anim);
    ParamAnimation odd;
    CHECK(animationFromJson(R"({"source":"music","envelope":[[0.5],"x",[0.2,0.3,"nope"]],"band":"bass"})", odd));
    CHECK(odd.source == AnimMusic && odd.envelope.size() == 1 && odd.envelope[0].ease == EaseLinear && odd.band == 1);
}

}

int main() {
    testNames();
    testEase();
    testEnvelope();
    testPhase();
    testClampAndJson();
    return testing::finish();
}
