#include "check.hpp"

#include "core/flow_synth.hpp"
#include "core/optical_flow.hpp"
#include "core/settings.hpp"
#include "media/flow_worker.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace nvj::flow;

constexpr int kW = 320;
constexpr int kH = 176;

float sceneValue(float x, float y, int channel) {
    const float c = static_cast<float>(channel);
    float v = 0.5f;
    v += 0.18f * std::sin(0.21f * x + 0.13f * y + c);
    v += 0.15f * std::sin(0.07f * x - 0.19f * y + 2.0f * c);
    v += 0.10f * std::sin(0.33f * x + 0.02f * y);
    v += 0.10f * std::sin(0.05f * x + 0.41f * y + 1.0f);
    v += 0.08f * std::sin(0.50f * x - 0.30f * y);
    v += 0.25f * std::exp(-((x - 90.0f) * (x - 90.0f) + (y - 60.0f) * (y - 60.0f)) / 260.0f);
    v -= 0.2f * std::exp(-((x - 220.0f) * (x - 220.0f) + (y - 110.0f) * (y - 110.0f)) / 420.0f);
    return std::clamp(v, 0.0f, 1.0f);
}

std::uint8_t toByte(float v) {
    return static_cast<std::uint8_t>(std::clamp(std::lround(v * 255.0f), 0l, 255l));
}

Image blank(int w, int h) {
    Image image;
    image.width = w;
    image.height = h;
    image.rgba.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4u, 255);
    return image;
}

struct Layers {
    float discX;
    float discY;
    float rectX;
    float rectY;
};

Layers layersAt(float tau) {
    return {80.0f + 9.0f * tau, 70.0f, 230.0f - 5.0f * tau, 60.0f + 4.0f * tau};
}

bool inDisc(const Layers& l, float px, float py) {
    return (px - l.discX) * (px - l.discX) + (py - l.discY) * (py - l.discY) < 30.0f * 30.0f;
}

bool inRect(const Layers& l, float px, float py) {
    return px > l.rectX - 28.0f && px < l.rectX + 28.0f && py > l.rectY - 22.0f && py < l.rectY + 22.0f;
}

Image makeLayered(float tau) {
    const Layers l = layersAt(tau);
    Image image = blank(kW, kH);
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float py = static_cast<float>(y) + 0.5f;
            std::uint8_t* p = &image.rgba[(static_cast<std::size_t>(y) * kW + static_cast<std::size_t>(x)) * 4u];
            for (int c = 0; c < 3; ++c) {
                float v;
                if (inDisc(l, px, py)) {
                    v = sceneValue(px - l.discX + 400.0f, py - l.discY + 300.0f, c);
                } else if (inRect(l, px, py)) {
                    v = sceneValue(px - l.rectX + 700.0f, py - l.rectY + 50.0f, c);
                } else {
                    v = sceneValue(px, py, c) * 0.8f + 0.1f;
                }
                p[c] = toByte(v);
            }
        }
    }
    return image;
}

Image makeOtherShot(float tau) {
    Image image = blank(kW, kH);
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            std::uint8_t* p = &image.rgba[(static_cast<std::size_t>(y) * kW + static_cast<std::size_t>(x)) * 4u];
            for (int c = 0; c < 3; ++c) {
                const float v = 1.0f - (sceneValue(static_cast<float>(y) * 1.3f + 40.0f + 3.0f * tau, static_cast<float>(x) * 0.9f + 90.0f, (c + 1) % 3) * 0.8f + 0.1f);
                p[c] = toByte(v);
            }
        }
    }
    return image;
}

Image makeNoise(std::uint32_t seed) {
    Image image = blank(kW, kH);
    std::uint32_t state = seed;
    for (std::size_t i = 0; i < image.rgba.size(); i += 4) {
        state = state * 1664525u + 1013904223u;
        const std::uint8_t value = static_cast<std::uint8_t>(state >> 24);
        image.rgba[i] = value;
        image.rgba[i + 1] = static_cast<std::uint8_t>(value / 2 + 30);
        image.rgba[i + 2] = static_cast<std::uint8_t>(255 - value);
    }
    return image;
}

Image makeFlat(std::uint8_t value) {
    Image image = blank(kW, kH);
    for (std::size_t i = 0; i < image.rgba.size(); i += 4) {
        image.rgba[i] = value;
        image.rgba[i + 1] = value;
        image.rgba[i + 2] = value;
    }
    return image;
}

