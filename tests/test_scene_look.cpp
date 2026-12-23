#include "check.hpp"

#include "control/control_system.hpp"
#include "core/effect_pace.hpp"
#include "core/preset.hpp"
#include "core/settings.hpp"
#include "scene3d/doc_build.hpp"
#include "scene3d/scene_doc.hpp"
#include "scene3d/scene_look.hpp"
#include "scene3d/scene_model.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <limits>
#include <string>
#include <vector>

using namespace nvj;

namespace {

constexpr float kNan = std::numeric_limits<float>::quiet_NaN();

bool near(float a, float b, float slack = 1e-4f) {
    return std::fabs(a - b) <= slack;
}

void setDataDirectory(const std::filesystem::path& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.string().c_str(), 1);
#endif
}

Vec3 project(const Mat4& m, Vec3 p) {
    const float x = m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z + m.m[12];
    const float y = m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z + m.m[13];
    const float z = m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z + m.m[14];
    const float w = m.m[3] * p.x + m.m[7] * p.y + m.m[11] * p.z + m.m[15];
    return {x / w, y / w, z / w};
}

SceneDoc throughText(const SceneDoc& doc) {
    SceneDoc back;
    std::string error;
    CHECK(docFromJson(docToJson(doc), back, error));
    CHECK(error.empty());
    return back;
}

void testToneCurve() {
    CHECK(near(sceneFromDisplay(1.0f), kDisplayWhite, 1e-3f));
    CHECK(sceneFromDisplay(0.0f) == 0.0f && sceneToDisplay(0.0f) == 0.0f);
    float before = -1.0f;
    for (int i = 0; i <= 255; ++i) {
        const float shown = static_cast<float>(i) / 255.0f;
        const float light = sceneFromDisplay(shown);
        CHECK(light > before);
        CHECK(near(sceneToDisplay(light), shown, 0.4f / 255.0f));
        before = light;
    }
    CHECK(near(sceneToDisplay(100.0f), 1.0f, 1e-3f));
    CHECK(sceneToDisplay(-1.0f) == 0.0f);
}

void testFog() {
    SceneFog fog;
    CHECK(fogShape(fog, 2.0f, 0.0f).density == 0.0f);
    CHECK(fogAmount(fogShape(fog, 2.0f, 0.0f), {0, 0, 0}, {100, 0, 0}) == 0.0f);
    fog.enabled = true;
    fog.start = 1.0f;
    fog.density = 0.5f;
    const FogShape even = fogShape(fog, 2.0f, -1.0f);
    CHECK(near(even.start, 2.0f) && near(even.density, 0.25f) && even.height == 0.0f);
    CHECK(fogAmount(even, {0, 0, 0}, {1.9f, 0, 0}) == 0.0f);
    CHECK(near(fogAmount(even, {0, 0, 0}, {6.0f, 0, 0}), 1.0f - std::exp(-1.0f)));
    CHECK(fogBehind(even, {0, 0, 0}, {0, 1, 0}) == 1.0f);
    fog.height = 0.5f;
    const FogShape low = fogShape(fog, 2.0f, -1.0f);
    CHECK(near(low.height, 1.0f) && near(low.floor, -1.0f));
    const Vec3 eye{0.0f, 1.0f, 5.0f};
    for (const Vec3 target : {Vec3{0.0f, 3.0f, -5.0f}, Vec3{2.0f, -0.5f, -6.0f}, Vec3{0.0f, 1.0f, -9.0f}, Vec3{1.0f, -3.0f, 0.0f}}) {
        const Vec3 ray = target - eye;
        const float reach = length(ray);
        double sum = 0.0;
        constexpr int kSteps = 20000;
        for (int i = 0; i < kSteps; ++i) {
            const float t = (static_cast<float>(i) + 0.5f) / static_cast<float>(kSteps) * reach;
            if (t < low.start) {
                continue;
            }
            const float y = (eye.y + ray.y * t / reach - low.floor) / low.height;
            sum += static_cast<double>(low.density * (y < 0.0f ? 1.0f : std::exp(-y)) * reach / static_cast<float>(kSteps));
        }
        CHECK(near(fogAmount(low, eye, target), 1.0f - std::exp(-static_cast<float>(sum)), 2e-3f));
    }
    CHECK(fogAmount(low, eye, {0, 3, -5}) < fogAmount(low, eye, {0, -0.5f, -5}));
    const float up = fogBehind(low, eye, normalize(Vec3{0.0f, 0.4f, -1.0f}));
    CHECK(up > 0.0f && up < 1.0f);
    CHECK(near(up, fogAmount(low, eye, eye + normalize(Vec3{0.0f, 0.4f, -1.0f}) * 400.0f), 2e-3f));
    CHECK(fogBehind(low, eye, {0, -1, 0}) == 1.0f);
}

