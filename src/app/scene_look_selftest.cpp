#include "app/scene_look_selftest.hpp"

#include "core/log.hpp"
#include "core/text_tokens.hpp"
#include "render/scene_player.hpp"
#include "render/scene_renderer.hpp"
#include "scene3d/builtin_docs.hpp"
#include "scene3d/doc_build.hpp"
#include "scene3d/material.hpp"
#include "scene3d/scene_doc.hpp"
#include "scene3d/scene_pack.hpp"

#include <glad/gl.h>

#include <stb_image_write.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;

constexpr int kWidth = 640;
constexpr int kHeight = 360;

struct Picture {
    std::vector<std::uint8_t> rgba;
    DrawReport drawn;
    bool ok = false;

    const std::uint8_t* at(float x, float y) const {
        const int px = std::clamp(static_cast<int>(x * kWidth), 0, kWidth - 1);
        const int py = std::clamp(static_cast<int>(y * kHeight), 0, kHeight - 1);
        return &rgba[(static_cast<size_t>(py) * kWidth + static_cast<size_t>(px)) * 4];
    }

    double light(float x0, float y0, float x1, float y1) const {
        double sum = 0.0;
        int count = 0;
        for (int y = static_cast<int>(y0 * kHeight); y < static_cast<int>(y1 * kHeight); ++y) {
            for (int x = static_cast<int>(x0 * kWidth); x < static_cast<int>(x1 * kWidth); ++x) {
                const std::uint8_t* p = &rgba[(static_cast<size_t>(y) * kWidth + static_cast<size_t>(x)) * 4];
                sum += p[0] + p[1] + p[2];
                ++count;
            }
        }
        return count > 0 ? sum / (3.0 * count) : 0.0;
    }
};

double difference(const Picture& a, const Picture& b, int* largest = nullptr) {
    if (!a.ok || !b.ok) {
        return 255.0;
    }
    double sum = 0.0;
    int most = 0;
    for (size_t i = 0; i < a.rgba.size(); ++i) {
        const int d = std::abs(static_cast<int>(a.rgba[i]) - static_cast<int>(b.rgba[i]));
        sum += d;
        most = std::max(most, d);
    }
    if (largest != nullptr) {
        *largest = most;
    }
    return sum / static_cast<double>(a.rgba.size());
}

int softEdges(const Picture& picture) {
    int count = 0;
    for (size_t i = 0; i < picture.rgba.size(); i += 4) {
        const int value = picture.rgba[i + 3];
        count += value > 8 && value < 247 ? 1 : 0;
    }
    return count;
}

std::string number(double value) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.2f", value);
    return text;
}

class Studio {
public:
    Studio(Engine& engine, json& items, const std::string& folder) : engine_(engine), renderer_(engine.sceneRenderer()), items_(items), folder_(folder) {
        ready_ = target_.create(kWidth, kHeight);
    }
    ~Studio() { target_.destroy(); }

    bool ready() const { return ready_; }
    bool passed() const { return passed_; }
    SceneRenderer& renderer() { return renderer_; }

    void expect(const std::string& name, bool condition, const std::string& detail = std::string()) {
        json item;
        item["name"] = "look: " + name;
        item["passed"] = condition;
        if (!detail.empty()) {
            item["detail"] = detail;
        }
        items_.push_back(std::move(item));
        passed_ = passed_ && condition;
        logLine("Scene self test look: " + name + ": " + (condition ? "passed" : "FAILED") + (detail.empty() ? std::string() : " (" + detail + ")"));
    }

    Picture shoot(const SceneDoc& doc, const std::string& name, const std::function<void(SceneFrame&)>& change = {}, const DocAssets& assets = {}, const std::function<void(ScenePlayer&)>& prepare = {}) {
        ScenePlayer player(name, [doc, assets](const GltfLimits& limits) { return buildSceneFromDoc(doc, assets, limits); });
        Picture picture;
        if (!player.wait()) {
            logLine("Scene self test look: '" + name + "' failed to load: " + player.error());
            return picture;
        }
        for (const std::string& warning : player.warnings()) {
            logLine("Scene self test look: '" + name + "': " + warning);
        }
        SceneFrame frame;
        frame.steady = true;
        frame.cameraMoves = false;
        if (change) {
            change(frame);
        }
        while (glGetError() != GL_NO_ERROR) {
        }
        if (prepare) {
            prepare(player);
        }
        renderer_.beginFrame();
        const auto begin = std::chrono::steady_clock::now();
        renderer_.draw(player, frame, target_);
        picture = read();
        lastMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        picture.drawn = renderer_.lastDraw();
        const GLenum problem = glGetError();
        picture.ok = problem == GL_NO_ERROR;
        if (!picture.ok) {
            expect(name + " draws without an OpenGL error", false, "error " + std::to_string(problem));
        }
        save(picture, name);
        return picture;
    }

    Picture shootGuest(const SceneDoc& owner, const SceneDoc& guest, const std::string& name) {
        ScenePlayer host(name + " host", [owner](const GltfLimits& limits) { return buildSceneFromDoc(owner, DocAssets{}, limits); });
        ScenePlayer visitor(name, [guest](const GltfLimits& limits) { return buildSceneFromDoc(guest, DocAssets{}, limits); });
        Picture picture;
        if (!host.wait() || !visitor.wait()) {
            logLine("Scene self test look: '" + name + "' failed to load");
            return picture;
        }
        SceneFrame frame;
        frame.steady = true;
        frame.cameraMoves = false;
        frame.world = 1;
        frame.worldOwner = true;
        while (glGetError() != GL_NO_ERROR) {
        }
        renderer_.beginFrame();
        renderer_.draw(host, frame, target_);
        save(read(), name + " host");
        frame.worldOwner = false;
        renderer_.draw(visitor, frame, target_);
        picture = read();
        picture.drawn = renderer_.lastDraw();
        const GLenum problem = glGetError();
        picture.ok = problem == GL_NO_ERROR && renderer_.lastDrawShared();
        if (problem != GL_NO_ERROR) {
            expect(name + " draws without an OpenGL error", false, "error " + std::to_string(problem));
        }
        save(picture, name);
        return picture;
    }

