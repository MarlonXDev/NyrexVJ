#include "app/scene_selftest.hpp"

#include "app/scene_look_selftest.hpp"

#include "audio/audio_features.hpp"
#include "core/composition.hpp"
#include "core/log.hpp"
#include "core/particles.hpp"
#include "core/spatial_depth.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "render/scene_player.hpp"
#include "scene3d/builtin_docs.hpp"
#include "scene3d/doc_build.hpp"
#include "scene3d/geometry_graph.hpp"
#include "scene3d/gltf.hpp"
#include "scene3d/procedural.hpp"
#include "scene3d/scene_doc.hpp"
#include "scene3d/scene_pack.hpp"
#include "scene3d/translucent_order.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;
namespace fs = std::filesystem;

constexpr int kSize = 256;

struct Shot {
    std::vector<uint8_t> pixels;
    int minX = kSize;
    int maxX = -1;
    int minY = kSize;
    int maxY = -1;
    int lit = 0;
    bool ok = false;

    int width() const { return maxX >= minX ? maxX - minX + 1 : 0; }
    int height() const { return maxY >= minY ? maxY - minY + 1 : 0; }
    double centreX() const { return (minX + maxX) * 0.5; }
    const uint8_t* at(int x, int y) const { return &pixels[(static_cast<size_t>(y) * kSize + static_cast<size_t>(x)) * 4]; }
};

struct Checker {
    json items = json::array();
    bool passed = true;

    void expect(const std::string& name, bool condition, const std::string& detail = std::string()) {
        json item;
        item["name"] = name;
        item["passed"] = condition;
        if (!detail.empty()) {
            item["detail"] = detail;
        }
        items.push_back(std::move(item));
        passed = passed && condition;
        logLine("Scene self test " + name + ": " + (condition ? "passed" : "FAILED") + (detail.empty() ? std::string() : " (" + detail + ")"));
    }
};

std::string pixelHash(const std::vector<uint8_t>& pixels) {
    uint64_t hash = 1469598103934665603ull;
    for (const uint8_t value : pixels) {
        hash = (hash ^ value) * 1099511628211ull;
    }
    char text[24];
    std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(hash));
    return text;
}

std::string number(double value) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.2f", value);
    return text;
}

Shot captureFrame(Engine& engine, ScenePlayer& player, SceneFrame frame, RenderTarget& target, bool sceneCamera = false) {
    Shot shot;
    if (!player.wait()) {
        logLine("Scene self test: '" + player.label() + "' failed to load: " + player.error());
        return shot;
    }
    if (!sceneCamera) {
        frame.editor = true;
        frame.editorCamera = true;
        frame.editYaw = 0.0f;
        frame.editPitch = 0.0f;
    }
    while (glGetError() != GL_NO_ERROR) {
    }
    engine.sceneRenderer().draw(player, frame, target);
    shot.pixels.resize(static_cast<size_t>(kSize) * kSize * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, kSize, kSize, GL_RGBA, GL_UNSIGNED_BYTE, shot.pixels.data());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    shot.ok = glGetError() == GL_NO_ERROR;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const uint8_t* p = shot.at(x, y);
            if (p[0] > 8 || p[1] > 8 || p[2] > 8) {
                ++shot.lit;
                shot.minX = std::min(shot.minX, x);
                shot.maxX = std::max(shot.maxX, x);
                shot.minY = std::min(shot.minY, y);
                shot.maxY = std::max(shot.maxY, y);
            }
        }
    }
    return shot;
}

Shot capture(Engine& engine, ScenePlayer& player, float time, RenderTarget& target) {
    SceneFrame frame;
    frame.time = time;
    frame.editDistance = 1.0f;
    return captureFrame(engine, player, frame, target);
}

struct Tint {
    double r = 0.0;
    double g = 0.0;
    double b = 0.0;
};

Tint meanTint(const Shot& shot) {
    Tint sum;
    int count = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const uint8_t* p = shot.at(x, y);
            if (p[0] > 8 || p[1] > 8 || p[2] > 8) {
                sum.r += p[0];
                sum.g += p[1];
                sum.b += p[2];
                ++count;
            }
        }
    }
    if (count > 0) {
        sum.r /= count;
        sum.g /= count;
        sum.b /= count;
    }
    return sum;
}

DocAssets bindingAssets() {
    DocAssets assets;
    assets.loadModel = [](const std::string&, const GltfLimits&) -> std::shared_ptr<const GltfResult> { return nullptr; };
    assets.loadImage = [](const std::string& name, std::string& error) -> std::shared_ptr<const SceneImage> {
        if (name != "ramp.png") {
            error = "not here";
            return nullptr;
        }
        auto image = std::make_shared<SceneImage>();
        image->width = 64;
        image->height = 64;
        image->rgba.resize(64u * 64u * 4u);
        for (int y = 0; y < 64; ++y) {
            for (int x = 0; x < 64; ++x) {
                uint8_t* p = &image->rgba[(static_cast<size_t>(y) * 64u + static_cast<size_t>(x)) * 4u];
                const int ramp = x * 255 / 63;
                p[0] = static_cast<uint8_t>(255 - ramp);
                p[1] = static_cast<uint8_t>(40 + (x % 16) * 8);
                p[2] = static_cast<uint8_t>(ramp);
                p[3] = 255;
            }
        }
        return image;
    };
    return assets;
}

std::unique_ptr<ScenePlayer> docScene(const SceneDoc& doc, const char* name) {
    const DocAssets assets = bindingAssets();
    return std::make_unique<ScenePlayer>(name, [doc, assets](const GltfLimits& limits) { return buildSceneFromDoc(doc, assets, limits); });
}

SceneDoc sphereDoc(std::initializer_list<DocBinding> list, bool textured) {
    SceneDoc doc = makeDefaultDoc();
    doc.objects.clear();
    DocObject sphere = makeDefaultObject(PrimitiveKind::Sphere);
    sphere.material.color = {0.9f, 0.12f, 0.1f};
    sphere.material.metallic = 0.0f;
    sphere.material.roughness = 0.35f;
    sphere.material.emissiveStrength = 0.0f;
    if (textured) {
        sphere.material.color = {1.0f, 1.0f, 1.0f};
        sphere.material.texture = "ramp.png";
    }
    size_t i = 0;
    for (const DocBinding& binding : list) {
        sphere.bindings[i++] = binding;
    }
    doc.objects.push_back(sphere);
    return doc;
}

SceneFrame musicFrame(float kick, double beat, bool materials) {
    AudioFeatures features;
    features.kick = kick;
    features.bass = kick;
    SceneFrame frame;
    frame.time = 1.1f;
    frame.editDistance = 1.9f;
    frame.setAudio(features, beat);
    frame.materialBindings = materials;
    return frame;
}

std::unique_ptr<ScenePlayer> fileScene(const fs::path& path) {
    return std::make_unique<ScenePlayer>(path.filename().string(), [path](const GltfLimits& limits) { return loadGltfFile(path, limits); });
}

struct Centre {
    double x = 0.0;
    double y = 0.0;
};

Centre centroid(const Shot& shot) {
    Centre sum;
    int count = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const uint8_t* p = shot.at(x, y);
            if (p[0] > 8 || p[1] > 8 || p[2] > 8) {
                sum.x += x;
                sum.y += y;
                ++count;
            }
        }
    }
    if (count > 0) {
        sum.x /= count;
        sum.y /= count;
    }
    return sum;
}

SceneDoc lopsidedDoc() {
    SceneDoc doc = makeDefaultDoc();
    doc.objects.clear();
    DocObject bar = makeDefaultObject(PrimitiveKind::Cube);
    bar.scale = {3.0f, 0.5f, 0.5f};
    bar.material.color = {0.15f, 0.8f, 0.25f};
    bar.material.metallic = 0.0f;
    bar.material.roughness = 0.5f;
    bar.material.emissiveStrength = 0.0f;
    bar.animations[0].enabled = false;
    DocObject ball = makeDefaultObject(PrimitiveKind::Sphere);
    ball.position = {1.8f, 1.1f, 0.0f};
    ball.scale = {0.7f, 0.7f, 0.7f};
    ball.material.color = {0.9f, 0.15f, 0.1f};
    ball.material.metallic = 0.0f;
    ball.material.roughness = 0.4f;
    ball.material.emissiveStrength = 0.0f;
    doc.objects.push_back(bar);
    doc.objects.push_back(ball);
    doc.camera.yawDegrees = 0.0f;
    doc.camera.pitchDegrees = 0.0f;
    doc.camera.orbitSpeed = 0.0f;
    doc.camera.pitchSway = 0.0f;
    doc.camera.distance = 1.0f;
    return doc;
}

SceneFrame stillFrame(double beat, bool moves = true) {
    SceneFrame frame;
    frame.time = 1.1f;
    frame.beat = beat;
    frame.cameraMoves = moves;
    return frame;
}

SceneFrame beatFrame(double beat) {
    SceneFrame frame;
    frame.time = 1.1f;
    frame.setAudio(AudioFeatures{}, beat);
    return frame;
}

SceneFrame loudFrame(double beat, bool moves = true) {
    AudioFeatures features;
    features.kick = 1.0f;
    features.bass = 1.0f;
    SceneFrame frame;
    frame.time = 1.1f;
    frame.setAudio(features, beat);
    frame.cameraMoves = moves;
    return frame;
}

double meanDifference(const Shot& a, const Shot& b) {
    if (a.pixels.size() != b.pixels.size() || a.pixels.empty()) {
        return 255.0;
    }
    double sum = 0.0;
    for (size_t i = 0; i < a.pixels.size(); ++i) {
        sum += std::abs(static_cast<int>(a.pixels[i]) - static_cast<int>(b.pixels[i]));
    }
    return sum / static_cast<double>(a.pixels.size());
}

}

SceneDoc ballDoc(std::array<float, 3> color, float roughness = 0.4f) {
    SceneDoc doc = makeDefaultDoc();
    doc.objects.clear();
    DocObject sphere = makeDefaultObject(PrimitiveKind::Sphere);
    sphere.material.color = color;
    sphere.material.metallic = 0.0f;
    sphere.material.roughness = roughness;
    sphere.material.emissiveStrength = 0.0f;
    doc.objects.push_back(sphere);
    return doc;
}

DocAssets modelFileAssets(const fs::path& models) {
    DocAssets assets = bindingAssets();
    assets.loadModel = [models](const std::string& name, const GltfLimits& limits) -> std::shared_ptr<const GltfResult> {
        if (name == "cube.glb" || name == "cube_copy.glb") {
            return std::make_shared<GltfResult>(loadGltfFile(models / "morph_cube.glb", limits));
        }
        if (name == "arm.glb") {
            return std::make_shared<GltfResult>(loadGltfFile(models / "skin_arm.glb", limits));
        }
        return nullptr;
    };
    return assets;
}

std::unique_ptr<ScenePlayer> docSceneWith(const SceneDoc& doc, const char* name, const DocAssets& assets) {
    return std::make_unique<ScenePlayer>(name, [doc, assets](const GltfLimits& limits) { return buildSceneFromDoc(doc, assets, limits); });
}

SceneFrame worldFrame(int world, bool owner, WorldPlacement placement = {}) {
    SceneFrame frame;
    frame.time = 0.0f;
    frame.beat = 0.0;
    frame.world = world;
    frame.worldOwner = owner;
    frame.placement = placement;
    return frame;
}

Shot layerOver(const Shot& below, const Shot& above) {
    Shot out = below;
    for (size_t i = 0; i + 3 < out.pixels.size(); i += 4) {
        if (above.pixels[i + 3] > 0) {
            for (size_t c = 0; c < 4; ++c) {
                out.pixels[i + c] = above.pixels[i + c];
            }
        }
    }
    return out;
}

double differingShare(const Shot& a, const Shot& b) {
    if (a.pixels.size() != b.pixels.size() || a.pixels.empty()) {
        return 1.0;
    }
    size_t different = 0;
    for (size_t i = 0; i + 3 < a.pixels.size(); i += 4) {
        int largest = 0;
        for (size_t c = 0; c < 3; ++c) {
            largest = std::max(largest, std::abs(static_cast<int>(a.pixels[i + c]) - static_cast<int>(b.pixels[i + c])));
        }
        if (largest > 6) {
            ++different;
        }
    }
    return static_cast<double>(different) / static_cast<double>(a.pixels.size() / 4);
}

int dominantCount(const Shot& shot, int channel) {
    int count = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const uint8_t* p = shot.at(x, y);
            const int own = p[channel];
            const int a = p[(channel + 1) % 3];
            const int b = p[(channel + 2) % 3];
            if (own > 60 && own > a * 2 && own > b * 2) {
                ++count;
            }
        }
    }
    return count;
}

SceneDoc jointDoc(std::array<float, 3> ownerColor, std::array<float, 3> memberColor, Vec3 memberAt) {
    SceneDoc doc = ballDoc(ownerColor);
    DocObject other = doc.objects[0];
    other.material.color = memberColor;
    other.position = memberAt;
    other.framing = false;
    other.name = "Second";
    doc.objects.push_back(other);
    sanitizeDoc(doc);
    return doc;
}

void runWorldChecks(Engine& engine, const fs::path& models, RenderTarget& target, Checker& check, json& report) {
    SceneRenderer& renderer = engine.sceneRenderer();
    const std::array<float, 3> red{0.9f, 0.1f, 0.08f};
    const std::array<float, 3> green{0.1f, 0.85f, 0.15f};
    const std::array<float, 3> blue{0.1f, 0.2f, 0.95f};

    {
        auto owner = docScene(ballDoc(red), "world owner");
        const Shot isolated = captureFrame(engine, *owner, worldFrame(0, false), target, true);
        renderer.resetWorlds();
        const Shot inWorld = captureFrame(engine, *owner, worldFrame(1, true), target, true);
        check.expect("world: an owner alone looks exactly like an isolated scene", isolated.ok && inWorld.ok && isolated.lit > 500 && renderer.lastDrawShared() && pixelHash(isolated.pixels) == pixelHash(inWorld.pixels), "lit " + std::to_string(isolated.lit));
        renderer.resetWorlds();
        WorldPlacement turn;
        turn.yawDegrees = 40.0f;
        const Shot turned = captureFrame(engine, *owner, worldFrame(1, true, turn), target, true);
        check.expect("world: the owner can be moved inside its own world", turned.ok && turned.lit > 100 && renderer.lastDrawShared());
    }

    for (const float depth : {0.8f, -0.8f}) {
        auto owner = docScene(ballDoc(red), "world red");
        auto member = docScene(ballDoc(green), "world green");
        owner->wait();
        member->wait();
        const float radius = owner->fitRadius();
        const Vec3 centre = owner->fitCenter();
        WorldPlacement place;
        place.x = 0.6f;
        place.z = depth;
        const Vec3 memberAt = centre + Vec3{place.x * radius, 0.0f, place.z * radius};
        auto joint = docScene(jointDoc(red, green, memberAt), "world joint");

        renderer.resetWorlds();
        const Shot below = captureFrame(engine, *owner, worldFrame(1, true), target, true);
        const Shot above = captureFrame(engine, *member, worldFrame(1, false, place), target, true);
        const bool sharedMember = renderer.lastDrawShared();
        const Shot layered = layerOver(below, above);
        const Shot reference = captureFrame(engine, *joint, worldFrame(0, false), target, true);
        const std::string label = depth > 0.0f ? "member in front" : "member behind";
        const double share = differingShare(layered, reference);
        check.expect("world: " + label + " matches one scene drawn together", below.ok && above.ok && sharedMember && layered.lit > 500 && share < 0.004 && meanDifference(layered, reference) < 0.25, "differing share " + number(share * 100.0) + " %, mean " + number(meanDifference(layered, reference)));
        const int greens = dominantCount(layered, 1);
        const int reds = dominantCount(layered, 0);
        report["world"]["occlusion"][depth > 0.0f ? "front" : "behind"] = {{"green", greens}, {"red", reds}, {"differingShare", share}};
        if (depth > 0.0f) {
            report["world"]["frontGreens"] = greens;
        } else {
            const int frontGreens = report["world"]["frontGreens"].get<int>();
            check.expect("world: occlusion depends on real depth, not on layer order", frontGreens > greens + 200, "green pixels " + std::to_string(frontGreens) + " in front, " + std::to_string(greens) + " behind");
        }
    }

    {
        auto first = docScene(ballDoc(red), "world a");
        auto big = docScene(ballDoc(blue), "world b big");
        auto member = docScene(ballDoc(green), "world a member");
        first->wait();
        WorldPlacement place;
        place.x = 0.5f;
        place.z = 0.3f;
        WorldPlacement huge;
        huge.z = 2.0f;
        huge.scale = 3.0f;
        renderer.resetWorlds();
        captureFrame(engine, *first, worldFrame(1, true), target, true);
        const Shot alone = captureFrame(engine, *member, worldFrame(1, false, place), target, true);
        renderer.resetWorlds();
        captureFrame(engine, *first, worldFrame(1, true), target, true);
        captureFrame(engine, *big, worldFrame(2, true, huge), target, true);
        const Shot withOther = captureFrame(engine, *member, worldFrame(1, false, place), target, true);
        check.expect("world: two worlds do not share a depth buffer", alone.ok && withOther.ok && alone.lit > 100 && pixelHash(alone.pixels) == pixelHash(withOther.pixels), "lit " + std::to_string(alone.lit));
        const size_t twoWorlds = renderer.worldDepthBytes();
        check.expect("world: each world in use holds one depth buffer", twoWorlds == 2u * kSize * kSize * 4u, "bytes " + std::to_string(twoWorlds));
        report["world"]["depthBytesTwoWorlds"] = twoWorlds;
        check.expect("world: depth memory is part of the 3D depth total", renderer.depthBytes() >= twoWorlds);
        for (int i = 0; i < 400; ++i) {
            renderer.beginFrame();
        }
        check.expect("world: depth buffers of idle worlds are freed", renderer.worldDepthBytes() == 0, "bytes " + std::to_string(renderer.worldDepthBytes()));
    }

    {
        auto owner = docScene(ballDoc(red), "world size owner");
        auto member = docScene(ballDoc(green), "world size member");
        owner->wait();
        member->wait();
        RenderTarget small;
        if (small.create(192, 192)) {
            renderer.resetWorlds();
            captureFrame(engine, *owner, worldFrame(1, true), target, true);
            const size_t before = renderer.worldDepthBytes();
            while (glGetError() != GL_NO_ERROR) {
            }
            renderer.draw(*member, worldFrame(1, false), small);
            const bool shared = renderer.lastDrawShared();
            const bool clean = glGetError() == GL_NO_ERROR;
            check.expect("world: a layer with another resolution falls back to its own scene", !shared && clean && renderer.worldDepthBytes() == before);
            small.destroy();
        }
    }

    {
        auto member = docScene(ballDoc(green), "world orphan");
        ScenePlayer broken("world broken", [](const GltfLimits&) {
            GltfResult result;
            result.ok = false;
            result.error = "broken on purpose";
            return result;
        });
        broken.wait();
        const Shot isolated = captureFrame(engine, *member, worldFrame(0, false), target, true);
        renderer.resetWorlds();
        while (glGetError() != GL_NO_ERROR) {
        }
        renderer.draw(broken, worldFrame(1, true), target);
        const Shot orphan = captureFrame(engine, *member, worldFrame(1, false, WorldPlacement{}), target, true);
        check.expect("world: a broken owner leaves the other layers drawing on their own", broken.state() == SceneState::Failed && orphan.ok && !renderer.lastDrawShared() && pixelHash(isolated.pixels) == pixelHash(orphan.pixels) && glGetError() == GL_NO_ERROR);
    }

    {
        SceneDoc bound = ballDoc(green);
        bound.objects[0].bindings[0] = {true, BindSource::Kick, BindTarget::Scale, 0.8f};
        auto still = docScene(ballDoc(green), "world still");
        auto moving = docScene(bound, "world moving");
        auto owner = docScene(ballDoc(red), "world beat owner");
        owner->wait();
        WorldPlacement place;
        place.x = 0.9f;
        place.z = 0.9f;
        place.scale = 0.5f;
        SceneFrame loud = worldFrame(1, false, place);
        loud.kick = 1.0f;
        loud.bass = 1.0f;
        loud.beatPulse = 1.0f;
        SceneFrame loudOwner = worldFrame(1, true);
        loudOwner.kick = 1.0f;
        loudOwner.bass = 1.0f;
        renderer.resetWorlds();
        captureFrame(engine, *owner, loudOwner, target, true);
        const Shot quietShot = captureFrame(engine, *still, loud, target, true);
        renderer.resetWorlds();
        captureFrame(engine, *owner, loudOwner, target, true);
        const Shot movingShot = captureFrame(engine, *moving, loud, target, true);
        check.expect("world: each layer keeps its own music bindings", quietShot.ok && movingShot.ok && quietShot.lit > 50 && movingShot.lit > quietShot.lit * 1.2, "lit " + std::to_string(quietShot.lit) + " -> " + std::to_string(movingShot.lit));
    }

    {
        const DocAssets assets = modelFileAssets(models);
        const auto modelDoc = [&](bool cubeFirst) {
            SceneDoc doc = makeDefaultDoc();
            doc.objects.clear();
            DocObject cube = makeDefaultObject(PrimitiveKind::Model);
            cube.model = "cube.glb";
            cube.name = "Cube";
            cube.position = {-0.25f, 0.0f, 0.35f};
            DocObject arm = makeDefaultObject(PrimitiveKind::Model);
            arm.model = "arm.glb";
            arm.name = "Arm";
            arm.position = {0.25f, 0.0f, -0.35f};
            if (cubeFirst) {
                doc.objects = {cube, arm};
            } else {
                doc.objects = {arm, cube};
            }
            sanitizeDoc(doc);
            return doc;
        };
        auto a = docSceneWith(modelDoc(true), "models a", assets);
        auto b = docSceneWith(modelDoc(false), "models b", assets);
        const Shot first = captureFrame(engine, *a, worldFrame(0, false), target, true);
        const Shot second = captureFrame(engine, *b, worldFrame(0, false), target, true);
        SceneDoc onlyCube = modelDoc(true);
        onlyCube.objects.pop_back();
        auto solo = docSceneWith(onlyCube, "models solo", assets);
        const Shot single = captureFrame(engine, *solo, worldFrame(0, false), target, true);
        SceneDoc swapped = modelDoc(true);
        std::swap(swapped.objects[0].position.z, swapped.objects[1].position.z);
        auto behind = docSceneWith(swapped, "models swapped", assets);
        const Shot flipped = captureFrame(engine, *behind, worldFrame(0, false), target, true);
        check.expect("shared scene: two models hide each other by depth, in any object order", first.ok && second.ok && first.lit > 1000 && pixelHash(first.pixels) == pixelHash(second.pixels), "lit " + std::to_string(first.lit) + ", one model alone " + std::to_string(single.lit));
        check.expect("shared scene: moving a model in front of the other changes what is hidden", flipped.ok && pixelHash(flipped.pixels) != pixelHash(first.pixels) && meanDifference(flipped, first) > 0.5, "mean difference " + number(meanDifference(flipped, first)));

        const auto reuseDoc = [&](const char* secondName) {
            SceneDoc doc = makeDefaultDoc();
            doc.objects.clear();
            DocObject one = makeDefaultObject(PrimitiveKind::Model);
            one.model = "cube.glb";
            one.name = "One";
            one.position = {-0.3f, 0.0f, 0.0f};
            DocObject two = one;
            two.model = secondName;
            two.name = "Two";
            two.position = {0.3f, 0.1f, -0.2f};
            doc.objects = {one, two};
            sanitizeDoc(doc);
            return doc;
        };
        auto shared = docSceneWith(reuseDoc("cube.glb"), "models shared", assets);
        auto copied = docSceneWith(reuseDoc("cube_copy.glb"), "models copied", assets);
        const Shot sharedShot = captureFrame(engine, *shared, worldFrame(0, false), target, true);
        const Shot copiedShot = captureFrame(engine, *copied, worldFrame(0, false), target, true);
        const size_t sharedVertices = shared->stats().vertices;
        const size_t copiedVertices = copied->stats().vertices;
        check.expect("shared scene: a model used twice is stored once and looks the same", sharedShot.ok && copiedShot.ok && sharedVertices * 2 == copiedVertices && pixelHash(sharedShot.pixels) == pixelHash(copiedShot.pixels), "vertices " + std::to_string(sharedVertices) + " vs " + std::to_string(copiedVertices));
        report["world"]["modelReuse"] = {{"sharedVertices", sharedVertices}, {"copiedVertices", copiedVertices}, {"sharedGpuBytes", shared->stats().gpuBytes}, {"copiedGpuBytes", copied->stats().gpuBytes}};
    }

    {
        SceneDoc tree = makeDefaultDoc();
        tree.objects.clear();
        DocObject parent = makeDefaultObject(PrimitiveKind::Sphere);
        parent.name = "Parent";
        parent.position = {0.4f, 0.0f, 0.0f};
        parent.scale = {1.2f, 1.2f, 1.2f};
        parent.material.color = red;
        DocObject child = makeDefaultObject(PrimitiveKind::Sphere);
        child.name = "Child";
        child.position = {0.5f, 0.3f, 0.0f};
        child.scale = {0.6f, 0.6f, 0.6f};
        child.material.color = green;
        tree.objects = {parent, child};
        sanitizeDoc(tree);
        docSetParent(tree, 1, 0);
        SceneDoc flat = tree;
        flat.objects[1].parent.clear();
        flat.objects[1].position = {0.4f + 1.2f * 0.5f, 1.2f * 0.3f, 0.0f};
        flat.objects[1].scale = {0.72f, 0.72f, 0.72f};
        auto nested = docScene(tree, "tree nested");
        auto baked = docScene(flat, "tree baked");
        const Shot a = captureFrame(engine, *nested, worldFrame(0, false), target, true);
        const Shot b = captureFrame(engine, *baked, worldFrame(0, false), target, true);
        const double share = differingShare(a, b);
        check.expect("shared scene: a child follows its parent exactly like the baked transform", a.ok && b.ok && a.lit > 500 && share < 0.001 && meanDifference(a, b) < 0.05, "differing share " + number(share * 100.0) + " %");
    }

    {
        SceneDoc many = ballDoc(red);
        many.objects[0].repeat = {RepeatKind::Line, 40, 2.0f, 1.2f};
        auto crowd = docScene(many, "world culling");
        crowd->wait();
        SceneFrame zoomed = worldFrame(0, false);
        zoomed.scale = 3.5f;
        renderer.setCulling(false);
        const Shot plain = captureFrame(engine, *crowd, zoomed, target, true);
        const size_t drawnPlain = renderer.drawnInstances();
        const size_t culledPlain = renderer.culledInstances();
        renderer.setCulling(true);
        const Shot culled = captureFrame(engine, *crowd, zoomed, target, true);
        const size_t drawnCulled = renderer.drawnInstances();
        const size_t culledCulled = renderer.culledInstances();
        check.expect("culling: instances outside the view are skipped and the picture stays the same", plain.ok && culled.ok && culledPlain == 0 && culledCulled > 10 && drawnCulled < drawnPlain && pixelHash(plain.pixels) == pixelHash(culled.pixels), "drawn " + std::to_string(drawnPlain) + " -> " + std::to_string(drawnCulled) + ", skipped " + std::to_string(culledCulled));
        report["world"]["culling"] = {{"instances", drawnPlain}, {"drawnWithCulling", drawnCulled}, {"skipped", culledCulled}};

        size_t scenes = 0;
        size_t same = 0;
        for (const BuiltinSceneInfo& info : builtinScenes()) {
            const auto build = info.build;
            ScenePlayer player(info.name, [build](const GltfLimits&) {
                GltfResult result;
                result.ok = true;
                result.scene = build();
                return result;
            });
            for (const float zoom : {1.0f, 2.5f, 4.0f}) {
                SceneFrame frame = worldFrame(0, false);
                frame.scale = zoom;
                frame.time = 0.9f;
                frame.beat = 1.7;
                renderer.setCulling(false);
                const Shot without = captureFrame(engine, player, frame, target, true);
                renderer.setCulling(true);
                const Shot with = captureFrame(engine, player, frame, target, true);
                ++scenes;
                if (without.ok && with.ok && pixelHash(without.pixels) == pixelHash(with.pixels)) {
                    ++same;
                }
            }
        }
        check.expect("culling: every built-in scene looks the same with and without it, at three zoom levels", scenes > 0 && same == scenes, std::to_string(same) + " of " + std::to_string(scenes));
        for (const char* file : {"skin_arm.glb", "skin_morph.glb", "morph_cube.glb", "blend_far_first.glb"}) {
            auto player = fileScene(models / file);
            bool identical = true;
            for (const float zoom : {1.0f, 4.0f}) {
                SceneFrame frame = worldFrame(0, false);
                frame.scale = zoom;
                renderer.setCulling(false);
                const Shot without = captureFrame(engine, *player, frame, target, true);
                renderer.setCulling(true);
                const Shot with = captureFrame(engine, *player, frame, target, true);
                identical = identical && without.ok && with.ok && pixelHash(without.pixels) == pixelHash(with.pixels);
            }
            check.expect(std::string("culling: model ") + file + " looks the same with and without it", identical);
        }
        renderer.setCulling(true);
    }

    {
        SceneDoc many = ballDoc(red);
        many.objects[0].repeat = {RepeatKind::Ring, 48, 1.5f, 1.0f};
        std::vector<std::unique_ptr<ScenePlayer>> layers;
        for (int i = 0; i < 4; ++i) {
            SceneDoc doc = many;
            doc.objects[0].material.color = i == 0 ? red : (i == 1 ? green : (i == 2 ? blue : std::array<float, 3>{0.9f, 0.8f, 0.1f}));
            layers.push_back(docScene(doc, "world speed"));
            layers.back()->wait();
        }
        constexpr int kRuns = 90;
        double isolatedMs = 0.0;
        double sharedMs = 0.0;
        for (int round = 0; round < 3; ++round) {
            for (const bool shared : {false, true}) {
                glFinish();
                const auto begin = std::chrono::steady_clock::now();
                for (int run = 0; run < kRuns; ++run) {
                    renderer.beginFrame();
                    renderer.resetWorlds();
                    for (int i = 0; i < 4; ++i) {
                        SceneFrame frame = worldFrame(shared ? 1 : 0, i == 0);
                        frame.time = static_cast<float>(run) * 0.02f;
                        if (shared && i > 0) {
                            frame.placement.x = 0.4f * static_cast<float>(i);
                            frame.placement.z = -0.3f * static_cast<float>(i);
                        }
                        renderer.draw(*layers[static_cast<size_t>(i)], frame, target);
                    }
                }
                glFinish();
                const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / kRuns;
                double& best = shared ? sharedMs : isolatedMs;
                best = round == 0 ? ms : std::min(best, ms);
            }
        }
        report["world"]["frameMs"] = {{"fourIsolated", isolatedMs}, {"fourShared", sharedMs}};
        check.expect("world: four layers in one world cost about the same as four separate scenes", sharedMs < isolatedMs * 1.5 + 0.5, "isolated " + number(isolatedMs) + " ms, shared " + number(sharedMs) + " ms");
    }
}

