#include "check.hpp"
#include "core/composition.hpp"
#include "core/output_map.hpp"
#include "core/output_map_json.hpp"
#include "core/preset.hpp"
#include "core/effect_json.hpp"
#include "core/transform.hpp"
#include "core/transform_control.hpp"
#include "core/transform_smooth.hpp"
#include "render/effect_library.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace nvj;

namespace {

bool close(float a, float b, float tolerance = 1e-3f) {
    return std::fabs(a - b) <= tolerance;
}

bool closePoint(const std::array<float, 2>& p, float x, float y, float tolerance = 1e-2f) {
    return close(p[0], x, tolerance) && close(p[1], y, tolerance);
}

void testDefaults() {
    const Transform transform;
    CHECK(transformIsIdentity(transform));
    CHECK(transformIsDefault(transform));
    CHECK(transform.fit == FitMode::Fit);
    Transform moved;
    moved.x = 0.1f;
    CHECK(!transformIsIdentity(moved));
    CHECK(!transformIsDefault(moved));
    Transform anchored;
    anchored.anchorX = 0.0f;
    CHECK(transformIsIdentity(anchored));
    CHECK(!transformIsDefault(anchored));
    Transform stretched;
    stretched.fit = FitMode::Stretch;
    CHECK(transformIsIdentity(stretched));
    CHECK(!transformIsDefault(stretched));
}

void testClamp() {
    Transform wild;
    wild.x = 99.0f;
    wild.y = -99.0f;
    wild.scaleX = 0.0f;
    wild.scaleY = 1000.0f;
    wild.rotation = 5000.0f;
    wild.anchorX = -2.0f;
    wild.anchorY = 2.0f;
    wild.fit = static_cast<FitMode>(77);
    normalizeTransform(wild);
    CHECK(wild.x == kTransformMaxShift && wild.y == -kTransformMaxShift);
    CHECK(wild.scaleX == kTransformMinScale && wild.scaleY == kTransformMaxScale);
    CHECK(wild.rotation == kTransformMaxRotation);
    CHECK(wild.anchorX == 0.0f && wild.anchorY == 1.0f);
    CHECK(wild.fit == FitMode::Fit);

    Transform broken;
    broken.x = std::numeric_limits<float>::quiet_NaN();
    broken.scaleX = std::numeric_limits<float>::infinity();
    broken.rotation = std::numeric_limits<float>::quiet_NaN();
    broken.anchorY = std::numeric_limits<float>::quiet_NaN();
    normalizeTransform(broken);
    CHECK(broken.x == 0.0f && broken.scaleX == 1.0f && broken.rotation == 0.0f && broken.anchorY == 0.5f);
}

void testFit() {
    const std::array<float, 2> none = fitFactors(FitMode::None, 400.0f, 200.0f, 100.0f, 100.0f);
    CHECK(none[0] == 1.0f && none[1] == 1.0f);
    const std::array<float, 2> fit = fitFactors(FitMode::Fit, 400.0f, 200.0f, 100.0f, 100.0f);
    CHECK(close(fit[0], 0.25f) && close(fit[1], 0.25f));
    const std::array<float, 2> fill = fitFactors(FitMode::Fill, 400.0f, 200.0f, 100.0f, 100.0f);
    CHECK(close(fill[0], 0.5f) && close(fill[1], 0.5f));
    const std::array<float, 2> stretch = fitFactors(FitMode::Stretch, 400.0f, 200.0f, 100.0f, 100.0f);
    CHECK(close(stretch[0], 0.25f) && close(stretch[1], 0.5f));
    const std::array<float, 2> zero = fitFactors(FitMode::Fit, 0.0f, 200.0f, 100.0f, 100.0f);
    CHECK(zero[0] == 1.0f && zero[1] == 1.0f);

    const float sourceAspect = 1920.0f / 1080.0f;
    const float targetAspect = 1.0f;
    const std::array<float, 2> vector = fitVector(FitMode::Fit, 1920.0f, 1080.0f, 500.0f, 500.0f);
    CHECK(vector[0] == std::max(targetAspect / sourceAspect, 1.0f));
    CHECK(vector[1] == std::max(sourceAspect / targetAspect, 1.0f));
    const std::array<float, 2> cover = fitVector(FitMode::Fill, 1920.0f, 1080.0f, 500.0f, 500.0f);
    CHECK(close(cover[0], 1.0f / sourceAspect) && close(cover[1], 1.0f));
    const std::array<float, 2> exact = fitVector(FitMode::Stretch, 1920.0f, 1080.0f, 500.0f, 500.0f);
    CHECK(exact[0] == 1.0f && exact[1] == 1.0f);
    const std::array<float, 2> native = fitVector(FitMode::None, 1920.0f, 1080.0f, 960.0f, 540.0f);
    CHECK(close(native[0], 0.5f) && close(native[1], 0.5f));

    const TransformFrame same = canvasFrame(1920.0f, 1080.0f);
    for (const FitMode mode : {FitMode::Fit, FitMode::Fill, FitMode::Stretch}) {
        const std::array<float, 2> f = fitFactors(mode, same.sourceWidth, same.sourceHeight, same.rectWidth, same.rectHeight);
        CHECK(close(f[0], 1.0f) && close(f[1], 1.0f));
    }
}

void testIdentityMapping() {
    const TransformFrame frame = canvasFrame(1600.0f, 900.0f);
    const Transform transform;
    CHECK(closePoint(transformForward(transform, frame, 0.0f, 0.0f), 0.0f, 0.0f));
    CHECK(closePoint(transformForward(transform, frame, 1.0f, 1.0f), 1600.0f, 900.0f));
    CHECK(closePoint(transformForward(transform, frame, 0.25f, 0.75f), 400.0f, 675.0f));
    CHECK(closePoint(transformBackward(transform, frame, 800.0f, 450.0f), 0.5f, 0.5f));
}

void testAnchor() {
    const TransformFrame frame = canvasFrame(1000.0f, 500.0f);
    Transform corner;
    corner.anchorX = 0.0f;
    corner.anchorY = 0.0f;
    corner.scaleX = 2.0f;
    corner.scaleY = 2.0f;
    CHECK(closePoint(transformForward(corner, frame, 0.0f, 0.0f), 0.0f, 0.0f));
    CHECK(closePoint(transformForward(corner, frame, 1.0f, 1.0f), 2000.0f, 1000.0f));

    Transform center;
    center.scaleX = 2.0f;
    center.scaleY = 2.0f;
    CHECK(closePoint(transformForward(center, frame, 0.5f, 0.5f), 500.0f, 250.0f));
    CHECK(closePoint(transformForward(center, frame, 0.0f, 0.0f), -500.0f, -250.0f));

    Transform pivot;
    pivot.anchorX = 1.0f;
    pivot.anchorY = 0.0f;
    pivot.rotation = 90.0f;
    CHECK(closePoint(transformForward(pivot, frame, 1.0f, 0.0f), 1000.0f, 0.0f));
    const std::array<float, 2> moved = transformForward(pivot, frame, 0.0f, 0.0f);
    CHECK(closePoint(moved, 1000.0f, -1000.0f));

    Transform shifted;
    shifted.x = 0.1f;
    shifted.y = -0.2f;
    shifted.anchorX = 0.0f;
    shifted.anchorY = 1.0f;
    CHECK(closePoint(transformForward(shifted, frame, 0.0f, 1.0f), 100.0f, 400.0f));
}

void testRoundTrip() {
    const TransformFrame frame = canvasFrame(1280.0f, 720.0f);
    unsigned seed = 12345;
    const auto next = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>((seed >> 8) & 0xFFFF) / 65535.0f;
    };
    bool good = true;
    for (int i = 0; i < 300; ++i) {
        Transform transform;
        transform.x = next() * 2.0f - 1.0f;
        transform.y = next() * 2.0f - 1.0f;
        transform.scaleX = 0.2f + next() * 3.0f;
        transform.scaleY = 0.2f + next() * 3.0f;
        transform.rotation = next() * 720.0f - 360.0f;
        transform.anchorX = next();
        transform.anchorY = next();
        const float u = next();
        const float v = next();
        const std::array<float, 2> p = transformForward(transform, frame, u, v);
        const std::array<float, 2> q = transformBackward(transform, frame, p[0], p[1]);
        good = good && close(q[0], u, 2e-3f) && close(q[1], v, 2e-3f);
    }
    CHECK(good);
}