Image gained(const Image& a, float gain, float offset = 0.0f) {
    Image out = a;
    for (std::size_t i = 0; i < out.rgba.size(); ++i) {
        if (i % 4 == 3) {
            continue;
        }
        out.rgba[i] = static_cast<std::uint8_t>(std::clamp(std::lround(static_cast<float>(a.rgba[i]) * gain + offset), 0l, 255l));
    }
    return out;
}

Image mixed(const Image& a, const Image& b, float weight) {
    Image out = a;
    for (std::size_t i = 0; i < out.rgba.size(); ++i) {
        if (i % 4 == 3) {
            continue;
        }
        out.rgba[i] = static_cast<std::uint8_t>(std::lround(static_cast<float>(a.rgba[i]) * (1.0f - weight) + static_cast<float>(b.rgba[i]) * weight));
    }
    return out;
}

Image noisy(const Image& a, float sigma, std::uint32_t seed) {
    Image out = a;
    std::uint32_t state = seed;
    for (std::size_t i = 0; i < out.rgba.size(); ++i) {
        if (i % 4 == 3) {
            continue;
        }
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k) {
            state = state * 1664525u + 1013904223u;
            sum += static_cast<float>(state >> 24) / 255.0f;
        }
        const float gauss = (sum - 2.0f) * 1.7320508f;
        out.rgba[i] = static_cast<std::uint8_t>(std::clamp(std::lround(static_cast<float>(a.rgba[i]) + gauss * sigma), 0l, 255l));
    }
    return out;
}

Luma lumaOf(const Image& image) {
    return lumaFromRgba(image.rgba.data(), image.width, image.height, image.width * 4, image.width, image.height);
}

CutOptions safe() {
    CutOptions options;
    options.brightnessSafe = true;
    return options;
}

bool cutOf(const Image& a, const Image& b, Tier tier, const CutOptions& options, Field* out = nullptr) {
    Field field;
    std::string error;
    const bool ok = estimate(lumaOf(a), lumaOf(b), tier, options, field, &error);
    CHECK(ok);
    if (out != nullptr) {
        *out = field;
    }
    return field.sceneCut;
}

struct Pair {
    std::string label;
    Image a;
    Image b;
};

std::vector<Pair> fadeSequence(const Image& shot, int steps, bool fromBlack) {
    std::vector<Pair> pairs;
    for (int i = 0; i < steps; ++i) {
        float first = 1.0f - static_cast<float>(i) / static_cast<float>(steps);
        float second = 1.0f - static_cast<float>(i + 1) / static_cast<float>(steps);
        if (fromBlack) {
            first = 1.0f - first;
            second = 1.0f - second;
        }
        pairs.push_back({std::string(fromBlack ? "fade in " : "fade out ") + std::to_string(steps) + " step " + std::to_string(i + 1), gained(shot, first), gained(shot, second)});
    }
    return pairs;
}

int countCuts(const std::vector<Pair>& pairs, Tier tier, const CutOptions& options) {
    int cuts = 0;
    for (const Pair& pair : pairs) {
        cuts += cutOf(pair.a, pair.b, tier, options) ? 1 : 0;
    }
    return cuts;
}

double psnr(const Image& a, const Image& b, int margin);

Image plainBlend(const Image& a, const Image& b, float t) {
    return mixed(a, b, t);
}

bool sameField(const Field& a, const Field& b) {
    return a.sceneCut == b.sceneCut && a.dx == b.dx && a.dy == b.dy && a.confidence == b.confidence && a.brightness == b.brightness && a.matchedCost == b.matchedCost && a.texturedMatched == b.texturedMatched;
}