SceneDoc graphDoc(const GeometryGraph& graph, std::array<float, 3> color = {0.9f, 0.1f, 0.08f}) {
    SceneDoc doc = makeDefaultDoc();
    doc.objects.clear();
    GeometryGraph copy = graph;
    docAddGraph(doc, copy);
    DocObject object = makeDefaultObject(PrimitiveKind::Graph);
    object.name = "Graph object";
    object.graph = doc.graphs[0].name;
    object.material.color = color;
    object.material.metallic = 0.0f;
    object.material.roughness = 0.4f;
    object.material.emissiveStrength = 0.0f;
    doc.objects.push_back(object);
    sanitizeDoc(doc);
    return doc;
}

GeometryGraph crowdGraph(int count, bool audio, PrimitiveKind kind = PrimitiveKind::Sphere) {
    GeometryGraph graph;
    graph.name = "Crowd";
    GeoNode sphere = makeGeoNode(GeoNodeType::Primitive, "n1");
    sphere.primitive = kind;
    GeoNode shrink = makeGeoNode(GeoNodeType::Transform, "n2");
    shrink.inputs[0] = "n1";
    shrink.scale = {0.25f, 0.25f, 0.25f};
    GeoNode ring = makeGeoNode(GeoNodeType::Instance, "n3");
    ring.inputs[0] = "n2";
    ring.instance = count > 64 ? GeoInstanceKind::Scatter : GeoInstanceKind::Ring;
    ring.count = count;
    ring.radius = 2.0f;
    graph.nodes = {sphere, shrink, ring};
    std::string last = "n3";
    if (audio) {
        GeoNode kick = makeGeoNode(GeoNodeType::Audio, "n4");
        kick.inputs[0] = last;
        kick.source = BindSource::Kick;
        kick.target = BindTarget::Scale;
        kick.bindAmount = 0.6f;
        GeoNode ripple = makeGeoNode(GeoNodeType::Audio, "n5");
        ripple.inputs[0] = "n4";
        ripple.source = BindSource::Bass;
        ripple.target = BindTarget::Inflate;
        ripple.bindAmount = 0.4f;
        graph.nodes.push_back(kick);
        graph.nodes.push_back(ripple);
        last = "n5";
    }
    GeoNode output = makeGeoNode(GeoNodeType::Output, "n9");
    output.inputs[0] = last;
    graph.nodes.push_back(output);
    return graph;
}

GeometryGraph plainSphereGraph() {
    GeometryGraph graph;
    graph.name = "Plain";
    GeoNode sphere = makeGeoNode(GeoNodeType::Primitive, "n1");
    GeoNode output = makeGeoNode(GeoNodeType::Output, "n2");
    output.inputs[0] = "n1";
    graph.nodes = {sphere, output};
    return graph;
}

double graphFrameMs(SceneRenderer& renderer, ScenePlayer& player, RenderTarget& target, bool audio) {
    constexpr int kRuns = 60;
    double best = 0.0;
    for (int round = 0; round < 3; ++round) {
        glFinish();
        const auto begin = std::chrono::steady_clock::now();
        for (int run = 0; run < kRuns; ++run) {
            renderer.beginFrame();
            SceneFrame frame = worldFrame(0, false);
            frame.time = static_cast<float>(run) * 0.02f;
            if (audio) {
                const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(run) * 0.5f);
                frame.kick = pulse;
                frame.bass = pulse;
                frame.beatPulse = pulse;
            }
            renderer.draw(player, frame, target);
        }
        glFinish();
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / kRuns;
        best = round == 0 ? ms : std::min(best, ms);
    }
    return best;
}

void runGeometryChecks(Engine& engine, RenderTarget& target, Checker& check, json& report) {
    SceneRenderer& renderer = engine.sceneRenderer();
    const std::array<float, 3> red{0.9f, 0.1f, 0.08f};
    geometryGraphCacheClear();

    {
        auto sphere = docScene(ballDoc(red), "geometry sphere");
        auto graph = docScene(graphDoc(plainSphereGraph(), red), "geometry plain graph");
        const Shot a = captureFrame(engine, *sphere, worldFrame(0, false), target, true);
        const Shot b = captureFrame(engine, *graph, worldFrame(0, false), target, true);
        check.expect("geometry graph: a graph with one sphere draws exactly like the sphere object", a.ok && b.ok && a.lit > 500 && pixelHash(a.pixels) == pixelHash(b.pixels), "lit " + std::to_string(a.lit) + " and " + std::to_string(b.lit));
        report["geometry"]["plainSphereHash"] = pixelHash(b.pixels);
    }

    {
        auto sphere = docScene(ballDoc(red), "geometry sphere");
        auto rock = docScene(graphDoc(makeDefaultGeometryGraph(), red), "geometry rock");
        rock->wait();
        const Shot flat = captureFrame(engine, *sphere, worldFrame(0, false), target, true);
        const Shot first = captureFrame(engine, *rock, worldFrame(0, false), target, true);
        const Shot second = captureFrame(engine, *rock, worldFrame(0, false), target, true);
        check.expect("geometry graph: the default rock draws, differs from a sphere and draws the same twice", first.ok && second.ok && first.lit > 500 && pixelHash(first.pixels) != pixelHash(flat.pixels) && pixelHash(first.pixels) == pixelHash(second.pixels), "lit " + std::to_string(first.lit));
        report["geometry"]["rockHash"] = pixelHash(first.pixels);
        report["geometry"]["rockVertices"] = rock->stats().vertices;
        report["geometry"]["rockGpuBytes"] = rock->stats().gpuBytes;
        report["geometry"]["rockLoadMs"] = rock->loadMilliseconds();
        report["geometry"]["rockUploadMs"] = rock->uploadMilliseconds();
    }

    {
        size_t gpuOne = 0;
        int litOne = 0;
        for (const int count : {1, 10, 1000}) {
            auto crowd = docScene(graphDoc(crowdGraph(count, false), red), "geometry crowd");
            crowd->wait();
            const Shot shot = captureFrame(engine, *crowd, worldFrame(0, false), target, true);
            const size_t drawn = renderer.drawnInstances();
            const size_t culled = renderer.culledInstances();
            if (count == 1) {
                gpuOne = crowd->stats().gpuBytes;
                litOne = shot.lit;
            }
            check.expect("geometry graph: " + std::to_string(count) + " instance(s) share one mesh and all are drawn or culled", shot.ok && shot.lit > 100 && (count != 10 || shot.lit < litOne / 4) && crowd->stats().meshes == 1 && crowd->stats().gpuBytes == gpuOne && drawn + culled == static_cast<size_t>(count), "drawn " + std::to_string(drawn) + ", culled " + std::to_string(culled) + ", lit " + std::to_string(shot.lit));
            report["geometry"]["instances"][std::to_string(count)] = {{"drawn", drawn}, {"culled", culled}, {"lit", shot.lit}, {"nodes", crowd->stats().nodes}, {"meshes", crowd->stats().meshes}, {"vertices", crowd->stats().vertices}, {"gpuBytes", crowd->stats().gpuBytes}, {"loadMs", crowd->loadMilliseconds()}, {"uploadMs", crowd->uploadMilliseconds()}};
        }
    }

    {
        auto reactive = docScene(graphDoc(crowdGraph(24, true), red), "geometry reactive");
        reactive->wait();
        const GeoCacheStats before = geometryGraphCacheStats();
        const Shot quiet = captureFrame(engine, *reactive, musicFrame(0.0f, 0.0, true), target, true);
        const Shot loud = captureFrame(engine, *reactive, musicFrame(1.0f, 0.0, true), target, true);
        const Shot quietAgain = captureFrame(engine, *reactive, musicFrame(0.0f, 0.0, true), target, true);
        const GeoCacheStats after = geometryGraphCacheStats();
        auto still = docScene(graphDoc(crowdGraph(24, false), red), "geometry unreactive");
        still->wait();
        const Shot stillLoud = captureFrame(engine, *still, musicFrame(1.0f, 0.0, true), target, true);
        check.expect("geometry graph: audio changes the picture and nothing is regenerated", quiet.ok && loud.ok && stillLoud.ok && pixelHash(loud.pixels) != pixelHash(stillLoud.pixels) && pixelHash(quiet.pixels) != pixelHash(loud.pixels) && pixelHash(quiet.pixels) == pixelHash(quietAgain.pixels) && after.misses == before.misses, "lit " + std::to_string(quiet.lit) + " -> " + std::to_string(loud.lit) + ", cache misses " + std::to_string(before.misses) + " -> " + std::to_string(after.misses));
        report["geometry"]["audio"] = {{"quietLit", quiet.lit}, {"loudLit", loud.lit}};
    }

    {
        GeometryGraph rock = makeDefaultGeometryGraph();
        GeoNode swell = makeGeoNode(GeoNodeType::Audio, "n6");
        swell.inputs[0] = "n3";
        swell.source = BindSource::Bass;
        swell.target = BindTarget::Inflate;
        swell.bindAmount = 0.5f;
        rock.nodes.insert(rock.nodes.begin() + 3, swell);
        rock.nodes[4].inputs[0] = "n6";
        auto deforming = docScene(graphDoc(rock, red), "geometry deform");
        deforming->wait();
        SceneFrame still = musicFrame(0.0f, 0.0, true);
        SceneFrame bass = musicFrame(0.0f, 0.0, true);
        bass.bass = 1.0f;
        const GeoCacheStats before = geometryGraphCacheStats();
        const Shot calm = captureFrame(engine, *deforming, still, target, true);
        const Shot swollen = captureFrame(engine, *deforming, bass, target, true);
        const GeoCacheStats after = geometryGraphCacheStats();
        check.expect("geometry graph: a bass reaction deforms the mesh in the shader", calm.ok && swollen.ok && pixelHash(calm.pixels) != pixelHash(swollen.pixels) && after.misses == before.misses, "lit " + std::to_string(calm.lit) + " -> " + std::to_string(swollen.lit));
    }

    {
        SceneDoc withCube = graphDoc(makeDefaultGeometryGraph(), red);
        DocObject cube = makeDefaultObject(PrimitiveKind::Cube);
        cube.position = {2.5f, 0.0f, 0.0f};
        withCube.objects.push_back(cube);
        auto on = docScene(withCube, "geometry on");
        const Shot withGraph = captureFrame(engine, *on, worldFrame(0, false), target, true);
        setGeometryGraphsEnabled(false);
        auto off = docScene(withCube, "geometry off");
        const Shot withoutGraph = captureFrame(engine, *off, worldFrame(0, false), target, true);
        setGeometryGraphsEnabled(true);
        SceneDoc cubeOnly = withCube;
        cubeOnly.objects.erase(cubeOnly.objects.begin());
        cubeOnly.graphs.clear();
        auto plain = docScene(cubeOnly, "geometry cube only");
        const Shot justCube = captureFrame(engine, *plain, worldFrame(0, false), target, true);
        bool warned = false;
        for (const std::string& w : off->warnings()) {
            warned = warned || w.compare(0, 40, "Geometry graphs are off in the settings,") == 0;
        }
        check.expect("geometry graph: with the setting off the graph object is left out, the rest draws and a warning is shown", withGraph.ok && withoutGraph.ok && withoutGraph.lit > 100 && justCube.ok && pixelHash(justCube.pixels) == pixelHash(withoutGraph.pixels) && pixelHash(withGraph.pixels) != pixelHash(withoutGraph.pixels) && warned && off->stats().meshes == 1 && on->stats().meshes == 2, "lit " + std::to_string(withGraph.lit) + " -> " + std::to_string(withoutGraph.lit));
    }

    {
        SceneDoc broken = graphDoc(makeDefaultGeometryGraph(), red);
        broken.graphs[0].nodes[1].inputs[0] = "n3";
        broken.graphs[0].nodes[2].inputs[0] = "n2";
        DocObject cube = makeDefaultObject(PrimitiveKind::Cube);
        broken.objects.push_back(cube);
        auto player = docScene(broken, "geometry loop");
        const Shot shot = captureFrame(engine, *player, worldFrame(0, false), target, true);
        bool named = false;
        for (const std::string& w : player->warnings()) {
            named = named || w.compare(0, 19, "Loop through node: ") == 0;
        }
        check.expect("geometry graph: a graph with a loop is reported and the rest of the scene still draws", shot.ok && shot.lit > 100 && named && player->stats().meshes == 1);
    }

    {
        SceneDoc repeated = ballDoc(red);
        repeated.objects[0].scale = {0.25f, 0.25f, 0.25f};
        repeated.objects[0].repeat = {RepeatKind::Ring, 64, 2.0f, 1.0f};
        auto builtIn = docScene(repeated, "geometry repeat");
        auto viaGraph = docScene(graphDoc(crowdGraph(64, false), red), "geometry 64");
        builtIn->wait();
        viaGraph->wait();
        const double repeatMs = graphFrameMs(renderer, *builtIn, target, false);
        const double graphMs = graphFrameMs(renderer, *viaGraph, target, false);
        report["geometry"]["frameMs"]["repeat64"] = repeatMs;
        report["geometry"]["frameMs"]["graph64"] = graphMs;
        check.expect("geometry graph: 64 instances cost about the same as the built-in repeat with 64 copies", graphMs < repeatMs * 1.5 + 0.5, "repeat " + number(repeatMs) + " ms, graph " + number(graphMs) + " ms");
        for (const int count : {1, 10, 1000}) {
            for (const bool audio : {false, true}) {
                auto crowd = docScene(graphDoc(crowdGraph(count, audio), red), "geometry speed");
                crowd->wait();
                const double ms = graphFrameMs(renderer, *crowd, target, audio);
                report["geometry"]["frameMs"][std::to_string(count)][audio ? "withAudio" : "plain"] = ms;
            }
        }
        {
            double cubeMs[2] = {0.0, 0.0};
            size_t cubeDrawn[2] = {0, 0};
            const int cubeCounts[2] = {1, 1000};
            for (int i = 0; i < 2; ++i) {
                auto cubes = docScene(graphDoc(crowdGraph(cubeCounts[i], false, PrimitiveKind::Cube), red), "geometry cubes speed");
                cubes->wait();
                cubeMs[i] = graphFrameMs(renderer, *cubes, target, false);
                cubeDrawn[i] = renderer.drawnInstances();
                report["geometry"]["frameMs"]["cubes" + std::to_string(cubeCounts[i])] = cubeMs[i];
                report["geometry"]["drawnCubes" + std::to_string(cubeCounts[i])] = cubeDrawn[i];
            }
            const double extraDraws = static_cast<double>(cubeDrawn[1]) - static_cast<double>(cubeDrawn[0]);
            const double perDrawMs = extraDraws > 0.0 ? (cubeMs[1] - cubeMs[0]) / extraDraws : 0.0;
            report["geometry"]["drawCallCostMs"] = perDrawMs;
            check.expect("geometry graph: the cost of one more draw call of a 12 triangle instance is measured", extraDraws > 100.0 && std::isfinite(perDrawMs), "1 cube " + number(cubeMs[0]) + " ms, 1000 cubes (" + std::to_string(cubeDrawn[1]) + " drawn) " + number(cubeMs[1]) + " ms, " + number(perDrawMs * 1000.0) + " us per extra draw call (software OpenGL, a graphics card is not measured)");
        }
        report["geometry"]["frameMs"]["rock"] = [&]() {
            auto rock = docScene(graphDoc(makeDefaultGeometryGraph(), red), "geometry rock speed");
            rock->wait();
            return graphFrameMs(renderer, *rock, target, false);
        }();
        report["geometry"]["frameMs"]["sphere"] = [&]() {
            auto sphere = docScene(ballDoc(red), "geometry sphere speed");
            sphere->wait();
            return graphFrameMs(renderer, *sphere, target, false);
        }();
    }
    const GeoCacheStats stats = geometryGraphCacheStats();
    report["geometry"]["cache"] = {{"entries", stats.entries}, {"vertices", stats.vertices}, {"hits", stats.hits}, {"misses", stats.misses}};
}