void testSliceFrame() {
    TransformFrame frame;
    frame.sourceWidth = 1000.0f;
    frame.sourceHeight = 500.0f;
    frame.targetWidth = 1000.0f;
    frame.targetHeight = 500.0f;
    frame.rectX = 100.0f;
    frame.rectY = 50.0f;
    frame.rectWidth = 200.0f;
    frame.rectHeight = 100.0f;
    Transform transform;
    CHECK(closePoint(transformForward(transform, frame, 0.5f, 0.5f), 200.0f, 100.0f));
    CHECK(closePoint(transformForward(transform, frame, 0.0f, 0.0f), 100.0f, 50.0f));
    CHECK(closePoint(transformForward(transform, frame, 1.0f, 1.0f), 300.0f, 150.0f));

    frame.rectWidth = 100.0f;
    frame.rectHeight = 100.0f;
    transform.fit = FitMode::Fit;
    std::array<std::array<float, 2>, 4> corners = transformCorners(transform, frame);
    CHECK(closePoint(corners[0], 100.0f, 75.0f) && closePoint(corners[2], 200.0f, 125.0f));
    transform.fit = FitMode::Fill;
    corners = transformCorners(transform, frame);
    CHECK(closePoint(corners[0], 50.0f, 50.0f) && closePoint(corners[2], 250.0f, 150.0f));
    transform.fit = FitMode::Stretch;
    corners = transformCorners(transform, frame);
    CHECK(closePoint(corners[0], 100.0f, 50.0f) && closePoint(corners[2], 200.0f, 150.0f));

    transform.fit = FitMode::Stretch;
    transform.x = 0.5f;
    transform.y = -0.5f;
    corners = transformCorners(transform, frame);
    CHECK(closePoint(corners[0], 150.0f, 0.0f));
}

void testJson() {
    CHECK(transformToJson(Transform{}).empty());
    Transform transform;
    transform.x = 0.25f;
    transform.scaleY = 2.0f;
    transform.rotation = -30.0f;
    transform.anchorX = 0.0f;
    transform.fit = FitMode::Fill;
    const nlohmann::json node = transformToJson(transform);
    CHECK(node.contains("x") && node.contains("scaleY") && node.contains("rotation") && node.contains("anchorX") && node.contains("fit"));
    CHECK(!node.contains("y") && !node.contains("scaleX") && !node.contains("anchorY"));
    CHECK(transformFromJson(node) == transform);

    CHECK(transformFromJson(nlohmann::json::parse("{\"x\": \"far\", \"scaleX\": null, \"fit\": 5, \"rotation\": 1e9}")) == Transform{[] {
        Transform t;
        t.rotation = kTransformMaxRotation;
        return t;
    }()});
    CHECK(transformFromJson(nlohmann::json::parse("[1,2,3]")) == Transform{});
    CHECK(transformFromJson(nlohmann::json::parse("{\"fit\": \"sideways\"}")).fit == FitMode::Fit);
    CHECK(fitModeFromName(fitModeName(FitMode::None)) == FitMode::None);
    CHECK(fitModeFromName(fitModeName(FitMode::Stretch)) == FitMode::Stretch);
}