void testCutMatrix() {
    const Image shot = makeLayered(2.8f);
    const Image next = makeLayered(3.0f);
    const Image later = makeLayered(3.2f);
    const Image other = makeOtherShot(0.0f);
    for (int t = 0; t < kTierCount; ++t) {
        const Tier tier = static_cast<Tier>(t);
        const auto classicCuts = [&](const std::vector<Pair>& pairs) { return countCuts(pairs, tier, CutOptions()); };
        const auto safeCuts = [&](const std::vector<Pair>& pairs) { return countCuts(pairs, tier, safe()); };
        const struct {
            const char* label;
            std::vector<Pair> pairs;
            bool realCut;
        } cases[] = {
            {"hard cut", {{"", shot, other}}, true},
            {"hard cut to a dark other shot", {{"", shot, gained(other, 0.4f)}}, true},
            {"hard cut to a brighter other shot", {{"", shot, gained(other, 1.0f, 40.0f)}}, true},
            {"fade out over 4 frames", fadeSequence(shot, 4, false), false},
            {"fade out over 2 frames", fadeSequence(shot, 2, false), false},
            {"fade in over 4 frames", fadeSequence(shot, 4, true), false},
            {"fade out over 15 frames", fadeSequence(shot, 15, false), false},
            {"flash with double gain", {{"", shot, gained(next, 2.0f)}, {"", gained(next, 2.0f), later}}, false},
            {"flash with 70 levels added", {{"", shot, gained(next, 1.0f, 70.0f)}, {"", gained(next, 1.0f, 70.0f), later}}, false},
            {"exposure ramp of 20 percent per frame", {{"", shot, gained(next, 0.8f)}, {"", gained(next, 0.8f), gained(later, 0.64f)}}, false},
            {"exposure step of 10 percent", {{"", shot, gained(next, 0.9f)}}, false},
            {"noise sigma 4", {{"", noisy(shot, 4.0f, 3), noisy(next, 4.0f, 9)}}, false},
            {"noise sigma 12", {{"", noisy(shot, 12.0f, 3), noisy(next, 12.0f, 9)}}, false},
            {"dissolve to another shot", {{"", mixed(shot, other, 0.125f), mixed(shot, other, 0.25f)}, {"", mixed(shot, other, 0.5f), mixed(shot, other, 0.625f)}}, false},
            {"two pictures of noise", {{"", makeNoise(11), makeNoise(97)}}, true},
        };
        for (const auto& c : cases) {
            const int classic = classicCuts(c.pairs);
            const int careful = safeCuts(c.pairs);
            std::printf("  tier=%-8s %-40s pairs %zu classic %d careful %d\n", tierName(tier), c.label, c.pairs.size(), classic, careful);
            if (c.realCut) {
                CHECK(classic == static_cast<int>(c.pairs.size()));
                CHECK(careful == static_cast<int>(c.pairs.size()));
            } else {
                CHECK(careful == 0);
            }
        }
        CHECK(classicCuts(fadeSequence(shot, 4, false)) == 4);
        CHECK(classicCuts(fadeSequence(shot, 2, false)) == 2);
        CHECK(classicCuts({{"", shot, gained(next, 2.0f)}}) == 1);
        CHECK(classicCuts({{"", shot, gained(next, 1.0f, 70.0f)}}) == 1);
        CHECK(classicCuts({{"", noisy(shot, 12.0f, 3), noisy(next, 12.0f, 9)}}) == 0);
        CHECK(safeCuts({{"", shot, gained(shot, 0.0f)}}) == 1);
        CHECK(safeCuts({{"", shot, makeFlat(255)}}) == 1);
        CHECK(safeCuts({{"", noisy(shot, 20.0f, 3), noisy(next, 20.0f, 9)}}) == 1);
    }
}

void testDefaultAndCarefulOnOtherPairs() {
    const Image shot = makeLayered(2.8f);
    const Image next = makeLayered(3.0f);
    const Image other = makeOtherShot(0.0f);
    const std::vector<Pair> pairs = {
        {"still", shot, shot},
        {"motion", shot, next},
        {"slight exposure", shot, gained(next, 0.95f)},
        {"noise", noisy(shot, 4.0f, 3), noisy(next, 4.0f, 9)},
        {"cut", shot, other},
        {"fade", shot, gained(shot, 0.5f)},
        {"to black", shot, makeFlat(0)},
        {"flat", makeFlat(90), makeFlat(90)},
    };
    for (int t = 0; t < kTierCount; ++t) {
        const Tier tier = static_cast<Tier>(t);
        for (const Pair& pair : pairs) {
            Field plain;
            Field explicitOff;
            Field careful;
            CHECK(estimate(lumaOf(pair.a), lumaOf(pair.b), tier, plain, nullptr));
            CHECK(estimate(lumaOf(pair.a), lumaOf(pair.b), tier, CutOptions(), explicitOff, nullptr));
            CHECK(estimate(lumaOf(pair.a), lumaOf(pair.b), tier, safe(), careful, nullptr));
            CHECK(sameField(plain, explicitOff));
            CHECK(plain.brightness == Brightness::None && explicitOff.brightness == Brightness::None);
            if (!plain.sceneCut) {
                CHECK(sameField(plain, careful));
            } else {
                CHECK(!careful.sceneCut || sameField(plain, careful));
            }
        }
    }
}