namespace {

struct Pixel4 {
    int r = 0;
    int g = 0;
    int b = 0;
    int a = 0;
};

Pixel4 pixelOf(const Shot& shot, int x, int y) {
    const uint8_t* p = shot.at(x, y);
    return {p[0], p[1], p[2], p[3]};
}

std::string describeResult(const Pixel4& p) {
    return "(" + std::to_string(p.r) + "," + std::to_string(p.g) + "," + std::to_string(p.b) + "," + std::to_string(p.a) + ")";
}

struct QuadSpec {
    Vec3 at{0.0f, 0.0f, 0.0f};
    std::array<float, 3> color{0.9f, 0.2f, 0.1f};
    float opacity = 1.0f;
    float yaw = 0.0f;
    float tilt = 90.0f;
    bool doubleSided = true;
    std::string texture;
};

QuadSpec makeQuad(Vec3 at, std::array<float, 3> color, float opacity = 1.0f, float yaw = 0.0f) {
    QuadSpec spec;
    spec.at = at;
    spec.color = color;
    spec.opacity = opacity;
    spec.yaw = yaw;
    return spec;
}

DocAssets alphaAssets() {
    DocAssets assets = bindingAssets();
    assets.loadImage = [](const std::string& name, std::string& error) -> std::shared_ptr<const SceneImage> {
        if (name != "checker.png" && name != "fade.png") {
            error = "not here";
            return nullptr;
        }
        auto image = std::make_shared<SceneImage>();
        image->width = 64;
        image->height = 64;
        image->rgba.resize(64u * 64u * 4u);
        for (int y = 0; y < 64; ++y) {
            for (int x = 0; x < 64; ++x) {
                uint8_t* p = &image->rgba[(static_cast<size_t>(y) * 64u + static_cast<size_t>(x)) * 4u];
                if (name == "checker.png") {
                    const uint8_t solid = ((x / 8) + (y / 8)) % 2 == 0 ? 255 : 0;
                    p[0] = solid;
                    p[1] = solid;
                    p[2] = solid;
                    p[3] = solid;
                } else {
                    p[0] = 255;
                    p[1] = 255;
                    p[2] = 255;
                    p[3] = static_cast<uint8_t>(x * 255 / 63);
                }
            }
        }
        return image;
    };
    return assets;
}

SceneDoc quadDoc(const std::vector<QuadSpec>& quads, bool transparent = true, std::array<float, 3> background = {0.0f, 0.0f, 0.0f}, float sceneOpacity = 1.0f) {
    SceneDoc doc = makeDefaultDoc();
    doc.objects.clear();
    int index = 0;
    for (const QuadSpec& q : quads) {
        DocObject object = makeDefaultObject(PrimitiveKind::Plane);
        object.name = "Quad " + std::to_string(++index);
        object.position = q.at;
        object.rotation = {q.tilt, q.yaw, 0.0f};
        object.scale = {2.0f, 1.0f, 1.4f};
        object.material.color = q.color;
        object.material.metallic = 0.0f;
        object.material.roughness = 0.5f;
        object.material.emissiveStrength = 0.0f;
        object.material.opacity = q.opacity;
        object.material.doubleSided = q.doubleSided;
        object.material.texture = q.texture;
        object.framing = true;
        object.animations[0].enabled = false;
        object.animations[1].enabled = false;
        doc.objects.push_back(object);
    }
    doc.camera.yawDegrees = 0.0f;
    doc.camera.pitchDegrees = 0.0f;
    doc.camera.orbitSpeed = 0.0f;
    doc.camera.pitchSway = 0.0f;
    doc.camera.distance = 1.0f;
    doc.background.transparent = transparent;
    doc.background.color = background;
    doc.background.opacity = sceneOpacity;
    sanitizeDoc(doc);
    return doc;
}

std::unique_ptr<ScenePlayer> alphaPlayer(const SceneDoc& doc, const char* name, std::function<void(Scene&)> tweak = nullptr) {
    const DocAssets assets = alphaAssets();
    return std::make_unique<ScenePlayer>(name, [doc, assets, tweak](const GltfLimits& limits) {
        GltfResult result = buildSceneFromDoc(doc, assets, limits);
        if (result.ok && tweak) {
            tweak(result.scene);
        }
        return result;
    });
}

Shot shoot(Engine& engine, const SceneDoc& doc, RenderTarget& target, bool solid = false, std::function<void(Scene&)> tweak = nullptr) {
    auto player = alphaPlayer(doc, "alpha scene", std::move(tweak));
    SceneFrame frame;
    frame.time = 0.0f;
    frame.beat = 0.0;
    frame.editDistance = 1.0f;
    frame.solidBackground = solid;
    return captureFrame(engine, *player, frame, target);
}

std::vector<QuadSpec> isolating(std::vector<QuadSpec> quads, size_t keep) {
    for (size_t i = 0; i < quads.size(); ++i) {
        quads[i].opacity = i == keep ? 1.0f : 0.0f;
    }
    return quads;
}

using ReferenceImage = std::vector<float>;

ReferenceImage overReference(const std::vector<const Shot*>& layers, const std::vector<float>& opacity, const std::array<float, 3>* background) {
    const size_t count = static_cast<size_t>(kSize) * static_cast<size_t>(kSize);
    ReferenceImage out(count * 4u, 0.0f);
    for (size_t i = 0; i < count; ++i) {
        float value[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        if (background) {
            for (size_t c = 0; c < 3; ++c) {
                value[c] = std::round(std::clamp((*background)[c], 0.0f, 1.0f) * 255.0f);
            }
            value[3] = 255.0f;
        }
        for (size_t l = 0; l < layers.size(); ++l) {
            const uint8_t* p = &layers[l]->pixels[i * 4u];
            if (p[3] < 128) {
                continue;
            }
            const float o = opacity[l];
            for (size_t c = 0; c < 3; ++c) {
                value[c] = static_cast<float>(p[c]) * o + value[c] * (1.0f - o);
            }
            value[3] = 255.0f * o + value[3] * (1.0f - o);
        }
        for (size_t c = 0; c < 4; ++c) {
            out[i * 4u + c] = value[c];
        }
    }
    return out;
}

struct PixelDeviation {
    double worst = 0.0;
    double mean = 0.0;
    int x = -1;
    int y = -1;
    size_t pixels = 0;
};

PixelDeviation deviation(const Shot& shot, const ReferenceImage& reference, bool withAlpha, const std::function<bool(int, int)>& include = nullptr) {
    PixelDeviation d;
    double sum = 0.0;
    size_t samples = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            if (include && !include(x, y)) {
                continue;
            }
            const uint8_t* p = shot.at(x, y);
            const float* r = &reference[(static_cast<size_t>(y) * kSize + static_cast<size_t>(x)) * 4u];
            for (size_t c = 0; c < (withAlpha ? 4u : 3u); ++c) {
                const double diff = std::fabs(static_cast<double>(p[c]) - static_cast<double>(r[c]));
                sum += diff;
                ++samples;
                if (diff > d.worst) {
                    d.worst = diff;
                    d.x = x;
                    d.y = y;
                }
            }
            ++d.pixels;
        }
    }
    d.mean = samples > 0 ? sum / static_cast<double>(samples) : 0.0;
    return d;
}

std::string describeResult(const PixelDeviation& d) {
    return "worst " + number(d.worst) + " at " + std::to_string(d.x) + "," + std::to_string(d.y) + ", mean " + number(d.mean) + " over " + std::to_string(d.pixels) + " pixels";
}

int largestDifference(const Shot& a, const Shot& b, bool withAlpha) {
    if (a.pixels.size() != b.pixels.size()) {
        return 255;
    }
    int worst = 0;
    for (size_t i = 0; i < a.pixels.size(); ++i) {
        if (!withAlpha && i % 4u == 3u) {
            continue;
        }
        worst = std::max(worst, std::abs(static_cast<int>(a.pixels[i]) - static_cast<int>(b.pixels[i])));
    }
    return worst;
}

size_t countWhere(const Shot& shot, const std::function<bool(const uint8_t*)>& test) {
    size_t count = 0;
    for (size_t i = 0; i + 3 < shot.pixels.size(); i += 4) {
        if (test(&shot.pixels[i])) {
            ++count;
        }
    }
    return count;
}

Shot withoutWhere(const Shot& shot, const Shot& hider) {
    Shot out = shot;
    for (size_t i = 0; i + 3 < out.pixels.size(); i += 4) {
        if (hider.pixels[i + 3] >= 128) {
            out.pixels[i + 3] = 0;
        }
    }
    return out;
}

constexpr const char* kBaselineRenderer = "llvmpipe (LLVM 20.1.2, 256 bits)";

struct DefaultBaseline {
    const char* name;
    const char* editor;
    const char* camera;
};

const DefaultBaseline kDefaultBaselines[] = {
    {"Chrome Orbs Mesh", "b8c74fb9a26a00cc", "5b2862ef3bf16283"},
    {"Crystal Cluster Mesh", "22ad173f8da5e9ce", "785362acfbd2fe0f"},
    {"Gold Knot Mesh", "e87ba13a1c6b7d37", "ecad183e1f2a7213"},
    {"Neon Cubes Mesh", "d5fadb3d5fa8f167", "0e60720fc919a943"},
    {"Orbit Rings Mesh", "caec8bfb8a71db0d", "0dd35e4ec756792c"},
    {"Pulse Columns Mesh", "52b25a14f7b5a1fb", "d78934683ac195ba"},
    {"Torus Knot Mesh", "b66c20b16a8b1ce2", "94c4815d8cae1a93"},
};

void runDefaultChecks(Engine& engine, RenderTarget& target, Checker& check, json& out) {
    const std::string renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const bool comparable = renderer == kBaselineRenderer;
    size_t compared = 0;
    size_t same = 0;
    for (const BuiltinSceneInfo& info : builtinScenes()) {
        const auto build = info.build;
        ScenePlayer player(info.name, [build](const GltfLimits&) {
            GltfResult result;
            result.ok = true;
            result.scene = build();
            return result;
        });
        const std::string editorHash = pixelHash(capture(engine, player, 0.7f, target).pixels);
        SceneFrame frame;
        const float time = 0.7f;
        frame.time = time;
        frame.beat = static_cast<double>(time) * 2.0;
        const std::string cameraHash = pixelHash(captureFrame(engine, player, frame, target, true).pixels);
        out["defaultHashes"][info.name] = {{"editor", editorHash}, {"camera", cameraHash}};
        for (const DefaultBaseline& baseline : kDefaultBaselines) {
            if (std::string(baseline.name) != info.name || !comparable) {
                continue;
            }
            ++compared;
            const bool equal = editorHash == baseline.editor && cameraHash == baseline.camera;
            same += equal ? 1 : 0;
            check.expect(std::string("alpha: scene ") + info.name + " with the default settings is the same picture as in 0.109.0", equal, editorHash + "/" + cameraHash + " against " + baseline.editor + "/" + baseline.camera);
        }
    }
    out["defaultCompared"] = comparable;
    out["defaultScenesSame"] = same;
    out["defaultScenesTotal"] = compared;
    if (!comparable) {
        logLine("Scene self test: the pictures of 0.109.0 were recorded on " + std::string(kBaselineRenderer) + " and are not compared on " + renderer);
    }
}

void runAlphaChecks(Engine& engine, const fs::path&, RenderTarget& target, Checker& check, json& report) {
    json& out = report["alpha"];
    const std::array<float, 3> red{0.9f, 0.15f, 0.1f};
    const std::array<float, 3> green{0.1f, 0.8f, 0.2f};
    const std::array<float, 3> blue{0.15f, 0.25f, 0.9f};
    const std::array<float, 3> white{1.0f, 1.0f, 1.0f};
    const Vec3 farAt{0.25f, 0.0f, -0.4f};
    const Vec3 nearAt{-0.25f, 0.0f, 0.4f};
    const Vec3 frontAt{0.0f, 0.0f, 0.9f};

    runDefaultChecks(engine, target, check, out);

    {
        const std::vector<QuadSpec> opaquePair = {makeQuad(farAt, red), makeQuad(nearAt, green)};
        const Shot clear = shoot(engine, quadDoc(opaquePair, true), target);
        const Shot black = shoot(engine, quadDoc(opaquePair, false), target);
        const Pixel4 corner = pixelOf(clear, 2, 2);
        const size_t strayColour = countWhere(clear, [](const uint8_t* p) { return p[3] == 0 && (p[0] != 0 || p[1] != 0 || p[2] != 0); });
        const size_t partial = countWhere(clear, [](const uint8_t* p) { return p[3] > 0 && p[3] < 255; });
        const size_t covered = countWhere(clear, [](const uint8_t* p) { return p[3] == 255; });
        check.expect("alpha: a transparent background clears the target to 0,0,0,0", clear.ok && corner.r == 0 && corner.g == 0 && corner.b == 0 && corner.a == 0 && strayColour == 0, "corner " + describeResult(corner) + ", pixels with colour but no alpha " + std::to_string(strayColour));
        check.expect("alpha: opaque objects over a transparent background have alpha 255 and no soft edge", covered > 2000 && partial == 0, "covered " + std::to_string(covered) + ", partial " + std::to_string(partial));
        const size_t notOpaque = countWhere(black, [](const uint8_t* p) { return p[3] != 255; });
        check.expect("alpha: the solid background keeps alpha 255 everywhere", black.ok && notOpaque == 0, "pixels without alpha 255: " + std::to_string(notOpaque));
        const int overBlack = largestDifference(clear, black, false);
        check.expect("alpha: depth and colour do not depend on the background mode (colour of the transparent picture is the solid picture over black)", overBlack == 0, "largest colour difference " + std::to_string(overBlack));
        out["transparentCovered"] = covered;
        out["transparentOverBlackDifference"] = overBlack;

        const std::array<float, 3> key{0.2f, 0.4f, 0.6f};
        const Shot keyed = shoot(engine, quadDoc(opaquePair, false, key), target);
        const Pixel4 keyCorner = pixelOf(keyed, 2, 2);
        const bool cornerRight = std::abs(keyCorner.r - 51) <= 1 && std::abs(keyCorner.g - 102) <= 1 && std::abs(keyCorner.b - 153) <= 1 && keyCorner.a == 255;
        const PixelDeviation onObjects = deviation(keyed, overReference({&clear}, {1.0f}, &key), false);
        check.expect("alpha: the background colour fills the empty part of the picture and leaves the objects alone", cornerRight && onObjects.worst <= 1.0, "corner " + describeResult(keyCorner) + ", " + describeResult(onObjects));
    }

    {
        std::vector<QuadSpec> specs = {makeQuad(farAt, red, 0.4f), makeQuad(nearAt, green, 0.5f), makeQuad(frontAt, blue, 0.0f)};
        const Shot isoFar = shoot(engine, quadDoc(isolating(specs, 0), true), target);
        const Shot isoNear = shoot(engine, quadDoc(isolating(specs, 1), true), target);
        const Shot mixed = shoot(engine, quadDoc(specs, true), target);
        const ReferenceImage right = overReference({&isoFar, &isoNear}, {0.4f, 0.5f}, nullptr);
        const ReferenceImage wrong = overReference({&isoNear, &isoFar}, {0.5f, 0.4f}, nullptr);
        const PixelDeviation toRight = deviation(mixed, right, true);
        const PixelDeviation toWrong = deviation(mixed, wrong, true);
        check.expect("alpha: two translucent planes over a transparent background match the over operator of the CPU (colour and alpha), a third plane at opacity 0 in front draws nothing", isoFar.ok && isoNear.ok && mixed.ok && toRight.worst <= 3.0, describeResult(toRight));
        check.expect("alpha: the oracle can tell the right depth order from the wrong one", toWrong.worst > 8.0, describeResult(toWrong));
        out["blendOracle"] = {{"worst", toRight.worst}, {"mean", toRight.mean}, {"wrongOrderWorst", toWrong.worst}};

        std::vector<QuadSpec> reversed = {specs[2], specs[1], specs[0]};
        const Shot swapped = shoot(engine, quadDoc(reversed, true), target);
        const int orderDifference = largestDifference(mixed, swapped, true);
        check.expect("alpha: the list order of translucent objects does not change the picture", orderDifference == 0, "largest difference " + std::to_string(orderDifference));

        const std::array<float, 3> key{0.3f, 0.5f, 0.2f};
        const Shot keyed = shoot(engine, quadDoc(specs, false, key), target);
        const PixelDeviation overKey = deviation(keyed, overReference({&isoFar, &isoNear}, {0.4f, 0.5f}, &key), false);
        check.expect("alpha: the same planes over a background colour match the CPU", keyed.ok && overKey.worst <= 3.0, describeResult(overKey));
        out["blendOverColour"] = {{"worst", overKey.worst}};

        const Shot black = shoot(engine, quadDoc(specs, false), target);
        const PixelDeviation premult = deviation(mixed, overReference({&black}, {1.0f}, nullptr), false);
        check.expect("alpha: transparent colour is premultiplied, so it equals the solid picture over black", premult.worst <= 2.0, describeResult(premult));
        out["premultipliedOverBlack"] = {{"worst", premult.worst}};
    }

    {
        const std::vector<QuadSpec> specs = {makeQuad({0.0f, 0.0f, 0.0f}, green), makeQuad({0.5f, 0.1f, 0.5f}, blue, 0.5f), makeQuad({-0.5f, -0.1f, -0.5f}, red, 0.5f)};
        const Shot isoOpaque = shoot(engine, quadDoc(isolating(specs, 0), true), target);
        const Shot isoFront = shoot(engine, quadDoc(isolating(specs, 1), true), target);
        const Shot isoBehind = shoot(engine, quadDoc(isolating(specs, 2), true), target);
        const Shot mixed = shoot(engine, quadDoc(specs, true), target);
        const Shot behindVisible = withoutWhere(isoBehind, isoOpaque);
        const ReferenceImage right = overReference({&isoOpaque, &behindVisible, &isoFront}, {1.0f, 0.5f, 0.5f}, nullptr);
        const ReferenceImage ignoresDepth = overReference({&isoOpaque, &isoBehind, &isoFront}, {1.0f, 0.5f, 0.5f}, nullptr);
        const PixelDeviation toRight = deviation(mixed, right, true);
        const PixelDeviation toIgnoring = deviation(mixed, ignoresDepth, true);
        check.expect("alpha: an opaque object hides a translucent one behind it and shows through a translucent one in front", isoOpaque.ok && mixed.ok && toRight.worst <= 3.0, describeResult(toRight));
        check.expect("alpha: the depth test against opaque objects is what this oracle measures", toIgnoring.worst > 8.0, describeResult(toIgnoring));
        out["depthOracle"] = {{"worst", toRight.worst}, {"ignoringDepthWorst", toIgnoring.worst}};
    }

    {
        const std::vector<QuadSpec> specs = {makeQuad(farAt, red, 0.4f), makeQuad(nearAt, green)};
        const Shot base = shoot(engine, quadDoc(specs, true), target);
        const Shot half = shoot(engine, quadDoc(specs, true, {0.0f, 0.0f, 0.0f}, 0.5f), target);
        const Shot none = shoot(engine, quadDoc(specs, true, {0.0f, 0.0f, 0.0f}, 0.0f), target);
        ReferenceImage halved(base.pixels.size());
        for (size_t i = 0; i < base.pixels.size(); ++i) {
            halved[i] = static_cast<float>(base.pixels[i]) * 0.5f;
        }
        const PixelDeviation toHalf = deviation(half, halved, true);
        check.expect("alpha: scene opacity 0.5 halves colour and alpha of the premultiplied picture", base.ok && half.ok && toHalf.worst <= 1.0, describeResult(toHalf));
        const size_t leftOver = countWhere(none, [](const uint8_t* p) { return p[0] != 0 || p[1] != 0 || p[2] != 0 || p[3] != 0; });
        check.expect("alpha: scene opacity 0 leaves nothing", none.ok && leftOver == 0, "pixels left " + std::to_string(leftOver));

        const std::array<float, 3> key{0.2f, 0.4f, 0.6f};
        const Shot keyedHalf = shoot(engine, quadDoc(specs, false, key, 0.5f), target);
        const Pixel4 corner = pixelOf(keyedHalf, 2, 2);
        const bool cornerRight = std::abs(corner.r - 26) <= 1 && std::abs(corner.g - 51) <= 1 && std::abs(corner.b - 77) <= 1 && std::abs(corner.a - 128) <= 1;
        check.expect("alpha: scene opacity on a solid background scales the background too", keyedHalf.ok && cornerRight, "corner " + describeResult(corner));

        const Shot preview = shoot(engine, quadDoc(specs, true, key, 0.5f), target, true);
        const Shot plain = shoot(engine, quadDoc(specs, false, key, 1.0f), target);
        check.expect("alpha: pictures that are always solid (thumbnails) ignore transparency and opacity", preview.ok && largestDifference(preview, plain, true) == 0, "largest difference " + std::to_string(largestDifference(preview, plain, true)));
        out["sceneOpacity"] = {{"worstAtHalf", toHalf.worst}, {"leftAtZero", leftOver}};
    }

    {
        SceneDoc single = ballDoc(red);
        single.camera.orbitSpeed = 0.0f;
        single.camera.pitchSway = 0.0f;
        single.camera.pitchDegrees = 0.0f;
        single.background.transparent = true;
        single.objects[0].material.opacity = 0.5f;
        single.objects[0].animations[0].enabled = false;
        single.objects[0].animations[1].enabled = false;
        single.objects[0].material.doubleSided = false;
        const Shot oneSided = shoot(engine, single, target);
        single.objects[0].material.doubleSided = true;
        const Shot twoSided = shoot(engine, single, target);
        const Pixel4 a = pixelOf(oneSided, kSize / 2, kSize / 2);
        const Pixel4 b = pixelOf(twoSided, kSize / 2, kSize / 2);
        check.expect("alpha: a single sided translucent sphere shows its front only, alpha 0.5", oneSided.ok && std::abs(a.a - 128) <= 2, "centre " + describeResult(a));
        check.expect("alpha: a double sided translucent sphere shows back and front, alpha 0.75", twoSided.ok && std::abs(b.a - 191) <= 2, "centre " + describeResult(b));
        out["doubleSided"] = {{"oneSidedAlpha", a.a}, {"twoSidedAlpha", b.a}};
    }

    {
        const Shot plain = shoot(engine, quadDoc({makeQuad({0.0f, 0.0f, 0.0f}, white)}, true), target);
        const int row = kSize / 2;
        int first = kSize;
        int last = -1;
        for (int x = 0; x < kSize; ++x) {
            if (pixelOf(plain, x, row).a == 255) {
                first = std::min(first, x);
                last = std::max(last, x);
            }
        }
        const double width = last >= first ? static_cast<double>(last - first + 1) : 0.0;
        QuadSpec fade = makeQuad({0.0f, 0.0f, 0.0f}, white);
        fade.texture = "fade.png";
        for (const float cutoff : {0.25f, 0.5f, 0.75f}) {
            const Shot masked = shoot(engine, quadDoc({fade}, true), target, false, [cutoff](Scene& scene) {
                for (SceneMaterial& material : scene.materials) {
                    material.alphaMode = AlphaMode::Mask;
                    material.alphaCutoff = cutoff;
                }
            });
            int visible = 0;
            for (int x = 0; x < kSize; ++x) {
                visible += pixelOf(masked, x, row).a == 255 ? 1 : 0;
            }
            const double share = width > 0.0 ? static_cast<double>(visible) / width : 0.0;
            const size_t soft = countWhere(masked, [](const uint8_t* p) { return p[3] > 0 && p[3] < 255; });
            check.expect("alpha: a masked material with cutoff " + number(cutoff) + " shows " + number((1.0 - cutoff) * 100.0) + " percent of the width and has no soft edge", masked.ok && std::fabs(share - (1.0 - cutoff)) < 0.05 && soft == 0, "share " + number(share) + ", soft pixels " + std::to_string(soft));
            out["mask"][number(cutoff)] = {{"share", share}, {"softPixels", soft}};
            if (cutoff == 0.5f) {
                const PixelDeviation colour = deviation(masked, overReference({&plain}, {1.0f}, nullptr), false, [&](int x, int y) { return pixelOf(masked, x, y).a == 255; });
                check.expect("alpha: the colour of a masked texture is not darkened by its own alpha", colour.worst <= 3.0, describeResult(colour));
                out["mask"]["colourWorst"] = colour.worst;
            }
        }
    }

    {
        QuadSpec checker = makeQuad({0.0f, 0.0f, 0.0f}, white);
        checker.texture = "checker.png";
        const auto edgeRatio = [&](const Shot& shot, size_t& edgePixels) {
            double sum = 0.0;
            size_t count = 0;
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    const Pixel4 p = pixelOf(shot, x, y);
                    if (p.a == 255) {
                        sum += p.g;
                        ++count;
                    }
                }
            }
            const double interior = count > 0 ? sum / static_cast<double>(count) : 0.0;
            double lowest = 10.0;
            edgePixels = 0;
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    const Pixel4 p = pixelOf(shot, x, y);
                    if (p.a >= 64 && p.a <= 224 && interior > 0.0) {
                        ++edgePixels;
                        lowest = std::min(lowest, static_cast<double>(p.g) * 255.0 / static_cast<double>(p.a) / interior);
                    }
                }
            }
            return lowest;
        };
        const Shot fixedEdges = shoot(engine, quadDoc({checker}, true), target, false, [](Scene& scene) {
            for (SceneMaterial& material : scene.materials) {
                material.alphaMode = AlphaMode::Blend;
            }
        });
        const Shot control = shoot(engine, quadDoc({checker}, true), target, false, [](Scene& scene) {
            for (SceneMaterial& material : scene.materials) {
                material.alphaMode = AlphaMode::Blend;
                material.emissiveTexture = material.baseTexture;
                material.emissiveStrength = 0.0f;
            }
        });
        size_t fixedPixels = 0;
        size_t controlPixels = 0;
        const double fixedLowest = edgeRatio(fixedEdges, fixedPixels);
        const double controlLowest = edgeRatio(control, controlPixels);
        check.expect("alpha: the edges of a translucent texture keep the colour of the texture (no dark halo)", fixedEdges.ok && fixedPixels > 100 && fixedLowest >= 0.88, "darkest edge " + number(fixedLowest * 100.0) + " percent of the inside, " + std::to_string(fixedPixels) + " edge pixels");
        check.expect("alpha: the same texture drawn the old way (straight upload) shows the halo, so the test can see it", control.ok && controlPixels > 100 && controlLowest < 0.8, "darkest edge " + number(controlLowest * 100.0) + " percent of the inside, " + std::to_string(controlPixels) + " edge pixels");
        out["halo"] = {{"darkestEdgeFixed", fixedLowest}, {"darkestEdgeStraight", controlLowest}, {"edgePixels", fixedPixels}};
    }

    {
        const std::vector<QuadSpec> specs = {makeQuad({0.0f, 0.0f, 0.0f}, red, 0.5f, 35.0f), makeQuad({0.0f, 0.0f, 0.0f}, green, 0.5f, -35.0f)};
        const Shot isoFirst = shoot(engine, quadDoc(isolating(specs, 0), true), target);
        const Shot isoSecond = shoot(engine, quadDoc(isolating(specs, 1), true), target);
        const Shot crossed = shoot(engine, quadDoc(specs, true), target);
        int minX = kSize;
        int maxX = -1;
        for (int y = 0; y < kSize; ++y) {
            for (int x = 0; x < kSize; ++x) {
                if (pixelOf(isoFirst, x, y).a == 255 && pixelOf(isoSecond, x, y).a == 255) {
                    minX = std::min(minX, x);
                    maxX = std::max(maxX, x);
                }
            }
        }
        const double middle = (minX + maxX) * 0.5;
        const auto overlap = [&](bool leftHalf) {
            return [&, leftHalf](int x, int y) {
                if (pixelOf(isoFirst, x, y).a != 255 || pixelOf(isoSecond, x, y).a != 255) {
                    return false;
                }
                return leftHalf ? x < middle - 6.0 : x > middle + 6.0;
            };
        };
        const ReferenceImage secondOnTop = overReference({&isoFirst, &isoSecond}, {0.5f, 0.5f}, nullptr);
        const ReferenceImage firstOnTop = overReference({&isoSecond, &isoFirst}, {0.5f, 0.5f}, nullptr);
        const PixelDeviation leftSecond = deviation(crossed, secondOnTop, false, overlap(true));
        const PixelDeviation rightSecond = deviation(crossed, secondOnTop, false, overlap(false));
        const PixelDeviation leftFirst = deviation(crossed, firstOnTop, false, overlap(true));
        const PixelDeviation rightFirst = deviation(crossed, firstOnTop, false, overlap(false));
        check.expect("alpha: two crossing translucent planes are drawn in a fixed order per object (the known limit at intersections)", crossed.ok && leftSecond.pixels > 200 && rightSecond.pixels > 200 && leftSecond.worst <= 3.0 && rightSecond.worst <= 3.0, "left " + describeResult(leftSecond) + "; right " + describeResult(rightSecond));
        check.expect("alpha: at that crossing one half differs from the true depth order by a clear amount", leftFirst.mean > 8.0 && rightFirst.mean > 8.0, "against the other order: left mean " + number(leftFirst.mean) + ", right mean " + number(rightFirst.mean));
        out["crossing"] = {{"fixedOrderWorstLeft", leftSecond.worst}, {"fixedOrderWorstRight", rightSecond.worst}, {"otherOrderMeanLeft", leftFirst.mean}, {"otherOrderMeanRight", rightFirst.mean}, {"overlapPixelsLeft", leftSecond.pixels}, {"overlapPixelsRight", rightSecond.pixels}};
    }

    {
        SceneRenderer& renderer = engine.sceneRenderer();
        SceneDoc ownerDoc = ballDoc(red);
        auto owner = docScene(ownerDoc, "alpha world owner");
        auto member = alphaPlayer(quadDoc({makeQuad({0.0f, 0.0f, 0.0f}, green, 0.5f)}, true), "alpha world member");
        owner->wait();
        member->wait();
        WorldPlacement place;
        place.x = 0.9f;
        place.z = 0.9f;
        renderer.resetWorlds();
        captureFrame(engine, *owner, worldFrame(1, true), target, true);
        const Shot above = captureFrame(engine, *member, worldFrame(1, false, place), target, true);
        const bool shared = renderer.lastDrawShared();
        const size_t soft = countWhere(above, [](const uint8_t* p) { return p[3] >= 120 && p[3] <= 136; });
        check.expect("alpha: a translucent object of a shared 3D world over empty space has alpha, not an invisible one", above.ok && shared && soft > 300, "pixels at alpha 0.5: " + std::to_string(soft));
        out["worldMemberHalfAlphaPixels"] = soft;
        renderer.resetWorlds();
    }

    {
        SceneRenderer& renderer = engine.sceneRenderer();
        Scene (*build)() = nullptr;
        for (const BuiltinSceneInfo& info : builtinScenes()) {
            if (std::string(info.name) == "Chrome Orbs Mesh") {
                build = info.build;
            }
        }
        if (build) {
            const auto timed = [&](bool transparent, float opacity) {
                ScenePlayer player("alpha timing", [transparent, opacity, build](const GltfLimits&) {
                    GltfResult result;
                    result.ok = true;
                    result.scene = build();
                    result.scene.background.transparent = transparent;
                    result.scene.background.opacity = opacity;
                    return result;
                });
                player.wait();
                return graphFrameMs(renderer, player, target, false);
            };
            const double solidMs = timed(false, 1.0f);
            const double transparentMs = timed(true, 1.0f);
            const double halfMs = timed(true, 0.5f);
            out["frameMs"] = {{"solid", solidMs}, {"transparent", transparentMs}, {"transparentWithSceneOpacity", halfMs}};
            check.expect("alpha: a transparent background and the scene opacity pass cost about the same as a solid one", transparentMs < solidMs * 1.5 + 1.0 && halfMs < transparentMs * 1.5 + 1.0, "solid " + number(solidMs) + " ms, transparent " + number(transparentMs) + " ms, with scene opacity " + number(halfMs) + " ms");
        }
    }
}

}