void testCone() {
    const Vec3 apex{0.5f, 3.0f, -0.4f};
    const Vec3 axis = normalize(Vec3{0.2f, -1.0f, 0.1f});
    const float cosine = std::cos(0.45f);
    const float range = 6.0f;
    unsigned seed = 7;
    const auto random = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>(seed >> 8) / 16777216.0f * 2.0f - 1.0f;
    };
    const auto inside = [&](Vec3 p) {
        const Vec3 offset = p - apex;
        const float along = dot(offset, axis);
        return along > 0.0f && along < range && along > cosine * length(offset);
    };
    int hits = 0;
    int wrong = 0;
    for (int i = 0; i < 400; ++i) {
        const Vec3 origin{random() * 8.0f, random() * 8.0f, random() * 8.0f};
        const Vec3 aim = apex + axis * (3.0f + random() * 3.0f) + Vec3{random() * 3.0f, random() * 3.0f, random() * 3.0f};
        const Vec3 direction = normalize(aim - origin);
        const float reach = 20.0f;
        const ConeSpan span = coneSpan(origin, direction, apex, axis, cosine, range, reach);
        hits += span.hit ? 1 : 0;
        for (int k = 0; k < 400; ++k) {
            const float t = (static_cast<float>(k) + 0.5f) / 400.0f * reach;
            const bool expected = inside(origin + direction * t);
            const bool shown = span.hit && t > span.from && t < span.to;
            const bool border = span.hit && (std::fabs(t - span.from) < 0.02f || std::fabs(t - span.to) < 0.02f);
            wrong += expected != shown && !border ? 1 : 0;
        }
    }
    CHECK(hits > 40);
    CHECK(wrong < 20);
}

void testShadowViews() {
    const Vec3 center{1.0f, 2.0f, -3.0f};
    for (const Vec3 toward : {Vec3{0.5f, 0.8f, 0.6f}, Vec3{0.0f, 1.0f, 0.0f}, Vec3{-1.0f, 0.1f, 0.0f}}) {
        const Mat4 view = sunShadowView(toward, center, 2.0f);
        const Vec3 middle = project(view, center);
        CHECK(near(middle.x, 0.0f, 1e-3f) && near(middle.y, 0.0f, 1e-3f) && std::fabs(middle.z) < 1.0f);
        const Vec3 closer = project(view, center + normalize(toward));
        CHECK(closer.z < middle.z);
        const Vec3 edge = project(view, center + normalize(cross(normalize(toward), Vec3{0.3f, 0.2f, 1.0f})) * 1.99f);
        CHECK(std::fabs(edge.x) <= 1.0f && std::fabs(edge.y) <= 1.0f && std::fabs(edge.z) <= 1.0f);
    }
    const Vec3 lamp{0.0f, 4.0f, 0.0f};
    const Mat4 spot = spotShadowView(lamp, {0.0f, -1.0f, 0.0f}, 40.0f, 0.05f, 20.0f);
    const Vec3 below = project(spot, {0.0f, 0.0f, 0.0f});
    CHECK(near(below.x, 0.0f, 1e-3f) && near(below.y, 0.0f, 1e-3f) && below.z < 1.0f && below.z > project(spot, {0.0f, 2.0f, 0.0f}).z);
    const float edge = 4.0f * std::tan(19.9f * 0.0174532925f);
    const Vec3 side = project(spot, {edge, 0.0f, 0.0f});
    CHECK(std::fabs(side.x) <= 1.0f && std::fabs(side.y) <= 1.0f);

    const SpotCone soft = spotCone(40.0f, 0.5f);
    CHECK(near(spotFalloff(soft, 1.0f), 1.0f) && spotFalloff(soft, std::cos(0.36f)) == 0.0f);
    CHECK(spotFalloff(soft, std::cos(0.26f)) > 0.0f && spotFalloff(soft, std::cos(0.26f)) < 1.0f);
    const SpotCone hard = spotCone(40.0f, 0.0f);
    CHECK(near(spotFalloff(hard, std::cos(0.33f)), 1.0f, 1e-3f) && spotFalloff(hard, std::cos(0.36f)) == 0.0f);
}