std::unique_ptr<Composition> make() {
    return std::make_unique<Composition>(defaultComposition());
}

void testPreset() {
    std::unique_ptr<Composition> comp = make();
    CHECK(compositionToJson(*comp).find("transform") == std::string::npos);
    CHECK(compositionToJson(*comp).find("clipTransforms") == std::string::npos);

    comp->layers[1].transform.x = 0.2f;
    comp->layers[1].transform.rotation = 15.0f;
    comp->layers[2].clipTransform[3].scaleX = 1.5f;
    comp->layers[2].clipTransform[3].fit = FitMode::Fill;
    comp->groups[0].transform.y = -0.3f;
    comp->master.transform.scaleX = 0.5f;
    comp->master.transform.scaleY = 0.5f;
    comp->master.transform.anchorX = 1.0f;
    const int plain = effectIndexByName("Transform");
    const int sliced = effectIndexByName("Slice Transform");
    CHECK(plain >= 0 && sliced >= 0 && plain != sliced);
    setEffect(comp->layers[0].fx[1], plain);
    comp->layers[0].fx[1].transform.x = -0.4f;
    comp->layers[0].fx[1].transform.fit = FitMode::Stretch;
    setEffect(comp->groups[1].fx[0], sliced);
    comp->groups[1].fx[0].transform.scaleX = 2.0f;
    comp->groups[1].fx[0].sliceOutput = 2;
    comp->groups[1].fx[0].sliceId = 7;

    const std::string text = compositionToJson(*comp);
    std::unique_ptr<Composition> back = std::make_unique<Composition>();
    std::string error;
    CHECK(compositionFromJson(text, *back, error));
    CHECK(back->layers[1].transform == comp->layers[1].transform);
    CHECK(back->layers[2].clipTransform[3] == comp->layers[2].clipTransform[3]);
    CHECK(back->layers[2].clipTransform[2] == Transform{});
    CHECK(back->groups[0].transform == comp->groups[0].transform);
    CHECK(back->master.transform == comp->master.transform);
    CHECK(back->layers[0].fx[1].effect == plain && back->layers[0].fx[1].transform == comp->layers[0].fx[1].transform);
    CHECK(back->groups[1].fx[0].effect == sliced && back->groups[1].fx[0].transform == comp->groups[1].fx[0].transform);
    CHECK(back->groups[1].fx[0].sliceOutput == 2 && back->groups[1].fx[0].sliceId == 7);
    CHECK(compositionToJson(*back) == text);

    comp->layers[2].setCell(3, 5);
    CHECK(comp->layers[2].clipTransform[3] == Transform{});
}

void testPresetDamaged() {
    std::unique_ptr<Composition> comp = make();
    comp->layers[0].transform.x = 0.5f;
    nlohmann::json doc = nlohmann::json::parse(compositionToJson(*comp));
    doc["layers"][0]["transform"] = nlohmann::json::parse("{\"x\": 50, \"scaleX\": -4, \"anchorX\": 9, \"fit\": \"zoom\"}");
    doc["layers"][1]["clipTransforms"] = nlohmann::json::parse("{\"1\": {\"y\": \"up\"}, \"99\": {\"y\": 1}, \"x\": {}}");
    doc["layers"][2]["clipTransforms"] = "not an object";
    doc["master"]["transform"] = nlohmann::json::parse("[1,2]");
    doc["groups"][0]["transform"] = nlohmann::json::parse("{\"rotation\": 1e30}");
    std::unique_ptr<Composition> back = std::make_unique<Composition>();
    std::string error;
    CHECK(compositionFromJson(doc.dump(), *back, error));
    CHECK(back->layers[0].transform.x == kTransformMaxShift);
    CHECK(back->layers[0].transform.scaleX == kTransformMinScale);
    CHECK(back->layers[0].transform.anchorX == 1.0f);
    CHECK(back->layers[0].transform.fit == FitMode::Fit);
    CHECK(back->layers[1].clipTransform[1] == Transform{});
    CHECK(back->layers[2].clipTransform[0] == Transform{});
    CHECK(back->master.transform == Transform{});
    CHECK(back->groups[0].transform.rotation == kTransformMaxRotation);

    std::unique_ptr<Composition> old = std::make_unique<Composition>();
    nlohmann::json plain = nlohmann::json::parse(compositionToJson(*make()));
    CHECK(compositionFromJson(plain.dump(), *old, error));
    CHECK(old->layers[0].transform == Transform{} && old->master.transform == Transform{});
}