namespace {

const char* const kMovingVideo = "void mainImage(out vec4 c, in vec2 p) { vec2 uv = p / iResolution.xy; c = vec4(0.5 + 0.5 * sin(6.0 * uv.x + iTime * 3.0), 0.1 + 0.8 * uv.y, 0.5 + 0.5 * cos(5.0 * uv.y - iTime * 2.0), 1.0); }\n";

void setDataEnvironment(const std::string& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.c_str(), 1);
#endif
}

void clearDataEnvironment() {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", "");
#else
    unsetenv("NYREXVJ_DATA_DIR");
#endif
}

class TempData {
public:
    explicit TempData(const char* name) {
        const char* current = std::getenv("NYREXVJ_DATA_DIR");
        had_ = current != nullptr;
        if (had_) {
            previous_ = current;
        }
        root_ = fs::temp_directory_path() / name;
        std::error_code ec;
        fs::remove_all(root_, ec);
        fs::create_directories(root_ / "clips", ec);
        fs::create_directories(root_ / "shaders", ec);
        setDataEnvironment(root_.string());
    }
    ~TempData() {
        if (had_) {
            setDataEnvironment(previous_);
        } else {
            clearDataEnvironment();
        }
        std::error_code ec;
        fs::remove_all(root_, ec);
    }
    TempData(const TempData&) = delete;
    TempData& operator=(const TempData&) = delete;
    const fs::path& root() const { return root_; }

private:
    fs::path root_;
    std::string previous_;
    bool had_ = false;
};

struct OutputFrame {
    std::vector<unsigned char> pixels;
    int width = 0;
    int height = 0;
    bool ok = false;

    const unsigned char* at(int x, int y) const { return &pixels[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u]; }
    size_t count() const { return static_cast<size_t>(width) * static_cast<size_t>(height); }
};

constexpr int kEngineWidth = 320;
constexpr int kEngineHeight = 180;

OutputFrame renderShow(Engine& engine, const Composition& show, bool alpha, int frames) {
    OutputFrame frame;
    Engine::OfflineOptions options;
    options.width = kEngineWidth;
    options.height = kEngineHeight;
    options.alpha = alpha;
    options.startSeconds = 0.0;
    std::string error;
    if (!engine.beginOffline(show, options, error)) {
        logLine("Scene self test: the offline start failed: " + error);
        return frame;
    }
    engine.settleOffline(4);
    for (int i = 0; i < frames; ++i) {
        engine.setAudio(AudioFeatures{});
        engine.update(i == 0 ? 0.0 : 1.0 / 30.0);
        engine.render();
    }
    glFinish();
    frame.ok = engine.readOutput(frame.pixels, frame.width, frame.height) && frame.width == kEngineWidth && frame.height == kEngineHeight;
    engine.endOffline();
    return frame;
}

Composition makeShow(int video, int scene, float sceneOpacity) {
    Composition show;
    if (video >= 0) {
        show.layers[0].setCell(0, video);
        show.layers[0].activeColumn = 0;
    }
    if (scene >= 0) {
        show.layers[1].setCell(0, scene);
        show.layers[1].activeColumn = 0;
        show.layers[1].opacity = sceneOpacity;
    }
    return show;
}

struct EngineDeviation {
    double worst = 0.0;
    double mean = 0.0;
    int x = -1;
    int y = -1;
};

EngineDeviation compareFrames(const OutputFrame& frame, const std::vector<float>& reference, bool withAlpha) {
    EngineDeviation d;
    double sum = 0.0;
    size_t samples = 0;
    for (int y = 0; y < frame.height; ++y) {
        for (int x = 0; x < frame.width; ++x) {
            const unsigned char* p = frame.at(x, y);
            const float* r = &reference[(static_cast<size_t>(y) * static_cast<size_t>(frame.width) + static_cast<size_t>(x)) * 4u];
            for (size_t c = 0; c < (withAlpha ? 4u : 3u); ++c) {
                const double diff = std::fabs(static_cast<double>(p[c]) - static_cast<double>(r[c]));
                sum += diff;
                ++samples;
                if (diff > d.worst) {
                    d.worst = diff;
                    d.x = x;
                    d.y = y;
                }
            }
        }
    }
    d.mean = samples > 0 ? sum / static_cast<double>(samples) : 0.0;
    return d;
}

std::string describeResult(const EngineDeviation& d) {
    return "worst " + number(d.worst) + " at " + std::to_string(d.x) + "," + std::to_string(d.y) + ", mean " + number(d.mean);
}

std::vector<float> premultipliedFrame(const OutputFrame& frame) {
    std::vector<float> out(frame.count() * 4u);
    for (size_t i = 0; i < frame.count(); ++i) {
        const float alpha = static_cast<float>(frame.pixels[i * 4u + 3u]) / 255.0f;
        for (size_t c = 0; c < 3; ++c) {
            out[i * 4u + c] = static_cast<float>(frame.pixels[i * 4u + c]) * alpha;
        }
        out[i * 4u + 3u] = static_cast<float>(frame.pixels[i * 4u + 3u]);
    }
    return out;
}

std::vector<float> overVideo(const OutputFrame& foreground, const OutputFrame& background, float opacity) {
    std::vector<float> out(foreground.count() * 4u);
    for (size_t i = 0; i < foreground.count(); ++i) {
        const float alpha = static_cast<float>(foreground.pixels[i * 4u + 3u]) / 255.0f;
        const float weight = alpha * opacity;
        for (size_t c = 0; c < 3; ++c) {
            out[i * 4u + c] = static_cast<float>(foreground.pixels[i * 4u + c]) * weight + static_cast<float>(background.pixels[i * 4u + c]) * (1.0f - weight);
        }
        out[i * 4u + 3u] = 255.0f * weight + static_cast<float>(background.pixels[i * 4u + 3u]) * (1.0f - weight);
    }
    return out;
}

double meanFrameDifference(const OutputFrame& a, const OutputFrame& b) {
    if (a.pixels.size() != b.pixels.size() || a.pixels.empty()) {
        return 255.0;
    }
    double sum = 0.0;
    for (size_t i = 0; i < a.pixels.size(); ++i) {
        sum += std::abs(static_cast<int>(a.pixels[i]) - static_cast<int>(b.pixels[i]));
    }
    return sum / static_cast<double>(a.pixels.size());
}