void testLimits() {
    SceneLook broken;
    broken.fog.color = {kNan, 4.0f, -1.0f};
    broken.fog.density = kNan;
    broken.fog.start = -3.0f;
    broken.fog.height = 1e9f;
    broken.glow.threshold = kNan;
    broken.glow.strength = 1e9f;
    broken.glow.radius = -1.0f;
    broken.shadow.size = 3000;
    broken.shadow.softness = kNan;
    broken.antialias = 7;
    clampLook(broken);
    const SceneLook defaults;
    CHECK(broken.fog.color[0] == defaults.fog.color[0] && broken.fog.color[1] == 1.0f && broken.fog.color[2] == 0.0f);
    CHECK(broken.fog.density == defaults.fog.density && broken.fog.start == 0.0f && broken.fog.height == kFogMaxHeight);
    CHECK(broken.glow.threshold == defaults.glow.threshold && broken.glow.strength == kGlowMaxStrength && broken.glow.radius == 0.0f);
    CHECK(broken.shadow.size == 2048 && broken.shadow.softness == defaults.shadow.softness && broken.antialias == 4);
    CHECK(clampSamples(-4) == 0 && clampSamples(1) == 0 && clampSamples(2) == 2 && clampSamples(100) == 8);
    CHECK(clampShadowSize(0) == kShadowMinSize && clampShadowSize(1 << 20) == kShadowMaxSize && clampShadowSize(1024) == 1024);
    for (int height : {1, 2, 64, 360, 720, 1080, 2160, 8192}) {
        CHECK(glowLevels(height) >= 1 && glowLevels(height) <= 7);
    }
    CHECK(glowLevels(1080) == 6);
    SceneQuality before = sceneQualityAt(0);
    CHECK(before.samples == kSceneMaxSamples && before.shadows && before.beams && before.glow);
    for (int level = 1; level < kSceneQualityLevels; ++level) {
        const SceneQuality now = sceneQualityAt(level);
        CHECK(now.samples <= before.samples && now.shadowSize <= before.shadowSize && now.beamSteps <= before.beamSteps && now.shadowReach <= before.shadowReach);
        before = now;
    }
    const SceneQuality off = sceneQualityOff();
    CHECK(off.samples == 0 && !off.shadows && !off.beams && !off.glow);
    for (int i = 0; i < kSceneEffectsCount; ++i) {
        SceneEffects effects = SceneEffects::Full;
        CHECK(sceneEffectsFromKey(sceneEffectsKey(static_cast<SceneEffects>(i)), effects) && static_cast<int>(effects) == i);
    }
    SceneEffects unknown = SceneEffects::Reduced;
    CHECK(!sceneEffectsFromKey("maximum", unknown) && !sceneEffectsFromKey(nullptr, unknown) && unknown == SceneEffects::Reduced);
}