void testBlackEdge() {
    const Image shot = makeLayered(2.8f);
    const Luma bright = lumaOf(shot);
    const Luma dim = lumaOf(gained(shot, 0.3f));
    const Luma black = lumaOf(makeFlat(0));
    const LumaRelation brightRelation = relateLuma(bright, black);
    std::printf("  mean luma of the test shot %.1f, of the dim copy %.1f\n", brightRelation.meanA, relateLuma(dim, black).meanA);
    CHECK(brightRelation.meanA > kFadeMaxMean);
    CHECK(relateLuma(dim, black).meanA < kFadeMaxMean);
    for (int t = 0; t < kTierCount; ++t) {
        const Tier tier = static_cast<Tier>(t);
        Field edge;
        CHECK(estimate(dim, black, tier, safe(), edge, nullptr));
        CHECK(!edge.sceneCut);
        CHECK(edge.brightness == Brightness::FadeEdge);
        CHECK(edge.maxMagnitude == 0.0f);
        for (float c : edge.confidence) {
            CHECK(c == 1.0f);
        }
        Field reverse;
        CHECK(estimate(black, dim, tier, safe(), reverse, nullptr));
        CHECK(!reverse.sceneCut && reverse.brightness == Brightness::FadeEdge);
        Field hard;
        CHECK(estimate(bright, black, tier, safe(), hard, nullptr));
        CHECK(hard.sceneCut && hard.brightness == Brightness::None);
        CHECK(estimate(black, bright, tier, safe(), hard, nullptr));
        CHECK(hard.sceneCut);
        CutOptions strict = safe();
        strict.fadeMaxMean = 0.0f;
        CHECK(estimate(dim, black, tier, strict, hard, nullptr));
        CHECK(hard.sceneCut);
        CutOptions wide = safe();
        wide.fadeMaxMean = 200.0f;
        CHECK(estimate(bright, black, tier, wide, edge, nullptr));
        CHECK(!edge.sceneCut && edge.brightness == Brightness::FadeEdge);
        CutOptions highCorrelation = safe();
        highCorrelation.minCorrelation = 1.01f;
        const Image next = makeLayered(3.0f);
        CHECK(estimate(lumaOf(shot), lumaOf(gained(next, 2.0f)), tier, highCorrelation, hard, nullptr));
        CHECK(hard.sceneCut);
        const Luma half = lumaOf(gained(next, 0.5f));
        const Luma base = lumaOf(shot);
        CHECK(estimate(base, half, tier, safe(), hard, nullptr));
        CHECK(!hard.sceneCut && hard.brightness == Brightness::Affine);
        CHECK(std::fabs(hard.brightnessGain - 0.5f) < 0.1f);
        CutOptions narrowGain = safe();
        narrowGain.minGain = 0.6f;
        CHECK(estimate(base, half, tier, narrowGain, hard, nullptr));
        CHECK(hard.sceneCut);
        CHECK(estimate(half, base, tier, safe(), hard, nullptr));
        CHECK(!hard.sceneCut && std::fabs(hard.brightnessGain - 2.0f) < 0.4f);
        narrowGain = safe();
        narrowGain.maxGain = 1.5f;
        CHECK(estimate(half, base, tier, narrowGain, hard, nullptr));
        CHECK(hard.sceneCut);
    }
    Field bothBlack;
    CHECK(estimate(black, black, Tier::Balanced, safe(), bothBlack, nullptr));
    CHECK(!bothBlack.sceneCut && bothBlack.brightness == Brightness::None);
    const LumaRelation none = relateLuma(Luma(), black);
    CHECK(!none.usable);
    const LumaRelation flat = relateLuma(black, black);
    CHECK(!flat.usable);
    const LumaRelation same = relateLuma(bright, bright);
    CHECK(same.usable && std::fabs(same.gain - 1.0f) < 1.0e-4f && std::fabs(same.correlation - 1.0f) < 1.0e-4f);
}