void runAlphaEngineChecks(Engine& engine, Checker& check, json& report) {
    json& out = report["alphaEngine"];
    const Composition saved = engine.comp;
    int sceneClip = -1;
    int videoClip = -1;
    int solidClip = -1;
    {
        TempData data("nyrexvj_alpha3d_selftest");
        ScenePack pack;
        pack.doc = quadDoc({makeQuad({-0.3f, 0.0f, 0.0f}, {0.1f, 0.8f, 0.2f}), makeQuad({0.3f, 0.1f, 0.4f}, {0.9f, 0.15f, 0.1f}, 0.5f)}, true);
        std::string error;
        bool wrote = writeScenePackFile(data.root() / "clips" / "alpha_fg.nyxclip", pack, error);
        ScenePack halfPack = pack;
        halfPack.doc.background.opacity = 0.5f;
        wrote = wrote && writeScenePackFile(data.root() / "clips" / "alpha_fg_half.nyxclip", halfPack, error);
        ScenePack solidPack = pack;
        solidPack.doc = quadDoc({makeQuad({-0.3f, 0.0f, 0.0f}, {0.1f, 0.8f, 0.2f}), makeQuad({0.3f, 0.1f, 0.4f}, {0.9f, 0.15f, 0.1f}, 0.5f)}, false);
        wrote = wrote && writeScenePackFile(data.root() / "clips" / "alpha_fg_solid.nyxclip", solidPack, error);
        {
            std::ofstream shader(data.root() / "shaders" / "alpha_bg.glsl", std::ios::binary | std::ios::trunc);
            shader << kMovingVideo;
        }
        rescanLibrary();
        engine.syncLibrary();
        sceneClip = clipIndexByName(packClipName("alpha_fg"));
        const int halfClip = clipIndexByName(packClipName("alpha_fg_half"));
        solidClip = clipIndexByName(packClipName("alpha_fg_solid"));
        videoClip = clipIndexByName(shaderClipName("alpha_bg"));
        check.expect("alpha engine: the scene packs with a transparent background and the moving video clip are in the library", wrote && sceneClip >= 0 && halfClip >= 0 && videoClip >= 0, "packs " + std::string(wrote ? "written" : error) + ", scene clips " + std::to_string(sceneClip) + "/" + std::to_string(halfClip) + ", video clip " + std::to_string(videoClip));
        if (wrote && sceneClip >= 0 && videoClip >= 0) {
            const OutputFrame fg = renderShow(engine, makeShow(-1, sceneClip, 1.0f), true, 3);
            const OutputFrame fgLive = renderShow(engine, makeShow(-1, sceneClip, 1.0f), false, 3);
            if (fg.ok) {
                const unsigned char* corner = fg.at(2, 2);
                size_t empty = 0;
                size_t solid = 0;
                size_t half = 0;
                size_t stray = 0;
                for (size_t i = 0; i < fg.count(); ++i) {
                    const unsigned char* p = &fg.pixels[i * 4u];
                    empty += p[3] == 0 ? 1 : 0;
                    solid += p[3] >= 253 ? 1 : 0;
                    half += p[3] >= 120 && p[3] <= 136 ? 1 : 0;
                    stray += p[3] == 0 && (p[0] != 0 || p[1] != 0 || p[2] != 0) ? 1 : 0;
                }
                check.expect("alpha engine: the export of a 3D layer with a transparent background has alpha 0 outside, 255 on the opaque object and about 128 on the translucent one", corner[3] == 0 && stray == 0 && empty * 5 > fg.count() && solid > 500 && half > 300, "corner alpha " + std::to_string(corner[3]) + ", empty " + std::to_string(empty) + ", opaque " + std::to_string(solid) + ", half " + std::to_string(half) + ", colour without alpha " + std::to_string(stray));
                out["export"] = {{"empty", empty}, {"opaque", solid}, {"half", half}, {"colourWithoutAlpha", stray}, {"pixels", fg.count()}};

                const auto straightAgainst = [&](const OutputFrame& scaled, float factor, size_t& compared) {
                    double worstColour = 0.0;
                    double worstAlpha = 0.0;
                    compared = 0;
                    for (size_t i = 0; i < fg.count(); ++i) {
                        const unsigned char* base = &fg.pixels[i * 4u];
                        const unsigned char* other = &scaled.pixels[i * 4u];
                        if (base[3] < 120) {
                            continue;
                        }
                        ++compared;
                        worstAlpha = std::max(worstAlpha, std::fabs(static_cast<double>(other[3]) - static_cast<double>(base[3]) * static_cast<double>(factor)));
                        for (size_t c = 0; c < 3; ++c) {
                            worstColour = std::max(worstColour, std::fabs(static_cast<double>(other[c]) - static_cast<double>(base[c])));
                        }
                    }
                    return std::array<double, 2>{worstColour, worstAlpha};
                };
                const OutputFrame layerHalf = renderShow(engine, makeShow(-1, sceneClip, 0.5f), true, 3);
                const OutputFrame sceneHalf = renderShow(engine, makeShow(-1, halfClip, 1.0f), true, 3);
                size_t comparedLayer = 0;
                size_t comparedScene = 0;
                const std::array<double, 2> layerDrift = layerHalf.ok ? straightAgainst(layerHalf, 0.5f, comparedLayer) : std::array<double, 2>{255.0, 255.0};
                const std::array<double, 2> sceneDrift = sceneHalf.ok ? straightAgainst(sceneHalf, 0.5f, comparedScene) : std::array<double, 2>{255.0, 255.0};
                check.expect("alpha engine: a layer at opacity 0.5 exports half the alpha and the same straight colour (no dark edge from the compositor)", layerHalf.ok && comparedLayer > 5000 && layerDrift[0] <= 6.0 && layerDrift[1] <= 1.5, "colour drift " + number(layerDrift[0]) + ", alpha drift " + number(layerDrift[1]) + " over " + std::to_string(comparedLayer) + " pixels");
                check.expect("alpha engine: a scene pack with scene opacity 0.5 exports half the alpha and the same straight colour", halfClip >= 0 && sceneHalf.ok && comparedScene > 5000 && sceneDrift[0] <= 6.0 && sceneDrift[1] <= 1.5, "colour drift " + number(sceneDrift[0]) + ", alpha drift " + number(sceneDrift[1]) + " over " + std::to_string(comparedScene) + " pixels");
                out["opacityExport"] = {{"layerColourDrift", layerDrift[0]}, {"layerAlphaDrift", layerDrift[1]}, {"sceneColourDrift", sceneDrift[0]}, {"sceneAlphaDrift", sceneDrift[1]}};
            } else {
                check.expect("alpha engine: the export of a 3D layer renders", false, "no picture");
            }
            if (fg.ok && fgLive.ok) {
                const EngineDeviation live = compareFrames(fgLive, premultipliedFrame(fg), false);
                size_t notOpaque = 0;
                for (size_t i = 0; i < fgLive.count(); ++i) {
                    notOpaque += fgLive.pixels[i * 4u + 3u] != 255 ? 1 : 0;
                }
                check.expect("alpha engine: the live output shows the scene over black without a halo (the premultiplied picture of the export) and stays opaque", live.worst <= 2.0 && notOpaque == 0, describeResult(live) + ", pixels not opaque " + std::to_string(notOpaque));
                out["liveOverBlack"] = {{"worst", live.worst}, {"notOpaque", notOpaque}};
            }

            if (fg.ok) {
                std::vector<OutputFrame> backgrounds;
                for (const int frames : {2, 30}) {
                    const OutputFrame bg = renderShow(engine, makeShow(videoClip, -1, 1.0f), true, frames);
                    backgrounds.push_back(bg);
                    for (const float opacity : {0.0f, 0.5f, 1.0f}) {
                        const OutputFrame comp = renderShow(engine, makeShow(videoClip, sceneClip, opacity), true, frames);
                        if (!bg.ok || !comp.ok) {
                            check.expect("alpha engine: 3D over the moving video at opacity " + number(opacity) + " after " + std::to_string(frames) + " frames renders", false, "no picture");
                            continue;
                        }
                        const EngineDeviation d = compareFrames(comp, overVideo(fg, bg, opacity), false);
                        size_t notOpaque = 0;
                        for (size_t i = 0; i < comp.count(); ++i) {
                            notOpaque += comp.pixels[i * 4u + 3u] < 253 ? 1 : 0;
                        }
                        check.expect("alpha engine: 3D over the moving video at opacity " + number(opacity) + " after " + std::to_string(frames) + " frames equals foreground times alpha plus video times the rest", d.worst <= 3.0 && notOpaque == 0, describeResult(d) + ", pixels below alpha 253 " + std::to_string(notOpaque));
                        out["overVideo"][std::to_string(frames)][number(opacity)] = {{"worst", d.worst}, {"mean", d.mean}};
                        if (frames == 30 && opacity == 0.5f) {
                            const OutputFrame normal = renderShow(engine, makeShow(videoClip, sceneClip, opacity), false, frames);
                            const double differs = meanFrameDifference(normal, comp);
                            check.expect("alpha engine: the live output and the export agree on a picture that is opaque anyway", normal.ok && differs < 0.01, "mean difference " + number(differs));
                        }
                    }
                }
                const double moved = backgrounds.size() == 2 ? meanFrameDifference(backgrounds[0], backgrounds[1]) : 0.0;
                check.expect("alpha engine: the video layer moves between the two test frames", moved > 5.0, "mean difference " + number(moved));
                out["videoMovement"] = moved;
            }

            if (fg.ok) {
                const auto effects = [&]() {
                    std::vector<int> list;
                    for (size_t i = 0; i < effectLibrary().size(); ++i) {
                        const EffectDef& def = effectLibrary()[i];
                        if (!def.name.empty() && def.error.empty() && !def.isPlugin) {
                            list.push_back(static_cast<int>(i));
                        }
                    }
                    return list;
                }();
                size_t baseEmpty = 0;
                size_t baseSolid = 0;
                for (size_t i = 0; i < fg.count(); ++i) {
                    baseEmpty += fg.pixels[i * 4u + 3u] == 0 ? 1 : 0;
                    baseSolid += fg.pixels[i * 4u + 3u] == 255 ? 1 : 0;
                }
                json audit = json::object();
                std::vector<std::string> keeps;
                std::vector<std::string> fills;
                std::vector<std::string> eats;
                std::vector<std::string> both;
                std::vector<std::pair<std::string, double>> againstBlack;
                std::vector<std::string> colourAtZero;
                for (const int index : effects) {
                    Composition show = makeShow(-1, sceneClip, 1.0f);
                    setEffect(show.layers[1].fx[0], index);
                    const OutputFrame result = renderShow(engine, show, true, 6);
                    if (!result.ok) {
                        continue;
                    }
                    size_t filled = 0;
                    size_t eaten = 0;
                    size_t colourWithoutAlpha = 0;
                    for (size_t i = 0; i < fg.count(); ++i) {
                        const unsigned char was = fg.pixels[i * 4u + 3u];
                        const unsigned char now = result.pixels[i * 4u + 3u];
                        filled += was == 0 && now > 8 ? 1 : 0;
                        eaten += was == 255 && now < 247 ? 1 : 0;
                        const unsigned char brightest = std::max(result.pixels[i * 4u], std::max(result.pixels[i * 4u + 1u], result.pixels[i * 4u + 2u]));
                        colourWithoutAlpha += now == 0 && brightest > 16 ? 1 : 0;
                    }
                    double premultipliedWorstMean = -1.0;
                    static const char* const kAddsOwnPicture[] = {"Shockwave", "Crystal Tunnel", "Sphere Map", "VHS", "Prism Glass", "Frosted Glass", "Crystal Facets", "Mandala Fold", "Shatter", "Image Terrain", "Kaleido Neon", "Chrome Liquid"};
                    bool addsOwnPicture = false;
                    for (const char* own : kAddsOwnPicture) {
                        addsOwnPicture = addsOwnPicture || effectLibrary()[static_cast<size_t>(index)].name == own;
                    }
                    if (solidClip >= 0 && !addsOwnPicture && effectLibrary()[static_cast<size_t>(index)].alphaKind == kEffectAlphaBody) {
                        Composition black = makeShow(-1, solidClip, 1.0f);
                        setEffect(black.layers[1].fx[0], index);
                        const OutputFrame overBlack = renderShow(engine, black, false, 6);
                        if (overBlack.ok && overBlack.count() == result.count()) {
                            double sum = 0.0;
                            for (size_t i = 0; i < result.count(); ++i) {
                                const double a = result.pixels[i * 4u + 3u] / 255.0;
                                for (size_t c = 0; c < 3; ++c) {
                                    sum += std::abs(result.pixels[i * 4u + c] * a - overBlack.pixels[i * 4u + c]);
                                }
                            }
                            premultipliedWorstMean = sum / static_cast<double>(result.count() * 3u);
                        }
                    }
                    unsigned long long opaqueHash = 0;
                    if (videoClip >= 0) {
                        Composition opaque = makeShow(videoClip, -1, 1.0f);
                        setEffect(opaque.layers[0].fx[0], index);
                        const OutputFrame solid = renderShow(engine, opaque, false, 6);
                        if (solid.ok) {
                            opaqueHash = 1469598103934665603ull;
                            for (size_t i = 0; i < solid.count() * 4u; ++i) {
                                opaqueHash = (opaqueHash ^ solid.pixels[i]) * 1099511628211ull;
                            }
                        }
                    }
                    const double filledShare = baseEmpty > 0 ? static_cast<double>(filled) / static_cast<double>(baseEmpty) : 0.0;
                    const double eatenShare = baseSolid > 0 ? static_cast<double>(eaten) / static_cast<double>(baseSolid) : 0.0;
                    const std::string& name = effectLibrary()[static_cast<size_t>(index)].name;
                    char hashText[17];
                    std::snprintf(hashText, sizeof(hashText), "%016llx", opaqueHash);
                    audit[name] = {{"filled", filledShare}, {"eaten", eatenShare}, {"colourWithoutAlpha", colourWithoutAlpha}, {"opaqueHash", hashText}, {"alphaKind", effectLibrary()[static_cast<size_t>(index)].alphaKind}};
                    if (premultipliedWorstMean >= 0.0) {
                        audit[name]["againstBlackMean"] = premultipliedWorstMean;
                        againstBlack.push_back({name, premultipliedWorstMean});
                    }
                    if (effectLibrary()[static_cast<size_t>(index)].alphaKind != kEffectAlphaLegacy && colourWithoutAlpha > 0) {
                        colourAtZero.push_back(name);
                    }
                    const bool fillsAlpha = filledShare >= 0.02;
                    const bool eatsAlpha = eatenShare >= 0.02;
                    (fillsAlpha && eatsAlpha ? both : (fillsAlpha ? fills : (eatsAlpha ? eats : keeps))).push_back(name);
                }
                const size_t measured = keeps.size() + fills.size() + eats.size() + both.size();
                const auto listed = [](const std::vector<std::string>& names, const char* name) { return std::find(names.begin(), names.end(), name) != names.end(); };
                check.expect("alpha engine: the effect audit measured every effect on a 3D layer with a transparent background and tells effects that keep alpha from effects that fill it", measured > 20 && measured == effects.size() && baseEmpty > 1000 && baseSolid > 500 && listed(keeps, "Posterize") && listed(keeps, "Invert") && listed(fills, "Glow"), "measured " + std::to_string(measured) + " of " + std::to_string(effects.size()) + ", picture without effect: empty " + std::to_string(baseEmpty) + ", opaque " + std::to_string(baseSolid));
                double worstAgainstBlack = 0.0;
                std::string worstName;
                for (const auto& item : againstBlack) {
                    if (item.second > worstAgainstBlack) {
                        worstAgainstBlack = item.second;
                        worstName = item.first;
                    }
                }
                check.expect("alpha engine: no alpha aware effect paints colour where its alpha is 0", colourAtZero.empty(), colourAtZero.empty() ? std::string("none") : colourAtZero.front() + " and " + std::to_string(colourAtZero.size() - 1) + " more");
                check.expect("alpha engine: every spatial effect that adds no picture of its own gives on a transparent 3D layer the same premultiplied colour as on the same scene over black, within 0.5 of 255 on average", againstBlack.size() >= 30 && worstAgainstBlack <= 0.5, std::to_string(againstBlack.size()) + " effects, worst mean " + number(worstAgainstBlack) + " (" + worstName + ")");
                out["effectAudit"]["againstBlackWorst"] = {{"effect", worstName}, {"mean", worstAgainstBlack}};
                out["effectAudit"]["measured"] = measured;
                out["effectAudit"]["keepAlpha"] = keeps;
                out["effectAudit"]["fillTransparentArea"] = fills;
                out["effectAudit"]["makeObjectTransparent"] = eats;
                out["effectAudit"]["both"] = both;
                out["effectAudit"]["values"] = audit;
            }

            {
                json particleOut = json::array();
                size_t drawn = 0;
                size_t expected = 0;
                for (const std::vector<particles::Preset>* list : {&particles::builtinPresets(), &particles::gpuPresets()}) {
                    for (const particles::Preset& preset : *list) {
                        const int clip = clipIndexByName(particleClipName(preset.name));
                        if (clip < 0) {
                            continue;
                        }
                        ++expected;
                        const OutputFrame frame = renderShow(engine, makeShow(-1, clip, 1.0f), true, 30);
                        if (!frame.ok) {
                            continue;
                        }
                        ++drawn;
                        size_t empty = 0;
                        size_t solid = 0;
                        size_t partial = 0;
                        for (size_t i = 0; i < frame.count(); ++i) {
                            const unsigned char a = frame.pixels[i * 4u + 3u];
                            empty += a == 0 ? 1 : 0;
                            solid += a == 255 ? 1 : 0;
                            partial += a > 0 && a < 255 ? 1 : 0;
                        }
                        particleOut.push_back({{"name", preset.name}, {"transparent", empty}, {"opaque", solid}, {"partial", partial}});
                    }
                }
                check.expect("alpha engine: every particle clip renders in the export so its alpha could be measured", expected > 0 && drawn == expected, "drawn " + std::to_string(drawn) + " of " + std::to_string(expected));
                out["particles"] = particleOut;
            }
        }
    }
    engine.comp = saved;
    rescanLibrary();
    engine.syncLibrary();
}

}

namespace {

SceneDoc withTranslucency(SceneDoc doc, TranslucentOrder order) {
    doc.translucency = order;
    return doc;
}

struct Placed {
    Shot shot;
    std::vector<float> depth;
    DrawReport report;
    std::vector<Vec3> centre;
};

Placed shootPlaced(Engine& engine, const SceneDoc& doc, RenderTarget& target, float distance = 1.0f, bool solid = false, std::function<void(Scene&)> tweak = nullptr) {
    Placed placed;
    auto player = alphaPlayer(doc, "translucency scene", std::move(tweak));
    SceneFrame frame;
    frame.time = 0.0f;
    frame.beat = 0.0;
    frame.editDistance = distance;
    frame.solidBackground = solid;
    placed.shot = captureFrame(engine, *player, frame, target);
    placed.report = engine.sceneRenderer().lastDraw();
    if (player->state() == SceneState::Ready) {
        const SceneEval eval = evaluateSceneFull(player->scene(), -1, 0.0f, nullptr);
        for (const SceneInstance& instance : eval.instances) {
            const Vec3 centre = transformPoint(instance.world, Vec3{0.0f, 0.0f, 0.0f});
            placed.centre.push_back(centre);
            placed.depth.push_back(dot(centre - placed.report.eye, placed.report.axis));
        }
    }
    return placed;
}

ReferenceImage weightedReference(const std::vector<const Shot*>& layers, const std::vector<float>& opacity, const std::vector<float>& depth, float nearPlane, float farPlane, bool ordered, const std::array<float, 3>* background) {
    const size_t count = static_cast<size_t>(kSize) * static_cast<size_t>(kSize);
    ReferenceImage out(count * 4u, 0.0f);
    for (size_t i = 0; i < count; ++i) {
        std::vector<WeightedFragment> fragments;
        for (size_t l = 0; l < layers.size(); ++l) {
            const uint8_t* p = &layers[l]->pixels[i * 4u];
            if (p[3] < 128) {
                continue;
            }
            WeightedFragment fragment;
            fragment.colour = {static_cast<float>(p[0]) / 255.0f, static_cast<float>(p[1]) / 255.0f, static_cast<float>(p[2]) / 255.0f};
            fragment.alpha = opacity[l];
            fragment.eyeDepth = depth[l];
            fragments.push_back(fragment);
        }
        const WeightedResult result = ordered ? resolveOrdered(fragments) : resolveWeighted(fragments, nearPlane, farPlane);
        float value[4];
        for (size_t c = 0; c < 3; ++c) {
            const float base = background ? std::round(std::clamp((*background)[c], 0.0f, 1.0f) * 255.0f) : 0.0f;
            value[c] = result.colour[c] * 255.0f * result.coverage + base * (1.0f - result.coverage);
        }
        value[3] = background ? 255.0f : result.coverage * 255.0f;
        for (size_t c = 0; c < 4; ++c) {
            out[i * 4u + c] = value[c];
        }
    }
    return out;
}

void runTranslucencyChecks(Engine& engine, RenderTarget& target, Checker& check, json& report) {
    json& out = report["translucency"];
    const std::array<float, 3> red{0.9f, 0.15f, 0.1f};
    const std::array<float, 3> green{0.1f, 0.8f, 0.2f};
    const std::array<float, 3> blue{0.15f, 0.25f, 0.9f};
    const std::array<float, 3> white{1.0f, 1.0f, 1.0f};
    SceneRenderer& renderer = engine.sceneRenderer();

    check.expect("translucency: no weighted blending targets exist before a scene asks for them", renderer.weightedBytes() == 0, "bytes " + std::to_string(renderer.weightedBytes()));
    {
        const Placed plain = shootPlaced(engine, quadDoc({makeQuad({0.25f, 0.0f, -0.4f}, red, 0.4f), makeQuad({-0.25f, 0.0f, 0.4f}, green, 0.5f)}, true), target);
        check.expect("translucency: a scene without the key sorts per object as before and says so", plain.shot.ok && plain.report.requested == TranslucentOrder::Sorted && plain.report.used == TranslucentOrder::Sorted && plain.report.translucent == 2, "requested " + std::string(translucentOrderKey(plain.report.requested)) + ", used " + translucentOrderKey(plain.report.used) + ", translucent " + std::to_string(plain.report.translucent));
    }

    const std::vector<QuadSpec> crossing = {makeQuad({0.0f, 0.0f, 0.0f}, red, 0.5f, 35.0f), makeQuad({0.0f, 0.0f, 0.0f}, green, 0.5f, -35.0f)};
    const std::vector<QuadSpec> crossingReversed = {crossing[1], crossing[0]};
    {
        const Shot sortedForward = shoot(engine, withTranslucency(quadDoc(crossing, true), TranslucentOrder::Sorted), target);
        const Shot sortedBackward = shoot(engine, withTranslucency(quadDoc(crossingReversed, true), TranslucentOrder::Sorted), target);
        const Shot stableForward = shoot(engine, withTranslucency(quadDoc(crossing, true), TranslucentOrder::Stable), target);
        const Shot stableBackward = shoot(engine, withTranslucency(quadDoc(crossingReversed, true), TranslucentOrder::Stable), target);
        const int sortedDifference = largestDifference(sortedForward, sortedBackward, true);
        const int stableDifference = largestDifference(stableForward, stableBackward, true);
        check.expect("translucency: two crossing planes at the same distance depend on the list order in the sorted mode (the old tie)", sortedForward.ok && sortedBackward.ok && sortedDifference > 8, "largest difference " + std::to_string(sortedDifference));
        check.expect("translucency: the stable order draws the same picture for both list orders", stableForward.ok && stableBackward.ok && stableDifference == 0, "largest difference " + std::to_string(stableDifference));
        const Shot isoFirst = shoot(engine, quadDoc(isolating(crossing, 0), true), target);
        const Shot isoSecond = shoot(engine, quadDoc(isolating(crossing, 1), true), target);
        const ReferenceImage firstOnTop = overReference({&isoSecond, &isoFirst}, {0.5f, 0.5f}, nullptr);
        const ReferenceImage secondOnTop = overReference({&isoFirst, &isoSecond}, {0.5f, 0.5f}, nullptr);
        const auto overlap = [&](int x, int y) { return pixelOf(isoFirst, x, y).a == 255 && pixelOf(isoSecond, x, y).a == 255; };
        const PixelDeviation toFirst = deviation(stableForward, firstOnTop, true, overlap);
        const PixelDeviation toSecond = deviation(stableForward, secondOnTop, true, overlap);
        check.expect("translucency: the stable order is one of the two fixed orders on the whole overlap (a valid over order, not a blend of both)", toFirst.pixels > 400 && (toFirst.worst <= 3.0 || toSecond.worst <= 3.0), "first on top " + describeResult(toFirst) + "; second on top " + describeResult(toSecond));
        out["crossing"] = {{"sortedListOrderDifference", sortedDifference}, {"stableListOrderDifference", stableDifference}, {"overlapPixels", toFirst.pixels}, {"stableToFirstOnTopWorst", toFirst.worst}, {"stableToSecondOnTopWorst", toSecond.worst}};
    }

    {
        const std::vector<QuadSpec> three = {makeQuad({0.25f, 0.0f, -0.4f}, red, 0.4f), makeQuad({0.0f, 0.1f, 0.0f}, green, 0.5f), makeQuad({-0.25f, 0.0f, 0.4f}, blue, 0.6f)};
        std::vector<size_t> permutation = {0, 1, 2};
        Shot first;
        int worstStable = 0;
        int worstWeighted = 0;
        int permutations = 0;
        Shot firstWeighted;
        do {
            std::vector<QuadSpec> listed;
            for (const size_t i : permutation) {
                listed.push_back(three[i]);
            }
            const Shot stable = shoot(engine, withTranslucency(quadDoc(listed, true), TranslucentOrder::Stable), target);
            const Shot weighted = shoot(engine, withTranslucency(quadDoc(listed, true), TranslucentOrder::Weighted), target);
            if (permutations == 0) {
                first = stable;
                firstWeighted = weighted;
            }
            worstStable = std::max(worstStable, largestDifference(first, stable, true));
            worstWeighted = std::max(worstWeighted, largestDifference(firstWeighted, weighted, true));
            ++permutations;
        } while (std::next_permutation(permutation.begin(), permutation.end()));
        check.expect("translucency: three planes at three distances give one picture in all six list orders (stable order)", permutations == 6 && first.ok && worstStable == 0, "largest difference " + std::to_string(worstStable));
        check.expect("translucency: weighted blending gives one picture in all six list orders (to the rounding of 16 bit adds)", permutations == 6 && firstWeighted.ok && worstWeighted <= 2, "largest difference " + std::to_string(worstWeighted));
        out["listOrders"] = {{"permutations", permutations}, {"stableLargestDifference", worstStable}, {"weightedLargestDifference", worstWeighted}};
    }

    if (!renderer.weightedAvailable()) {
        check.expect("translucency: weighted blending is available on this renderer (float render targets)", false, "the renderer reported that the targets are not available");
    } else {
        const std::vector<QuadSpec> specs = {makeQuad({0.25f, 0.0f, -0.4f}, red, 0.4f), makeQuad({0.0f, 0.1f, 0.0f}, green, 0.5f), makeQuad({-0.25f, 0.0f, 0.4f}, blue, 0.6f)};
        std::vector<Shot> isolated;
        for (size_t i = 0; i < specs.size(); ++i) {
            isolated.push_back(shoot(engine, quadDoc(isolating(specs, i), true), target));
        }
        const std::vector<const Shot*> layers = {&isolated[0], &isolated[1], &isolated[2]};
        const std::vector<float> opacity = {0.4f, 0.5f, 0.6f};
        const Placed weighted = shootPlaced(engine, withTranslucency(quadDoc(specs, true), TranslucentOrder::Weighted), target);
        check.expect("translucency: a scene with the weighted key draws with weighted blending", weighted.shot.ok && weighted.report.used == TranslucentOrder::Weighted && weighted.depth.size() == specs.size(), "used " + std::string(translucentOrderKey(weighted.report.used)) + ", instances " + std::to_string(weighted.depth.size()));
        if (weighted.depth.size() == specs.size()) {
            const ReferenceImage cpu = weightedReference(layers, opacity, weighted.depth, weighted.report.nearPlane, weighted.report.farPlane, false, nullptr);
            const ReferenceImage exact = weightedReference(layers, opacity, weighted.depth, weighted.report.nearPlane, weighted.report.farPlane, true, nullptr);
            const PixelDeviation toCpu = deviation(weighted.shot, cpu, true);
            const PixelDeviation toExact = deviation(weighted.shot, exact, true);
            const Shot sorted = shoot(engine, quadDoc(specs, true), target);
            const PixelDeviation sortedToExact = deviation(sorted, exact, true);
            size_t overlaps = 0;
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    int covering = 0;
                    for (const Shot* layer : layers) {
                        covering += pixelOf(*layer, x, y).a == 255 ? 1 : 0;
                    }
                    overlaps += covering >= 2 ? 1 : 0;
                }
            }
            check.expect("translucency: the weighted picture matches the CPU formula (colour and alpha, three planes, up to three layers per pixel)", toCpu.worst <= 3.0 && overlaps > 1000, describeResult(toCpu) + ", pixels with two or more layers " + std::to_string(overlaps));
            check.expect("translucency: the weighted picture stays close to the exact depth order where layers overlap (an approximation, measured)", toExact.mean < 8.0 && sortedToExact.worst <= 3.0, "weighted against exact: " + describeResult(toExact) + "; the sorted picture against exact: " + describeResult(sortedToExact));
            out["weightedAgainstCpu"] = {{"worst", toCpu.worst}, {"mean", toCpu.mean}, {"overlapPixels", overlaps}};
            out["weightedAgainstExact"] = {{"worst", toExact.worst}, {"mean", toExact.mean}, {"sortedWorst", sortedToExact.worst}, {"sortedMean", sortedToExact.mean}};
            out["depthRange"] = {{"near", weighted.report.nearPlane}, {"far", weighted.report.farPlane}, {"eyeDepths", weighted.depth}};
        }