void testLayerControls() {
    SceneLayerLook neutral;
    for (const SceneLayerControl& control : sceneLayerControls()) {
        CHECK(neutral.*control.value == control.neutral);
        CHECK(control.low <= control.neutral && control.neutral <= control.high && control.low < control.high);
    }
    SceneFog fog;
    SceneGlow glow;
    CHECK(!layeredFog(fog, neutral).enabled && !layeredGlow(glow, neutral).enabled);
    fog.enabled = true;
    fog.height = 1.0f;
    glow.enabled = true;
    CHECK(layeredFog(fog, neutral) == fog && layeredGlow(glow, neutral) == glow);
    SceneLayerLook moved;
    moved.fog = -1.0f;
    moved.glow = -1.0f;
    CHECK(!layeredFog(fog, moved).enabled && !layeredGlow(glow, moved).enabled);
    moved.fog = 0.5f;
    moved.glow = 0.5f;
    moved.fogStart = 1.0f;
    moved.fogHeight = 0.0f;
    CHECK(near(layeredFog(fog, moved).density, fog.density + 0.5f) && near(layeredFog(fog, moved).start, fog.start + 1.0f));
    CHECK(layeredFog(fog, moved).height > 0.0f && layeredFog(fog, moved).height < 0.01f);
    CHECK(layeredFog(SceneFog{}, moved).enabled && layeredGlow(SceneGlow{}, moved).enabled);
    CHECK(layeredFog(SceneFog{}, moved).height == 0.0f);
    SceneLayerLook broken;
    broken.fog = kNan;
    broken.light = 90.0f;
    broken.fogStart = -90.0f;
    clampLayerLook(broken);
    CHECK(broken.fog == 0.0f && broken.light == 2.0f && broken.fogStart == -3.0f);
}

class QuietHost final : public ControlHost {
public:
    void triggerClip(int, int) override {}
    void triggerColumn(int) override {}
    void clearLayer(int) override {}
    void switchDeck(int) override {}
    void tap() override {}
    void resync() override {}
    bool blackout() const override { return false; }
    void setBlackout(bool) override {}
};

void testControls() {
    Composition comp;
    QuietHost host;
    ControlRouter router(comp, host);
    for (const SceneLayerControl& control : sceneLayerControls()) {
        const int index = controlTargetIndex(std::string("layer/3/") + control.target);
        CHECK(index >= 0 && controlTargets()[static_cast<size_t>(index)].kind == ControlKind::Continuous);
        const float start = (control.neutral - control.low) / (control.high - control.low);
        CHECK(near(router.value(index), start, 1e-3f));
        CHECK(router.set(index, 1.0f, false) && near(comp.layers[2].sceneLook.*control.value, control.high));
        CHECK(router.set(index, 0.0f, false) && near(comp.layers[2].sceneLook.*control.value, control.low));
        CHECK(router.set(index, start, false) && near(comp.layers[2].sceneLook.*control.value, control.neutral, 1e-3f));
        CHECK(!router.set(index, kNan, false));
    }
    CHECK(controlTargetIndex("layer/16/scene-fog") >= 0 && controlTargetIndex("layer/17/scene-fog") < 0);

    const nlohmann::json plain = nlohmann::json::parse(compositionToJson(Composition{}));
    Composition moved;
    float share = 0.1f;
    for (const SceneLayerControl& control : sceneLayerControls()) {
        CHECK(!plain["layers"][0].contains(control.key));
        moved.layers[1].sceneLook.*control.value = control.low + (control.high - control.low) * share;
        share += 0.05f;
    }
    Composition back;
    std::string error;
    const std::string text = compositionToJson(moved);
    CHECK(compositionFromJson(text, back, error) && back.layers[1] == moved.layers[1] && back.layers[0] == moved.layers[0]);
    CHECK(!(back.layers[1] == Composition{}.layers[1]));
    nlohmann::json odd = nlohmann::json::parse(text);
    odd["layers"][1]["sceneLight"] = 1e9;
    odd["layers"][1]["sceneFog"] = "thick";
    CHECK(compositionFromJson(odd.dump(), back, error));
    CHECK(back.layers[1].sceneLook.light == 2.0f && back.layers[1].sceneLook.fog == 0.0f);
}