void testFadeWithMotion() {
    std::vector<Pair> pairs;
    for (int i = 0; i < 4; ++i) {
        const float first = 1.0f - static_cast<float>(i) / 4.0f;
        const float second = 1.0f - static_cast<float>(i + 1) / 4.0f;
        pairs.push_back({"", gained(makeLayered(2.8f + 0.2f * static_cast<float>(i)), first), gained(makeLayered(2.8f + 0.2f * static_cast<float>(i + 1)), second)});
    }
    for (int t = 0; t < kTierCount; ++t) {
        const Tier tier = static_cast<Tier>(t);
        const int classic = countCuts(pairs, tier, CutOptions());
        const int careful = countCuts(pairs, tier, safe());
        std::printf("  tier=%-8s fade out over 4 frames with moving objects: classic %d careful %d\n", tierName(tier), classic, careful);
        CHECK(classic == 4);
        CHECK(careful == 0);
    }
}

void testSynthesisAcrossAFade() {
    const Image shot = makeLayered(2.8f);
    struct Case {
        float from;
        float to;
        bool edge;
    };
    const Case cases[] = {{1.0f, 0.75f, false}, {0.75f, 0.5f, false}, {0.5f, 0.25f, false}, {0.25f, 0.0f, true}, {0.0f, 0.25f, true}};
    for (const Case& c : cases) {
        const Image a = gained(shot, c.from);
        const Image b = gained(shot, c.to);
        const Image truth = gained(shot, (c.from + c.to) * 0.5f);
        Field careful;
        Field classic;
        CHECK(estimate(lumaOf(a), lumaOf(b), Tier::Balanced, safe(), careful, nullptr));
        CHECK(estimate(lumaOf(a), lumaOf(b), Tier::Balanced, classic, nullptr));
        CHECK(!careful.sceneCut);
        CHECK(classic.sceneCut || c.from == 0.0f);
        Image fromCareful;
        Image fromClassic;
        interpolateImage(a, b, careful, 0.5f, fromCareful);
        interpolateImage(a, b, classic, 0.5f, fromClassic);
        const double carefulDb = psnr(fromCareful, truth, 0);
        const double classicDb = psnr(fromClassic, truth, 0);
        std::printf("  fade %.2f to %.2f: picture in the middle %.1f dB against the real mid picture, held picture %.1f dB (%s)\n", c.from, c.to, carefulDb, classicDb, careful.brightness == Brightness::Affine ? "matched brightness" : careful.brightness == Brightness::FadeEdge ? "fade edge" : "plain");
        CHECK(carefulDb > 38.0);
        CHECK(carefulDb > classicDb + 8.0);
        CHECK(careful.brightness == (c.edge ? Brightness::FadeEdge : Brightness::Affine));
        Image exactA;
        interpolateImage(a, b, careful, 0.0f, exactA);
        CHECK(psnr(exactA, a, 0) > 45.0);
    }
    Field careful;
    const Image a = gained(shot, 1.0f);
    const Image b = gained(shot, 0.75f);
    CHECK(estimate(lumaOf(a), lumaOf(b), Tier::Balanced, safe(), careful, nullptr));
    Image blurred;
    motionBlurImage(a, careful, 1.0f, blurred);
    CHECK(blurred.valid());
    std::vector<float> packed = packField(careful);
    CHECK(packed.size() == careful.blocks() * 4u);
}

void testSettingsKey() {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / ("nvj_flowq_" + std::to_string(static_cast<long long>(std::chrono::steady_clock::now().time_since_epoch().count())));
    std::error_code ec;
    fs::create_directories(dir, ec);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", dir.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", dir.string().c_str(), 1);