void testSliceIds() {
    OutputSpec spec = defaultOutputSpec(0);
    CHECK(spec.sliceId == kPrimarySliceId);
    CHECK(sliceIdOf(spec, 0) == 1);
    CHECK(findSliceById(spec, 1) == 0);
    CHECK(findSliceById(spec, 0) == -1);
    CHECK(findSliceById(spec, 9) == -1);

    CHECK(addSlice(spec));
    CHECK(addSlice(spec));
    CHECK(sliceIdOf(spec, 1) == 2 && sliceIdOf(spec, 2) == 3);
    CHECK(findSliceById(spec, 3) == 2);
    CHECK(duplicateSlice(spec, 1));
    CHECK(sliceIdOf(spec, 3) == 4);

    CHECK(removeSlice(spec, 1));
    CHECK(findSliceById(spec, 2) == -1);
    CHECK(sliceIdOf(spec, 1) == 3 && sliceIdOf(spec, 2) == 4);
    CHECK(addSlice(spec));
    CHECK(sliceIdOf(spec, 3) == 5);

    spec.slices[0].map.slice = {0.25f, 0.0f, 0.5f, 1.0f};
    const std::uint32_t second = sliceIdOf(spec, 1);
    CHECK(removeSlice(spec, 0));
    CHECK(spec.sliceId == second);
    CHECK(findSliceById(spec, second) == 0);
    CHECK(spec.map.slice[0] == 0.25f);
    CHECK(findSliceById(spec, kPrimarySliceId) == -1);

    const nlohmann::json doc = outputToJson(spec);
    OutputSpec back;
    CHECK(outputFromJson(doc, back));
    CHECK(back.sliceId == spec.sliceId && back.nextSliceId == spec.nextSliceId);
    CHECK(sliceIdOf(back, 1) == sliceIdOf(spec, 1) && sliceIdOf(back, 2) == sliceIdOf(spec, 2));
    CHECK(back == spec);
    CHECK(addSlice(back));
    CHECK(sliceIdOf(back, 3) == spec.nextSliceId);
    CHECK(doc.contains("sliceId") && doc.contains("nextSliceId") && doc["slices"][0].contains("id"));

    OutputSpec plain = defaultOutputSpec(1);
    CHECK(addSlice(plain));
    CHECK(addSlice(plain));
    const nlohmann::json plainDoc = outputToJson(plain);
    CHECK(!plainDoc.contains("sliceId") && !plainDoc.contains("nextSliceId") && !plainDoc["slices"][0].contains("id") && !plainDoc["slices"][1].contains("id"));
    OutputSpec plainBack;
    CHECK(outputFromJson(plainDoc, plainBack));
    CHECK(plainBack == plain);
    CHECK(removeSlice(plain, 1));
    CHECK(outputToJson(plain).contains("sliceId"));
}

void testSliceIdsOldFiles() {
    OutputSpec spec = defaultOutputSpec(1);
    CHECK(addSlice(spec));
    CHECK(addSlice(spec));
    nlohmann::json doc = outputToJson(spec);
    doc.erase("sliceId");
    doc.erase("nextSliceId");
    for (nlohmann::json& slice : doc["slices"]) {
        slice.erase("id");
    }
    OutputSpec old;
    CHECK(outputFromJson(doc, old));
    CHECK(old.sliceId == kPrimarySliceId);
    CHECK(sliceIdOf(old, 1) != 0 && sliceIdOf(old, 2) != 0);
    CHECK(sliceIdOf(old, 1) != sliceIdOf(old, 2) && sliceIdOf(old, 1) != old.sliceId && sliceIdOf(old, 2) != old.sliceId);
    CHECK(old.nextSliceId > sliceIdOf(old, 1) && old.nextSliceId > sliceIdOf(old, 2));

    doc = outputToJson(spec);
    doc["slices"][0]["id"] = 1;
    doc["slices"][1]["id"] = 1;
    doc["sliceId"] = 1;
    doc["nextSliceId"] = 2;
    OutputSpec clash;
    CHECK(outputFromJson(doc, clash));
    CHECK(clash.sliceId == 1);
    CHECK(sliceIdOf(clash, 1) != 0 && sliceIdOf(clash, 2) != 0);
    CHECK(sliceIdOf(clash, 1) != 1 && sliceIdOf(clash, 2) != 1 && sliceIdOf(clash, 1) != sliceIdOf(clash, 2));

    doc = outputToJson(spec);
    doc["slices"][0]["id"] = "a";
    doc["slices"][1]["id"] = -3;
    doc["sliceId"] = 99999999999.0;
    OutputSpec damaged;
    CHECK(outputFromJson(doc, damaged));
    CHECK(damaged.sliceId == kPrimarySliceId);
    CHECK(sliceIdOf(damaged, 1) != 0 && sliceIdOf(damaged, 2) != 0 && sliceIdOf(damaged, 1) != sliceIdOf(damaged, 2));
}

void testEffectsExist() {
    const std::vector<EffectDef>& library = effectLibrary();
    const int plain = effectIndexByName("Transform");
    const int sliced = effectIndexByName("Slice Transform");
    CHECK(plain >= 0 && library[static_cast<size_t>(plain)].transformKind == kTransformEffect);
    CHECK(sliced >= 0 && library[static_cast<size_t>(sliced)].transformKind == kSliceTransformEffect);
    const int smooth = effectIndexByName("Smooth Transform");
    CHECK(smooth >= 0 && library[static_cast<size_t>(smooth)].transformKind == kSmoothTransformEffect);
    CHECK(smooth > sliced);
    CHECK(library[static_cast<size_t>(smooth)].paramCount() == 9 && std::string(library[static_cast<size_t>(smooth)].paramNames[0]) == "Glide" && std::string(library[static_cast<size_t>(smooth)].paramNames[1]) == "Position X");
    for (const int index : {plain, sliced}) {
        const EffectDef& def = library[static_cast<size_t>(index)];
        CHECK(def.paramCount() == kTransformPartCount);
        CHECK(std::string(def.paramNames[0]) == "Position X" && std::string(def.paramNames[1]) == "Position Y" && std::string(def.paramNames[2]) == "Scale" && std::string(def.paramNames[3]) == "Rotation");
    }
    int others = 0;
    for (const EffectDef& def : library) {
        others += def.transformKind != 0 ? 1 : 0;
    }
    CHECK(others == 3);
    EffectSlot slot;
    slot.transform.x = 0.3f;
    slot.sliceId = 4;
    setEffect(slot, plain);
    CHECK(slot.transform == Transform{} && slot.sliceId == 0);
}