void testSettings() {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "nyrexvj_scene_look_test";
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
    std::filesystem::create_directories(folder, ec);
    setDataDirectory(folder);
    Settings settings;
    CHECK(settings.sceneEffects == "auto" && settings.sceneAntialias == -1);
    settings.sceneEffects = sceneEffectsKey(SceneEffects::Reduced);
    settings.sceneAntialias = 0;
    Settings back;
    CHECK(saveSettings(settings) && loadSettings(back) && back.sceneEffects == settings.sceneEffects && back.sceneAntialias == 0);
    settings.sceneEffects = "maximum";
    settings.sceneAntialias = 5;
    Settings odd;
    CHECK(saveSettings(settings) && loadSettings(odd) && odd.sceneEffects == "auto" && odd.sceneAntialias == 4);
    std::filesystem::remove_all(folder, ec);
}

void testDocument() {
    const SceneDoc plain = makeDefaultDoc();
    CHECK(plain.look == SceneLook{});
    CHECK(!nlohmann::json::parse(docToJson(plain)).contains("look"));
    CHECK(docRequiredVersion(plain) == kDocBaseVersion);

    const SceneDoc fresh = makeFreshDoc();
    CHECK(fresh.look.antialias == 4 && fresh.look.glow.enabled && fresh.look.fog.enabled && !fresh.look.sky);
    CHECK(fresh.look.fog.color == fresh.background.color);
    CHECK(docRequiredVersion(fresh) == kDocBaseVersion);
    const SceneDoc freshBack = throughText(fresh);
    CHECK(freshBack.look == fresh.look && freshBack.lights[0].shadow);
    CHECK(docToJson(freshBack) == docToJson(fresh));

    SceneDoc doc = makeDefaultDoc();
    doc.look.fog = {true, {0.2f, 0.3f, 0.4f}, 2.0f, 0.75f, 1.5f};
    doc.look.glow = {true, 1.5f, 1.25f, 0.25f};
    doc.look.shadow = {1024, 0.75f};
    doc.look.sky = true;
    doc.look.antialias = 8;
    CHECK(throughText(doc).look == doc.look);

    nlohmann::json odd = nlohmann::json::parse(docToJson(doc));
    odd["look"]["fog"]["density"] = "much";
    odd["look"]["glow"] = 4;
    odd["look"]["shadows"]["size"] = 1e30;
    odd["look"]["antialias"] = -5;
    SceneDoc back;
    std::string error;
    CHECK(docFromJson(odd.dump(), back, error));
    CHECK(back.look.fog.density == SceneFog{}.density && back.look.glow == SceneGlow{});
    CHECK(back.look.shadow.size == kShadowMaxSize && back.look.antialias == 0);
    odd["look"] = nlohmann::json::array({1, 2});
    CHECK(docFromJson(odd.dump(), back, error) && back.look == SceneLook{});
}

void testLights() {
    SceneDoc doc = makeDefaultDoc();
    DocLight spot = makeDefaultLight(LightKind::Spot);
    spot.angle = 24.0f;
    spot.softness = 0.6f;
    spot.beam = 2.0f;
    spot.shadow = true;
    spot.target = {0.5f, -1.0f, 0.25f};
    spot.intensity = 400.0f;
    doc.lights.push_back(spot);
    CHECK(docRequiredVersion(doc) == kDocStageVersion);
    const SceneDoc back = throughText(doc);
    CHECK(back.lights.size() == 2 && back.lights[1].kind == LightKind::Spot);
    CHECK(near(back.lights[1].angle, 24.0f) && near(back.lights[1].softness, 0.6f) && near(back.lights[1].beam, 2.0f) && back.lights[1].shadow);
    CHECK(near(back.lights[1].target.y, -1.0f) && near(back.lights[1].intensity, 400.0f));

    DocLight broken = spot;
    broken.target = broken.position;
    broken.angle = 900.0f;
    broken.beam = kNan;
    broken.softness = -2.0f;
    doc.lights[1] = broken;
    sanitizeDoc(doc);
    CHECK(length(doc.lights[1].target - doc.lights[1].position) > 0.5f);
    CHECK(doc.lights[1].angle == kSpotMaxAngle && doc.lights[1].beam == 0.0f && doc.lights[1].softness == 0.0f);

    SceneDoc many = makeDefaultDoc();
    many.lights.assign(kScenePlainLights, makeDefaultLight(LightKind::Point));
    CHECK(docRequiredVersion(many) == kDocBaseVersion);
    many.lights.push_back(makeDefaultLight(LightKind::Point));
    CHECK(docRequiredVersion(many) == kDocStageVersion);
    CHECK(throughText(many).lights.size() == kScenePlainLights + 1);
}