#endif
    nvj::Settings plain;
    CHECK(!plain.flowBrightnessSafeCuts);
    CHECK(nvj::saveSettings(plain));
    {
        std::ifstream in(dir / "settings.json", std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        CHECK(text.str().find("flowBrightnessSafeCuts") == std::string::npos);
    }
    nvj::Settings changed;
    changed.flowBrightnessSafeCuts = true;
    CHECK(nvj::saveSettings(changed));
    nvj::Settings loaded;
    CHECK(nvj::loadSettings(loaded));
    CHECK(loaded.flowBrightnessSafeCuts);
    {
        std::ofstream out(dir / "settings.json", std::ios::binary | std::ios::trunc);
        out << R"({"flowBrightnessSafeCuts":"yes"})";
    }
    nvj::Settings wrong;
    CHECK(nvj::loadSettings(wrong));
    CHECK(!wrong.flowBrightnessSafeCuts);
    {
        std::ofstream out(dir / "settings.json", std::ios::binary | std::ios::trunc);
        out << R"({"flowMode":"interpolate","flowQuality":"fine"})";
    }
    nvj::Settings old;
    CHECK(nvj::loadSettings(old));
    CHECK(!old.flowBrightnessSafeCuts && old.flowMode == "interpolate");
    Settings flowSettings;
    CHECK(flowSettings == Settings());
    flowSettings.brightnessSafeCuts = true;
    CHECK(flowSettings != Settings());
    CHECK(sanitised(flowSettings).brightnessSafeCuts);
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", "");
#else
    unsetenv("NYREXVJ_DATA_DIR");
#endif
    fs::remove_all(dir, ec);
}

nvj::VideoFrame frameOf(const Image& image, std::vector<std::uint8_t>& storage, unsigned long long id, double time) {
    storage = image.rgba;
    nvj::VideoFrame frame;
    frame.width = image.width;
    frame.height = image.height;
    frame.outWidth = image.width;
    frame.outHeight = image.height;
    frame.time = time;
    frame.id = id;
    frame.layout = nvj::VideoLayout::Rgba;
    frame.planeCount = 1;
    frame.planes[0].data = storage.data();
    frame.planes[0].width = image.width;
    frame.planes[0].height = image.height;
    frame.planes[0].stride = image.width * 4;
    frame.planes[0].channels = 4;
    frame.planes[0].bytes = 1;
    return frame;
}