    double lastMs() const { return lastMs_; }

private:
    Picture read() const {
        Picture picture;
        picture.rgba.resize(static_cast<size_t>(kWidth) * kHeight * 4);
        glBindFramebuffer(GL_FRAMEBUFFER, target_.fbo);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, kWidth, kHeight, GL_RGBA, GL_UNSIGNED_BYTE, picture.rgba.data());
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return picture;
    }

    void save(const Picture& picture, const std::string& name) const {
        if (folder_.empty()) {
            return;
        }
        std::error_code ec;
        const std::filesystem::path folder = pathFromUtf8(folder_);
        std::filesystem::create_directories(folder, ec);
        std::string file = name;
        std::replace(file.begin(), file.end(), ' ', '_');
        std::vector<std::uint8_t> rows(picture.rgba.size());
        const size_t stride = static_cast<size_t>(kWidth) * 4;
        for (int y = 0; y < kHeight; ++y) {
            std::copy_n(picture.rgba.begin() + static_cast<std::ptrdiff_t>(static_cast<size_t>(kHeight - 1 - y) * stride), stride, rows.begin() + static_cast<std::ptrdiff_t>(static_cast<size_t>(y) * stride));
        }
        for (size_t i = 3; i < rows.size(); i += 4) {
            const int back = (((i / 4) % kWidth) / 16 + (i / 4) / kWidth / 16) % 2 == 0 ? 40 : 60;
            const int rest = 255 - rows[i];
            for (size_t c = 1; c <= 3; ++c) {
                rows[i - c] = static_cast<std::uint8_t>(std::min(rows[i - c] + back * rest / 255, 255));
            }
            rows[i] = 255;
        }
        stbi_write_png(pathToUtf8(folder / pathFromUtf8(file + ".png")).c_str(), kWidth, kHeight, 4, rows.data(), kWidth * 4);
    }

    Engine& engine_;
    SceneRenderer& renderer_;
    json& items_;
    std::string folder_;
    RenderTarget target_;
    bool ready_ = false;
    bool passed_ = true;
    double lastMs_ = 0.0;
};

DocObject solid(PrimitiveKind kind, const char* name, Vec3 position, Vec3 scale, std::array<float, 3> color) {
    DocObject object = makeDefaultObject(kind);
    object.name = name;
    object.position = position;
    object.scale = scale;
    object.framing = true;
    object.material.color = color;
    return object;
}