Transform advance(SmoothTransformState& state, const Transform& goal, float glide, int rate, double seconds, unsigned long long& frame) {
    const int frames = static_cast<int>(std::lround(seconds * rate));
    Transform result = goal;
    for (int i = 0; i < frames; ++i) {
        ++frame;
        result = smoothTransformStep(state, goal, glide, 1.0f / static_cast<float>(rate), frame);
    }
    return result;
}

Transform farGoal() {
    Transform goal;
    goal.x = 0.4f;
    goal.y = -0.2f;
    goal.rotation = 90.0f;
    goal.scaleX = 4.0f;
    goal.scaleY = 0.25f;
    return goal;
}

void testSmoothMath() {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    CHECK(smoothHalfLife(0.0f) == 0.0f);
    CHECK(close(smoothHalfLife(0.5f), 1.0f, 1e-6f));
    CHECK(close(smoothHalfLife(1.0f), kSmoothMaxHalfLife, 1e-6f));
    CHECK(smoothHalfLife(-3.0f) == 0.0f);
    CHECK(close(smoothHalfLife(9.0f), kSmoothMaxHalfLife, 1e-6f));
    CHECK(smoothHalfLife(nan) == 0.0f);
    CHECK(close(smoothFollow(1.0f, 1.0f), 0.5f, 1e-6f));
    CHECK(close(smoothFollow(1.0f, 2.0f), 0.75f, 1e-6f));
    CHECK(close(smoothFollow(2.0f, 1.0f), 1.0f - std::sqrt(0.5f), 1e-6f));
    CHECK(smoothFollow(0.0f, 0.0f) == 1.0f);
    CHECK(smoothFollow(0.0f, 0.016f) == 1.0f);
    CHECK(smoothFollow(1.0f, 0.0f) == 0.0f);
    CHECK(smoothFollow(1.0f, -1.0f) == 0.0f);
    CHECK(smoothFollow(1.0f, nan) == 0.0f);
    CHECK(smoothFollow(1.0f, inf) == 0.0f);
    CHECK(smoothFollow(nan, 1.0f) == 1.0f);
}

void testSmoothHalfLifeAtThreeRates() {
    for (const int rate : {30, 60, 144}) {
        SmoothTransformState state;
        unsigned long long frame = 100;
        const Transform start = smoothTransformStep(state, Transform{}, 0.5f, 0.0f, frame);
        CHECK(transformIsIdentity(start) && state.valid);
        const Transform goal = farGoal();
        const Transform half = advance(state, goal, 0.5f, rate, 1.0, frame);
        CHECK(close(half.x, 0.2f, 1e-3f));
        CHECK(close(half.y, -0.1f, 1e-3f));
        CHECK(close(half.rotation, 45.0f, 0.05f));
        CHECK(close(half.scaleX, 2.0f, 2e-3f));
        CHECK(close(half.scaleY, 0.5f, 1e-3f));
        const Transform quarter = advance(state, goal, 0.5f, rate, 1.0, frame);
        CHECK(close(quarter.x, 0.3f, 1e-3f));
        CHECK(close(quarter.rotation, 67.5f, 0.05f));
        CHECK(close(quarter.scaleX, std::pow(4.0f, 0.75f), 4e-3f));
        CHECK(!smoothTransformSettled(state, goal));
    }
}

void testSmoothRatesAgree() {
    Transform results[3];
    const int rates[3] = {30, 60, 144};
    for (int i = 0; i < 3; ++i) {
        SmoothTransformState state;
        unsigned long long frame = 7;
        smoothTransformStep(state, Transform{}, 0.7f, 0.0f, frame);
        results[i] = advance(state, farGoal(), 0.7f, rates[i], 1.5, frame);
    }
    for (int i = 1; i < 3; ++i) {
        CHECK(close(results[i].x, results[0].x, 2e-4f));
        CHECK(close(results[i].y, results[0].y, 2e-4f));
        CHECK(close(results[i].rotation, results[0].rotation, 0.02f));
        CHECK(close(results[i].scaleX, results[0].scaleX, 2e-3f));
    }
}

void testSmoothSettlesAndSkips() {
    SmoothTransformState state;
    unsigned long long frame = 1;
    smoothTransformStep(state, Transform{}, 1.0f, 0.0f, frame);
    const Transform goal = farGoal();
    advance(state, goal, 1.0f, 60, 120.0, frame);
    CHECK(smoothTransformSettled(state, goal));
    const Transform held = smoothTransformStep(state, goal, 1.0f, 1.0f / 60.0f, ++frame);
    CHECK(held.x == goal.x && held.y == goal.y && held.scaleX == goal.scaleX && held.scaleY == goal.scaleY && held.rotation == goal.rotation);

    const Transform back = advance(state, Transform{}, 1.0f, 60, 120.0, frame);
    CHECK(transformIsIdentity(back));
    CHECK(smoothTransformSettled(state, Transform{}));
}

void testSmoothFirstUseAndGlideZero() {
    SmoothTransformState state;
    const Transform goal = farGoal();
    const Transform first = smoothTransformStep(state, goal, 0.9f, 1.0f / 60.0f, 500);
    CHECK(first == clampedTransform(goal));
    CHECK(state.valid && state.frame == 500);

    SmoothTransformState instant;
    smoothTransformStep(instant, Transform{}, 0.0f, 0.0f, 10);
    const Transform moved = smoothTransformStep(instant, goal, 0.0f, 1.0f / 60.0f, 11);
    CHECK(moved.x == goal.x && moved.y == goal.y && moved.rotation == goal.rotation && moved.scaleX == goal.scaleX);
    Transform other = goal;
    other.x = -0.3f;
    const Transform whilePaused = smoothTransformStep(instant, other, 0.0f, 0.0f, 12);
    CHECK(whilePaused.x == -0.3f);
}