void testWorkerOption() {
    const Image shot = makeLayered(2.8f);
    const Image faded = gained(shot, 0.6f);
    std::vector<std::uint8_t> storeA;
    std::vector<std::uint8_t> storeB;
    nvj::VideoFrame a = frameOf(shot, storeA, 1, 0.0);
    nvj::VideoFrame b = frameOf(faded, storeB, 2, 1.0 / 30.0);
    Field plain;
    Field careful;
    std::string error;
    CHECK(nvj::analyseFrames(a, b, Tier::Balanced, plain, nullptr, &error));
    CHECK(nvj::analyseFrames(a, b, Tier::Balanced, safe(), careful, nullptr, &error));
    CHECK(plain.sceneCut);
    CHECK(!careful.sceneCut && careful.brightness == Brightness::Affine);

    const auto shared = [](nvj::VideoFrame frame) { return std::make_shared<const nvj::VideoFrame>(frame); };
    nvj::FlowWorker worker;
    worker.setTier(Tier::Balanced);
    CHECK(worker.submit(shared(a), shared(b)));
    for (int i = 0; i < 400 && !worker.idle(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    nvj::FlowResult first = worker.lookup(1, 2);
    CHECK(first.ready && first.field && first.field->sceneCut);
    CHECK(worker.stats().cuts == 1);

    nvj::FlowWorker carefulWorker;
    carefulWorker.setTier(Tier::Balanced);
    carefulWorker.setCutOptions(safe());
    CHECK(carefulWorker.submit(shared(a), shared(b)));
    for (int i = 0; i < 400 && !carefulWorker.idle(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    nvj::FlowResult second = carefulWorker.lookup(1, 2);
    CHECK(second.ready && second.field && !second.field->sceneCut);
    CHECK(second.field->brightness == Brightness::Affine);
    CHECK(carefulWorker.stats().cuts == 0);

    carefulWorker.setCutOptions(CutOptions());
    CHECK(!carefulWorker.lookup(1, 2).ready);
    CHECK(carefulWorker.submit(shared(a), shared(b)));
    for (int i = 0; i < 400 && !carefulWorker.idle(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    nvj::FlowResult third = carefulWorker.lookup(1, 2);
    CHECK(third.ready && third.field && third.field->sceneCut);
}

Image translated(float shift) {
    Image image = blank(kW, kH);
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            std::uint8_t* p = &image.rgba[(static_cast<std::size_t>(y) * kW + static_cast<std::size_t>(x)) * 4u];
            for (int c = 0; c < 3; ++c) {
                p[c] = toByte(sceneValue(static_cast<float>(x) + 0.5f - shift, static_cast<float>(y) + 0.5f, c));
            }
        }
    }
    return image;
}

double psnr(const Image& a, const Image& b, int margin) {
    double sum = 0.0;
    std::size_t count = 0;
    for (int y = margin; y < a.height - margin; ++y) {
        for (int x = margin; x < a.width - margin; ++x) {
            for (int c = 0; c < 3; ++c) {
                const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(a.width) + static_cast<std::size_t>(x)) * 4u + static_cast<std::size_t>(c);
                const double d = (static_cast<double>(a.rgba[i]) - static_cast<double>(b.rgba[i])) / 255.0;
                sum += d * d;
                ++count;
            }
        }
    }
    const double mse = sum / static_cast<double>(count);
    return mse < 1.0e-12 ? 99.0 : 10.0 * std::log10(1.0 / mse);
}

void testLargeMotion() {
    for (int t = 0; t < kTierCount; ++t) {
        const Tier tier = static_cast<Tier>(t);
        for (float shift : {2.0f, 6.0f, 12.0f, 18.0f, 32.0f, 48.0f}) {
            const Image a = translated(0.0f);
            const Image b = translated(shift);
            const Image truth = translated(shift * 0.5f);
            Field field;
            CHECK(estimate(lumaOf(a), lumaOf(b), tier, field, nullptr));
            Image out;
            interpolateImage(a, b, field, 0.5f, out);
            const Image blend = plainBlend(a, b, 0.5f);
            const Quality q = measureQuality(lumaOf(a), lumaOf(b), tier);
            const double flowDb = psnr(out, truth, 24);
            const double holdDb = psnr(a, truth, 24);
            const double blendDb = psnr(blend, truth, 24);
            std::printf("  tier=%-8s shift %4.0f px: %-8s score %.2f consistent %.2f unmatched %.2f saturated %.2f backward error %.2f px | against the real picture: flow %.1f dB, held %.1f dB, blend %.1f dB\n", tierName(tier), shift, verdictName(q.verdict), q.score, q.consistentFraction, q.unmatchedFraction, q.saturatedFraction, q.meanBackwardError, flowDb, holdDb, blendDb);
            CHECK(q.valid);
            if (shift <= 18.0f) {
                CHECK(q.verdict == Verdict::Good);
                CHECK(q.score >= kQualityGood);
                CHECK(q.consistentFraction >= 0.9f);
                CHECK(flowDb > 60.0 || (shift == 18.0f && flowDb > 40.0));
                CHECK(flowDb > holdDb + 20.0);
            } else {
                CHECK(q.verdict == Verdict::Poor);
                CHECK(q.score < kQualityPoor);
                CHECK(q.meanBackwardError > 3.0f);
                CHECK(flowDb > holdDb - 2.0);
                CHECK(blendDb > holdDb - 0.5);
            }
        }
    }
    const Image still = translated(0.0f);
    const Quality calm = measureQuality(lumaOf(still), lumaOf(still), Tier::Balanced);
    CHECK(calm.valid && calm.verdict == Verdict::Good && calm.score == 1.0f && calm.meanBackwardError < 0.01f);
    const Quality flat = measureQuality(lumaOf(makeFlat(90)), lumaOf(makeFlat(90)), Tier::Fast);
    CHECK(flat.valid && flat.verdict == Verdict::Good);
    const Quality cut = measureQuality(lumaOf(makeNoise(11)), lumaOf(makeNoise(97)), Tier::Balanced);
    CHECK(cut.valid && cut.sceneCut && cut.verdict == Verdict::Poor);
    CHECK(!measureQuality(Luma(), lumaOf(still), Tier::Fast).valid);
    CHECK(std::string(verdictName(Verdict::Good)) == "good" && std::string(verdictName(Verdict::Degraded)) == "degraded" && std::string(verdictName(Verdict::Poor)) == "poor");
    CHECK(maxSearchShift(Tier::Fast) == 20.0f && maxSearchShift(Tier::Balanced) == 26.0f && maxSearchShift(Tier::Fine) == 48.0f);
    Field fine;
    CHECK(estimate(lumaOf(still), lumaOf(translated(5.0f)), Tier::Fine, fine, nullptr));
    CHECK(fine.backwardConsistent > 0.9f);
    Field fast;
    CHECK(estimate(lumaOf(still), lumaOf(translated(5.0f)), Tier::Fast, fast, nullptr));
    CHECK(fast.backwardConsistent < 0.0f);
    Field wrong;
    CHECK(estimate(lumaOf(still), lumaOf(translated(40.0f)), Tier::Fine, wrong, nullptr));
    CHECK(wrong.backwardConsistent < 0.6f);
}

double ringPsnr(const Image& a, const Image& truth, float tau, float width) {
    const Layers l = layersAt(tau);
    double sum = 0.0;
    std::size_t count = 0;
    for (int y = 0; y < kH; ++y) {
        for (int x = 0; x < kW; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float py = static_cast<float>(y) + 0.5f;
            const float dDisc = std::fabs(std::sqrt((px - l.discX) * (px - l.discX) + (py - l.discY) * (py - l.discY)) - 30.0f);
            const float rx = std::max(std::fabs(px - l.rectX) - 28.0f, 0.0f);
            const float ry = std::max(std::fabs(py - l.rectY) - 22.0f, 0.0f);
            const bool insideRect = std::fabs(px - l.rectX) <= 28.0f && std::fabs(py - l.rectY) <= 22.0f;
            float dRect = std::sqrt(rx * rx + ry * ry);
            if (insideRect) {
                dRect = std::min({28.0f - std::fabs(px - l.rectX), 22.0f - std::fabs(py - l.rectY)});
            }
            if (dDisc > width && dRect > width) {
                continue;
            }
            for (int c = 0; c < 3; ++c) {
                const std::size_t i = (static_cast<std::size_t>(y) * kW + static_cast<std::size_t>(x)) * 4u + static_cast<std::size_t>(c);
                const double d = (static_cast<double>(a.rgba[i]) - static_cast<double>(truth.rgba[i])) / 255.0;
                sum += d * d;
                ++count;
            }
        }
    }
    const double mse = sum / static_cast<double>(count);
    return mse < 1.0e-12 ? 99.0 : 10.0 * std::log10(1.0 / mse);
}

void testHaloAtObjectBorders() {
    for (int t = 0; t < kTierCount; ++t) {
        const Tier tier = static_cast<Tier>(t);
        for (float step : {0.2f, 0.5f, 1.0f, 1.6f}) {
            const Image a = makeLayered(2.8f);
            const Image b = makeLayered(2.8f + step);
            const Image truth = makeLayered(2.8f + step * 0.5f);
            Field field;
            CHECK(estimate(lumaOf(a), lumaOf(b), tier, field, nullptr));
            Image out;
            interpolateImage(a, b, field, 0.5f, out);
            const Image blend = plainBlend(a, b, 0.5f);
            const float tau = 2.8f + step * 0.5f;
            const double ringFlow = ringPsnr(out, truth, tau, 6.0f);
            const double ringHold = ringPsnr(a, truth, tau, 6.0f);
            const double ringBlend = ringPsnr(blend, truth, tau, 6.0f);
            const double wholeFlow = psnr(out, truth, 8);
            const double wholeBlend = psnr(blend, truth, 8);
            const Quality q = measureQuality(lumaOf(a), lumaOf(b), tier);
            std::printf("  tier=%-8s object step %4.1f px: border ring flow %.1f dB, held %.1f dB, blend %.1f dB; whole picture flow %.1f dB, blend %.1f dB; %s (score %.2f)\n", tierName(tier), 9.0f * step, ringFlow, ringHold, ringBlend, wholeFlow, wholeBlend, verdictName(q.verdict), q.score);
            if (step <= 1.0f) {
                CHECK(ringFlow > ringHold + 2.0);
                CHECK(ringFlow >= ringBlend);
                CHECK(wholeFlow > wholeBlend + 0.2);
                CHECK(q.verdict == Verdict::Good);
            } else {
                CHECK(ringFlow > ringHold + 0.5);
                CHECK(ringFlow > ringBlend - 1.5);
                CHECK(wholeFlow > wholeBlend);
                CHECK(q.verdict != Verdict::Poor);
            }
        }
    }
}

}

int main() {
    testCutMatrix();
    testDefaultAndCarefulOnOtherPairs();
    testBlackEdge();
    testFadeWithMotion();
    testSynthesisAcrossAFade();
    testSettingsKey();
    testWorkerOption();
    testLargeMotion();
    testHaloAtObjectBorders();
    return testing::finish();
}