SceneDoc stageDoc() {
    SceneDoc doc = makeDefaultDoc();
    doc.objects.clear();
    doc.objects.push_back(solid(PrimitiveKind::Plane, "Floor", {0.0f, -0.5f, 0.0f}, {14.0f, 1.0f, 14.0f}, {0.55f, 0.55f, 0.58f}));
    doc.objects.back().framing = false;
    DocObject cube = solid(PrimitiveKind::Cube, "Cube", {-0.9f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, {0.85f, 0.25f, 0.2f});
    cube.rotation = {0.0f, 30.0f, 0.0f};
    doc.objects.push_back(cube);
    doc.objects.push_back(solid(PrimitiveKind::Sphere, "Ball", {0.9f, 0.0f, 0.2f}, {1.0f, 1.0f, 1.0f}, {0.2f, 0.5f, 0.85f}));
    doc.objects.push_back(solid(PrimitiveKind::Cylinder, "Post", {0.2f, 0.6f, -2.4f}, {0.4f, 2.2f, 0.4f}, {0.8f, 0.75f, 0.3f}));
    doc.camera.orbitSpeed = 0.0f;
    doc.camera.distance = 0.75f;
    doc.camera.yawDegrees = 10.0f;
    doc.camera.pitchDegrees = 20.0f;
    doc.sky.intensity = 0.5f;
    return doc;
}

void checkEdges(Studio& studio, json& report) {
    SceneDoc doc = stageDoc();
    doc.objects.erase(doc.objects.begin());
    doc.background.transparent = true;
    const Picture rough = studio.shoot(doc, "edges 0");
    const int limit = sceneSampleLimit();
    report["samplesLimit"] = limit;
    int before = softEdges(rough);
    studio.expect("without smooth edges every pixel is covered or empty", rough.ok && before == 0, std::to_string(before) + " soft pixels");
    for (const int samples : {2, 4, 8}) {
        doc.look.antialias = samples;
        const Picture smooth = studio.shoot(doc, "edges " + std::to_string(samples));
        const int soft = softEdges(smooth);
        studio.expect("smooth edges " + std::to_string(samples) + "x", smooth.ok && soft > 300 && smooth.drawn.samples == std::min(samples, limit) && !smooth.drawn.extended, std::to_string(soft) + " soft pixels, " + std::to_string(smooth.drawn.samples) + " samples");
        const std::uint8_t* inside = smooth.at(0.40f, 0.31f);
        const std::uint8_t* wanted = rough.at(0.40f, 0.31f);
        studio.expect("smooth edges " + std::to_string(samples) + "x keep the surfaces", std::abs(inside[0] - wanted[0]) <= 1 && std::abs(inside[1] - wanted[1]) <= 1 && std::abs(inside[2] - wanted[2]) <= 1);
    }
    bool premultiplied = true;
    doc.look.antialias = 4;
    const Picture smooth = studio.shoot(doc, "edges again");
    for (size_t i = 0; i < smooth.rgba.size(); i += 4) {
        const int alpha = smooth.rgba[i + 3];
        premultiplied = premultiplied && smooth.rgba[i] <= alpha + 1 && smooth.rgba[i + 1] <= alpha + 1 && smooth.rgba[i + 2] <= alpha + 1;
    }
    studio.expect("smooth edges stay premultiplied", smooth.ok && premultiplied);

    SceneDoc clear = doc;
    clear.objects[1].material.opacity = 0.4f;
    clear.objects[0].material.opacity = 0.6f;
    for (const TranslucentOrder order : {TranslucentOrder::Sorted, TranslucentOrder::Weighted}) {
        clear.translucency = order;
        const std::string name = order == TranslucentOrder::Sorted ? "sorted" : "weighted";
        clear.look.antialias = 0;
        const Picture hard = studio.shoot(clear, "clear " + name + " 0");
        clear.look.antialias = 4;
        const Picture soft = studio.shoot(clear, "clear " + name + " 4");
        const double change = difference(hard, soft);
        studio.expect("smooth edges work with see-through objects, " + name, soft.ok && soft.drawn.samples > 0 && soft.drawn.used == order && change > 0.02 && change < 2.5, "difference " + number(change));
    }
}

void checkGlow(Studio& studio) {
    SceneDoc doc = stageDoc();
    doc.objects[2].material.color = {0.1f, 0.1f, 0.1f};
    doc.objects[2].material.emissive = {0.1f, 0.7f, 1.0f};
    doc.objects[2].material.emissiveStrength = 6.0f;
    const Picture plain = studio.shoot(doc, "glow off");
    doc.look.glow.enabled = true;
    const Picture shining = studio.shoot(doc, "glow on");
    const double beside = shining.light(0.685f, 0.22f, 0.705f, 0.29f) - plain.light(0.685f, 0.22f, 0.705f, 0.29f);
    studio.expect("glow shines over the edge of a bright object", shining.ok && shining.drawn.glow && beside > 6.0, "light beside the object +" + number(beside));
    doc.look.antialias = 4;
    const Picture both = studio.shoot(doc, "glow on smooth");
    studio.expect("glow works with smooth edges", both.ok && both.drawn.glow && both.drawn.samples > 0 && difference(both, shining) < 4.0, "difference " + number(difference(both, shining)));
    doc.look.antialias = 0;
    doc.objects[2].material.emissiveStrength = 0.0f;
    doc.objects[2].material.color = {1.0f, 1.0f, 1.0f};
    doc.look.glow.threshold = 1.2f;
    const Picture lit = studio.shoot(doc, "glow lit only");
    doc.look.glow.enabled = false;
    const Picture same = studio.shoot(doc, "glow lit only off");
    int largest = 0;
    const double change = difference(lit, same, &largest);
    studio.expect("a scene without bright light looks the same with glow on", lit.ok && change < 1.2, "difference " + number(change) + ", most " + std::to_string(largest));
    SceneDoc polished = stageDoc();
    polished.objects[2].material.color = {1.0f, 1.0f, 1.0f};
    polished.objects[2].material.metallic = 1.0f;
    polished.objects[2].material.roughness = 0.0f;
    polished.lights[0].intensity = 60.0f;
    const Picture bare = studio.shoot(polished, "polished");
    polished.look.glow.enabled = true;
    const Picture shiny = studio.shoot(polished, "polished glow");
    int white = 0;
    int holes = 0;
    for (size_t i = 0; i < bare.rgba.size() && bare.ok && shiny.ok; i += 4) {
        const bool bright = std::min({bare.rgba[i], bare.rgba[i + 1], bare.rgba[i + 2]}) > 250;
        white += bright ? 1 : 0;
        holes += bright && std::min({shiny.rgba[i], shiny.rgba[i + 1], shiny.rgba[i + 2]}) < 240 ? 1 : 0;
    }
    studio.expect("the reflection of a strong light on polished metal stays white with glow", white > 10 && holes == 0, std::to_string(holes) + " dark of " + std::to_string(white) + " white pixels");
    doc.background.transparent = true;
    doc.objects.erase(doc.objects.begin());
    doc.objects[1].material.emissive = {1.0f, 0.4f, 0.1f};
    doc.objects[1].material.emissiveStrength = 8.0f;
    doc.look.glow.enabled = true;
    const Picture open = studio.shoot(doc, "glow transparent");
    const std::uint8_t* halo = open.at(0.69f, 0.25f);
    studio.expect("glow reaches over a transparent background", open.ok && halo[0] > 6 && halo[3] >= halo[0], "halo " + std::to_string(halo[0]) + ", alpha " + std::to_string(halo[3]));
}

void checkFog(Studio& studio) {
    SceneDoc doc = stageDoc();
    const Picture plain = studio.shoot(doc, "fog off");
    doc.look.fog.enabled = true;
    doc.look.fog.color = {0.35f, 0.45f, 0.6f};
    doc.look.fog.density = 0.0f;
    const Picture none = studio.shoot(doc, "fog zero");
    studio.expect("fog without density changes nothing", none.ok && difference(plain, none) == 0.0);
    doc.look.fog.density = 0.6f;
    const Picture foggy = studio.shoot(doc, "fog on");
    const std::uint8_t* distant = foggy.at(0.05f, 0.95f);
    const bool colored = std::abs(distant[0] - 89) <= 2 && std::abs(distant[1] - 115) <= 2 && std::abs(distant[2] - 153) <= 2;
    studio.expect("the far background has the fog color", foggy.ok && foggy.drawn.fog && colored, std::to_string(distant[0]) + "," + std::to_string(distant[1]) + "," + std::to_string(distant[2]));
    doc.look.fog.height = 0.5f;
    doc.look.fog.density = 0.6f;
    doc.camera.pitchDegrees = 4.0f;
    const Picture low = studio.shoot(doc, "fog low");
    studio.expect("low fog is thinner higher up", low.ok && low.light(0.0f, 0.93f, 1.0f, 1.0f) < low.light(0.0f, 0.42f, 0.1f, 0.48f) - 20.0, number(low.light(0.0f, 0.93f, 1.0f, 1.0f)) + " against " + number(low.light(0.0f, 0.42f, 0.1f, 0.48f)));
    doc.camera.pitchDegrees = 20.0f;
    doc.look.fog = SceneFog{};
    const Picture layered = studio.shoot(doc, "fog from the layer", [](SceneFrame& frame) {
        frame.look.fog = 0.5f;
        frame.look.fogColor = 1.0f;
        frame.colorA = {0.0f, 0.6f, 0.3f};
    });
    const std::uint8_t* tinted = layered.at(0.05f, 0.95f);
    studio.expect("the layer control adds fog in color A", layered.ok && layered.drawn.fog && tinted[1] > tinted[0] + 60, std::to_string(tinted[0]) + "," + std::to_string(tinted[1]) + "," + std::to_string(tinted[2]));
    doc.look.sky = true;
    const Picture sky = studio.shoot(doc, "sky");
    const std::uint8_t* above = sky.at(0.5f, 0.98f);
    studio.expect("the sky is drawn behind the objects", sky.ok && sky.drawn.sky && above[2] > above[0] && above[2] > 60, std::to_string(above[0]) + "," + std::to_string(above[1]) + "," + std::to_string(above[2]));
    doc.look.sky = false;
    const Picture faded = studio.shoot(doc, "sky from the layer half", [](SceneFrame& frame) { frame.look.skyShown = 0.5f; });
    const Picture whole = studio.shoot(doc, "sky from the layer", [](SceneFrame& frame) { frame.look.skyShown = 1.0f; });
    const int half = faded.at(0.5f, 0.98f)[2];
    studio.expect("the layer control fades the sky in", faded.ok && whole.ok && difference(whole, sky) == 0.0 && half > 20 && half < above[2] - 10, std::to_string(half) + " of " + std::to_string(above[2]));
    doc.look.sky = true;
    doc.look.fog = makeFreshDoc().look.fog;
    doc.camera.pitchDegrees = 4.0f;
    const Picture night = studio.shoot(doc, "sky and black fog");
    studio.expect("the black fog of a new scene leaves the sky visible", night.ok && night.light(0.3f, 0.9f, 0.7f, 1.0f) > 60.0 && night.light(0.0f, 0.45f, 0.1f, 0.5f) < 20.0, number(night.light(0.3f, 0.9f, 0.7f, 1.0f)) + " above, " + number(night.light(0.0f, 0.45f, 0.1f, 0.5f)) + " at the horizon");
    doc.look.fog.enabled = true;
    doc.look.fog.color = {0.35f, 0.45f, 0.6f};
    doc.look.fog.start = 1.5f;
    doc.look.fog.height = 0.4f;
    doc.look.fog.density = 0.8f;
    doc.look.antialias = 4;
    doc.look.glow.enabled = true;
    doc.camera.pitchDegrees = 4.0f;
    studio.shoot(doc, "sky and low fog");
}

void checkShadows(Studio& studio) {
    SceneDoc doc = stageDoc();
    doc.lights[0].position = {0.7f, 0.9f, 0.3f};
    const Picture without = studio.shoot(doc, "shadow off");
    doc.lights[0].shadow = true;
    const Picture with = studio.shoot(doc, "shadow on");
    double darker = 0.0;
    int brighter = 0;
    for (size_t i = 0; i < with.rgba.size() && with.ok && without.ok; i += 4) {
        const int change = static_cast<int>(without.rgba[i + 1]) - static_cast<int>(with.rgba[i + 1]);
        darker += change > 25 ? 1.0 : 0.0;
        brighter += change < -2 ? 1 : 0;
    }
    const double share = darker / (kWidth * kHeight);
    studio.expect("a directional light casts shadows", with.ok && with.drawn.shadows == 1 && share > 0.008 && share < 0.2, "darker share " + number(share * 100.0) + " %");
    studio.expect("a shadow makes nothing brighter", brighter == 0, std::to_string(brighter) + " pixels");
    const auto litFloor = [&without](const Picture& picture) { return std::fabs(picture.light(0.72f, 0.02f, 0.98f, 0.42f) - without.light(0.72f, 0.02f, 0.98f, 0.42f)); };
    studio.expect("lit surfaces have no shadow stripes", with.ok && litFloor(with) < 0.1, "difference " + number(litFloor(with)));
    int halfDark[2] = {0, 0};
    for (const float softness : {0.0f, 1.0f}) {
        doc.look.shadow.softness = softness;
        const Picture edge = studio.shoot(doc, softness > 0.5f ? "shadow soft" : "shadow hard");
        studio.expect(softness > 0.5f ? "a soft shadow has no stripes" : "a hard shadow has no stripes", edge.ok && litFloor(edge) < 0.1, "difference " + number(litFloor(edge)));
        for (size_t i = 0; i < edge.rgba.size() && edge.ok; i += 4) {
            const int change = static_cast<int>(without.rgba[i]) - static_cast<int>(edge.rgba[i]);
            halfDark[softness > 0.5f ? 1 : 0] += change > 12 && change < 90 ? 1 : 0;
        }
    }
    studio.expect("softness makes the edge of a shadow wider", halfDark[1] > halfDark[0] * 2, std::to_string(halfDark[0]) + " then " + std::to_string(halfDark[1]) + " half dark pixels");
    doc.look.shadow.size = 512;
    const Picture coarse = studio.shoot(doc, "shadow 512");
    studio.expect("the shadow resolution can be chosen", coarse.ok && coarse.drawn.shadowSize == 512 && litFloor(coarse) < 0.1, "difference " + number(litFloor(coarse)));
    doc.look.shadow = SceneShadowLook{};
    doc.objects[1].material.opacity = 0.4f;
    const Picture glassy = studio.shoot(doc, "shadow see-through");
    studio.expect("a see-through object casts no shadow", glassy.ok && glassy.drawn.shadowTriangles < with.drawn.shadowTriangles);
}

SceneDoc clubDoc() {
    SceneDoc doc = stageDoc();
    doc.sky.intensity = 0.12f;
    doc.lights.clear();
    DocLight left = makeDefaultLight(LightKind::Spot);
    left.position = {-2.2f, 2.8f, 1.4f};
    left.target = {-0.9f, -0.4f, 0.0f};
    left.color = {0.3f, 0.6f, 1.0f};
    left.angle = 30.0f;
    left.intensity = 60.0f;
    doc.lights.push_back(left);
    DocLight right = left;
    right.position = {2.4f, 2.8f, 0.8f};
    right.target = {0.9f, -0.4f, 0.2f};
    right.color = {1.0f, 0.35f, 0.6f};
    doc.lights.push_back(right);
    doc.camera.distance = 1.0f;
    doc.camera.pitchDegrees = 12.0f;
    return doc;
}

void checkSpots(Studio& studio) {
    SceneDoc doc = clubDoc();
    for (DocLight& light : doc.lights) {
        light.beam = 0.0f;
        light.shadow = false;
    }
    const Picture open = studio.shoot(doc, "spots");
    studio.expect("spotlights light only their cone", open.ok && open.drawn.extended && open.drawn.lights == 2 && open.light(0.55f, 0.26f, 0.63f, 0.29f) > open.light(0.76f, 0.12f, 0.82f, 0.15f) + 40.0, number(open.light(0.55f, 0.26f, 0.63f, 0.29f)) + " against " + number(open.light(0.76f, 0.12f, 0.82f, 0.15f)));
    for (DocLight& light : doc.lights) {
        light.shadow = true;
    }
    const Picture shaded = studio.shoot(doc, "spots shadows");
    studio.expect("two spotlights cast shadows", shaded.ok && shaded.drawn.shadows == 2 && difference(open, shaded) > 0.15, "difference " + number(difference(open, shaded)));
    for (DocLight& light : doc.lights) {
        light.beam = 1.5f;
    }
    const Picture beams = studio.shoot(doc, "spots beams");
    const auto air = [&](float x, float y) { return beams.light(x - 0.02f, y - 0.03f, x + 0.02f, y + 0.03f) - shaded.light(x - 0.02f, y - 0.03f, x + 0.02f, y + 0.03f); };
    studio.expect("light beams can be seen in the air", beams.ok && beams.drawn.beams == 2 && air(0.274f, 0.70f) > 25.0 && air(0.70f, 0.70f) > 25.0 && std::fabs(air(0.5f, 0.95f)) < 1.0, "left +" + number(air(0.274f, 0.70f)) + ", right +" + number(air(0.70f, 0.70f)) + ", between +" + number(air(0.5f, 0.95f)));
    doc.look.antialias = 4;
    doc.look.glow.enabled = true;
    doc.look.fog.enabled = true;
    doc.look.fog.color = {0.05f, 0.05f, 0.09f};
    const Picture all = studio.shoot(doc, "spots everything");
    studio.expect("beams, fog, glow, shadows and smooth edges work together", all.ok && all.drawn.beams == 2 && all.drawn.glow && all.drawn.fog && all.drawn.shadows == 2 && all.drawn.samples > 0);
    doc.background.transparent = true;
    doc.objects.erase(doc.objects.begin());
    studio.shoot(doc, "spots transparent");

    SceneRenderer& renderer = studio.renderer();
    renderer.setEffects(SceneEffects::Off);
    const Picture off = studio.shoot(clubDoc(), "effects off");
    studio.expect("3D effects off draws the scene without them", off.ok && off.drawn.samples == 0 && !off.drawn.glow && off.drawn.beams == 0 && off.drawn.shadows == 0 && difference(off, open) < 0.5, "difference " + number(difference(off, open)));
    renderer.setEffects(SceneEffects::Reduced);
    SceneDoc heavy = clubDoc();
    heavy.look.antialias = 8;
    heavy.look.shadow.size = 4096;
    heavy.look.shadow.softness = 0.0f;
    const Picture reduced = studio.shoot(heavy, "effects reduced");
    studio.expect("reduced 3D effects use fewer samples and smaller shadows", reduced.ok && reduced.drawn.samples == 2 && reduced.drawn.shadowSize == 1024 && reduced.drawn.beams == 2);
    renderer.setEffects(SceneEffects::Automatic);
    renderer.setQualityLevel(kSceneQualityLevels - 1);
    const Picture lowest = studio.shoot(heavy, "effects lowest");
    studio.expect("the automatic quality can drop beams and smooth edges", lowest.ok && lowest.drawn.samples == 0 && lowest.drawn.beams == 0 && lowest.drawn.shadowSize == 512);
    for (int i = 0; i < 4; ++i) {
        studio.shoot(stageDoc(), "effects not wanted");
    }
    const bool idle = !renderer.looksInUse();
    SceneDoc smooth = stageDoc();
    smooth.look.antialias = 4;
    const Picture dropped = studio.shoot(smooth, "edges lowest");
    studio.expect("the automatic quality can give dropped smooth edges back", idle && dropped.ok && dropped.drawn.samples == 0 && renderer.looksInUse());
    renderer.setQualityLevel(0);
    renderer.setAntialias(4);
    const Picture forced = studio.shoot(stageDoc(), "edges forced");
    studio.expect("the setting smooths scenes that have no smooth edges of their own", forced.ok && forced.drawn.samples == std::min(4, sceneSampleLimit()));
    renderer.setAntialias(-1);
}

void checkGlass(Studio& studio) {
    SceneDoc doc = stageDoc();
    doc.objects[2].material.shading = MaterialShading::Glass;
    doc.objects[2].material.glass = glassPresets()[static_cast<size_t>(std::max(glassPresetIndex("crystal"), 0))].settings;
    const Picture plain = studio.shoot(doc, "glass plain");
    doc.look.antialias = 4;
    const Picture smooth = studio.shoot(doc, "glass smooth");
    studio.expect("glass works with smooth edges", smooth.ok && studio.renderer().lastSnapshotTaken() && difference(plain, smooth) < 3.0, "difference " + number(difference(plain, smooth)));
    doc.look.glow.enabled = true;
    doc.look.glow.threshold = 2.0f;
    const Picture lit = studio.shoot(doc, "glass scene light");
    studio.expect("glass looks the same in the scene light target", lit.ok && studio.renderer().lastSnapshotTaken() && difference(lit, smooth) < 2.0, "difference " + number(difference(lit, smooth)));
}

struct WallPicture {
    GLuint texture = 0;
    static constexpr int kSide = 160;
    static constexpr int kRise = 90;

    WallPicture() {
        std::vector<std::uint8_t> pixels(static_cast<size_t>(kSide) * kRise * 4);
        for (int y = 0; y < kRise; ++y) {
            for (int x = 0; x < kSide; ++x) {
                const bool right = x >= kSide / 2;
                const bool top = y >= kRise / 2;
                const std::uint8_t color[4][3] = {{200, 40, 40}, {40, 200, 40}, {40, 40, 200}, {220, 220, 60}};
                const std::uint8_t* c = color[(top ? 2 : 0) + (right ? 1 : 0)];
                std::copy_n(c, 3, &pixels[(static_cast<size_t>(y) * kSide + static_cast<size_t>(x)) * 4]);
                pixels[(static_cast<size_t>(y) * kSide + static_cast<size_t>(x)) * 4 + 3] = 255;
            }
        }
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kSide, kRise, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    ~WallPicture() { glDeleteTextures(1, &texture); }
};

void checkPictures(Studio& studio) {
    const WallPicture wall;
    const auto show = [&wall](SceneFrame& frame) { frame.pictures[0] = {wall.texture, WallPicture::kSide, WallPicture::kRise}; };
    SceneDoc doc = makeDefaultDoc();
    doc.objects.clear();
    DocObject screen = solid(PrimitiveKind::Cube, "Wall", {0.0f, 0.0f, 0.0f}, {3.2f, 1.8f, 0.1f}, {0.8f, 0.8f, 0.8f});
    screen.material.picture.kind = PictureKind::Below;
    doc.objects.push_back(screen);
    doc.camera.orbitSpeed = 0.0f;
    doc.camera.pitchDegrees = 0.0f;
    doc.camera.distance = 0.5f;
    const auto corner = [](const Picture& picture, float x, float y, int r, int g, int b) {
        const std::uint8_t* p = picture.at(x, y);
        return std::max({std::abs(p[0] - r), std::abs(p[1] - g), std::abs(p[2] - b)});
    };
    const auto quarters = [&](const Picture& picture) {
        return std::max({corner(picture, 0.35f, 0.35f, 200, 40, 40), corner(picture, 0.65f, 0.35f, 40, 200, 40), corner(picture, 0.35f, 0.65f, 40, 40, 200), corner(picture, 0.65f, 0.65f, 220, 220, 60)});
    };
    const Picture led = studio.shoot(doc, "wall led", show);
    studio.expect("an LED wall shows the picture upright in its own colors", led.ok && led.drawn.pictures == 1 && quarters(led) <= 14, "largest error " + std::to_string(quarters(led)));
    doc.look.glow.enabled = true;
    doc.look.antialias = 4;
    const Picture glowing = studio.shoot(doc, "wall led glow", show);
    int largest = 0;
    const double change = difference(led, glowing, &largest);
    studio.expect("an LED wall at brightness 1 does not glow", glowing.ok && change < 1.0, "difference " + number(change));
    doc.objects[0].material.picture.light = 3.0f;
    const Picture bright = studio.shoot(doc, "wall led bright", show);
    studio.expect("a brighter LED wall glows", bright.ok && bright.light(0.81f, 0.55f, 0.84f, 0.75f) > glowing.light(0.81f, 0.55f, 0.84f, 0.75f) + 5.0);
    doc.look = SceneLook{};
    doc.objects[0].material.picture.light = 1.0f;
    doc.objects[0].scale = {1.8f, 1.8f, 0.1f};
    doc.camera.distance = 0.62f;
    for (const PictureFit fit : {PictureFit::Stretch, PictureFit::Whole, PictureFit::Fill}) {
        doc.objects[0].material.picture.fit = fit;
        const Picture square = studio.shoot(doc, std::string("wall square ") + (fit == PictureFit::Stretch ? "stretch" : (fit == PictureFit::Whole ? "fit" : "fill")), show);
        const std::uint8_t* top = square.at(0.5f, 0.86f);
        if (fit == PictureFit::Whole) {
            studio.expect("a wide picture on a square surface keeps its shape and leaves bars", square.ok && top[0] + top[1] + top[2] < 60, std::to_string(top[0]) + "," + std::to_string(top[1]) + "," + std::to_string(top[2]));
        } else {
            studio.expect(fit == PictureFit::Fill ? "fill covers the whole surface" : "stretch covers the whole surface", square.ok && top[0] + top[1] + top[2] > 150);
        }
    }
    doc.objects[0].scale = {3.2f, 1.8f, 0.1f};
    doc.camera.distance = 0.5f;
    doc.objects[0].material.picture.use = PictureUse::Color;
    studio.shoot(doc, "wall surface", show);
    doc.objects[0].material.picture.use = PictureUse::Light;
    const Picture missing = studio.shoot(doc, "wall missing");
    studio.expect("a missing picture leaves the wall dark", missing.ok && missing.drawn.missingPictures == 1 && missing.light(0.3f, 0.3f, 0.7f, 0.7f) < 20.0, "light " + number(missing.light(0.3f, 0.3f, 0.7f, 0.7f)));

    SceneDoc kinds = makeDefaultDoc();
    kinds.objects.clear();
    kinds.camera.orbitSpeed = 0.0f;
    kinds.camera.pitchDegrees = 14.0f;
    kinds.camera.distance = 0.62f;
    const PrimitiveKind list[] = {PrimitiveKind::Sphere, PrimitiveKind::Cube, PrimitiveKind::Cylinder, PrimitiveKind::Cone, PrimitiveKind::Plane, PrimitiveKind::Torus, PrimitiveKind::TorusKnot, PrimitiveKind::Capsule, PrimitiveKind::Pyramid, PrimitiveKind::Ring, PrimitiveKind::Tube, PrimitiveKind::Disc, PrimitiveKind::Prism, PrimitiveKind::Icosphere};
    int index = 0;
    for (const PrimitiveKind kind : list) {
        DocObject object = solid(kind, primitiveLabel(kind), {static_cast<float>(index % 5) * 1.3f - 2.6f, 1.2f - static_cast<float>(index / 5) * 1.3f, 0.0f}, {1.0f, 1.0f, 1.0f}, {0.8f, 0.8f, 0.8f});
        object.material.picture.kind = PictureKind::Below;
        object.rotation = {0.0f, kind == PrimitiveKind::Cube ? 20.0f : 0.0f, 0.0f};
        if (kind == PrimitiveKind::Plane || kind == PrimitiveKind::Disc) {
            object.rotation = {60.0f, 0.0f, 0.0f};
        }
        kinds.objects.push_back(object);
        ++index;
    }
    studio.shoot(kinds, "pictures on all shapes", show);
}

void checkClubStage(Studio& studio) {
    const WallPicture wall;
    const auto show = [&wall](SceneFrame& frame) { frame.pictures[0] = {wall.texture, WallPicture::kSide, WallPicture::kRise}; };
    const std::vector<BuiltinDocInfo>& docs = builtinDocs();
    const auto found = std::find_if(docs.begin(), docs.end(), [](const BuiltinDocInfo& info) { return std::string(info.name) == "Club Stage Mesh"; });
    if (found == docs.end()) {
        studio.expect("the built-in stage is there", false);
        return;
    }
    const Picture stage = studio.shoot(found->make(), "club stage", show);
    studio.expect("the built-in stage shows the picture on its walls and four beams", stage.ok && stage.drawn.pictures == 3 && stage.drawn.beams == 4 && stage.drawn.shadows == 2 && stage.drawn.glow && stage.drawn.samples > 0, std::to_string(stage.drawn.pictures) + " pictures, " + std::to_string(stage.drawn.beams) + " beams, " + std::to_string(stage.drawn.shadows) + " shadows");
}

void checkText(Studio& studio) {
    SceneDoc doc = makeDefaultDoc();
    doc.objects.clear();
    DocObject text = makeDefaultObject(PrimitiveKind::Text);
    text.text.text = "Ag%8&\nBO\xC3\x84\xC3\x9F";
    text.material.color = {0.9f, 0.6f, 0.2f};
    text.material.roughness = 0.35f;
    doc.objects.push_back(text);
    doc.camera.orbitSpeed = 0.0f;
    doc.camera.yawDegrees = -24.0f;
    doc.camera.pitchDegrees = 10.0f;
    doc.look.antialias = 4;
    const Picture picture = studio.shoot(doc, "text");
    const double lit = picture.light(0.2f, 0.1f, 0.8f, 0.9f);
    studio.expect("3D text is drawn", picture.ok && lit > 12.0, "light " + number(lit));
    doc.objects[0].text.text = "O";
    doc.camera.yawDegrees = 0.0f;
    doc.camera.pitchDegrees = 0.0f;
    const Picture ring = studio.shoot(doc, "text hole");
    studio.expect("letters keep their holes", ring.ok && ring.light(0.49f, 0.48f, 0.51f, 0.52f) < 4.0 && ring.light(0.3f, 0.3f, 0.7f, 0.7f) > 10.0, "middle " + number(ring.light(0.49f, 0.48f, 0.51f, 0.52f)));
    doc.objects[0].text.text = "NyrexVJ";
    doc.objects[0].text.style.bevel = 0.06f;
    doc.objects[0].text.style.depth = 0.5f;
    doc.camera.yawDegrees = 30.0f;
    doc.camera.pitchDegrees = 18.0f;
    studio.shoot(doc, "text bevel");
    doc.objects[0].text.text = "{title}";
    const auto say = [](const std::string& title, bool wait) {
        return [title, wait](ScenePlayer& player) {
            TokenValues values;
            values.title = title;
            player.texts().update(player.scene(), values, 0, wait);
        };
    };
    const auto whole = [](const Picture& shown) { return shown.light(0.0f, 0.0f, 1.0f, 1.0f); };
    const Picture silent = studio.shoot(doc, "text live without words", {}, {}, say("", true));
    const Picture early = studio.shoot(doc, "text live not ready", {}, {}, say("DJ Nova", false));
    const Picture spoken = studio.shoot(doc, "text live", {}, {}, say("DJ Nova", true));
    studio.expect("a live text without words draws nothing", silent.ok && spoken.ok && whole(spoken) > whole(silent) + 1.0, number(whole(silent)) + " against " + number(whole(spoken)));
    studio.expect("a live text shows nothing until its letters are ready", early.ok && difference(early, silent) == 0.0, "difference " + number(difference(early, silent)));
    const DocObject one = doc.objects[0];
    for (int i = 1; i < 24; ++i) {
        doc.objects.push_back(one);
        doc.objects.back().text.text = "{title} " + std::to_string(i);
        doc.objects.back().position = {0.0f, 0.4f * static_cast<float>(i), 0.0f};
    }
    size_t built = 0;
    studio.shoot(doc, "text live many", {}, {}, [&built](ScenePlayer& player) {
        TokenValues values;
        const auto begin = std::chrono::steady_clock::now();
        for (int step = 0; built < 48 && std::chrono::steady_clock::now() - begin < std::chrono::seconds(60); ++step) {
            values.title = built < 24 ? "First" : "Second";
            player.texts().update(player.scene(), values, 0, false);
            built = player.texts().builds();
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    });
    studio.expect("every one of many live texts gets its turn", built >= 48, std::to_string(built) + " texts built");
}

void checkWireframe(Studio& studio) {
    SceneDoc doc = stageDoc();
    const Picture full = studio.shoot(doc, "wire off");
    doc.objects[1].material.wireframe = true;
    doc.objects[2].material.wireframe = true;
    const Picture lines = studio.shoot(doc, "wire on");
    const double change = difference(full, lines);
    studio.expect("a wireframe object shows what is behind it", lines.ok && change > 0.5, "difference " + number(change));
    doc.look.antialias = 4;
    const Picture smooth = studio.shoot(doc, "wire smooth");
    studio.expect("a wireframe object works with smooth edges", smooth.ok && difference(lines, smooth) < 3.0, "difference " + number(difference(lines, smooth)));
}

void checkDepthPicture(Studio& studio) {
    SceneDoc doc = stageDoc();
    doc.objects.erase(doc.objects.begin());
    std::vector<float> first;
    for (const int samples : {0, 4}) {
        doc.look.antialias = samples;
        const Picture picture = studio.shoot(doc, "depth " + std::to_string(samples), [](SceneFrame& frame) { frame.wantsDepth = true; });
        const GLuint texture = studio.renderer().depthPicture();
        GLint width = 0;
        GLint height = 0;
        std::vector<float> values;
        if (texture != 0) {
            glBindTexture(GL_TEXTURE_2D, texture);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
            values.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glGetTexImage(GL_TEXTURE_2D, 0, GL_RED, GL_FLOAT, values.data());
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        const auto at = [&](float x, float y) { return values.empty() ? -1.0f : values[static_cast<size_t>(y * static_cast<float>(height - 1)) * static_cast<size_t>(width) + static_cast<size_t>(x * static_cast<float>(width - 1))]; };
        int empty = 0;
        float nearest = 0.0f;
        for (const float value : values) {
            empty += value == 0.0f ? 1 : 0;
            nearest = std::max(nearest, value);
        }
        const std::string name = samples > 0 ? "with smooth edges" : "without smooth edges";
        studio.expect("the depth picture is near in front and empty behind, " + name, picture.ok && width == kWidth / 2 && height == kHeight / 2 && at(0.02f, 0.02f) == 0.0f && nearest > 0.55f && nearest <= 1.0f && empty > width * height / 4, "nearest " + number(nearest) + ", empty " + std::to_string(empty));
        if (samples == 0) {
            first = std::move(values);
        } else {
            double change = 0.0;
            for (size_t i = 0; i < values.size() && i < first.size(); ++i) {
                change += std::fabs(static_cast<double>(values[i]) - first[i]);
            }
            change /= static_cast<double>(std::max(values.size(), static_cast<size_t>(1)));
            studio.expect("smooth edges do not change the depth picture", !first.empty() && first.size() == values.size() && change < 0.01, "difference " + number(change));
        }
    }
    studio.shoot(doc, "depth not wanted");
    studio.expect("a scene without a depth effect makes no depth picture", studio.renderer().depthPicture() == 0);
}

void checkSharedWorld(Studio& studio) {
    const auto covered = [](const Picture& picture) {
        int count = 0;
        for (size_t i = 3; i < picture.rgba.size(); i += 4) {
            count += picture.rgba[i] > 247 ? 1 : 0;
        }
        return count;
    };
    SceneDoc owner = stageDoc();
    owner.look.antialias = 4;
    owner.look.glow.enabled = true;
    owner.look.fog.enabled = true;
    owner.look.fog.density = 0.4f;
    owner.lights[0].shadow = true;
    SceneDoc guest = stageDoc();
    guest.objects = {solid(PrimitiveKind::Icosphere, "Guest", {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 1.0f}, {0.9f, 0.6f, 0.2f})};
    const Picture open = studio.shootGuest(owner, guest, "world guest");
    studio.expect("a layer in a shared world takes the look of the lowest layer", open.ok && open.drawn.samples > 0 && open.drawn.sceneLight && open.drawn.fog && covered(open) > 200 && softEdges(open) > 20, std::to_string(covered(open)) + " covered, " + std::to_string(softEdges(open)) + " soft pixels");
    DocObject wall = solid(PrimitiveKind::Cube, "Wall", {0.0f, 1.0f, 2.2f}, {30.0f, 30.0f, 0.1f}, {0.4f, 0.4f, 0.4f});
    wall.framing = false;
    owner.objects.push_back(wall);
    const Picture hidden = studio.shootGuest(owner, guest, "world hidden");
    studio.expect("an object of the lowest layer hides the other layers of the world", hidden.ok && covered(hidden) == 0, std::to_string(covered(hidden)) + " covered pixels");
}

void checkCost(Studio& studio, json& report) {
    json& times = report["lookMs"];
    const auto measure = [&](const char* name, const SceneDoc& doc) {
        studio.shoot(doc, std::string("time ") + name);
        double best = 1e9;
        for (int i = 0; i < 3; ++i) {
            studio.shoot(doc, std::string("time ") + name);
            best = std::min(best, studio.lastMs());
        }
        times[name] = best;
        logLine("Scene self test look: " + std::string(name) + " " + number(best) + " ms");
    };
    SceneDoc doc = stageDoc();
    measure("plain", doc);
    doc.look.antialias = 4;
    measure("smooth edges 4x", doc);
    doc.look.antialias = 0;
    doc.look.glow.enabled = true;
    measure("glow", doc);
    doc.look.glow.enabled = false;
    doc.look.fog.enabled = true;
    measure("fog", doc);
    doc.look.fog.enabled = false;
    doc.lights[0].shadow = true;
    measure("shadow", doc);
    measure("two spotlights with beams", clubDoc());
}

void checkMemory(Studio& studio, json& report) {
    SceneDoc doc = clubDoc();
    doc.look.antialias = 4;
    doc.look.glow.enabled = true;
    studio.shoot(doc, "memory");
    const size_t used = studio.renderer().lookBytes();
    report["lookBytes"] = used;
    for (std::uint64_t i = 0; i < 2 * kSceneIdleFrames + 5; ++i) {
        studio.renderer().beginFrame();
    }
    const size_t left = studio.renderer().lookBytes();
    studio.expect("the picture buffers are freed when no scene needs them", used > 0 && left == 0, std::to_string(used / 1024) + " KiB, then " + std::to_string(left / 1024) + " KiB");
}

}

bool runSceneLookChecks(Engine& engine, json& items, json& report, const std::string& pictureFolder) {
    Studio studio(engine, items, pictureFolder);
    if (!studio.ready() || !engine.sceneRenderer().lookReady()) {
        studio.expect("the shaders for the 3D look are ready", false);
        return false;
    }
    engine.sceneRenderer().setQualityLevel(0);
    engine.sceneRenderer().setEffects(SceneEffects::Automatic);
    engine.sceneRenderer().setAntialias(-1);
    checkEdges(studio, report);
    checkGlow(studio);
    checkFog(studio);
    checkShadows(studio);
    checkSpots(studio);
    checkGlass(studio);
    checkPictures(studio);
    checkClubStage(studio);
    checkText(studio);
    checkWireframe(studio);
    checkDepthPicture(studio);
    checkSharedWorld(studio);
    checkCost(studio, report);
    checkMemory(studio, report);
    return studio.passed();
}

int runSceneLookSelfTest(Engine& engine, const std::string& pictureFolder, const std::string& outputPath) {
    json items = json::array();
    json report;
    report["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const bool passed = runSceneLookChecks(engine, items, report, pictureFolder);
    int failed = 0;
    for (const json& item : items) {
        failed += item["passed"].get<bool>() ? 0 : 1;
    }
    logLine("Scene self test look: " + std::to_string(items.size() - static_cast<size_t>(failed)) + " passed, " + std::to_string(failed) + " failed");
    report["checks"] = std::move(items);
    report["passed"] = passed;
    if (!outputPath.empty()) {
        std::ofstream file(pathFromUtf8(outputPath), std::ios::binary);
        file << report.dump(2);
    }
    return passed ? 0 : 1;
}

}