        const std::vector<QuadSpec> crossSpecs = crossing;
        const Shot crossForward = shoot(engine, withTranslucency(quadDoc(crossSpecs, true), TranslucentOrder::Weighted), target);
        const Shot crossBackward = shoot(engine, withTranslucency(quadDoc(crossingReversed, true), TranslucentOrder::Weighted), target);
        const int crossDifference = largestDifference(crossForward, crossBackward, true);
        check.expect("translucency: two crossing planes give the same weighted picture in both list orders", crossForward.ok && crossBackward.ok && crossDifference <= 2, "largest difference " + std::to_string(crossDifference));
        out["crossing"]["weightedListOrderDifference"] = crossDifference;

        {
            const std::vector<QuadSpec> opaqueFront = {makeQuad({0.1f, 0.0f, 0.5f}, green, 1.0f), makeQuad({-0.1f, 0.0f, -0.4f}, red, 0.5f)};
            const Shot isoGreen = shoot(engine, quadDoc(isolating(opaqueFront, 0), true), target);
            const Shot front = shoot(engine, withTranslucency(quadDoc(opaqueFront, true), TranslucentOrder::Weighted), target);
            const PixelDeviation hidden = deviation(front, overReference({&isoGreen}, {1.0f}, nullptr), true, [&](int x, int y) { return pixelOf(isoGreen, x, y).a == 255; });
            check.expect("translucency: an opaque plane in front hides a weighted translucent plane behind it", front.ok && hidden.pixels > 2000 && hidden.worst <= 1.0, describeResult(hidden));
            const std::vector<QuadSpec> opaqueBack = {makeQuad({0.1f, 0.0f, -0.5f}, green, 1.0f), makeQuad({-0.1f, 0.0f, 0.4f}, red, 0.5f)};
            const Shot isoBack = shoot(engine, quadDoc(isolating(opaqueBack, 0), true), target);
            const Shot isoRed = shoot(engine, quadDoc(isolating(opaqueBack, 1), true), target);
            const Shot behind = shoot(engine, withTranslucency(quadDoc(opaqueBack, true), TranslucentOrder::Weighted), target);
            const PixelDeviation shows = deviation(behind, overReference({&isoBack, &isoRed}, {1.0f, 0.5f}, nullptr), true);
            check.expect("translucency: a weighted translucent plane in front of an opaque one mixes with it like the sorted picture", behind.ok && shows.worst <= 3.0, describeResult(shows));
            out["opaque"] = {{"frontWorst", hidden.worst}, {"behindWorst", shows.worst}};
        }

        {
            const std::array<float, 3> key{0.3f, 0.5f, 0.2f};
            const std::vector<QuadSpec> specsKey = {makeQuad({0.25f, 0.0f, -0.4f}, red, 0.4f), makeQuad({-0.25f, 0.0f, 0.4f}, blue, 0.6f)};
            std::vector<Shot> iso;
            for (size_t i = 0; i < specsKey.size(); ++i) {
                iso.push_back(shoot(engine, quadDoc(isolating(specsKey, i), true), target));
            }
            const Placed solidPicture = shootPlaced(engine, withTranslucency(quadDoc(specsKey, false, key), TranslucentOrder::Weighted), target);
            if (solidPicture.depth.size() == specsKey.size()) {
                const ReferenceImage cpu = weightedReference({&iso[0], &iso[1]}, {0.4f, 0.6f}, solidPicture.depth, solidPicture.report.nearPlane, solidPicture.report.farPlane, false, &key);
                const PixelDeviation overKey = deviation(solidPicture.shot, cpu, true);
                check.expect("translucency: weighted blending over a background colour matches the CPU formula and keeps alpha at 255", solidPicture.report.used == TranslucentOrder::Weighted && overKey.worst <= 3.0, describeResult(overKey));
                out["overBackground"] = {{"worst", overKey.worst}, {"mean", overKey.mean}};
            } else {
                check.expect("translucency: weighted blending over a background colour matches the CPU formula and keeps alpha at 255", false, "no depths");
            }
        }

        {
            check.expect("translucency: the weighted targets exist for the surface that used them and take 10 bytes per pixel", renderer.weightedBytes() == static_cast<size_t>(kSize) * kSize * 10u, "bytes " + std::to_string(renderer.weightedBytes()));
            renderer.allowWeighted(false);
            const SceneDoc doc = quadDoc({makeQuad({0.25f, 0.0f, -0.4f}, red, 0.4f), makeQuad({-0.25f, 0.0f, 0.4f}, blue, 0.6f)}, true);
            const Placed fallback = shootPlaced(engine, withTranslucency(doc, TranslucentOrder::Weighted), target);
            const Shot stable = shoot(engine, withTranslucency(doc, TranslucentOrder::Stable), target);
            renderer.allowWeighted(true);
            check.expect("translucency: when the float targets are refused the scene falls back to the stable order and says so", fallback.report.requested == TranslucentOrder::Weighted && fallback.report.used == TranslucentOrder::Stable && largestDifference(fallback.shot, stable, true) == 0, "used " + std::string(translucentOrderKey(fallback.report.used)) + ", difference to the stable picture " + std::to_string(largestDifference(fallback.shot, stable, true)));
        }
    }

    {
        const std::array<float, 3> distances{0.4f, 1.0f, 3.0f};
        const std::array<float, 7> gaps{0.00001f, 0.00004f, 0.0005f, 0.002f, 0.008f, 0.03f, 0.1f};
        json table = json::array();
        bool resolved = true;
        bool sensitive = false;
        double smallestClean = 1e9;
        for (const float distance : distances) {
            for (const float gap : gaps) {
                const std::vector<QuadSpec> pair = {makeQuad({0.0f, 0.0f, -0.5f * gap}, red), makeQuad({0.0f, 0.0f, 0.5f * gap}, green)};
                const Placed placed = shootPlaced(engine, quadDoc(pair, true), target, distance);
                if (!placed.shot.ok || placed.depth.size() != 2) {
                    resolved = false;
                    continue;
                }
                SpatialLens lens;
                lens.nearPlane = placed.report.nearPlane;
                lens.farPlane = placed.report.farPlane;
                const double eyeDepth = std::max(static_cast<double>(placed.depth[0]), static_cast<double>(placed.depth[1]));
                const double step = static_cast<double>(depthResolution(lens, static_cast<float>(eyeDepth), kStageDepthBits));
                const double worldGap = std::fabs(static_cast<double>(placed.depth[0]) - static_cast<double>(placed.depth[1]));
                const double steps = step > 0.0 ? worldGap / step : 1e9;
                const Shot nearOnly = shootPlaced(engine, quadDoc(isolating(pair, 1), true), target, distance).shot;
                size_t covered = 0;
                size_t leaked = 0;
                for (int y = 0; y < kSize; ++y) {
                    for (int x = 0; x < kSize; ++x) {
                        if (pixelOf(nearOnly, x, y).a != 255) {
                            continue;
                        }
                        ++covered;
                        const Pixel4 p = pixelOf(placed.shot, x, y);
                        if (p.r > p.g) {
                            ++leaked;
                        }
                    }
                }
                json row;
                row["distance"] = distance;
                row["gap"] = gap;
                row["gapSteps"] = steps;
                row["covered"] = covered;
                row["leaked"] = leaked;
                table.push_back(row);
                if (steps >= 4.0 && leaked > 0) {
                    resolved = false;
                }
                if (steps >= 4.0 && leaked == 0) {
                    smallestClean = std::min(smallestClean, steps);
                }
                if (steps < 1.5 && leaked > 0) {
                    sensitive = true;
                }
            }
        }
        out["zFight"] = table;
        check.expect("translucency: two opaque planes that are at least 4 steps of the 24 bit depth buffer apart never show the far one, at three camera distances and seven gaps", resolved && smallestClean < 1e9, "smallest clean gap " + number(smallestClean) + " steps");
        out["zFightSensitive"] = sensitive;
    }

    {
        QuadSpec fade = makeQuad({0.0f, 0.0f, 0.0f}, white);
        fade.texture = "fade.png";
        QuadSpec checker = makeQuad({0.0f, 0.0f, 0.0f}, white);
        checker.texture = "checker.png";
        const auto row = kSize / 2;
        json maskRows = json::array();
        bool stableShare = true;
        for (const float distance : {0.5f, 1.0f, 2.0f, 4.0f, 8.0f}) {
            const Shot plain = shootPlaced(engine, quadDoc({makeQuad({0.0f, 0.0f, 0.0f}, white)}, true), target, distance).shot;
            int first = kSize;
            int last = -1;
            for (int x = 0; x < kSize; ++x) {
                if (pixelOf(plain, x, row).a == 255) {
                    first = std::min(first, x);
                    last = std::max(last, x);
                }
            }
            const double width = last >= first ? static_cast<double>(last - first + 1) : 0.0;
            const Shot masked = shootPlaced(engine, quadDoc({fade}, true), target, distance, false, [](Scene& scene) {
                for (SceneMaterial& material : scene.materials) {
                    material.alphaMode = AlphaMode::Mask;
                    material.alphaCutoff = 0.5f;
                }
            }).shot;
            int visible = 0;
            for (int x = 0; x < kSize; ++x) {
                visible += pixelOf(masked, x, row).a == 255 ? 1 : 0;
            }
            const double share = width > 8.0 ? static_cast<double>(visible) / width : -1.0;
            const size_t soft = countWhere(masked, [](const uint8_t* p) { return p[3] > 0 && p[3] < 255; });
            const Shot hard = shootPlaced(engine, quadDoc({checker}, true), target, distance, false, [](Scene& scene) {
                for (SceneMaterial& material : scene.materials) {
                    material.alphaMode = AlphaMode::Mask;
                    material.alphaCutoff = 0.5f;
                }
            }).shot;
            size_t hardCovered = 0;
            size_t plainCovered = 0;
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    plainCovered += pixelOf(plain, x, y).a == 255 ? 1 : 0;
                    hardCovered += pixelOf(hard, x, y).a == 255 ? 1 : 0;
                }
            }
            const double checkerShare = plainCovered > 0 ? static_cast<double>(hardCovered) / static_cast<double>(plainCovered) : -1.0;
            if (share >= 0.0 && (std::fabs(share - 0.5) > 0.06 || soft != 0)) {
                stableShare = false;
            }
            json entry;
            entry["distance"] = distance;
            entry["widthPixels"] = width;
            entry["gradientShare"] = share;
            entry["softPixels"] = soft;
            entry["checkerShare"] = checkerShare;
            maskRows.push_back(entry);
        }
        out["maskOverDistance"] = maskRows;
        check.expect("translucency: a masked gradient keeps its cutoff share (50 percent within 6 points) and has no soft edge at five camera distances", stableShare, maskRows.dump());
    }

    {
        QuadSpec checker = makeQuad({0.0f, 0.0f, 0.0f}, white);
        checker.texture = "checker.png";
        double lowestOverall = 10.0;
        json rows = json::array();
        bool measured = true;
        for (const float distance : {0.5f, 1.0f, 2.0f, 4.0f}) {
            const Shot picture = shootPlaced(engine, quadDoc({checker}, true), target, distance, false, [](Scene& scene) {
                for (SceneMaterial& material : scene.materials) {
                    material.alphaMode = AlphaMode::Blend;
                }
            }).shot;
            double sum = 0.0;
            size_t count = 0;
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    const Pixel4 p = pixelOf(picture, x, y);
                    if (p.a == 255) {
                        sum += p.g;
                        ++count;
                    }
                }
            }
            const double interior = count > 0 ? sum / static_cast<double>(count) : 0.0;
            double lowest = 10.0;
            size_t edges = 0;
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    const Pixel4 p = pixelOf(picture, x, y);
                    if (p.a >= 64 && p.a <= 224 && interior > 0.0) {
                        ++edges;
                        lowest = std::min(lowest, static_cast<double>(p.g) * 255.0 / static_cast<double>(p.a) / interior);
                    }
                }
            }
            if (edges > 100) {
                lowestOverall = std::min(lowestOverall, lowest);
            } else {
                measured = measured && picture.ok;
            }
            json entry;
            entry["distance"] = distance;
            entry["edgePixels"] = edges;
            entry["darkestEdge"] = edges > 0 ? lowest : -1.0;
            rows.push_back(entry);
        }
        out["haloOverDistance"] = rows;
        check.expect("translucency: the edges of a translucent texture keep the colour of the texture at four camera distances (no dark halo)", measured && lowestOverall >= 0.85, "darkest edge " + number(lowestOverall * 100.0) + " percent of the inside; " + rows.dump());
    }
}

}

namespace {

SceneDoc materialDoc(MaterialShading shading, const GlassSettings& glass, const std::string& shader, bool model) {
    SceneDoc doc = makeDefaultDoc();
    doc.objects.clear();
    doc.background.transparent = true;
    DocObject object = makeDefaultObject(model ? PrimitiveKind::Model : PrimitiveKind::Sphere);
    object.id = "material";
    if (model) {
        object.model = kGlassPrismModelName;
        object.rotation = {0.0f, 90.0f, 0.0f};
    }
    object.material.color = {0.8f, 0.8f, 0.8f};
    object.material.shading = shading;
    object.material.glass = glass;
    object.material.shader = shader;
    doc.objects.push_back(object);
    return doc;
}

std::unique_ptr<ScenePlayer> materialScene(const SceneDoc& doc, const std::map<std::string, std::string>& shaders, const char* name) {
    auto prism = std::make_shared<GltfResult>();
    const std::vector<uint8_t> glb = glassPrismGlb();
    *prism = loadGltfMemory(glb.data(), glb.size(), fs::path(), GltfLimits{});
    DocAssets assets;
    assets.loadShader = [shaders](const std::string& file, std::string& text, std::string& error) {
        const auto found = shaders.find(file);
        if (found == shaders.end()) {
            error = "missing";
            return false;
        }
        text = found->second;
        return true;
    };
    assets.loadModel = [prism](const std::string&, const GltfLimits&) -> std::shared_ptr<const GltfResult> { return prism; };
    return std::make_unique<ScenePlayer>(name, [doc, assets](const GltfLimits& limits) { return buildSceneFromDoc(doc, assets, limits); });
}

double regionDifference(const Shot& a, const Shot& b, int from, int to) {
    if (a.pixels.size() != b.pixels.size() || a.pixels.empty()) {
        return 255.0;
    }
    double sum = 0.0;
    int count = 0;
    for (int y = from; y < to; ++y) {
        for (int x = from; x < to; ++x) {
            const uint8_t* p = a.at(x, y);
            const uint8_t* q = b.at(x, y);
            for (int c = 0; c < 3; ++c) {
                sum += std::abs(static_cast<int>(p[c]) - static_cast<int>(q[c]));
                ++count;
            }
        }
    }
    return count > 0 ? sum / count : 255.0;
}

}

void runMaterialChecks(Engine& engine, RenderTarget& target, Checker& check, json& report) {
    json& out = report["materials"];
    SceneRenderer& renderer = engine.sceneRenderer();
    RenderTarget backdrop;
    if (!backdrop.create(kSize, kSize)) {
        check.expect("materials: the background picture can be made", false);
        return;
    }
    std::vector<uint8_t> stripes(static_cast<size_t>(kSize) * kSize * 4);
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            uint8_t* p = &stripes[(static_cast<size_t>(y) * kSize + static_cast<size_t>(x)) * 4];
            const bool red = (x / 8) % 2 == 0;
            p[0] = red ? 240 : 30;
            p[1] = 40;
            p[2] = red ? 30 : 240;
            p[3] = 255;
        }
    }
    glBindTexture(GL_TEXTURE_2D, backdrop.texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, kSize, kSize, GL_RGBA, GL_UNSIGNED_BYTE, stripes.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    Shot reference;
    reference.pixels = stripes;
    reference.ok = true;

    const auto shoot = [&](const SceneDoc& doc, const std::map<std::string, std::string>& shaders, bool withBackdrop, const char* name) {
        auto player = materialScene(doc, shaders, name);
        SceneFrame frame;
        frame.time = 0.0f;
        frame.editDistance = 1.0f;
        if (withBackdrop) {
            frame.backdrop = backdrop.texture;
            frame.backdropWidth = kSize;
            frame.backdropHeight = kSize;
        }
        return captureFrame(engine, *player, frame, target);
    };
    const GlassSettings crystal = glassPresets()[static_cast<size_t>(glassPresetIndex("crystal"))].settings;
    GlassSettings straight;
    straight.ior = 1.0f;
    straight.refraction = 0.0f;
    straight.dispersion = 0.0f;
    straight.fresnel = 0.0f;
    straight.transmission = 1.0f;
    straight.blur = 0.0f;
    GlassSettings noSplit = crystal;
    noSplit.dispersion = 0.0f;
    GlassSettings split = crystal;
    split.dispersion = 1.0f;
    const std::map<std::string, std::string> none;
    const int low = kSize * 2 / 5;
    const int high = kSize * 3 / 5;

    const Shot glass = shoot(materialDoc(MaterialShading::Glass, crystal, "", false), none, true, "glass crystal");
    const bool snapshot = renderer.lastSnapshotTaken();
    const bool usedBackdrop = renderer.lastBackdropUsed();
    const size_t glassDraws = renderer.materialDraws();
    check.expect("materials: a glass object is drawn by the glass material", glass.ok && glassDraws == 1, "draws " + std::to_string(glassDraws));
    check.expect("materials: glass reads the picture behind it and a snapshot of its own scene", usedBackdrop && snapshot);
    if (glass.ok) {
        const uint8_t* corner = glass.at(2, 2);
        const uint8_t* centre = glass.at(kSize / 2, kSize / 2);
        check.expect("materials: areas outside the glass stay transparent", corner[3] == 0 && corner[0] == 0, "corner alpha " + std::to_string(corner[3]));
        check.expect("materials: the glass covers its own area and shows the stripes behind it", centre[3] > 240 && std::max(centre[0], centre[2]) > 120, "centre " + std::to_string(centre[0]) + "," + std::to_string(centre[1]) + "," + std::to_string(centre[2]) + "," + std::to_string(centre[3]));
    }
    const Shot through = shoot(materialDoc(MaterialShading::Glass, straight, "", false), none, true, "glass straight");
    const double throughDifference = regionDifference(through, reference, low, high);
    check.expect("materials: glass with index 1 and no strength shows the picture behind it unchanged", through.ok && throughDifference < 14.0, "difference " + number(throughDifference));
    const double bent = regionDifference(glass, through, low, high);
    check.expect("materials: refraction moves the picture behind the glass", glass.ok && bent > 20.0, "difference " + number(bent));
    const Shot calm = shoot(materialDoc(MaterialShading::Glass, noSplit, "", false), none, true, "glass no dispersion");
    const Shot rainbow = shoot(materialDoc(MaterialShading::Glass, split, "", false), none, true, "glass dispersion");
    const double spread = regionDifference(calm, rainbow, kSize / 4, kSize * 3 / 4);
    check.expect("materials: dispersion splits the colours", calm.ok && rainbow.ok && spread > 3.0, "difference " + number(spread));
    const Shot pattern = shoot(materialDoc(MaterialShading::Glass, crystal, "", false), none, false, "glass pattern");
    const bool noBackdropUsed = !renderer.lastBackdropUsed();
    const Shot patternAgain = shoot(materialDoc(MaterialShading::Glass, crystal, "", false), none, false, "glass pattern again");
    if (pattern.ok) {
        const uint8_t* centre = pattern.at(kSize / 2, kSize / 2);
        check.expect("materials: without a picture behind it the glass shows the test pattern", noBackdropUsed && centre[3] > 240 && (centre[0] > 20 || centre[1] > 20 || centre[2] > 20), "centre " + std::to_string(centre[0]) + "," + std::to_string(centre[1]) + "," + std::to_string(centre[2]));
        check.expect("materials: the test pattern is the same every time", meanDifference(pattern, patternAgain) < 0.01);
    }

    const std::map<std::string, std::string> shaders = {
        {"rim_glow.glsl", exampleMaterialShaderText()},
        {"broken_compile.glsl", "// nyrexvj-material 1\n\nvec4 materialFragment(MaterialInput m) {\n    return undefinedThing;\n}\n"},
    };
    const size_t snapshotBefore = renderer.snapshotBytes();
    const Shot rim = shoot(materialDoc(MaterialShading::Custom, GlassSettings{}, "rim_glow.glsl", false), shaders, true, "custom rim glow");
    check.expect("materials: a custom shader draws the object", rim.ok && rim.lit > 200 && renderer.materialDraws() == 1, "lit " + std::to_string(rim.lit));
    check.expect("materials: a shader without background takes no snapshot", !renderer.lastSnapshotTaken() && !renderer.lastBackdropUsed() && renderer.snapshotBytes() == snapshotBefore);
    const Shot broken = shoot(materialDoc(MaterialShading::Custom, GlassSettings{}, "broken_compile.glsl", false), shaders, true, "custom broken");
    const std::string error = renderer.materialShaderError("broken_compile.glsl");
    check.expect("materials: a shader that does not compile falls back to the standard material", broken.ok && broken.lit > 200 && renderer.materialFallbacks() == 1 && renderer.materialDraws() == 0, "fallbacks " + std::to_string(renderer.materialFallbacks()));
    check.expect("materials: the compile error names the line in the shader file", error.find("0:4:") != std::string::npos, error.substr(0, 200));

    {
        std::map<std::string, std::string> many;
        SceneDoc doc = materialDoc(MaterialShading::Glass, crystal, "", false);
        for (int i = 0; i < kMaterialMaxPrograms; ++i) {
            const std::string file = "many" + std::to_string(i) + ".glsl";
            many[file] = "// nyrexvj-material 1\nvec4 materialFragment(MaterialInput m) {\n    return vec4(" + std::to_string(i + 1) + ".0 / 16.0, 0.5, 0.25, 1.0);\n}\n";
            DocObject object = makeDefaultObject(PrimitiveKind::Sphere);
            object.id = "many" + std::to_string(i);
            object.position = {static_cast<float>(i % 4) - 1.5f, static_cast<float>(i / 4) - 1.5f, 0.0f};
            object.scale = {0.4f, 0.4f, 0.4f};
            object.material.shading = MaterialShading::Custom;
            object.material.shader = file;
            doc.objects.push_back(object);
        }
        const Shot first = shoot(doc, many, true, "many materials");
        const size_t draws = renderer.materialDraws();
        const size_t builds = renderer.materialBuilds();
        const Shot second = shoot(doc, many, true, "many materials again");
        const std::string counts = std::to_string(draws) + " draws, " + std::to_string(builds) + " then " + std::to_string(renderer.materialBuilds()) + " builds";
        check.expect("materials: as many shaders as a scene may have and the glass are drawn together", first.ok && draws == static_cast<size_t>(kMaterialMaxPrograms) + 1, counts);
        check.expect("materials: programs in use are kept and not built again for the next picture", second.ok && builds == renderer.materialBuilds() && meanDifference(first, second) < 0.01, counts);
    }

    const std::map<std::string, std::string> goodFirst = {{"swap.glsl", exampleMaterialShaderText()}};
    const std::map<std::string, std::string> badLater = {{"swap.glsl", "// nyrexvj-material 1\nvec4 materialFragment(MaterialInput m) {\n    return nothingHere;\n}\n"}};
    shoot(materialDoc(MaterialShading::Custom, GlassSettings{}, "swap.glsl", false), goodFirst, true, "swap good");
    const Shot kept = shoot(materialDoc(MaterialShading::Custom, GlassSettings{}, "swap.glsl", false), badLater, true, "swap bad");
    check.expect("materials: a broken edit keeps the last working shader running", kept.ok && renderer.materialDraws() == 1 && !renderer.materialShaderError("swap.glsl").empty());

    const Shot model = shoot(materialDoc(MaterialShading::Glass, crystal, "", true), none, true, "glass model");
    check.expect("materials: an imported glTF model gets the glass as an override", model.ok && renderer.materialDraws() == 1 && model.lit > 100, "draws " + std::to_string(renderer.materialDraws()) + ", lit " + std::to_string(model.lit));
    const Shot original = shoot(materialDoc(MaterialShading::Standard, crystal, "", true), none, true, "standard model");
    check.expect("materials: without an override the model keeps its own material", original.ok && renderer.materialDraws() == 0 && original.lit > 100);

    {
        auto builtin = std::make_unique<ScenePlayer>("glass prism builtin", [](const GltfLimits&) {
            GltfResult result;
            result.scene = makeGlassPrismScene();
            result.ok = true;
            return result;
        });
        SceneFrame frame;
        frame.time = 0.0f;
        frame.backdrop = backdrop.texture;
        frame.backdropWidth = kSize;
        frame.backdropHeight = kSize;
        const Shot shot = captureFrame(engine, *builtin, frame, target, true);
        check.expect("materials: the built-in Glass Prism scene draws two glass objects", shot.ok && renderer.materialDraws() == 2, "draws " + std::to_string(renderer.materialDraws()));
    }
    out["snapshotBytes"] = renderer.snapshotBytes();
    out["programs"] = renderer.materialProgramCount();
    backdrop.destroy();
}