void testSmoothPauseAndResume() {
    SmoothTransformState state;
    unsigned long long frame = 20;
    smoothTransformStep(state, Transform{}, 0.5f, 0.0f, frame);
    Transform goal;
    goal.x = 0.4f;
    for (int i = 0; i < 90; ++i) {
        const Transform still = smoothTransformStep(state, goal, 0.5f, 0.0f, ++frame);
        CHECK(still.x == 0.0f);
    }
    const Transform resumed = advance(state, goal, 0.5f, 60, 1.0, frame);
    CHECK(close(resumed.x, 0.2f, 1e-3f));
}

void testSmoothRestarts() {
    Transform goal;
    goal.x = 0.4f;
    SmoothTransformState state;
    smoothTransformStep(state, Transform{}, 0.5f, 0.0f, 100);
    const Transform fresh = smoothTransformStep(state, goal, 0.5f, 1.0f / 60.0f, 100 + kSmoothStaleFrames + 1);
    CHECK(fresh.x == goal.x);

    smoothTransformStep(state, Transform{}, 0.5f, 0.0f, 300);
    smoothTransformStep(state, Transform{}, 0.5f, 0.0f, 301);
    const Transform gap = smoothTransformStep(state, goal, 0.5f, 1.0f / 60.0f, 301 + kSmoothStaleFrames);
    const float expected = 0.4f * smoothFollow(1.0f, static_cast<float>(kSmoothStaleFrames) / 60.0f);
    CHECK(close(gap.x, expected, 1e-4f) && gap.x > 0.0f && gap.x < goal.x);

    SmoothTransformState backwards;
    smoothTransformStep(backwards, Transform{}, 0.5f, 0.0f, 900);
    const Transform again = smoothTransformStep(backwards, goal, 0.5f, 1.0f / 60.0f, 5);
    CHECK(again.x == goal.x && backwards.frame == 5);

    SmoothTransformState twice;
    smoothTransformStep(twice, Transform{}, 0.5f, 0.0f, 40);
    const Transform one = smoothTransformStep(twice, goal, 0.5f, 1.0f / 60.0f, 41);
    Transform changed = goal;
    changed.x = -0.4f;
    const Transform two = smoothTransformStep(twice, changed, 0.5f, 1.0f / 60.0f, 41);
    CHECK(one.x == two.x && one.x > 0.0f);
}

void testSmoothDamagedValues() {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    SmoothTransformState state;
    unsigned long long frame = 1;
    smoothTransformStep(state, Transform{}, 0.5f, 0.0f, frame);
    Transform wild;
    wild.x = 99.0f;
    wild.y = nan;
    wild.scaleX = 0.0f;
    wild.scaleY = inf;
    wild.rotation = -5000.0f;
    const Transform result = advance(state, wild, 0.5f, 60, 3.0, frame);
    CHECK(std::isfinite(result.x) && std::isfinite(result.y) && std::isfinite(result.scaleX) && std::isfinite(result.scaleY) && std::isfinite(result.rotation));
    CHECK(result.x > 0.0f && result.x <= kTransformMaxShift);
    CHECK(result.scaleX >= kTransformMinScale && result.scaleX <= 1.0f);
    CHECK(result.scaleY <= kTransformMaxScale);
    CHECK(result.rotation >= -kTransformMaxRotation && result.rotation <= 0.0f);

    SmoothTransformState brokenTime;
    smoothTransformStep(brokenTime, Transform{}, 0.5f, 0.0f, 1);
    Transform goal;
    goal.x = 0.4f;
    for (const float seconds : {nan, inf, -1.0f}) {
        const Transform kept = smoothTransformStep(brokenTime, goal, 0.5f, seconds, brokenTime.frame + 1);
        CHECK(kept.x == 0.0f);
    }
    const Transform brokenGlide = smoothTransformStep(brokenTime, goal, nan, 1.0f / 60.0f, brokenTime.frame + 1);
    CHECK(brokenGlide.x == goal.x);
}

void testSmoothAnchorAndFit() {
    SmoothTransformState state;
    smoothTransformStep(state, Transform{}, 0.9f, 0.0f, 1);
    Transform goal;
    goal.anchorX = 0.0f;
    goal.anchorY = 1.0f;
    goal.fit = FitMode::Stretch;
    goal.x = 0.4f;
    const Transform result = smoothTransformStep(state, goal, 0.9f, 1.0f / 60.0f, 2);
    CHECK(result.anchorX == 0.0f && result.anchorY == 1.0f && result.fit == FitMode::Stretch);
    CHECK(result.x > 0.0f && result.x < 0.4f);
}

void testSmoothPreset() {
    std::unique_ptr<Composition> comp = make();
    const int smooth = effectIndexByName("Smooth Transform");
    CHECK(smooth >= 0);
    setEffect(comp->layers[1].fx[2], smooth);
    comp->layers[1].fx[2].params[0] = 0.8f;
    comp->layers[1].fx[2].transform.x = 0.25f;
    comp->layers[1].fx[2].transform.rotation = 30.0f;
    comp->layers[1].fx[2].transform.scaleX = 2.0f;
    setEffect(comp->master.fx[3], smooth);
    const std::string text = compositionToJson(*comp);
    CHECK(text.find("Smooth Transform") != std::string::npos);
    CHECK(text.find("\"slice\"") == std::string::npos);
    std::unique_ptr<Composition> back = std::make_unique<Composition>();
    std::string error;
    std::vector<std::string> warnings;
    CHECK(compositionFromJson(text, *back, error, &warnings));
    CHECK(warnings.empty());
    CHECK(back->layers[1].fx[2] == comp->layers[1].fx[2]);
    CHECK(back->layers[1].fx[2].params[0] == 0.8f);
    CHECK(back->master.fx[3].effect == smooth && back->master.fx[3].transform == Transform{});
    CHECK(compositionToJson(*back) == text);
    CHECK(compositionToJson(*make()).find("Smooth Transform") == std::string::npos);
}