void testBuild() {
    SceneDoc doc = makeDefaultDoc();
    DocObject floor = makeDefaultObject(PrimitiveKind::Plane);
    floor.position.y = -1.25f;
    doc.objects.push_back(floor);
    DocLight spot = makeDefaultLight(LightKind::Spot);
    spot.position = {0.0f, 3.0f, 0.0f};
    spot.target = {0.0f, -1.0f, 0.0f};
    doc.lights.push_back(spot);
    doc.look.fog.enabled = true;
    doc.look.antialias = 4;
    const DocAssets assets;
    const GltfResult built = buildSceneFromDoc(doc, assets, GltfLimits{});
    CHECK(built.ok);
    CHECK(built.scene.look == doc.look);
    CHECK(near(built.scene.floor, -1.25f, 1e-3f));
    CHECK(built.scene.lights.size() == 2 && built.scene.lights[1].kind == LightKind::Spot);
    CHECK(near(built.scene.lights[1].direction.y, -1.0f) && built.scene.lights[1].shadow && built.scene.lights[1].beam > 0.0f);
    std::string error;
    Scene broken = built.scene;
    CHECK(validateScene(broken, error));
    broken.lights[1].angle = kNan;
    CHECK(!validateScene(broken, error));
}

void testEffectPace() {
    constexpr double kBudget = 15.0;
    constexpr int kLowest = kSceneQualityLevels - 1;
    struct Rig {
        QualityController effects;
        QualityController layers;
        EffectPace pace;
        unsigned long long frame = 0;
        int changes = 0;

        void run(const std::array<double, kSceneQualityLevels>& effectMs, double otherMs, int frames, bool looksInUse) {
            for (int i = 0; i < frames; ++i, ++frame) {
                const int before = effects.steps();
                const double share = layers.scale();
                const double ms = ((looksInUse ? effectMs[static_cast<size_t>(before)] : 0.0) + otherMs) * share * share;
                if (!looksInUse || !pace.update(effects, layers, true, kLowest, ms, kBudget, frame)) {
                    layers.update(ms, kBudget);
                }
                changes += effects.steps() != before ? 1 : 0;
            }
        }
    };

    Rig beams;
    beams.run({22.0, 19.0, 16.0, 13.0, 4.0}, 3.5, 36000, true);
    CHECK(beams.effects.steps() == kLowest && beams.layers.steps() == 0);
    CHECK(beams.changes < 20);
    beams.run({6.0, 5.0, 4.0, 3.0, 1.0}, 2.0, 3600, true);
    CHECK(beams.effects.steps() == 0);

    Rig crowded;
    crowded.run({}, 52.0, 2000, false);
    CHECK(crowded.layers.steps() == 4 && crowded.effects.steps() == 0);
    crowded.run({12.0, 10.0, 8.0, 6.0, 3.0}, 50.0, 2000, true);
    CHECK(crowded.effects.steps() == kLowest);
    crowded.run({3.0, 2.5, 2.0, 1.5, 1.0}, 2.0, 6000, true);
    CHECK(crowded.effects.steps() == 0 && crowded.layers.steps() == 0);

    Rig calm;
    calm.run({6.0, 5.0, 4.0, 3.0, 2.0}, 5.0, 6000, true);
    CHECK(calm.changes == 0 && calm.layers.steps() == 0);
}

}

int main() {
    testToneCurve();
    testFog();
    testCone();
    testShadowViews();
    testLimits();
    testLayerControls();
    testControls();
    testSettings();
    testDocument();
    testLights();
    testBuild();
    testEffectPace();
    return testing::finish();
}