int runSceneSelfTest(Engine& engine, const std::string& modelDirectory, const std::string& outputPath) {
    const std::string lookOnly = "look=";
    if (modelDirectory.rfind(lookOnly, 0) == 0) {
        return runSceneLookSelfTest(engine, modelDirectory.substr(lookOnly.size()), outputPath);
    }
    Checker check;
    json report;
    report["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const fs::path models = fs::path(std::u8string(modelDirectory.begin(), modelDirectory.end()));
    if (!engine.sceneRenderer().ready() || !engine.sceneRenderer().pbrReady()) {
        logLine("Scene self test: the scene renderer is not available");
        return 1;
    }
    RenderTarget target;
    if (!target.create(kSize, kSize)) {
        logLine("Scene self test: the render target could not be created");
        return 1;
    }

    {
        auto player = fileScene(models / "skin_arm.glb");
        const Shot rest = capture(engine, *player, 0.0f, target);
        const Shot bent = capture(engine, *player, 1.0f, target);
        check.expect("skinned model draws", rest.ok && bent.ok && rest.lit > 200 && bent.lit > 200, "lit " + std::to_string(rest.lit) + "/" + std::to_string(bent.lit));
        check.expect("skinning bends the arm", bent.width() > rest.width() * 2 && bent.height() < rest.height() * 0.85, "width " + std::to_string(rest.width()) + " -> " + std::to_string(bent.width()) + ", height " + std::to_string(rest.height()) + " -> " + std::to_string(bent.height()));
        check.expect("skinned mesh ignores its node transform", rest.lit > 0 && std::abs(rest.centreX() - kSize * 0.5) < 40.0, "centre " + number(rest.centreX()));
        check.expect("skinning is deterministic", meanDifference(bent, capture(engine, *player, 1.0f, target)) < 0.001);
    }
    {
        auto player = fileScene(models / "morph_cube.glb");
        const Shot rest = capture(engine, *player, 0.0f, target);
        const Shot lifted = capture(engine, *player, 1.0f, target);
        check.expect("morph model draws", rest.ok && lifted.ok && rest.lit > 200, "lit " + std::to_string(rest.lit));
        check.expect("morph target changes the shape", rest.height() > 0 && lifted.height() > rest.height() * 1.5, "height " + std::to_string(rest.height()) + " -> " + std::to_string(lifted.height()));
    }
    {
        auto player = fileScene(models / "morph_many.glb");
        const Shot shot = capture(engine, *player, 0.0f, target);
        const double ratio = shot.width() > 0 ? static_cast<double>(shot.height()) / shot.width() : 0.0;
        check.expect("only the eight strongest morph weights apply", shot.ok && ratio > 1.55 && ratio < 2.05, "height/width " + number(ratio));
    }
    {
        auto player = fileScene(models / "skin_morph.glb");
        const Shot rest = capture(engine, *player, 0.0f, target);
        const Shot both = capture(engine, *player, 1.0f, target);
        check.expect("skin and morph together", rest.ok && both.ok && both.width() > rest.width() * 2);
    }
    {
        auto nearFirst = fileScene(models / "blend_near_first.glb");
        auto farFirst = fileScene(models / "blend_far_first.glb");
        const Shot a = capture(engine, *nearFirst, 0.0f, target);
        const Shot b = capture(engine, *farFirst, 0.0f, target);
        const double difference = meanDifference(a, b);
        check.expect("blending does not depend on the draw order", a.ok && b.ok && difference < 0.5, "difference " + number(difference));
        if (a.ok) {
            const uint8_t* centre = a.at(kSize / 2, kSize / 2);
            const uint8_t* wall = a.at(kSize / 2 + (a.maxX - a.minX) * 38 / 100, kSize / 2);
            const int tint = std::abs(static_cast<int>(centre[0]) - wall[0]) + std::abs(static_cast<int>(centre[1]) - wall[1]) + std::abs(static_cast<int>(centre[2]) - wall[2]);
            check.expect("blended planes tint the wall behind", tint > 30 && centre[0] > centre[2], "tint " + std::to_string(tint) + " centre " + std::to_string(centre[0]) + "," + std::to_string(centre[1]) + "," + std::to_string(centre[2]));
        }
    }
    {
        auto player = fileScene(models / "blend_opaque_mesh.glb");
        const Shot shot = capture(engine, *player, 0.0f, target);
        if (shot.ok) {
            const uint8_t* centre = shot.at(kSize / 2, kSize / 2);
            const bool nearWins = centre[1] > centre[0] + 40 && centre[1] > centre[2] + 40;
            check.expect("opaque parts of one blended mesh hide what lies behind them", nearWins, "centre " + std::to_string(centre[0]) + "," + std::to_string(centre[1]) + "," + std::to_string(centre[2]));
        } else {
            check.expect("opaque parts of one blended mesh hide what lies behind them", false, "no picture");
        }
    }
    {
        auto player = fileScene(models / "lights_cameras.glb");
        const Shot shot = capture(engine, *player, 0.0f, target);
        check.expect("file lights and cameras do not change the picture", shot.ok && shot.lit > 100 && player->scene().lights.empty());
    }
    {
        SceneDoc doc = makeDefaultDoc();
        doc.objects.clear();
        for (int i = 0; i < 9; ++i) {
            DocObject arm = makeDefaultObject(PrimitiveKind::Model);
            arm.model = "skin_arm.glb";
            arm.position = {static_cast<float>(i) * 3.0f, 0.0f, 0.0f};
            arm.repeat = {RepeatKind::Line, 64, 1.0f, 1.0f};
            doc.objects.push_back(arm);
        }
        DocAssets assets;
        assets.loadModel = [models](const std::string& name, const GltfLimits& limits) -> std::shared_ptr<const GltfResult> {
            return std::make_shared<GltfResult>(loadGltfFile(models / name, limits));
        };
        assets.loadImage = [](const std::string&, std::string& error) -> std::shared_ptr<const SceneImage> {
            error = "not here";
            return nullptr;
        };
        ScenePlayer crowd("crowd", [doc, assets](const GltfLimits& limits) { return buildSceneFromDoc(doc, assets, limits); });
        const Shot shot = capture(engine, crowd, 0.5f, target);
        const size_t skipped = engine.sceneRenderer().skippedSkinned();
        check.expect("joint limit skips surplus figures without errors", shot.ok && skipped == 576 - kSceneMaxJointsPerFrame / 2, "skipped " + std::to_string(skipped));
        report["crowdSkipped"] = skipped;
    }
    {
        const char* const pairs[][2] = {{"skin_morph.glb", "meshopt_quant_skin_morph.glb"}, {"skin_morph.glb", "meshopt_exact_skin_morph.glb"}, {"skin_morph.glb", "draco_skin_morph.glb"}};
        for (const auto& pair : pairs) {
            if (!fs::exists(models / pair[1])) {
                continue;
            }
            auto plain = fileScene(models / pair[0]);
            auto packed = fileScene(models / pair[1]);
            const Shot a = capture(engine, *plain, 1.0f, target);
            const Shot b = capture(engine, *packed, 1.0f, target);
            if (!b.ok && packed->state() == SceneState::Failed) {
                const bool refused = packed->error().find("NYREXVJ_") != std::string::npos;
                check.expect(std::string(pair[1]) + " is refused with a clear message", refused, packed->error());
                continue;
            }
            const double difference = meanDifference(a, b);
            check.expect(std::string(pair[1]) + " looks like the original", a.ok && b.ok && difference < 3.0, "difference " + number(difference));
        }
    }
    {
        std::vector<double> milliseconds;
        for (const char* name : {"skin_arm.glb", "morph_cube.glb", "blend_near_first.glb"}) {
            auto player = fileScene(models / name);
            capture(engine, *player, 0.0f, target);
            const auto begin = std::chrono::steady_clock::now();
            for (int i = 0; i < 30; ++i) {
                capture(engine, *player, static_cast<float>(i) * 0.05f, target);
            }
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / 30.0;
            report["frameMs"][name] = ms;
        }
    }
    {
        auto plain = docScene(sphereDoc({}, false), "matbind plain");
        const Shot base = captureFrame(engine, *plain, musicFrame(1.0f, 0.0, true), target);
        check.expect("material test sphere draws", base.ok && base.lit > 1500, "lit " + std::to_string(base.lit));
        const Tint baseTint = meanTint(base);
        check.expect("the plain sphere is red", baseTint.r > baseTint.g * 2.0 && baseTint.r > baseTint.b * 2.0, "tint " + number(baseTint.r) + "," + number(baseTint.g) + "," + number(baseTint.b));

        auto hue = docScene(sphereDoc({{true, BindSource::Kick, BindTarget::Hue, 1.0f / 3.0f}}, false), "matbind hue");
        const Shot third = captureFrame(engine, *hue, musicFrame(1.0f, 0.0, true), target);
        const Tint thirdTint = meanTint(third);
        check.expect("a third of a colour turn moves red to green", third.ok && thirdTint.g > thirdTint.r * 2.0 && thirdTint.g > thirdTint.b * 2.0, "tint " + number(thirdTint.r) + "," + number(thirdTint.g) + "," + number(thirdTint.b));
        const Shot silent = captureFrame(engine, *hue, musicFrame(0.0f, 0.5, true), target);
        check.expect("without music the colour stays", meanDifference(base, silent) < 0.05 || meanDifference(captureFrame(engine, *plain, musicFrame(0.0f, 0.5, true), target), silent) < 0.05);
        auto turn = docScene(sphereDoc({{true, BindSource::Kick, BindTarget::Hue, 1.0f}}, false), "matbind turn");
        const double whole = meanDifference(base, captureFrame(engine, *turn, musicFrame(1.0f, 0.0, true), target));
        check.expect("a whole colour turn comes back to the start", whole < 0.6, "difference " + number(whole));
        report["matbind"]["hueThirdTint"] = {thirdTint.r, thirdTint.g, thirdTint.b};

        const double offByMusic = meanDifference(base, captureFrame(engine, *hue, musicFrame(1.0f, 0.0, false), target));
        check.expect("switch off: material bindings are ignored", offByMusic < 0.001, "difference " + number(offByMusic));
        auto scaled = docScene(sphereDoc({{true, BindSource::Kick, BindTarget::Scale, 0.5f}, {true, BindSource::Kick, BindTarget::Hue, 0.4f}}, false), "matbind scale");
        const Shot big = captureFrame(engine, *scaled, musicFrame(1.0f, 0.0, false), target);
        check.expect("switch off: size still follows the music", big.lit > base.lit * 1.6, "lit " + std::to_string(base.lit) + " -> " + std::to_string(big.lit));
        const Tint bigTint = meanTint(big);
        check.expect("switch off: colour stays red", bigTint.r > bigTint.g * 2.0, "tint " + number(bigTint.r) + "," + number(bigTint.g));

        SceneDoc shiny = sphereDoc({}, false);
        shiny.objects[0].material.metallic = 0.9f;
        shiny.objects[0].material.roughness = 0.2f;
        auto glossy = docScene(shiny, "matbind glossy");
        shiny.objects[0].bindings[0] = {true, BindSource::Kick, BindTarget::Roughness, 0.7f};
        auto dull = docScene(shiny, "matbind dull");
        const Shot sharp = captureFrame(engine, *glossy, musicFrame(1.0f, 0.0, true), target);
        const Shot rough = captureFrame(engine, *dull, musicFrame(1.0f, 0.0, true), target);
        const double roughDifference = meanDifference(sharp, rough);
        check.expect("roughness changes the shine", sharp.ok && rough.ok && roughDifference > 0.8 && std::abs(sharp.lit - rough.lit) < sharp.lit / 20, "difference " + number(roughDifference));
        report["matbind"]["roughnessDifference"] = roughDifference;

        auto flat = docScene(sphereDoc({}, true), "matbind flat");
        const Shot texturedBase = captureFrame(engine, *flat, musicFrame(1.0f, 0.0, true), target);
        auto slid = docScene(sphereDoc({{true, BindSource::Kick, BindTarget::UvX, 0.3f}}, true), "matbind slide");
        const double slidDifference = meanDifference(texturedBase, captureFrame(engine, *slid, musicFrame(1.0f, 0.0, true), target));
        check.expect("texture shift moves the texture", texturedBase.ok && slidDifference > 3.0, "difference " + number(slidDifference));
        auto slidAround = docScene(sphereDoc({{true, BindSource::Kick, BindTarget::UvX, 1.0f}, {true, BindSource::Kick, BindTarget::UvY, -2.0f}}, true), "matbind around");
        const double aroundDifference = meanDifference(texturedBase, captureFrame(engine, *slidAround, musicFrame(1.0f, 0.0, true), target));
        check.expect("a whole texture shift comes back to the start", aroundDifference < 0.6, "difference " + number(aroundDifference));
        report["matbind"]["uvDifference"] = slidDifference;

        auto inflated = docScene(sphereDoc({{true, BindSource::Kick, BindTarget::Inflate, 0.5f}}, false), "matbind inflate");
        auto deflated = docScene(sphereDoc({{true, BindSource::Kick, BindTarget::Inflate, -0.5f}}, false), "matbind deflate");
        const Shot grown = captureFrame(engine, *inflated, musicFrame(1.0f, 0.0, true), target);
        const Shot shrunk = captureFrame(engine, *deflated, musicFrame(1.0f, 0.0, true), target);
        check.expect("inflate makes the shape bigger", grown.lit > base.lit * 1.2, "lit " + std::to_string(base.lit) + " -> " + std::to_string(grown.lit));
        check.expect("negative inflate makes the shape smaller", shrunk.lit < base.lit * 0.85 && shrunk.lit > 100, "lit " + std::to_string(base.lit) + " -> " + std::to_string(shrunk.lit));
        const double calm = meanDifference(base, captureFrame(engine, *inflated, musicFrame(0.0f, 0.5, true), target));
        check.expect("inflate does nothing without music", calm < 0.05 || meanDifference(captureFrame(engine, *plain, musicFrame(0.0f, 0.5, true), target), captureFrame(engine, *inflated, musicFrame(0.0f, 0.5, true), target)) < 0.001);
        report["matbind"]["inflateLit"] = {base.lit, grown.lit, shrunk.lit};

        auto ripple = docScene(sphereDoc({{true, BindSource::Kick, BindTarget::Ripple, 0.8f}}, false), "matbind ripple");
        SceneFrame early = musicFrame(1.0f, 0.0, true);
        SceneFrame later = early;
        later.time = 1.45f;
        const Shot waveA = captureFrame(engine, *ripple, early, target);
        const Shot waveB = captureFrame(engine, *ripple, later, target);
        const Shot waveC = captureFrame(engine, *ripple, early, target);
        check.expect("ripple changes the surface", meanDifference(base, waveA) > 0.4, "difference " + number(meanDifference(base, waveA)));
        check.expect("ripple moves with time", meanDifference(waveA, waveB) > 0.2, "difference " + number(meanDifference(waveA, waveB)));
        check.expect("ripple repeats exactly at the same time", meanDifference(waveA, waveC) < 0.001);

        auto everything = docScene(sphereDoc({{true, BindSource::Band2, BindTarget::Hue, 0.2f}, {true, BindSource::Beat, BindTarget::Roughness, 0.4f}, {true, BindSource::Kick, BindTarget::Ripple, 0.3f}, {true, BindSource::Band7, BindTarget::Inflate, 0.2f}}, false), "matbind all");
        auto twin = docScene(sphereDoc({{true, BindSource::Band2, BindTarget::Hue, 0.2f}, {true, BindSource::Beat, BindTarget::Roughness, 0.4f}, {true, BindSource::Kick, BindTarget::Ripple, 0.3f}, {true, BindSource::Band7, BindTarget::Inflate, 0.2f}}, false), "matbind twin");
        bool repeatable = true;
        bool moving = false;
        std::string firstHash;
        for (int step = 0; step < 12; ++step) {
            const double beat = 0.23 * step;
            const double time = 0.31 * step;
            SceneFrame frame;
            frame.time = static_cast<float>(time);
            frame.editDistance = 1.9f;
            frame.setAudio(virtualAudio(beat, time), beat);
            const Shot one = captureFrame(engine, *everything, frame, target);
            const Shot two = captureFrame(engine, *twin, frame, target);
            repeatable = repeatable && one.ok && two.ok && pixelHash(one.pixels) == pixelHash(two.pixels);
            if (step == 0) {
                firstHash = pixelHash(one.pixels);
            } else {
                moving = moving || pixelHash(one.pixels) != firstHash;
            }
            report["matbind"]["previewHashes"][std::to_string(step)] = pixelHash(one.pixels);
        }
        check.expect("the same music gives the same picture on two players", repeatable);
        check.expect("different music moments give different pictures", moving);

        const SceneDoc unknown = [] {
            SceneDoc doc;
            std::string error;
            const std::string text = "{\"format\":\"nyxscene\",\"version\":2,\"name\":\"odd\",\"objects\":[{\"name\":\"Ball\",\"kind\":\"sphere\",\"bindings\":[{\"source\":\"band2\",\"target\":\"hue\",\"amount\":0.2},{\"source\":\"theremin\",\"target\":\"scale\",\"amount\":1},{\"source\":\"kick\",\"target\":\"sparkle\",\"amount\":1}]}]}";
            docFromJson(text, doc, error);
            return doc;
        }();
        auto odd = docScene(unknown, "matbind odd");
        const Shot oddShot = captureFrame(engine, *odd, musicFrame(1.0f, 0.0, true), target);
        int noted = 0;
        for (const std::string& warning : odd->warnings()) {
            noted += warning.find("unknown source 'theremin'") != std::string::npos || warning.find("unknown target 'sparkle'") != std::string::npos ? 1 : 0;
        }
        check.expect("unknown sources and targets are dropped with a note and the scene still draws", oddShot.ok && oddShot.lit > 300 && noted == 2, "lit " + std::to_string(oddShot.lit) + ", notes " + std::to_string(noted));

        auto manual = docScene(sphereDoc({{true, BindSource::Beat, BindTarget::UvX, 0.5f}}, true), "matbind beat");
        const Shot onBeat = captureFrame(engine, *manual, musicFrame(0.0f, 0.0, true), target);
        const Shot offBeat = captureFrame(engine, *manual, musicFrame(0.0f, 0.5, true), target);
        check.expect("the beat source follows the beat position", meanDifference(onBeat, offBeat) > 1.0, "difference " + number(meanDifference(onBeat, offBeat)));
    }
    {
        const std::string materialsOn = "bindings on";
        std::vector<double> frameMs;
        for (int mode = 0; mode < 3; ++mode) {
            SceneDoc doc = makeDefaultDoc();
            doc.objects.clear();
            for (int i = 0; i < 24; ++i) {
                DocObject sphere = makeDefaultObject(PrimitiveKind::Sphere);
                sphere.position = {static_cast<float>(i % 6) * 2.2f, static_cast<float>(i / 6) * 2.2f, 0.0f};
                if (mode > 0) {
                    sphere.bindings[0] = {true, BindSource::Band2, BindTarget::Hue, 0.3f};
                    sphere.bindings[1] = {true, BindSource::Beat, BindTarget::Roughness, 0.3f};
                    sphere.bindings[2] = {true, BindSource::Kick, BindTarget::Inflate, 0.2f};
                    sphere.bindings[3] = {true, BindSource::Band5, BindTarget::Ripple, 0.2f};
                }
                doc.objects.push_back(sphere);
            }
            auto player = docScene(doc, "matbind cost");
            captureFrame(engine, *player, musicFrame(1.0f, 0.0, mode == 2), target);
            const auto begin = std::chrono::steady_clock::now();
            for (int i = 0; i < 40; ++i) {
                SceneFrame frame;
                frame.time = static_cast<float>(i) * 0.05f;
                frame.editDistance = 1.9f;
                frame.setAudio(virtualAudio(0.1 * i, 0.05 * i), 0.1 * i);
                frame.materialBindings = mode == 2;
                captureFrame(engine, *player, frame, target);
            }
            frameMs.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / 40.0);
        }
        report["matbind"]["frameMs"] = {{"noBindings", frameMs[0]}, {"bindingsOff", frameMs[1]}, {"bindingsOn", frameMs[2]}};
        {
            SceneDoc crowd = makeDefaultDoc();
            crowd.objects.clear();
            for (int i = 0; i < 64; ++i) {
                DocObject sphere = makeDefaultObject(PrimitiveKind::Cube);
                sphere.repeat = {RepeatKind::Ring, 8, 3.0f, 1.0f};
                crowd.objects.push_back(sphere);
            }
            const DocAssets assets = bindingAssets();
            GltfResult plainBuild = buildSceneFromDoc(crowd, assets);
            for (DocObject& object : crowd.objects) {
                object.bindings[0] = {true, BindSource::Band2, BindTarget::Hue, 0.3f};
                object.bindings[1] = {true, BindSource::Beat, BindTarget::Roughness, 0.3f};
                object.bindings[2] = {true, BindSource::Kick, BindTarget::Inflate, 0.2f};
                object.bindings[3] = {true, BindSource::Band5, BindTarget::Ripple, 0.2f};
            }
            GltfResult boundBuild = buildSceneFromDoc(crowd, assets);
            SceneAudio audio;
            audio.kick = 0.7f;
            audio.bands[1] = 0.4f;
            audio.bands[4] = 0.6f;
            audio.beat = 0.5f;
            double plainMicros = 0.0;
            double boundMicros = 0.0;
            size_t instances = 0;
            for (int round = 0; round < 3; ++round) {
                for (int mode = 0; mode < 2; ++mode) {
                    const Scene& scene = mode == 0 ? plainBuild.scene : boundBuild.scene;
                    const auto begin = std::chrono::steady_clock::now();
                    for (int i = 0; i < 400; ++i) {
                        instances = evaluateSceneFull(scene, -1, static_cast<float>(i) * 0.01f, &audio).instances.size();
                    }
                    const double micros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begin).count() / 400.0;
                    (mode == 0 ? plainMicros : boundMicros) = round == 0 ? micros : std::min(mode == 0 ? plainMicros : boundMicros, micros);
                }
            }
            report["matbind"]["evaluateMicros"] = {{"instances", instances}, {"noBindings", plainMicros}, {"fourBindings", boundMicros}};
            check.expect("evaluating bindings stays cheap", instances == 512 && boundMicros < plainMicros * 3.0 + 200.0, "us " + number(plainMicros) + " -> " + number(boundMicros) + " for " + std::to_string(instances) + " instances");
        }
        check.expect("material bindings cost stays measured and small", frameMs[2] < frameMs[0] * 1.5 + 4.0, "ms " + number(frameMs[0]) + " / " + number(frameMs[1]) + " / " + number(frameMs[2]));
    }
    {
        const SceneDoc base = lopsidedDoc();
        auto basePlayer = docScene(base, "camera base");
        const Shot still = captureFrame(engine, *basePlayer, stillFrame(0.0), target, true);
        check.expect("camera test scene draws", still.ok && still.lit > 1500 && still.width() > still.height() * 1.5, "lit " + std::to_string(still.lit) + ", " + std::to_string(still.width()) + "x" + std::to_string(still.height()));
        const Centre stillCentre = centroid(still);

        bool identical = true;
        for (const double beat : {0.0, 1.3, 4.7, 9.9}) {
            const Shot on = captureFrame(engine, *basePlayer, stillFrame(beat, true), target, true);
            const Shot off = captureFrame(engine, *basePlayer, stillFrame(beat, false), target, true);
            identical = identical && on.ok && off.ok && pixelHash(on.pixels) == pixelHash(off.pixels);
        }
        check.expect("without camera features the switch changes nothing", identical);

        const auto variant = [&](const char* name, const std::function<void(SceneDoc&)>& edit) {
            SceneDoc doc = base;
            edit(doc);
            return docScene(doc, name);
        };

        auto moveRight = variant("camera move x", [](SceneDoc& doc) { doc.camera.move.x = 1.0f; });
        const Shot shifted = captureFrame(engine, *moveRight, stillFrame(0.0), target, true);
        const Centre shiftedCentre = centroid(shifted);
        check.expect("look-at offset moves the view sideways", shifted.ok && stillCentre.x - shiftedCentre.x > 12.0, "centre x " + number(stillCentre.x) + " -> " + number(shiftedCentre.x));
        const Shot shiftedOff = captureFrame(engine, *moveRight, stillFrame(0.0, false), target, true);
        check.expect("switch off: look-at offset is ignored", meanDifference(still, shiftedOff) < 0.001);

        auto moveUp = variant("camera move y", [](SceneDoc& doc) { doc.camera.move.y = 1.0f; });
        auto moveDown = variant("camera move y down", [](SceneDoc& doc) { doc.camera.move.y = -1.0f; });
        const Centre upCentre = centroid(captureFrame(engine, *moveUp, stillFrame(0.0), target, true));
        const Centre downCentre = centroid(captureFrame(engine, *moveDown, stillFrame(0.0), target, true));
        check.expect("look-at offset up and down move the view in opposite ways", (upCentre.y - stillCentre.y) * (downCentre.y - stillCentre.y) < 0.0 && std::abs(upCentre.y - downCentre.y) > 20.0, "centre y " + number(upCentre.y) + " / " + number(stillCentre.y) + " / " + number(downCentre.y));

        auto moveDepth = variant("camera move z", [](SceneDoc& doc) { doc.camera.move.z = 1.5f; });
        check.expect("look-at offset in depth changes the picture", meanDifference(still, captureFrame(engine, *moveDepth, stillFrame(0.0), target, true)) > 0.5);

        auto rolled = variant("camera roll", [](SceneDoc& doc) { doc.camera.rollDegrees = 90.0f; });
        const Shot turned = captureFrame(engine, *rolled, stillFrame(0.0), target, true);
        check.expect("roll turns the picture sideways", turned.ok && turned.height() > turned.width() * 1.5 && turned.lit > still.lit * 0.9 && turned.lit < still.lit * 1.1, "size " + std::to_string(turned.width()) + "x" + std::to_string(turned.height()) + ", lit " + std::to_string(still.lit) + " -> " + std::to_string(turned.lit));
        check.expect("switch off: roll is ignored", meanDifference(still, captureFrame(engine, *rolled, stillFrame(0.0, false), target, true)) < 0.001);
        const Shot editorBase = captureFrame(engine, *basePlayer, stillFrame(0.0), target);
        check.expect("the free preview camera ignores roll and look-at offset of the scene camera", editorBase.ok && meanDifference(editorBase, captureFrame(engine, *rolled, stillFrame(0.0), target)) < 0.001 && meanDifference(editorBase, captureFrame(engine, *moveRight, stillFrame(0.0), target)) < 0.001);
        auto rolledHalf = variant("camera roll half", [](SceneDoc& doc) { doc.camera.rollDegrees = 180.0f; });
        const Centre flipped = centroid(captureFrame(engine, *rolledHalf, stillFrame(0.0), target, true));
        check.expect("a half turn of roll mirrors the picture through the centre", std::abs((flipped.x - 127.5) + (stillCentre.x - 127.5)) < 2.0 && std::abs((flipped.y - 127.5) + (stillCentre.y - 127.5)) < 2.0, "centre " + number(stillCentre.x) + "," + number(stillCentre.y) + " -> " + number(flipped.x) + "," + number(flipped.y));

        const auto bound = [&](BindSource source, BindTarget goal, float amount, const char* name) {
            return variant(name, [&](SceneDoc& doc) { doc.camera.bindings[0] = {true, source, goal, amount}; });
        };
        auto turnedByMusic = bound(BindSource::Bass, BindTarget::Orbit, 1.0f, "camera orbit binding");
        auto sideCamera = variant("camera side", [](SceneDoc& doc) { doc.camera.yawDegrees = 90.0f; });
        const Shot side = captureFrame(engine, *sideCamera, loudFrame(0.0), target, true);
        const Shot orbited = captureFrame(engine, *turnedByMusic, loudFrame(0.0), target, true);
        check.expect("orbit binding turns the camera like a camera placed there", orbited.ok && meanDifference(side, orbited) < 0.05 && meanDifference(still, orbited) > 1.5, "difference " + number(meanDifference(side, orbited)));
        check.expect("orbit binding is quiet without music", meanDifference(still, captureFrame(engine, *turnedByMusic, stillFrame(0.0), target, true)) < 0.001);
        check.expect("switch off: orbit binding is ignored", meanDifference(captureFrame(engine, *basePlayer, loudFrame(0.0, false), target, true), captureFrame(engine, *turnedByMusic, loudFrame(0.0, false), target, true)) < 0.001);

        auto tiltedByMusic = bound(BindSource::Kick, BindTarget::Tilt, 1.0f, "camera tilt binding");
        auto highCamera = variant("camera high", [](SceneDoc& doc) { doc.camera.pitchDegrees = 45.0f; });
        const double tiltDifference = meanDifference(captureFrame(engine, *highCamera, loudFrame(0.0), target, true), captureFrame(engine, *tiltedByMusic, loudFrame(0.0), target, true));
        check.expect("tilt binding raises the camera like a camera placed there", tiltDifference < 0.05, "difference " + number(tiltDifference));

        auto widenedByMusic = bound(BindSource::Bass, BindTarget::Fov, 1.0f, "camera fov binding");
        auto wideCamera = variant("camera wide", [](SceneDoc& doc) { doc.camera.fovDegrees = 76.0f; });
        const double fovDifference = meanDifference(captureFrame(engine, *wideCamera, loudFrame(0.0), target, true), captureFrame(engine, *widenedByMusic, loudFrame(0.0), target, true));
        check.expect("field of view binding widens the lens like a camera set there", fovDifference < 0.05 && fovDifference + 0.0 < meanDifference(still, captureFrame(engine, *widenedByMusic, loudFrame(0.0), target, true)), "difference " + number(fovDifference));

        auto rollByMusic = bound(BindSource::Beat, BindTarget::Roll, 2.0f, "camera roll binding");
        auto moveByMusic = bound(BindSource::Bass, BindTarget::MoveX, 2.0f, "camera move binding");
        check.expect("roll binding follows the beat", meanDifference(captureFrame(engine, *rollByMusic, beatFrame(0.0), target, true), captureFrame(engine, *rollByMusic, beatFrame(0.5), target, true)) > 1.0);
        const Centre movedByMusic = centroid(captureFrame(engine, *moveByMusic, loudFrame(0.0), target, true));
        check.expect("move binding shifts the view", stillCentre.x - movedByMusic.x > 12.0, "centre x " + number(stillCentre.x) + " -> " + number(movedByMusic.x));

        SceneFrame layerOrbit = stillFrame(0.0);
        layerOrbit.cameraOrbit = 90.0f;
        const Shot layerSide = captureFrame(engine, *basePlayer, layerOrbit, target, true);
        const Shot sideStill = captureFrame(engine, *sideCamera, stillFrame(0.0), target, true);
        check.expect("layer orbit control turns the camera like a camera placed there", layerSide.ok && meanDifference(sideStill, layerSide) < 0.001, "difference " + number(meanDifference(sideStill, layerSide)));
        layerOrbit.cameraMoves = false;
        check.expect("switch off: layer orbit control is ignored", meanDifference(still, captureFrame(engine, *basePlayer, layerOrbit, target, true)) < 0.001);
        SceneFrame layerTilt = stillFrame(0.0);
        layerTilt.cameraTilt = 45.0f;
        check.expect("layer tilt control raises the camera like a camera placed there", meanDifference(captureFrame(engine, *highCamera, stillFrame(0.0), target, true), captureFrame(engine, *basePlayer, layerTilt, target, true)) < 0.001);
        SceneFrame layerFov = stillFrame(0.0);
        layerFov.cameraFov = 30.0f;
        check.expect("layer field of view control widens the lens like a camera set there", meanDifference(captureFrame(engine, *wideCamera, stillFrame(0.0), target, true), captureFrame(engine, *basePlayer, layerFov, target, true)) < 0.05);

        const auto twoCameras = [&](float glide, CameraGlide shape, float firstBeats) {
            SceneDoc doc = base;
            doc.cutBeats = 4.0f;
            doc.glide = glide;
            doc.glideShape = shape;
            doc.camera.beats = firstBeats;
            DocCamera second = doc.camera;
            second.name = "Camera 2";
            second.yawDegrees = 90.0f;
            second.beats = 0.0f;
            docAddCamera(doc, second);
            docCameraAt(doc, 0).beats = firstBeats;
            return docScene(doc, "camera glide");
        };
        auto cuts = twoCameras(0.0f, CameraGlide::Smooth, 0.0f);
        auto gliding = twoCameras(1.0f, CameraGlide::Linear, 0.0f);
        const Shot first = captureFrame(engine, *cuts, stillFrame(1.0), target, true);
        const Shot second = captureFrame(engine, *cuts, stillFrame(5.0), target, true);
        check.expect("hard cut shows the first camera, then the second", meanDifference(still, first) < 0.001 && meanDifference(sideStill, second) < 0.001 && meanDifference(first, second) > 1.5);
        const double jumpCut = meanDifference(captureFrame(engine, *cuts, stillFrame(3.999), target, true), captureFrame(engine, *cuts, stillFrame(4.001), target, true));
        const double jumpGlide = meanDifference(captureFrame(engine, *gliding, stillFrame(3.999), target, true), captureFrame(engine, *gliding, stillFrame(4.001), target, true));
        check.expect("gliding removes the jump at the cut", jumpCut > 1.5 && jumpGlide < 0.3, "difference at the cut " + number(jumpCut) + " -> " + number(jumpGlide));
        auto halfWay = variant("camera halfway", [](SceneDoc& doc) { doc.camera.yawDegrees = 45.0f; });
        const double halfDifference = meanDifference(captureFrame(engine, *halfWay, stillFrame(0.0), target, true), captureFrame(engine, *gliding, stillFrame(2.0), target, true));
        check.expect("a linear glide is halfway between the cameras in the middle of the shot", halfDifference < 0.3, "difference " + number(halfDifference));
        const double offGlide = meanDifference(first, captureFrame(engine, *gliding, stillFrame(2.0, false), target, true));
        check.expect("switch off: no glide, the old hard cut stays", offGlide < 0.001 && meanDifference(second, captureFrame(engine, *gliding, stillFrame(5.0, false), target, true)) < 0.3, "difference " + number(offGlide));
        auto timed = twoCameras(0.0f, CameraGlide::Smooth, 2.0f);
        check.expect("shot length keeps a camera for its own beats", meanDifference(still, captureFrame(engine, *timed, stillFrame(1.9), target, true)) < 0.001 && meanDifference(sideStill, captureFrame(engine, *timed, stillFrame(2.1), target, true)) < 0.001);
        check.expect("switch off: shot lengths are ignored", meanDifference(still, captureFrame(engine, *timed, stillFrame(2.1, false), target, true)) < 0.001);

        bool repeatable = true;
        bool moving = false;
        auto busy = variant("camera busy", [](SceneDoc& doc) {
            doc.cutBeats = 4.0f;
            doc.glide = 0.5f;
            doc.camera.move = {0.4f, 0.2f, 0.0f};
            doc.camera.rollDegrees = 8.0f;
            doc.camera.orbitSpeed = 0.2f;
            doc.camera.bindings[0] = {true, BindSource::Bass, BindTarget::Orbit, 0.1f};
            doc.camera.bindings[1] = {true, BindSource::Band3, BindTarget::MoveY, 0.3f};
            DocCamera other = doc.camera;
            other.yawDegrees = 120.0f;
            other.rollDegrees = -20.0f;
            docAddCamera(doc, other);
        });
        auto busyTwin = variant("camera busy twin", [](SceneDoc& doc) {
            doc.cutBeats = 4.0f;
            doc.glide = 0.5f;
            doc.camera.move = {0.4f, 0.2f, 0.0f};
            doc.camera.rollDegrees = 8.0f;
            doc.camera.orbitSpeed = 0.2f;
            doc.camera.bindings[0] = {true, BindSource::Bass, BindTarget::Orbit, 0.1f};
            doc.camera.bindings[1] = {true, BindSource::Band3, BindTarget::MoveY, 0.3f};
            DocCamera other = doc.camera;
            other.yawDegrees = 120.0f;
            other.rollDegrees = -20.0f;
            docAddCamera(doc, other);
        });
        std::string firstHash;
        for (int step = 0; step < 16; ++step) {
            const double beat = 0.55 * step;
            const double time = 0.31 * step;
            SceneFrame frame;
            frame.time = static_cast<float>(time);
            frame.setAudio(virtualAudio(beat, time), beat);
            const Shot one = captureFrame(engine, *busy, frame, target, true);
            const Shot two = captureFrame(engine, *busyTwin, frame, target, true);
            repeatable = repeatable && one.ok && two.ok && pixelHash(one.pixels) == pixelHash(two.pixels);
            if (step == 0) {
                firstHash = pixelHash(one.pixels);
            } else {
                moving = moving || pixelHash(one.pixels) != firstHash;
            }
            report["camera"]["previewHashes"][std::to_string(step)] = pixelHash(one.pixels);
        }
        check.expect("the same music and beats give the same camera on two players", repeatable);
        check.expect("the camera moves from moment to moment", moving);

        const fs::path cameraModel = models / "lights_cameras.glb";
        if (fs::exists(cameraModel)) {
            SceneDoc doc = makeDefaultDoc();
            doc.objects.clear();
            DocObject triangle = makeDefaultObject(PrimitiveKind::Model);
            triangle.model = "lights_cameras.glb";
            triangle.material.emissiveStrength = 0.0f;
            doc.objects.push_back(triangle);
            DocAssets assets;
            assets.loadModel = [models](const std::string& name, const GltfLimits& limits) -> std::shared_ptr<const GltfResult> {
                return std::make_shared<GltfResult>(loadGltfFile(models / name, limits));
            };
            assets.loadImage = [](const std::string&, std::string& error) -> std::shared_ptr<const SceneImage> {
                error = "not here";
                return nullptr;
            };
            ScenePlayer plain("camera file", [doc, assets](const GltfLimits& limits) { return buildSceneFromDoc(doc, assets, limits); });
            plain.wait();
            const std::vector<SceneFileCamera>& found = plain.scene().fileCameras;
            check.expect("cameras of a model file are found with their names", found.size() == 2 && found[0].name.find("main") != std::string::npos && !found[0].orthographic && found[1].orthographic, "found " + std::to_string(found.size()));
            if (found.size() == 2) {
                SceneDoc withFile = doc;
                withFile.camera = docCameraFromScene(sceneCameraFromFile(found[0], plain.fitCenter(), plain.fitRadius()), "main");
                withFile.camera.orbitSpeed = 0.0f;
                ScenePlayer used("camera file used", [withFile, assets](const GltfLimits& limits) { return buildSceneFromDoc(withFile, assets, limits); });
                const Shot view = captureFrame(engine, used, stillFrame(0.0), target, true);
                const bool placed = view.ok && view.lit > 300 && std::abs(view.minX - 128) <= 8 && view.width() >= 68 && view.width() <= 98 && view.height() >= 68 && view.height() <= 98;
                check.expect("an imported model camera shows the model as the file's camera would", placed, "x " + std::to_string(view.minX) + ".." + std::to_string(view.maxX) + ", y " + std::to_string(view.minY) + ".." + std::to_string(view.maxY));
                report["camera"]["fileCameraBox"] = {view.minX, view.maxX, view.minY, view.maxY};
            }
        } else {
            logLine("Scene self test: lights_cameras.glb is not in the model folder, the model camera check is skipped");
        }

        {
            std::vector<double> frameMs;
            for (int mode = 0; mode < 3; ++mode) {
                SceneDoc doc = base;
                doc.cutBeats = 4.0f;
                for (int i = 0; i < 7; ++i) {
                    DocCamera extra = doc.camera;
                    extra.yawDegrees = 45.0f * static_cast<float>(i + 1);
                    extra.beats = static_cast<float>(1 + i % 3);
                    extra.rollDegrees = 3.0f * static_cast<float>(i);
                    extra.move = {0.1f * static_cast<float>(i), 0.0f, 0.0f};
                    docAddCamera(doc, extra);
                }
                if (mode > 0) {
                    doc.glide = 0.6f;
                    doc.camera.bindings[0] = {true, BindSource::Bass, BindTarget::Orbit, 0.2f};
                    doc.camera.bindings[1] = {true, BindSource::Band3, BindTarget::MoveX, 0.2f};
                    doc.camera.bindings[2] = {true, BindSource::Beat, BindTarget::Roll, 0.2f};
                }
                auto player = docScene(doc, "camera cost");
                captureFrame(engine, *player, stillFrame(0.0, mode == 2), target, true);
                const auto begin = std::chrono::steady_clock::now();
                for (int i = 0; i < 60; ++i) {
                    SceneFrame frame;
                    frame.time = static_cast<float>(i) * 0.05f;
                    frame.setAudio(virtualAudio(0.2 * i, 0.05 * i), 0.2 * i);
                    frame.cameraMoves = mode != 1;
                    captureFrame(engine, *player, frame, target, true);
                }
                frameMs.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / 60.0);
            }
            report["camera"]["frameMs"] = {{"eightCamerasMovesOff", frameMs[1]}, {"eightCuts", frameMs[0]}, {"eightGlidingWithBindings", frameMs[2]}};
            check.expect("eight gliding cameras cost stays measured and small", frameMs[2] < frameMs[0] * 1.5 + 4.0, "ms " + number(frameMs[0]) + " / " + number(frameMs[1]) + " / " + number(frameMs[2]));
        }
        {
            SceneDoc doc = base;
            doc.cutBeats = 4.0f;
            doc.glide = 0.6f;
            doc.camera.bindings[0] = {true, BindSource::Bass, BindTarget::Orbit, 0.2f};
            doc.camera.bindings[1] = {true, BindSource::Band3, BindTarget::MoveX, 0.2f};
            doc.camera.bindings[2] = {true, BindSource::Beat, BindTarget::Roll, 0.2f};
            for (int i = 0; i < 7; ++i) {
                DocCamera extra = doc.camera;
                extra.yawDegrees = 45.0f * static_cast<float>(i + 1);
                docAddCamera(doc, extra);
            }
            const GltfResult built = buildSceneFromDoc(doc, bindingAssets());
            SceneAudio audio;
            audio.bass = 0.8f;
            audio.bands[2] = 0.5f;
            audio.beat = 0.4f;
            double best = 1e9;
            float sink = 0.0f;
            for (int round = 0; round < 5; ++round) {
                const auto begin = std::chrono::steady_clock::now();
                for (int i = 0; i < 20000; ++i) {
                    const CameraPose pose = cameraPoseAt(built.scene, 0.013 * i, 0.01f * static_cast<float>(i), audio, true);
                    const CameraView view = cameraView(pose, {}, 1.0f, 1.0f);
                    sink += view.eye.x;
                }
                best = std::min(best, std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - begin).count() / 20000.0);
            }
            report["camera"]["poseMicros"] = best;
            check.expect("working out the camera pose takes a few microseconds", best < 25.0 && std::isfinite(sink), "us " + number(best));
        }
    }
    {
        size_t checked = 0;
        for (const BuiltinSceneInfo& info : builtinScenes()) {
            const auto build = info.build;
            ScenePlayer player(info.name, [build](const GltfLimits&) {
                GltfResult result;
                result.ok = true;
                result.scene = build();
                return result;
            });
            const Shot a = capture(engine, player, 0.7f, target);
            const Shot b = capture(engine, player, 0.7f, target);
            for (const float time : {0.0f, 0.7f, 2.3f}) {
                report["builtinHashes"][info.name][number(time)] = pixelHash(capture(engine, player, time, target).pixels);
                SceneFrame frame;
                frame.time = time;
                frame.beat = static_cast<double>(time) * 2.0;
                report["builtinCameraHashes"][info.name][number(time)] = pixelHash(captureFrame(engine, player, frame, target, true).pixels);
            }
            check.expect(std::string("built-in scene ") + info.name + " draws the same twice", a.ok && a.lit > 300 && meanDifference(a, b) < 0.001);
            ++checked;
        }
        report["builtinScenes"] = checked;
    }
    runWorldChecks(engine, models, target, check, report);
    runGeometryChecks(engine, target, check, report);
    runAlphaChecks(engine, models, target, check, report);
    runAlphaEngineChecks(engine, check, report);
    runTranslucencyChecks(engine, target, check, report);
    runMaterialChecks(engine, target, check, report);
    target.destroy();

    check.passed = runSceneLookChecks(engine, check.items, report, std::string()) && check.passed;
    report["checks"] = std::move(check.items);
    report["passed"] = check.passed;
    const std::string text = report.dump(2);
    logLine("Scene self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream out(outputPath);
        out << text << '\n';
    }
    return check.passed ? 0 : 1;
}

}