void testControlRange() {
    for (int p = 0; p < kTransformPartCount; ++p) {
        const TransformPart part = static_cast<TransformPart>(p);
        const Transform neutral;
        CHECK(transformUnit(neutral, part) == 0.5f);
        Transform transform;
        setTransformUnit(transform, part, 0.5f);
        CHECK(transform == Transform{});
        for (const float unit : {0.0f, 0.1f, 0.25f, 0.5f, 0.77f, 1.0f}) {
            setTransformUnit(transform, part, unit);
            CHECK(close(transformUnit(transform, part), unit, 1e-5f));
            CHECK(transformPartFromUnit(part, unit) >= transformPartFromUnit(part, 0.0f));
        }
        CHECK(std::string(transformPartId(part)).find(' ') == std::string::npos);
    }
    Transform transform;
    setTransformUnit(transform, TransformPart::X, 1.0f);
    setTransformUnit(transform, TransformPart::Y, 0.25f);
    setTransformUnit(transform, TransformPart::Rotation, 0.75f);
    setTransformUnit(transform, TransformPart::RotationY, 0.0f);
    CHECK(transform.x == 1.0f && transform.y == -0.5f && transform.rotation == 90.0f && transform.rotationY == -180.0f);
    setTransformUnit(transform, TransformPart::Scale, 1.0f);
    CHECK(close(transform.scaleX, 8.0f) && close(transform.scaleY, 8.0f));
    setTransformUnit(transform, TransformPart::Scale, 0.0f);
    CHECK(close(transform.scaleX, 0.125f) && close(transform.scaleY, 0.125f));
}

void testControlKeepsRatio() {
    Transform transform;
    transform.scaleX = 2.0f;
    transform.scaleY = 0.5f;
    CHECK(close(transformPartValue(transform, TransformPart::Scale), 1.0f));
    setTransformPart(transform, TransformPart::Scale, 2.0f);
    CHECK(close(transform.scaleX, 4.0f) && close(transform.scaleY, 1.0f));
    setTransformPart(transform, TransformPart::Scale, 8.0f);
    CHECK(close(transform.scaleX, 8.0f) && close(transform.scaleY, 2.0f));
    setTransformPart(transform, TransformPart::Scale, 0.01f);
    CHECK(close(transform.scaleY, kTransformMinScale) && close(transform.scaleX, kTransformMinScale * 4.0f));
    setTransformPart(transform, TransformPart::ScaleX, 3.0f);
    CHECK(transform.scaleX == 3.0f && close(transform.scaleY, kTransformMinScale));
    for (int i = 0; i < 200000; ++i) {
        setTransformPart(transform, TransformPart::Scale, i % 2 == 0 ? 0.6f : 0.9f);
    }
    CHECK(close(transform.scaleX / transform.scaleY, 3.0f / kTransformMinScale, 0.2f));
    setTransformPart(transform, TransformPart::X, std::numeric_limits<float>::quiet_NaN());
    CHECK(transform.x == 0.0f);
}

void testControlOutsideTheRange() {
    Transform transform;
    transform.x = 1.6f;
    transform.rotation = 270.0f;
    transform.scaleX = 0.06f;
    transform.scaleY = 0.06f;
    CHECK(transformUnit(transform, TransformPart::X) == 1.0f);
    CHECK(close(transformUnit(transform, TransformPart::Rotation), 0.25f));
    CHECK(transformUnit(transform, TransformPart::Scale) == 0.0f);
    const Transform kept = transform;
    for (const TransformPart part : {TransformPart::X, TransformPart::Rotation, TransformPart::Scale, TransformPart::ScaleX}) {
        setTransformUnit(transform, part, transformUnit(transform, part));
        CHECK(transform == kept);
        setTransformUnit(transform, part, std::numeric_limits<float>::quiet_NaN());
        CHECK(transform == kept);
    }
    setTransformUnit(transform, TransformPart::X, 0.9f);
    CHECK(close(transform.x, 0.8f));
    transform.rotation = 360.0f;
    CHECK(close(transformUnit(transform, TransformPart::Rotation), 0.5f));
    transform.rotation = 180.0f;
    CHECK(transformUnit(transform, TransformPart::Rotation) == 1.0f);
    transform.rotation = -180.0f;
    CHECK(transformUnit(transform, TransformPart::Rotation) == 0.0f);
}

void testEffectControls() {
    EffectSlot slot;
    setEffect(slot, effectIndexByName("Transform"));
    CHECK(transformEffectKind(slot) == kTransformEffect);
    for (int p = 0; p < kTransformPartCount; ++p) {
        CHECK(effectControl(slot, p) == 0.5f);
    }
    setEffectControl(slot, 0, 0.75f);
    setEffectControl(slot, 1, 0.0f);
    setEffectControl(slot, 3, 1.0f);
    CHECK(slot.transform.x == 0.5f && slot.transform.y == -1.0f && slot.transform.rotation == 180.0f);
    CHECK(effectControl(slot, 0) == 0.75f && effectControl(slot, 1) == 0.0f && effectControl(slot, 3) == 1.0f);
    CHECK(slot.params == effectLibrary()[static_cast<size_t>(slot.effect)].defaults);
    setEffectControl(slot, 9, 0.2f);
    CHECK(slot.params[9] == 0.2f);
    setEffectControl(slot, -1, 0.2f);
    setEffectControl(slot, kParamCount, 0.2f);
    CHECK(effectControl(slot, -1) == 0.0f && effectControl(slot, kParamCount) == 0.0f);

    EffectSlot smooth;
    setEffect(smooth, effectIndexByName("Smooth Transform"));
    setEffectControl(smooth, 0, 0.9f);
    setEffectControl(smooth, 1, 0.75f);
    CHECK(smooth.params[0] == 0.9f && effectControl(smooth, 0) == 0.9f && smooth.transform.x == 0.5f);
    CHECK(transformEffectPart(kSmoothTransformEffect, 0) == -1 && transformEffectPart(kTransformEffect, 8) == -1 && transformEffectPart(0, 0) == -1);

    EffectSlot plain;
    setEffect(plain, effectIndexByName("Glitch"));
    const Transform before = plain.transform;
    setEffectControl(plain, 0, 0.8f);
    CHECK(plain.params[0] == 0.8f && plain.transform == before && effectControl(plain, 0) == 0.8f);
}

void testMovedTransform() {
    EffectSlot slot;
    setEffect(slot, effectIndexByName("Transform"));
    slot.transform.x = 1.7f;
    slot.transform.rotation = 300.0f;
    slot.transform.scaleX = 2.0f;
    slot.transform.scaleY = 1.0f;
    slot.transform.anchorX = 0.2f;
    const EffectValues still = transformEffectValues(slot, kTransformEffect);
    CHECK(movedTransform(slot.transform, kTransformEffect, still, still) == slot.transform);
    EffectValues now = still;
    now[1] = 0.75f;
    Transform moved = movedTransform(slot.transform, kTransformEffect, still, now);
    CHECK(moved.y == 0.5f && moved.x == 1.7f && moved.rotation == 300.0f && moved.scaleX == 2.0f && moved.anchorX == 0.2f);
    now = still;
    now[0] += 0.1f;
    moved = movedTransform(slot.transform, kTransformEffect, still, now);
    CHECK(close(moved.x, 1.9f));
    now[0] += 3.0f;
    CHECK(movedTransform(slot.transform, kTransformEffect, still, now).x == kTransformMaxShift);
    now = still;
    now[2] = 0.5f;
    moved = movedTransform(slot.transform, kTransformEffect, still, now);
    CHECK(close(moved.scaleX / moved.scaleY, 2.0f) && close(moved.scaleX * moved.scaleY, 1.0f));
    CHECK(slot.transform.x == 1.7f);
}

void testOldTransformSlotsKeepTheirLook() {
    EffectChain chain;
    setEffect(chain[0], effectIndexByName("Transform"));
    chain[0].transform.x = 0.3f;
    chain[0].opacity = 0.25f;
    chain[0].blend = BlendAdd;
    chain[0].reactBand = BandBass;
    chain[0].animations[2].source = AnimTime;
    nlohmann::json saved = effectsToJson(chain);
    EffectChain back;
    effectsFromJson(saved, back, nullptr);
    CHECK(back[0] == chain[0]);
    saved[0].erase("live");
    saved[0]["params"] = {0.9, 0.1, 0.9, 0.1};
    EffectChain old;
    effectsFromJson(saved, old, nullptr);
    CHECK(old[0].transform == chain[0].transform);
    CHECK(old[0].opacity == 1.0f && old[0].blend == BlendNormal && old[0].reactBand == BandOff && !old[0].animations[2].active());
    CHECK(effectControl(old[0], 1) == 0.5f && close(effectControl(old[0], 0), 0.65f));

    EffectChain other;
    setEffect(other[0], effectIndexByName("Glitch"));
    other[0].opacity = 0.25f;
    const nlohmann::json plain = effectsToJson(other);
    CHECK(!plain[0].contains("live"));
    EffectChain otherBack;
    effectsFromJson(plain, otherBack, nullptr);
    CHECK(otherBack[0].opacity == 0.25f);
}

void testSmoothTurnsInPerspective() {
    SmoothTransformState state;
    smoothTransformStep(state, Transform{}, 0.5f, 0.0f, 1);
    Transform goal;
    goal.rotationX = 40.0f;
    goal.rotationY = -80.0f;
    unsigned long long frame = 1;
    Transform now = advance(state, goal, 0.5f, 60, 1.0, frame);
    CHECK(close(now.rotationX, 20.0f, 0.5f) && close(now.rotationY, -40.0f, 1.0f));
    CHECK(!smoothTransformSettled(state, goal));
    now = advance(state, goal, 0.5f, 60, 14.0, frame);
    CHECK(now.rotationX == 40.0f && now.rotationY == -80.0f && smoothTransformSettled(state, goal));
}

}

int main() {
    testControlRange();
    testControlKeepsRatio();
    testControlOutsideTheRange();
    testEffectControls();
    testMovedTransform();
    testOldTransformSlotsKeepTheirLook();
    testSmoothTurnsInPerspective();
    testDefaults();
    testClamp();
    testFit();
    testIdentityMapping();
    testAnchor();
    testRoundTrip();
    testSliceFrame();
    testJson();
    testPreset();
    testPresetDamaged();
    testSliceIds();
    testSliceIdsOldFiles();
    testEffectsExist();
    testSmoothMath();
    testSmoothHalfLifeAtThreeRates();
    testSmoothRatesAgree();
    testSmoothSettlesAndSkips();
    testSmoothFirstUseAndGlideZero();
    testSmoothPauseAndResume();
    testSmoothRestarts();
    testSmoothDamagedValues();
    testSmoothAnchorAndFit();
    testSmoothPreset();
    return testing::finish();
}
