#include "app/stagesim_selftest.hpp"

#include "control/pixel_out.hpp"
#include "core/gpu_diag.hpp"
#include "core/log.hpp"
#include "core/pixel_map.hpp"
#include "core/spatial_depth.hpp"
#include "core/stage_sim.hpp"
#include "render/engine.hpp"
#include "render/pixel_sampler.hpp"
#include "render/recorder.hpp"
#include "render/stage_sim_view.hpp"

#include <glad/gl.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

namespace {

using json = nlohmann::json;

class CheckList {
public:
    void check(const std::string& name, bool ok, const std::string& detail = std::string()) {
        json item = json::object();
        item["name"] = name;
        item["ok"] = ok;
        if (!detail.empty()) {
            item["detail"] = detail;
        }
        items_.push_back(item);
        if (!ok) {
            ++failed_;
            logLine("Stage simulator self test failed: " + name + (detail.empty() ? std::string() : " (" + detail + ")"));
        }
    }

    int failed() const { return failed_; }
    const json& items() const { return items_; }

private:
    json items_ = json::array();
    int failed_ = 0;
};

std::string number(double value, int digits = 2) {
    char text[48];
    std::snprintf(text, sizeof(text), "%.*f", digits, value);
    return text;
}

struct Rgb {
    int r = 0;
    int g = 0;
    int b = 0;
};

Rgb pixelAt(const std::vector<std::uint8_t>& rgba, int width, int height, float viewX, float viewY) {
    const int x = std::clamp(static_cast<int>(std::lround(viewX * static_cast<float>(width))), 0, width - 1);
    const int row = std::clamp(static_cast<int>(std::lround((1.0f - viewY) * static_cast<float>(height))), 0, height - 1);
    const size_t at = (static_cast<size_t>(row) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u;
    return {rgba[at], rgba[at + 1], rgba[at + 2]};
}

bool isRed(const Rgb& c) { return c.r > 200 && c.g < 60 && c.b < 60; }
bool isGreen(const Rgb& c) { return c.g > 200 && c.r < 60 && c.b < 60; }
bool isBlue(const Rgb& c) { return c.b > 200 && c.r < 100 && c.g < 120; }
bool isYellow(const Rgb& c) { return c.r > 200 && c.g > 200 && c.b < 100; }
bool isDark(const Rgb& c) { return c.r < 40 && c.g < 40 && c.b < 40; }

OutputSet noOutputs() {
    OutputSet outputs = defaultOutputs();
    for (OutputSpec& spec : outputs) {
        spec.enabled = false;
    }
    return outputs;
}

OutputMapping projectorMap(Vec3f position = {0.0f, 1.5f, 6.0f}, float yaw = 0.0f, float fovY = 30.0f) {
    OutputMapping map;
    map.spatial = defaultSpatialSetup();
    map.spatial.projector.pose.position = position;
    map.spatial.projector.pose.yaw = yaw;
    map.spatial.projector.lens.fovY = fovY;
    return map;
}

OutputSet withProjectors(std::initializer_list<OutputMapping> maps) {
    OutputSet outputs = noOutputs();
    size_t index = 0;
    for (const OutputMapping& map : maps) {
        outputs[index].enabled = true;
        outputs[index].map = map;
        ++index;
    }
    return outputs;
}

Vec3f wallPoint(float a, float b) {
    return surfacePoint(SpatialSurface{}, a, b);
}

struct Frame {
    std::vector<std::uint8_t> rgba;
    int width = 0;
    int height = 0;
    SpatialDevice camera;
};

bool shoot(StageSimView& view, const StageSimConfig& config, const OutputSet& outputs, const PixelMapConfig* pixels, const SpatialDevice& camera, unsigned int texture, const std::vector<std::uint8_t>* led, Frame& frame) {
    const StageScene scene = buildStageScene(config, outputs, pixels);
    view.setScene(config, scene);
    view.setPattern(config.settings.picture);
    view.render(camera, texture, led);
    glFinish();
    frame.camera = camera;
    frame.camera.lens.aspect = static_cast<float>(view.width()) / static_cast<float>(view.height());
    frame.width = view.width();
    frame.height = view.height();
    return view.readPixels(frame.rgba);
}

Rgb seen(const Frame& frame, const Vec3f& world) {
    const ProjectedPoint p = projectPoint(frame.camera, world);
    return pixelAt(frame.rgba, frame.width, frame.height, p.x, p.y);
}

SpatialDevice audienceCamera() {
    SpatialDevice device;
    device.pose = poseLookAt({0.0f, 1.6f, 9.0f}, {0.0f, 1.6f, 0.0f});
    device.lens.fovY = 55.0f;
    device.lens.aspect = 16.0f / 9.0f;
    device.lens.nearPlane = 0.05f;
    device.lens.farPlane = 600.0f;
    return device;
}

struct RegressionScene {
    const char* name;
    StageSimConfig config;
    OutputSet outputs;
    SpatialDevice camera;
    bool led = false;
};

std::vector<RegressionScene> regressionScenes() {
    std::vector<RegressionScene> scenes;
    {
        RegressionScene s{"wall_grid", {}, withProjectors({projectorMap()}), audienceCamera()};
        s.config.settings.picture = StagePicture::Grid;
        scenes.push_back(s);
    }
    {
        OutputMapping left = projectorMap({-2.0f, 1.5f, 6.0f});
        OutputMapping right = projectorMap({2.0f, 1.5f, 6.0f});
        for (const SpatialSurface& face : boxSurfaces("Pillar", {0.0f, 1.2f, 2.0f}, 1.0f, 2.4f, 1.0f)) {
            left.spatial.surfaces.push_back(face);
            right.spatial.surfaces.push_back(face);
        }
        SpatialDevice camera = audienceCamera();
        camera.pose = poseLookAt({3.0f, 2.2f, 9.0f}, {0.0f, 1.4f, 0.0f});
        RegressionScene s{"pillar_two_projectors", {}, withProjectors({left, right}), camera};
        s.config.settings.picture = StagePicture::Bars;
        scenes.push_back(s);
    }
    {
        RegressionScene s{"platforms_led", {}, withProjectors({projectorMap()}), audienceCamera()};
        s.config.settings.picture = StagePicture::Grid;
        StagePlatform a;
        a.center = {-1.0f, 0.25f, 2.0f};
        StagePlatform b;
        b.center = {0.3f, 0.25f, 2.3f};
        addStagePlatform(s.config, a);
        addStagePlatform(s.config, b);
        StageWall wall;
        wall.fixture = 0;
        wall.center = {1.5f, 1.8f, 0.0f};
        wall.width = 4.0f;
        wall.height = 2.0f;
        addStageWall(s.config, wall);
        s.led = true;
        scenes.push_back(s);
    }
    {
        StageOrbit orbit;
        orbit.target = {0.0f, 1.5f, 0.0f};
        orbit.yaw = 25.0f;
        orbit.pitch = -20.0f;
        orbit.distance = 120.0f;
        orbit.fovY = 20.0f;
        RegressionScene s{"far_orbit", {}, withProjectors({projectorMap()}), stageOrbitDevice(orbit, 16.0f / 9.0f)};
        s.config.settings.picture = StagePicture::Grid;
        StagePlatform a;
        a.center = {-1.0f, 0.25f, 2.0f};
        addStagePlatform(s.config, a);
        scenes.push_back(s);
    }
    return scenes;
}

bool shootRegression(StageSimView& view, const RegressionScene& scene, Frame& frame) {
    PixelMapConfig pixels;
    PixelFixture matrix = makePixelMatrix(4, 2);
    matrix.serpentine = false;
    pixels.fixtures.push_back(matrix);
    std::vector<std::uint8_t> led;
    for (int i = 0; i < 8; ++i) {
        led.insert(led.end(), {static_cast<std::uint8_t>(30 * i + 20), static_cast<std::uint8_t>(255 - 30 * i), 160, 255});
    }
    return shoot(view, scene.config, scene.outputs, scene.led ? &pixels : nullptr, scene.camera, 0, scene.led ? &led : nullptr, frame);
}

void testCreation(CheckList& recorder, json& report) {
    StageSimView view;
    recorder.check("view: not ready before create", !view.ready() && view.texture() == 0 && view.bytes() == 0);
    const bool created = view.create(640, 360);
    recorder.check("view: create works", created, view.error());
    if (!created) {
        return;
    }
    recorder.check("view: size is kept", view.width() == 640 && view.height() == 360 && view.texture() != 0);
    recorder.check("view: no GL error after create", glGetError() == GL_NO_ERROR);
    const size_t small = view.bytes();
    recorder.check("view: small size takes 8 bytes per pixel", small == 640u * 360u * 8u, std::to_string(small));
    view.release();
    recorder.check("view: release frees everything", !view.ready() && view.texture() == 0 && view.bytes() == 0);
    recorder.check("view: no GL error after release", glGetError() == GL_NO_ERROR);
    recorder.check("view: create works again", view.create(1280, 720));
    report["bytes1280x720"] = static_cast<double>(view.bytes());
    recorder.check("view: large size stays small in video memory", view.bytes() < 16u * 1024u * 1024u, number(static_cast<double>(view.bytes()) / (1024.0 * 1024.0), 2) + " MiB");
    recorder.check("view: tiny and huge sizes are clamped", view.create(1, 1) && view.width() >= 64 && view.height() >= 36 && view.create(99999, 99999) && view.width() <= 2048 && view.height() <= 1152);
    view.release();
    recorder.check("view: render on a released view does nothing", (view.render(audienceCamera(), 0, nullptr), glGetError() == GL_NO_ERROR));
    std::vector<std::uint8_t> none;
    recorder.check("view: no pixels from a released view", !view.readPixels(none));
}

void testPicture(StageSimView& view, CheckList& recorder) {
    StageSimConfig config;
    config.settings.picture = StagePicture::Grid;
    const OutputSet outputs = withProjectors({projectorMap()});
    Frame frame;
    SpatialDevice through = outputs[0].map.spatial.projector;
    recorder.check("picture: frame is read back", shoot(view, config, outputs, nullptr, through, 0, nullptr, frame));
    const Rgb topLeft = seen(frame, wallPoint(0.03f, 0.05f));
    const Rgb topRight = seen(frame, wallPoint(0.97f, 0.05f));
    const Rgb bottomRight = seen(frame, wallPoint(0.97f, 0.95f));
    const Rgb bottomLeft = seen(frame, wallPoint(0.03f, 0.95f));
    recorder.check("picture: top left marker is red", isRed(topLeft), std::to_string(topLeft.r) + "," + std::to_string(topLeft.g) + "," + std::to_string(topLeft.b));
    recorder.check("picture: top right marker is green", isGreen(topRight), std::to_string(topRight.r) + "," + std::to_string(topRight.g) + "," + std::to_string(topRight.b));
    recorder.check("picture: bottom right marker is blue", isBlue(bottomRight), std::to_string(bottomRight.r) + "," + std::to_string(bottomRight.g) + "," + std::to_string(bottomRight.b));
    recorder.check("picture: bottom left marker is yellow", isYellow(bottomLeft), std::to_string(bottomLeft.r) + "," + std::to_string(bottomLeft.g) + "," + std::to_string(bottomLeft.b));
    const ProjectedPoint left = projectPoint(frame.camera, wallPoint(0.0f, 0.5f));
    const ProjectedPoint right = projectPoint(frame.camera, wallPoint(1.0f, 0.5f));
    recorder.check("picture: the wall sits inside the projector view", left.inside && right.inside && left.x < right.x);
    const Rgb outside = pixelAt(frame.rgba, frame.width, frame.height, 0.02f, 0.5f);
    recorder.check("picture: beside the wall stays dark", isDark(outside), std::to_string(outside.r) + "," + std::to_string(outside.g) + "," + std::to_string(outside.b));

    config.settings.picture = StagePicture::Corners;
    recorder.check("picture: corner pattern renders", shoot(view, config, outputs, nullptr, through, 0, nullptr, frame));
    const Rgb corner = seen(frame, wallPoint(0.05f, 0.05f));
    recorder.check("picture: corner pattern shows its red corner", isRed(corner));
    const Rgb whiteCorner = seen(frame, wallPoint(0.95f, 0.95f));
    recorder.check("picture: corner pattern shows its white corner", whiteCorner.r > 200 && whiteCorner.g > 200 && whiteCorner.b > 200);

    OutputMapping flipped = projectorMap();
    flipped.flipX = true;
    config.settings.picture = StagePicture::Grid;
    recorder.check("picture: flipped slice renders", shoot(view, config, withProjectors({flipped}), nullptr, through, 0, nullptr, frame));
    recorder.check("picture: flipX moves the red marker to the right", isRed(seen(frame, wallPoint(0.97f, 0.05f))) && isGreen(seen(frame, wallPoint(0.03f, 0.05f))));

    OutputMapping cropped = projectorMap();
    cropped.slice = {0.0f, 0.0f, 0.5f, 0.5f};
    recorder.check("picture: cropped slice renders", shoot(view, config, withProjectors({cropped}), nullptr, through, 0, nullptr, frame));
    const Rgb cropTop = seen(frame, wallPoint(0.03f, 0.05f));
    const Rgb cropRight = seen(frame, wallPoint(0.97f, 0.05f));
    recorder.check("picture: a cropped slice stretches its part over the wall", isRed(cropTop) && !isGreen(cropRight) && !isRed(cropRight));
}

void testFrustum(StageSimView& view, CheckList& recorder) {
    StageSimConfig config;
    config.settings.picture = StagePicture::Bars;
    OutputSet narrow = withProjectors({projectorMap({0.0f, 1.5f, 6.0f}, 0.0f, 12.0f)});
    Frame frame;
    recorder.check("frustum: narrow projector renders", shoot(view, config, narrow, nullptr, audienceCamera(), 0, nullptr, frame));
    const Rgb centre = seen(frame, wallPoint(0.5f, 0.5f));
    const Rgb edge = seen(frame, wallPoint(0.03f, 0.5f));
    recorder.check("frustum: inside the cone the picture shows", !isDark(centre), std::to_string(centre.r) + "," + std::to_string(centre.g) + "," + std::to_string(centre.b));
    recorder.check("frustum: outside the cone the surface stays dark", isDark(edge), std::to_string(edge.r) + "," + std::to_string(edge.g) + "," + std::to_string(edge.b));

    OutputSet away = withProjectors({projectorMap({0.0f, 1.5f, 6.0f}, 180.0f, 30.0f)});
    recorder.check("frustum: a projector turned away renders", shoot(view, config, away, nullptr, audienceCamera(), 0, nullptr, frame));
    recorder.check("frustum: a projector turned away lights nothing", isDark(seen(frame, wallPoint(0.5f, 0.5f))) && isDark(seen(frame, wallPoint(0.1f, 0.5f))));

    OutputSet behind = withProjectors({projectorMap({0.0f, 1.5f, -6.0f}, 180.0f, 30.0f)});
    recorder.check("frustum: a projector behind the surface renders", shoot(view, config, behind, nullptr, audienceCamera(), 0, nullptr, frame));
    recorder.check("frustum: the back side of a one-sided surface stays dark", isDark(seen(frame, wallPoint(0.5f, 0.5f))));
    OutputMapping twoSided = projectorMap({0.0f, 1.5f, -6.0f}, 180.0f, 30.0f);
    twoSided.spatial.surfaces[0].doubleSided = true;
    recorder.check("frustum: a double sided surface renders", shoot(view, config, withProjectors({twoSided}), nullptr, audienceCamera(), 0, nullptr, frame));
    recorder.check("frustum: a double sided surface is lit from behind", !isDark(seen(frame, wallPoint(0.5f, 0.5f))));
}

void testOverlap(StageSimView& view, CheckList& recorder) {
    StageSimConfig config;
    config.settings.picture = StagePicture::Bars;
    Frame frame;
    OutputSet one = withProjectors({projectorMap()});
    recorder.check("overlap: one projector renders", shoot(view, config, one, nullptr, audienceCamera(), 0, nullptr, frame));
    const Rgb single = seen(frame, wallPoint(0.4f, 0.9f));
    OutputSet two = withProjectors({projectorMap(), projectorMap({0.2f, 1.5f, 6.0f})});
    recorder.check("overlap: two projectors render", shoot(view, config, two, nullptr, audienceCamera(), 0, nullptr, frame));
    const Rgb doubled = seen(frame, wallPoint(0.4f, 0.9f));
    recorder.check("overlap: two stacked projectors add up", doubled.r > single.r + 60 && std::abs(doubled.r - (2 * single.r - 18)) < 16, std::to_string(single.r) + " -> " + std::to_string(doubled.r));

    OutputMapping blendedA = projectorMap();
    blendedA.blend.left = 0.3f;
    blendedA.blend.right = 0.3f;
    blendedA.blend.top = 0.3f;
    blendedA.blend.bottom = 0.3f;
    OutputSet blended = withProjectors({blendedA});
    recorder.check("overlap: edge blending renders", shoot(view, config, blended, nullptr, audienceCamera(), 0, nullptr, frame));
    const Rgb centreLevel = seen(frame, wallPoint(0.5f, 0.5f));
    OutputSet plain = withProjectors({projectorMap()});
    Frame plainFrame;
    recorder.check("overlap: the unblended reference renders", shoot(view, config, plain, nullptr, audienceCamera(), 0, nullptr, plainFrame));
    const Rgb plainCentre = seen(plainFrame, wallPoint(0.5f, 0.5f));
    const Rgb nearEdge = seen(frame, wallPoint(0.95f, 0.9f));
    const Rgb plainEdge = seen(plainFrame, wallPoint(0.95f, 0.9f));
    recorder.check("overlap: blending keeps the middle of the picture", plainCentre.r > 200 && std::abs(centreLevel.r - plainCentre.r) < 12);
    recorder.check("overlap: blending darkens the edge", plainEdge.r > 200 && nearEdge.r < plainEdge.r - 60, std::to_string(nearEdge.r) + " vs " + std::to_string(plainEdge.r));
}

void testEnginePicture(Engine& engine, StageSimView& view, CheckList& recorder) {
    const int width = engine.width();
    const int height = engine.height();
    if (width <= 0 || height <= 0) {
        recorder.check("engine picture: output size is known", false);
        return;
    }
    std::vector<std::uint8_t> pattern(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 255);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const bool top = y >= height / 2;
            const bool left = x < width / 2;
            std::uint8_t* p = &pattern[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u];
            p[0] = top && left ? 255 : (top ? 0 : (left ? 0 : 255));
            p[1] = top && left ? 0 : (top ? 255 : (left ? 0 : 255));
            p[2] = top ? 0 : 255;
        }
    }
    glBindTexture(GL_TEXTURE_2D, engine.outputTexture());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pattern.data());

    StageSimConfig config;
    config.settings.picture = StagePicture::Program;
    OutputSet outputs = withProjectors({projectorMap()});
    Frame frame;
    recorder.check("engine picture: renders", shoot(view, config, outputs, nullptr, outputs[0].map.spatial.projector, engine.outputTexture(), nullptr, frame));
    const Rgb topLeft = seen(frame, wallPoint(0.25f, 0.25f));
    const Rgb topRight = seen(frame, wallPoint(0.75f, 0.25f));
    const Rgb bottomLeft = seen(frame, wallPoint(0.25f, 0.75f));
    const Rgb bottomRight = seen(frame, wallPoint(0.75f, 0.75f));
    recorder.check("engine picture: top left quadrant is red", isRed(topLeft), std::to_string(topLeft.r) + "," + std::to_string(topLeft.g) + "," + std::to_string(topLeft.b));
    recorder.check("engine picture: top right quadrant is green", isGreen(topRight));
    recorder.check("engine picture: bottom left quadrant is blue", isBlue(bottomLeft));
    recorder.check("engine picture: bottom right quadrant is white", bottomRight.r > 200 && bottomRight.g > 200 && bottomRight.b > 200);

    OutputMapping viewer = projectorMap();
    viewer.spatial.source = SpatialSource::ViewerCamera;
    viewer.spatial.camera.pose = poseLookAt({0.0f, 1.6f, 8.0f}, {0.0f, 1.6f, 0.0f});
    viewer.spatial.camera.lens.fovY = 30.0f;
    OutputSet viewerSet = withProjectors({viewer});
    recorder.check("engine picture: viewer camera source renders", shoot(view, config, viewerSet, nullptr, outputs[0].map.spatial.projector, engine.outputTexture(), nullptr, frame));
    const Rgb vLeft = seen(frame, wallPoint(0.15f, 0.2f));
    const Rgb vRight = seen(frame, wallPoint(0.85f, 0.2f));
    recorder.check("engine picture: viewer camera source keeps left and right", isRed(vLeft) && isGreen(vRight), std::to_string(vLeft.r) + "," + std::to_string(vLeft.g) + " / " + std::to_string(vRight.r) + "," + std::to_string(vRight.g));
}

void testLedWall(Engine& engine, StageSimView& view, CheckList& recorder, json& report) {
    StageSimConfig config;
    StageWall wall;
    wall.name = "Test wall";
    wall.fixture = 0;
    wall.center = {0.0f, 1.8f, 0.0f};
    wall.width = 4.0f;
    wall.height = 2.0f;
    addStageWall(config, wall);
    PixelMapConfig pixels;
    PixelFixture fixture = makePixelMatrix(4, 2);
    fixture.serpentine = false;
    fixture.x = 0.0f;
    fixture.y = 0.0f;
    fixture.w = 1.0f;
    fixture.h = 1.0f;
    pixels.fixtures.push_back(fixture);
    OutputSet outputs = noOutputs();
    const StageScene scene = buildStageScene(config, outputs, &pixels);
    recorder.check("led wall: scene has the wall", scene.walls.size() == 1 && scene.walls[0].pixels.size() == 8);

    const Rgb palette[8] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}, {0, 255, 255}, {255, 0, 255}, {255, 255, 255}, {255, 128, 0}};
    std::vector<std::uint8_t> led;
    for (const Rgb& c : palette) {
        led.insert(led.end(), {static_cast<std::uint8_t>(c.r), static_cast<std::uint8_t>(c.g), static_cast<std::uint8_t>(c.b), 255});
    }
    Frame frame;
    recorder.check("led wall: renders", shoot(view, config, outputs, &pixels, audienceCamera(), 0, &led, frame));
    recorder.check("led wall: the view counts the pixels", view.ledPixels() == 8);
    int right = 0;
    std::string seenColors;
    for (size_t i = 0; i < 8; ++i) {
        const Rgb got = seen(frame, scene.walls[0].pixels[i]);
        const Rgb want = palette[i];
        seenColors += std::to_string(got.r) + "," + std::to_string(got.g) + "," + std::to_string(got.b) + " ";
        if (std::abs(got.r - want.r) < 14 && std::abs(got.g - want.g) < 14 && std::abs(got.b - want.b) < 14) {
            ++right;
        }
    }
    recorder.check("led wall: every pixel shows its own colour at its place", right == 8, std::to_string(right) + " of 8: " + seenColors);
    const Rgb between = seen(frame, {0.0f, 1.8f, 0.0f});
    recorder.check("led wall: the gap between pixels stays dark", isDark(between), std::to_string(between.r) + "," + std::to_string(between.g) + "," + std::to_string(between.b));
    recorder.check("led wall: no GL error", glGetError() == GL_NO_ERROR);

    const int width = engine.width();
    const int height = engine.height();
    if (width <= 0 || height <= 0) {
        recorder.check("led wall chain: output size is known", false);
        return;
    }
    std::vector<std::uint8_t> pattern(static_cast<size_t>(width) * static_cast<size_t>(height) * 4u, 255);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const bool top = y >= height / 2;
            const bool left = x < width / 2;
            std::uint8_t* p = &pattern[(static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4u];
            p[0] = top && left ? 255 : (top ? 0 : (left ? 0 : 255));
            p[1] = top && left ? 0 : (top ? 255 : (left ? 0 : 255));
            p[2] = top ? 0 : 255;
        }
    }
    glBindTexture(GL_TEXTURE_2D, engine.outputTexture());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pattern.data());
    PixelSampler sampler;
    for (int i = 0; i < 3; ++i) {
        sampler.capture(engine.outputTexture(), width, height, 256, steadyNowSeconds());
    }
    glFinish();
    PixelOutput output;
    output.setAspect(static_cast<float>(width) / static_cast<float>(height));
    output.setConfig(pixels);
    output.setMode(PixelMode::Offline);
    PixelSource source;
    source.width = sampler.planeWidth();
    source.height = sampler.planeHeight();
    source.rgba = sampler.plane();
    source.bottomUp = true;
    output.setSource(source, steadyNowSeconds());
    double now = steadyNowSeconds();
    for (int i = 0; i < 6; ++i) {
        output.update(0.05, now + i * 0.05);
    }
    recorder.check("led wall chain: the mapper has dots", output.dots().size() == 8, std::to_string(output.dots().size()));
    const StageScene chainScene = buildStageScene(config, outputs, &output.config());
    std::vector<std::uint8_t> rgb;
    const bool filled = stageWallColors(chainScene.walls[0], output.plan(), output.dots(), rgb);
    recorder.check("led wall chain: the colours map onto the wall", filled && rgb.size() == 24);
    std::vector<std::uint8_t> packed;
    for (size_t i = 0; i < 8 && filled; ++i) {
        packed.insert(packed.end(), {rgb[i * 3], rgb[i * 3 + 1], rgb[i * 3 + 2], 255});
    }
    recorder.check("led wall chain: renders", shoot(view, config, outputs, &output.config(), audienceCamera(), 0, &packed, frame));
    int correct = 0;
    for (size_t i = 0; i < 8; ++i) {
        const Vec3f at = chainScene.walls[0].pixels[i];
        const Rgb got = seen(frame, at);
        const bool leftSide = at.x < 0.0f;
        const bool upper = at.y > 1.8f;
        const bool ok = upper ? (leftSide ? isRed(got) : isGreen(got)) : (leftSide ? isBlue(got) : (got.r > 200 && got.g > 200 && got.b > 200));
        correct += ok ? 1 : 0;
    }
    recorder.check("led wall chain: engine picture to mapper to wall puts each quadrant in place", correct == 8, std::to_string(correct) + " of 8");
    sampler.release();

    pixels.fixtures[0].rotation = 180;
    output.setConfig(pixels);
    for (int i = 0; i < 6; ++i) {
        output.update(0.05, now + 1.0 + i * 0.05);
    }
    const StageScene rotatedScene = buildStageScene(config, outputs, &output.config());
    recorder.check("led wall chain: rotating the fixture keeps the panel layout", rotatedScene.walls[0].pixels == chainScene.walls[0].pixels);
    report["ledWallPixels"] = 8;
}

void testState(StageSimView& view, CheckList& recorder, StageDepthMode mode = StageDepthMode::Buffer) {
    GLuint own = 0;
    glGenFramebuffers(1, &own);
    glBindFramebuffer(GL_FRAMEBUFFER, own);
    glViewport(3, 4, 50, 60);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ZERO, GL_ONE, GL_ZERO);
    glDepthFunc(GL_GREATER);
    glUseProgram(0);
    glBindVertexArray(0);
    StageSimConfig config;
    config.settings.depthMode = mode;
    StagePlatform platform;
    addStagePlatform(config, platform);
    const OutputSet outputs = withProjectors({projectorMap()});
    const StageScene scene = buildStageScene(config, outputs, nullptr);
    view.setScene(config, scene);
    view.render(audienceCamera(), 0, nullptr);
    GLint fbo = -1;
    GLint viewport[4] = {0, 0, 0, 0};
    GLint program = -1;
    GLint vao = -1;
    GLint depthFunc = 0;
    GLint src = 0;
    GLint dst = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_VIEWPORT, viewport);
    glGetIntegerv(GL_CURRENT_PROGRAM, &program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
    glGetIntegerv(GL_BLEND_SRC_RGB, &src);
    glGetIntegerv(GL_BLEND_DST_RGB, &dst);
    recorder.check(std::string("state: ") + stageDepthModeName(mode) + " mode: the framebuffer binding is restored", fbo == static_cast<GLint>(own));
    recorder.check(std::string("state: ") + stageDepthModeName(mode) + " mode: the viewport is restored", viewport[0] == 3 && viewport[1] == 4 && viewport[2] == 50 && viewport[3] == 60);
    recorder.check(std::string("state: ") + stageDepthModeName(mode) + " mode: program and vertex array are restored", program == 0 && vao == 0);
    recorder.check(std::string("state: ") + stageDepthModeName(mode) + " mode: depth test and blend flags are restored", glIsEnabled(GL_DEPTH_TEST) == GL_FALSE && glIsEnabled(GL_BLEND) == GL_TRUE);
    recorder.check(std::string("state: ") + stageDepthModeName(mode) + " mode: depth function and blend function are restored", depthFunc == GL_GREATER && src == GL_ONE && dst == GL_ZERO);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &own);
    glDepthFunc(GL_LESS);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
}


std::uint64_t fnv1a(const std::vector<std::uint8_t>& bytes) {
    std::uint64_t hash = 0xcbf29ce484222325ull;
    for (std::uint8_t byte : bytes) {
        hash ^= byte;
        hash *= 0x100000001b3ull;
    }
    return hash;
}

std::string hex64(std::uint64_t value) {
    char text[24];
    std::snprintf(text, sizeof(text), "0x%016llx", static_cast<unsigned long long>(value));
    return text;
}

struct BaselineImage {
    const char* scene;
    std::uint64_t hash;
};

const char* const kBaselineRenderer = "llvmpipe (LLVM 20.1.2, 256 bits)";
const BaselineImage kBaselineImages[4] = {
    {"wall_grid", 0x15e90e819a911fb5ull},
    {"pillar_two_projectors", 0x4bd8466af80031a8ull},
    {"platforms_led", 0xc40fa4c31be7e20full},
    {"far_orbit", 0xc0186a3c6b1280a3ull},
};

void testRegression(StageSimView& view, CheckList& recorder, json& report) {
    const std::string renderer = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const bool comparable = renderer == kBaselineRenderer;
    json entries = json::object();
    int same = 0;
    int total = 0;
    for (const RegressionScene& scene : regressionScenes()) {
        Frame frame;
        const bool shot = shootRegression(view, scene, frame);
        recorder.check(std::string("regression: ") + scene.name + " renders with the default settings", shot && scene.config.settings.depthMode == StageDepthMode::Buffer && scene.config.settings.showOutlines);
        const std::uint64_t hash = fnv1a(frame.rgba);
        entries[scene.name] = hex64(hash);
        for (const BaselineImage& baseline : kBaselineImages) {
            if (std::string(baseline.scene) == scene.name && comparable) {
                ++total;
                same += hash == baseline.hash ? 1 : 0;
                recorder.check(std::string("regression: ") + scene.name + " is the same picture as before this change", hash == baseline.hash, hex64(hash) + " against " + hex64(baseline.hash));
            }
        }
    }
    report["regressionHashes"] = entries;
    report["regressionCompared"] = comparable;
    report["regressionSame"] = same;
    report["regressionTotal"] = total;
    if (!comparable) {
        logLine("Stage simulator self test: the pictures of the earlier version were recorded on " + std::string(kBaselineRenderer) + " and are not compared on " + renderer);
    }
}

GLuint uniformTexture(std::uint8_t value) {
    GLint previous = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    std::vector<std::uint8_t> texels(4u * 4u * 4u, value);
    for (size_t i = 3; i < texels.size(); i += 4) {
        texels[i] = 255;
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previous));
    return texture;
}

struct OracleScene {
    const char* name;
    StageSimConfig config;
    OutputSet outputs;
    SpatialDevice camera;
};

std::vector<OracleScene> oracleScenes() {
    std::vector<OracleScene> scenes;
    const auto plain = [](StagePicture picture = StagePicture::Program) {
        StageSimConfig config;
        config.settings.picture = picture;
        config.settings.showCones = false;
        config.settings.showOutlines = false;
        return config;
    };
    scenes.push_back({"wall", plain(), withProjectors({projectorMap()}), audienceCamera()});
    {
        OutputMapping left = projectorMap({-2.0f, 1.5f, 6.0f});
        OutputMapping right = projectorMap({2.0f, 1.5f, 6.0f});
        for (const SpatialSurface& face : boxSurfaces("Pillar", {0.0f, 1.2f, 2.0f}, 1.0f, 2.4f, 1.0f)) {
            left.spatial.surfaces.push_back(face);
            right.spatial.surfaces.push_back(face);
        }
        SpatialDevice camera = audienceCamera();
        camera.pose = poseLookAt({3.0f, 2.2f, 9.0f}, {0.0f, 1.4f, 0.0f});
        scenes.push_back({"pillar", plain(), withProjectors({left, right}), camera});
    }
    {
        StageSimConfig config = plain();
        StagePlatform a;
        a.center = {-1.0f, 0.25f, 2.0f};
        StagePlatform b;
        b.center = {0.3f, 0.25f, 2.3f};
        addStagePlatform(config, a);
        addStagePlatform(config, b);
        SpatialDevice camera = audienceCamera();
        camera.pose = poseLookAt({0.5f, 3.2f, 9.0f}, {0.0f, 0.3f, 2.5f});
        scenes.push_back({"platforms", config, withProjectors({projectorMap()}), camera});
    }
    {
        StageSimConfig config = plain();
        StageWall wall;
        wall.fixture = -1;
        wall.center = {2.0f, 1.8f, -0.1f};
        wall.width = 4.0f;
        wall.height = 2.0f;
        addStageWall(config, wall);
        scenes.push_back({"led_body", config, withProjectors({projectorMap()}), audienceCamera()});
    }
    {
        OutputMapping left = projectorMap({-1.5f, 1.5f, 6.0f});
        left.blend.right = 0.25f;
        left.blend.top = 0.2f;
        left.brightness = 0.8f;
        OutputMapping right = projectorMap({1.5f, 1.5f, 6.0f});
        right.blend.left = 0.25f;
        right.blend.bottom = 0.2f;
        scenes.push_back({"blend", plain(), withProjectors({left, right}), audienceCamera()});
    }
    {
        StageSimConfig config = plain();
        StagePlatform a;
        a.center = {-1.0f, 0.25f, 2.0f};
        addStagePlatform(config, a);
        StageOrbit orbit;
        orbit.target = {0.0f, 1.0f, 1.0f};
        orbit.yaw = 18.0f;
        orbit.pitch = -22.0f;
        orbit.distance = 250.0f;
        orbit.fovY = 12.0f;
        scenes.push_back({"far", config, withProjectors({projectorMap()}), stageOrbitDevice(orbit, 16.0f / 9.0f)});
    }
    return scenes;
}

struct OracleResult {
    long long colourCompared = 0;
    long long colourMismatch = 0;
    long long excludedEdge = 0;
    long long excludedAmbiguous = 0;
    int worstChannel = 0;
    long long depthCompared = 0;
    long long depthMismatch = 0;
    double worstDepthUnits = 0.0;
    double worstDepthUlps = 0.0;
    long long stepBands[5] = {0, 0, 0, 0, 0};
    long long mismatchFloor = 0;
    long long mismatchWall = 0;
    long long mismatchSurface = 0;
    long long mismatchOther = 0;
    int firstX = -1;
    int firstY = -1;
    float firstExpected = 0.0f;
    float firstGot = 0.0f;
    int firstElement = -1;
};

const double kDepthToleranceSteps = 5.0;
const double kDepthToleranceUlps = 4.0;

int stepBand(double units) {
    if (units <= 1.0) {
        return 0;
    }
    if (units <= 2.0) {
        return 1;
    }
    if (units <= 3.0) {
        return 2;
    }
    if (units <= kDepthToleranceSteps) {
        return 3;
    }
    return 4;
}

OracleResult compareWithReference(const Frame& frame, const std::vector<float>* depth, const SpatialDevice& usedCamera, const ReferenceImage& reference) {
    OracleResult result;
    for (int y = 0; y < reference.height; ++y) {
        const int row = reference.height - 1 - y;
        for (int x = 0; x < reference.width; ++x) {
            const size_t ri = reference.index(x, y);
            if (reference.edge[ri] != 0) {
                ++result.excludedEdge;
                continue;
            }
            if (reference.ambiguous[ri] != 0) {
                ++result.excludedAmbiguous;
                continue;
            }
            const size_t gi = (static_cast<size_t>(row) * static_cast<size_t>(reference.width) + static_cast<size_t>(x)) * 4u;
            ++result.colourCompared;
            int worst = 0;
            for (size_t c = 0; c < 3; ++c) {
                const int expected = static_cast<int>(std::lround(std::clamp(reference.rgb[ri * 3 + c], 0.0f, 1.0f) * 255.0f));
                worst = std::max(worst, std::abs(expected - static_cast<int>(frame.rgba[gi + c])));
            }
            result.worstChannel = std::max(result.worstChannel, worst);
            if (worst > 3) {
                ++result.colourMismatch;
            }
            if (depth != nullptr) {
                const float window = (*depth)[static_cast<size_t>(row) * static_cast<size_t>(reference.width) + static_cast<size_t>(x)];
                ++result.depthCompared;
                if (reference.element[ri] < 0) {
                    if (window < 0.999999f) {
                        ++result.depthMismatch;
                    }
                } else {
                    const float eye = eyeDepthFromNdc(usedCamera.lens, window * 2.0f - 1.0f);
                    const double resolution = depthResolution(usedCamera.lens, reference.eyeDepth[ri], kStageDepthBits);
                    const double difference = std::fabs(static_cast<double>(eye) - static_cast<double>(reference.eyeDepth[ri]));
                    const double units = difference / std::max(resolution, 1e-9);
                    const float expectedDepth = reference.eyeDepth[ri];
                    const double ulp = static_cast<double>(std::nextafter(expectedDepth, std::numeric_limits<float>::infinity()) - expectedDepth);
                    result.worstDepthUnits = std::max(result.worstDepthUnits, units);
                    result.worstDepthUlps = std::max(result.worstDepthUlps, difference / std::max(ulp, 1e-12));
                    ++result.stepBands[stepBand(units)];
                    if (units > kDepthToleranceSteps && difference / std::max(ulp, 1e-12) > kDepthToleranceUlps) {
                        ++result.depthMismatch;
                        const int element = reference.element[ri];
                        if (element == kReferenceElementFloor) {
                            ++result.mismatchFloor;
                        } else if (element >= kReferenceElementSurfaceBase) {
                            ++result.mismatchSurface;
                        } else if (element >= kReferenceElementWallBase) {
                            ++result.mismatchWall;
                        } else {
                            ++result.mismatchOther;
                        }
                        if (result.firstX < 0) {
                            result.firstX = x;
                            result.firstY = y;
                            result.firstExpected = expectedDepth;
                            result.firstGot = eye;
                            result.firstElement = element;
                        }
                    }
                }
            }
        }
    }
    return result;
}

const char* modeLabel(StageDepthMode mode) {
    return stageDepthModeName(mode);
}

void testOracle(CheckList& recorder, json& report) {
    const GLuint texture = uniformTexture(51);
    json scenesReport = json::object();
    ReferenceOptions base;
    base.width = 320;
    base.height = 180;
    base.picture = [](float, float) { return ReferenceColour{0.2f, 0.2f, 0.2f}; };
    StageSimView view;
    if (!view.create(base.width, base.height)) {
        recorder.check("oracle: the view for the comparison is created", false, view.error());
        glDeleteTextures(1, &texture);
        return;
    }
    long long totalColour = 0;
    long long totalDepth = 0;
    long long totalMismatch = 0;
    for (const OracleScene& scene : oracleScenes()) {
        json sceneReport = json::object();
        std::vector<std::uint8_t> bufferPixels;
        std::vector<std::uint8_t> sortedPixels;
        ReferenceImage bufferReference;
        for (StageDepthMode mode : {StageDepthMode::Buffer, StageDepthMode::Improved, StageDepthMode::Sorted}) {
            StageSimConfig config = scene.config;
            config.settings.depthMode = mode;
            Frame frame;
            const bool shot = shoot(view, config, scene.outputs, nullptr, scene.camera, texture, nullptr, frame);
            const SpatialDevice used = view.lastCamera();
            std::vector<float> depth;
            const bool haveDepth = mode != StageDepthMode::Sorted && view.readDepth(depth);
            const StageScene built = buildStageScene(config, scene.outputs, nullptr);
            ReferenceOptions options = base;
            options.mode = mode;
            const ReferenceImage reference = renderStageReference(config, built, used, options);
            const OracleResult result = compareWithReference(frame, haveDepth ? &depth : nullptr, used, reference);
            const std::string label = std::string("oracle: ") + scene.name + " in mode " + modeLabel(mode);
            recorder.check(label + " renders", shot && reference.width == base.width);
            recorder.check(label + " has enough pixels to compare", result.colourCompared > 2000, std::to_string(result.colourCompared) + " compared, " + std::to_string(result.excludedEdge) + " near an edge, " + std::to_string(result.excludedAmbiguous) + " undecided");
            recorder.check(label + ": every compared pixel is within 3 of 255 of the CPU reference", result.colourMismatch == 0, std::to_string(result.colourMismatch) + " of " + std::to_string(result.colourCompared) + " differ, worst channel step " + std::to_string(result.worstChannel));
            if (mode != StageDepthMode::Sorted) {
                recorder.check(label + ": the depth buffer matches the CPU depth within 5 steps of the buffer or 4 float ulps", haveDepth && result.depthMismatch == 0, std::to_string(result.depthMismatch) + " of " + std::to_string(result.depthCompared) + " differ, worst " + number(result.worstDepthUnits, 2) + " steps (" + number(result.worstDepthUlps, 1) + " float ulps); on floor " + std::to_string(result.mismatchFloor) + ", wall body " + std::to_string(result.mismatchWall) + ", surface " + std::to_string(result.mismatchSurface) + ", other " + std::to_string(result.mismatchOther) + "; first at " + std::to_string(result.firstX) + "," + std::to_string(result.firstY) + " element " + std::to_string(result.firstElement) + " expected " + number(result.firstExpected, 5) + " m, got " + number(result.firstGot, 5) + " m");
            }
            recorder.check(label + ": no GL error", glGetError() == GL_NO_ERROR);
            json item = json::object();
            item["colourCompared"] = result.colourCompared;
            item["colourMismatch"] = result.colourMismatch;
            item["worstChannelStep"] = result.worstChannel;
            item["excludedNearEdge"] = result.excludedEdge;
            item["excludedUndecided"] = result.excludedAmbiguous;
            if (mode != StageDepthMode::Sorted) {
                item["depthCompared"] = result.depthCompared;
                item["depthMismatch"] = result.depthMismatch;
                item["worstDepthSteps"] = result.worstDepthUnits;
                item["worstDepthFloatUlps"] = result.worstDepthUlps;
                item["depthStepBands"] = {{"upTo1", result.stepBands[0]}, {"upTo2", result.stepBands[1]}, {"upTo3", result.stepBands[2]}, {"upTo5", result.stepBands[3]}, {"over5", result.stepBands[4]}};
            }
            item["nearPlane"] = used.lens.nearPlane;
            item["farPlane"] = used.lens.farPlane;
            sceneReport[modeLabel(mode)] = item;
            totalColour += result.colourCompared;
            totalDepth += result.depthCompared;
            totalMismatch += result.colourMismatch + result.depthMismatch;
            if (mode == StageDepthMode::Buffer) {
                bufferPixels = frame.rgba;
                bufferReference = reference;
            } else if (mode == StageDepthMode::Sorted) {
                sortedPixels = frame.rgba;
            }
        }
        long long differ = 0;
        long long considered = 0;
        for (int y = 0; y < bufferReference.height; ++y) {
            for (int x = 0; x < bufferReference.width; ++x) {
                const size_t ri = bufferReference.index(x, y);
                if (bufferReference.edge[ri] != 0 || bufferReference.ambiguous[ri] != 0) {
                    continue;
                }
                const size_t gi = (static_cast<size_t>(bufferReference.height - 1 - y) * static_cast<size_t>(bufferReference.width) + static_cast<size_t>(x)) * 4u;
                ++considered;
                for (size_t c = 0; c < 3; ++c) {
                    if (std::abs(static_cast<int>(bufferPixels[gi + c]) - static_cast<int>(sortedPixels[gi + c])) > 3) {
                        ++differ;
                        break;
                    }
                }
            }
        }
        recorder.check(std::string("oracle: ") + scene.name + ": sorted drawing and the depth buffer give the same picture", differ == 0 && considered > 2000, std::to_string(differ) + " of " + std::to_string(considered) + " differ");
        sceneReport["sortedAgainstBufferDiffering"] = differ;
        scenesReport[scene.name] = sceneReport;
    }
    report["oracle"] = scenesReport;
    report["oracleColourPixels"] = totalColour;
    report["oracleDepthPixels"] = totalDepth;
    report["oracleMismatches"] = totalMismatch;
    recorder.check("oracle: no pixel of any scene and mode differs from the CPU reference", totalMismatch == 0, std::to_string(totalMismatch) + " differ in " + std::to_string(totalColour) + " colour and " + std::to_string(totalDepth) + " depth samples");
    view.release();
    glDeleteTextures(1, &texture);
}

void testImprovedGain(CheckList& recorder, json& report) {
    const GLuint texture = uniformTexture(51);
    StageSimView view;
    if (!view.create(320, 180)) {
        recorder.check("improved: the view is created", false, view.error());
        glDeleteTextures(1, &texture);
        return;
    }
    json gain = json::object();
    for (const OracleScene& scene : oracleScenes()) {
        const std::string name = scene.name;
        if (name != "platforms" && name != "far") {
            continue;
        }
        long long against[3] = {0, 0, 0};
        const StageDepthMode modes[2] = {StageDepthMode::Buffer, StageDepthMode::Improved};
        for (int m = 0; m < 2; ++m) {
            StageSimConfig config = scene.config;
            config.settings.depthMode = modes[m];
            Frame frame;
            shoot(view, config, scene.outputs, nullptr, scene.camera, texture, nullptr, frame);
            const SpatialDevice used = view.lastCamera();
            const StageScene built = buildStageScene(config, scene.outputs, nullptr);
            ReferenceOptions options;
            options.width = 320;
            options.height = 180;
            options.mode = StageDepthMode::Improved;
            options.picture = [](float, float) { return ReferenceColour{0.2f, 0.2f, 0.2f}; };
            const ReferenceImage exact = renderStageReference(config, built, used, options);
            const OracleResult result = compareWithReference(frame, nullptr, used, exact);
            against[m] = result.colourMismatch;
            if (m == 0) {
                against[2] = result.colourCompared;
            }
        }
        recorder.check("improved: " + name + ": the plain depth buffer disagrees with the exact picture where a platform meets the floor, the fitted planes do not", against[1] == 0 && (name == "far" || against[0] > 0), "plain " + std::to_string(against[0]) + ", fitted " + std::to_string(against[1]) + " of " + std::to_string(against[2]));
        json item = json::object();
        item["plainDisagree"] = against[0];
        item["fittedDisagree"] = against[1];
        item["compared"] = against[2];
        gain[name] = item;
    }
    report["improvedGain"] = gain;

    StageSimConfig config;
    config.settings.showOutlines = false;
    const OutputSet outputs = withProjectors({projectorMap()});
    SpatialDevice far = audienceCamera();
    far.pose = poseLookAt({0.0f, 40.0f, 280.0f}, {0.0f, 1.5f, 0.0f});
    far.lens.fovY = 12.0f;
    Frame frame;
    shoot(view, config, outputs, nullptr, far, texture, nullptr, frame);
    const SpatialLens plain = view.lastCamera().lens;
    config.settings.depthMode = StageDepthMode::Improved;
    shoot(view, config, outputs, nullptr, far, texture, nullptr, frame);
    const SpatialLens fitted = view.lastCamera().lens;
    const float plainStep = depthResolution(plain, 280.0f, kStageDepthBits);
    const float fittedStep = depthResolution(fitted, 280.0f, kStageDepthBits);
    recorder.check("improved: from 280 m the depth step is far smaller than with the plain planes", fittedStep < plainStep * 0.01f && fitted.nearPlane > plain.nearPlane, number(plainStep * 1000.0, 3) + " mm against " + number(fittedStep * 1000.0, 5) + " mm");
    report["farDepthStepMm"] = {{"plain", plainStep * 1000.0}, {"fitted", fittedStep * 1000.0}, {"plainNear", plain.nearPlane}, {"plainFar", plain.farPlane}, {"fittedNear", fitted.nearPlane}, {"fittedFar", fitted.farPlane}};
    recorder.check("improved: the wall body of an LED wall (4 mm behind the picture) is far above the depth step at 280 m only with fitted planes", fittedStep < 0.004f && plainStep > 0.004f, number(plainStep * 1000.0, 3) + " mm and " + number(fittedStep * 1000.0, 5) + " mm");
    view.release();
    glDeleteTextures(1, &texture);
}

void testNoDepth(CheckList& recorder, json& report) {
    const GLuint texture = uniformTexture(51);
    StageSimView view;
    recorder.check("no depth: the view is created without a depth buffer", view.create(320, 180, false) && view.ready());
    recorder.check("no depth: it says so", !view.depthRequested() && !view.depthAvailable() && !view.depthFailed() && view.depthBits() == 0);
    recorder.check("no depth: it holds 4 bytes per pixel instead of 8", view.bytes() == 320u * 180u * 4u, std::to_string(view.bytes()));
    recorder.check("no depth: it draws sorted whatever the setting says", view.effectiveMode() == StageDepthMode::Sorted);
    std::vector<float> depth;
    recorder.check("no depth: there is no depth to read", !view.readDepth(depth));
    recorder.check("no depth: no GL error after create", glGetError() == GL_NO_ERROR);
    long long compared = 0;
    long long mismatch = 0;
    for (const OracleScene& scene : oracleScenes()) {
        const std::string name = scene.name;
        if (name == "platforms" || name == "far") {
            continue;
        }
        StageSimConfig config = scene.config;
        config.settings.depthMode = StageDepthMode::Improved;
        Frame frame;
        shoot(view, config, scene.outputs, nullptr, scene.camera, texture, nullptr, frame);
        const StageScene built = buildStageScene(config, scene.outputs, nullptr);
        ReferenceOptions options;
        options.width = 320;
        options.height = 180;
        options.mode = StageDepthMode::Sorted;
        options.picture = [](float, float) { return ReferenceColour{0.2f, 0.2f, 0.2f}; };
        const ReferenceImage reference = renderStageReference(config, built, view.lastCamera(), options);
        const OracleResult result = compareWithReference(frame, nullptr, view.lastCamera(), reference);
        compared += result.colourCompared;
        mismatch += result.colourMismatch;
        recorder.check("no depth: " + name + " matches the CPU reference", result.colourMismatch == 0 && result.colourCompared > 2000, std::to_string(result.colourMismatch) + " of " + std::to_string(result.colourCompared) + " differ");
    }
    report["noDepthCompared"] = compared;
    report["noDepthMismatch"] = mismatch;
    view.release();
    StageSimView withDepth;
    recorder.check("no depth: a view that asks for depth gets it", withDepth.create(320, 180, true) && withDepth.depthRequested() && withDepth.depthAvailable() && !withDepth.depthFailed() && withDepth.depthBits() >= 16);
    recorder.check("no depth: it holds 8 bytes per pixel again", withDepth.bytes() == 320u * 180u * 8u);
    report["depthBitsOfTheView"] = withDepth.depthBits();
    withDepth.release();
    recorder.check("no depth: release frees everything", withDepth.bytes() == 0 && !withDepth.depthAvailable());
    glDeleteTextures(1, &texture);
}

void testDepthPerformance(CheckList& recorder, json& report) {
    struct Size {
        int width;
        int height;
        const char* key;
    };
    const Size sizes[2] = {{640, 360, "640x360"}, {960, 540, "960x540"}};
    StageSimConfig config;
    for (int i = 0; i < 2; ++i) {
        StageWall wall;
        wall.name = "Wall " + std::to_string(i + 1);
        wall.fixture = i;
        wall.center = {-3.0f + 6.0f * static_cast<float>(i), 2.0f, 0.0f};
        wall.width = 5.0f;
        wall.height = 2.5f;
        addStageWall(config, wall);
    }
    for (int i = 0; i < 6; ++i) {
        StagePlatform platform;
        platform.center = {-4.0f + 1.6f * static_cast<float>(i), 0.25f, 2.0f};
        addStagePlatform(config, platform);
    }
    config.settings.picture = StagePicture::Grid;
    PixelMapConfig pixels;
    for (int i = 0; i < 2; ++i) {
        PixelFixture matrix = makePixelMatrix(64, 64);
        matrix.universe = i * 30;
        pixels.fixtures.push_back(matrix);
    }
    OutputSet outputs = noOutputs();
    for (size_t i = 0; i < 4; ++i) {
        outputs[i].enabled = true;
        outputs[i].map = projectorMap({-3.0f + 2.0f * static_cast<float>(i), 1.5f, 6.0f});
        outputs[i].map.spatial.surfaces[0].divisions = 16;
    }
    const StageScene scene = buildStageScene(config, outputs, &pixels);
    std::vector<std::uint8_t> led(8192u * 4u, 180);
    const SpatialDevice camera = audienceCamera();
    json perf = json::object();
    const int warmup = 12;
    const int blocks = 15;
    const int blockFrames = 10;
    const int rounds = blocks * blockFrames;
    struct Variant {
        const char* key;
        StageDepthMode mode;
        bool attachment;
    };
    const Variant variants[4] = {{"buffer", StageDepthMode::Buffer, true}, {"improved", StageDepthMode::Improved, true}, {"sorted", StageDepthMode::Sorted, true}, {"sorted_no_attachment", StageDepthMode::Sorted, false}};
    for (const Size& size : sizes) {
        json bySize = json::object();
        std::vector<std::unique_ptr<StageSimView>> views;
        std::vector<gpudiag::WindowStats> stats(4);
        std::vector<double> totals(4, 0.0);
        bool created = true;
        for (const Variant& variant : variants) {
            views.push_back(std::make_unique<StageSimView>());
            StageSimView& view = *views.back();
            if (!view.create(size.width, size.height, variant.attachment)) {
                recorder.check(std::string("depth timing: create ") + size.key + " " + variant.key, false, view.error());
                created = false;
                break;
            }
            StageSimConfig run = config;
            run.settings.depthMode = variant.mode;
            view.setScene(run, scene);
            view.setPattern(run.settings.picture);
            for (int i = 0; i < warmup; ++i) {
                view.render(camera, 0, &led);
            }
        }
        if (!created) {
            continue;
        }
        glFinish();
        for (int block = 0; block < blocks; ++block) {
            for (size_t v = 0; v < 4; ++v) {
                for (int i = 0; i < blockFrames; ++i) {
                    const auto begin = std::chrono::steady_clock::now();
                    views[v]->render(camera, 0, &led);
                    glFinish();
                    const double millis = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
                    stats[v].add(millis);
                    totals[v] += millis;
                }
            }
        }
        for (size_t v = 0; v < 4; ++v) {
            json entry = json::object();
            entry["frames"] = rounds;
            entry["p50Ms"] = stats[v].percentile(0.50);
            entry["p95Ms"] = stats[v].percentile(0.95);
            entry["p99Ms"] = stats[v].percentile(0.99);
            entry["maxMs"] = stats[v].maxMs();
            entry["averageMs"] = totals[v] / rounds;
            entry["cpuMs"] = views[v]->cpuMillis();
            entry["bytes"] = static_cast<double>(views[v]->bytes());
            entry["triangles"] = views[v]->triangles();
            bySize[variants[v].key] = entry;
            recorder.check(std::string("depth timing: ") + size.key + " " + variants[v].key + " draws all " + std::to_string(rounds) + " pictures", stats[v].count() == static_cast<std::uint64_t>(rounds) && stats[v].percentile(0.99) < 1000.0, "p50 " + number(stats[v].percentile(0.50), 2) + " ms, p95 " + number(stats[v].percentile(0.95), 2) + " ms, p99 " + number(stats[v].percentile(0.99), 2) + " ms");
            recorder.check(std::string("depth timing: ") + size.key + " " + variants[v].key + " has no GL error", glGetError() == GL_NO_ERROR);
        }
        perf[size.key] = bySize;
    }
    report["depthPerformance"] = perf;
    report["depthPerformanceNote"] = "software OpenGL, a function check only; the four variants are drawn in turn in blocks of 10 pictures so that a slow machine hits all of them alike, the percentiles come from the per picture times of 150 pictures each (0.25 ms steps), they say nothing about a graphics card";
}

void testTiming(Engine& engine, CheckList& recorder, json& report) {
    struct Size {
        int width;
        int height;
        const char* key;
    };
    const Size sizes[3] = {{640, 360, "640x360"}, {960, 540, "960x540"}, {1280, 720, "1280x720"}};
    StageSimConfig config;
    for (int i = 0; i < 2; ++i) {
        StageWall wall;
        wall.name = "Wall " + std::to_string(i + 1);
        wall.fixture = i;
        wall.center = {-3.0f + 6.0f * static_cast<float>(i), 2.0f, 0.0f};
        wall.width = 5.0f;
        wall.height = 2.5f;
        addStageWall(config, wall);
    }
    for (int i = 0; i < 6; ++i) {
        StagePlatform platform;
        platform.center = {-4.0f + 1.6f * static_cast<float>(i), 0.25f, 2.0f};
        addStagePlatform(config, platform);
    }
    PixelMapConfig pixels;
    for (int i = 0; i < 2; ++i) {
        PixelFixture matrix = makePixelMatrix(64, 64);
        matrix.universe = i * 30;
        pixels.fixtures.push_back(matrix);
    }
    OutputSet outputs = noOutputs();
    for (size_t i = 0; i < 4; ++i) {
        outputs[i].enabled = true;
        outputs[i].map = projectorMap({-3.0f + 2.0f * static_cast<float>(i), 1.5f, 6.0f});
        outputs[i].map.spatial.surfaces[0].divisions = 16;
    }
    const StageScene scene = buildStageScene(config, outputs, &pixels);
    std::vector<std::uint8_t> led(8192u * 4u, 180);
    SpatialDevice camera = audienceCamera();
    json timings = json::object();
    for (const Size& size : sizes) {
        StageSimView view;
        if (!view.create(size.width, size.height)) {
            recorder.check(std::string("timing: create ") + size.key, false, view.error());
            continue;
        }
        view.setScene(config, scene);
        view.setPattern(StagePicture::Grid);
        for (int i = 0; i < 5; ++i) {
            view.render(camera, engine.outputTexture(), &led);
        }
        glFinish();
        const int rounds = 60;
        const auto begin = std::chrono::steady_clock::now();
        for (int i = 0; i < rounds; ++i) {
            view.render(camera, engine.outputTexture(), &led);
        }
        glFinish();
        const double average = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / rounds;
        json entry = json::object();
        entry["frameMs"] = average;
        entry["cpuMs"] = view.cpuMillis();
        entry["gpuMs"] = view.gpuMillis();
        entry["bytes"] = static_cast<double>(view.bytes());
        entry["triangles"] = view.triangles();
        entry["ledPixels"] = view.ledPixels();
        timings[size.key] = entry;
        recorder.check(std::string("timing: ") + size.key + " draws in a sensible time", average < 400.0, number(average, 2) + " ms");
        recorder.check(std::string("timing: ") + size.key + " keeps the scene lean", view.bytes() < 24u * 1024u * 1024u, number(static_cast<double>(view.bytes()) / (1024.0 * 1024.0), 2) + " MiB");
        recorder.check(std::string("timing: ") + size.key + " has no GL error", glGetError() == GL_NO_ERROR);
    }
    report["timings"] = timings;

    const auto buildBegin = std::chrono::steady_clock::now();
    const int buildRounds = 50;
    StageScene rebuilt;
    for (int i = 0; i < buildRounds; ++i) {
        rebuilt = buildStageScene(config, outputs, &pixels);
    }
    const double buildMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - buildBegin).count() / buildRounds;
    const auto coverBegin = std::chrono::steady_clock::now();
    StageCoverage coverage;
    for (int i = 0; i < buildRounds; ++i) {
        coverage = computeStageCoverage(rebuilt);
    }
    const double coverMicros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - coverBegin).count() / buildRounds;
    report["sceneBuildUs"] = buildMicros;
    report["coverageUs"] = coverMicros;
    report["coverageSamples"] = coverage.samples;
    report["coverageRayCasts"] = coverage.rayCasts;
    report["sceneBytes"] = static_cast<double>(rebuilt.bytes());
    recorder.check("timing: the scene builds quickly", buildMicros < 50000.0, number(buildMicros, 0) + " us");
    recorder.check("timing: the coverage check is quick", coverMicros < 100000.0, number(coverMicros, 0) + " us");

    StageSimView idle;
    recorder.check("idle: a closed simulator holds no video memory", idle.bytes() == 0 && !idle.ready());
}

}

namespace {

void testAdditiveOrder(CheckList& recorder, json& report) {
    const std::uint8_t level = 130;
    const GLuint texture = uniformTexture(level);
    ReferenceOptions base;
    base.width = 320;
    base.height = 180;
    const float value = static_cast<float>(level) / 255.0f;
    base.picture = [value](float, float) { return ReferenceColour{value, value, value}; };
    StageSimView view;
    if (!view.create(base.width, base.height)) {
        recorder.check("draw order: the view for the comparison is created", false, view.error());
        glDeleteTextures(1, &texture);
        return;
    }
    OutputMapping a = projectorMap({-2.0f, 1.5f, 6.0f});
    a.brightness = 0.9f;
    OutputMapping b = projectorMap({0.0f, 1.5f, 6.0f});
    b.brightness = 0.7f;
    OutputMapping c = projectorMap({2.0f, 1.5f, 6.5f}, 0.0f, 34.0f);
    c.brightness = 1.0f;
    for (const SpatialSurface& face : boxSurfaces("Pillar", {0.0f, 1.2f, 2.0f}, 1.0f, 2.4f, 1.0f)) {
        a.spatial.surfaces.push_back(face);
        b.spatial.surfaces.push_back(face);
        c.spatial.surfaces.push_back(face);
    }
    const std::vector<OutputMapping> maps = {a, b, c};
    SpatialDevice camera = audienceCamera();
    camera.pose = poseLookAt({2.5f, 2.2f, 9.0f}, {0.0f, 1.4f, 0.0f});
    StageSimConfig config;
    config.settings.picture = StagePicture::Program;
    config.settings.showCones = false;
    config.settings.showOutlines = false;
    json table = json::object();
    int worstOrderDifference = 0;
    long long totalMismatch = 0;
    long long totalCompared = 0;
    long long saturated = 0;
    int pictures = 0;
    for (const StageDepthMode mode : {StageDepthMode::Buffer, StageDepthMode::Improved, StageDepthMode::Sorted}) {
        config.settings.depthMode = mode;
        std::vector<std::uint8_t> first;
        int modeWorst = 0;
        std::vector<size_t> order = {0, 1, 2};
        do {
            std::vector<OutputMapping> listed;
            for (const size_t i : order) {
                listed.push_back(maps[i]);
            }
            OutputSet outputs = noOutputs();
            for (size_t i = 0; i < listed.size(); ++i) {
                outputs[i].enabled = true;
                outputs[i].map = listed[i];
            }
            Frame frame;
            const bool shot = shoot(view, config, outputs, nullptr, camera, texture, nullptr, frame);
            std::string orderText;
            for (const size_t i : order) {
                orderText += std::to_string(i + 1);
            }
            recorder.check(std::string("draw order: three overlapping projectors render in mode ") + modeLabel(mode) + " in the list order " + orderText, shot);
            ++pictures;
            if (first.empty()) {
                first = frame.rgba;
                const SpatialDevice used = view.lastCamera();
                const StageScene built = buildStageScene(config, outputs, nullptr);
                ReferenceOptions options = base;
                options.mode = mode;
                const ReferenceImage reference = renderStageReference(config, built, used, options);
                const OracleResult result = compareWithReference(frame, nullptr, used, reference);
                totalMismatch += result.colourMismatch;
                totalCompared += result.colourCompared;
                recorder.check(std::string("draw order: the additive picture of three projectors in mode ") + modeLabel(mode) + " matches the CPU sum with its clamp at 255", result.colourCompared > 2000 && result.colourMismatch == 0, std::to_string(result.colourMismatch) + " of " + std::to_string(result.colourCompared) + " differ, worst channel step " + std::to_string(result.worstChannel));
                for (size_t i = 0; i + 3 < frame.rgba.size(); i += 4) {
                    saturated += frame.rgba[i] == 255 && frame.rgba[i + 1] == 255 && frame.rgba[i + 2] == 255 ? 1 : 0;
                }
            } else {
                int worst = 0;
                for (size_t i = 0; i < first.size(); ++i) {
                    if (i % 4u == 3u) {
                        continue;
                    }
                    worst = std::max(worst, std::abs(static_cast<int>(first[i]) - static_cast<int>(frame.rgba[i])));
                }
                modeWorst = std::max(modeWorst, worst);
            }
        } while (std::next_permutation(order.begin(), order.end()));
        worstOrderDifference = std::max(worstOrderDifference, modeWorst);
        recorder.check(std::string("draw order: the list order of the projectors changes no channel by more than 3 in mode ") + modeLabel(mode) + " (the additive passes add up in any order)", modeWorst <= 3, "largest channel difference over six orders " + std::to_string(modeWorst));
        table[modeLabel(mode)] = {{"largestOrderDifference", modeWorst}};
    }
    recorder.check("draw order: the sum of the projectors saturates at 255 in a clear area of the picture", saturated > 300, std::to_string(saturated) + " saturated pixels in three modes");
    report["drawOrder"] = table;
    report["drawOrderPictures"] = pictures;
    report["drawOrderSaturatedPixels"] = saturated;
    report["drawOrderReferenceCompared"] = totalCompared;
    report["drawOrderReferenceMismatch"] = totalMismatch;
    recorder.check("draw order: no GL error", glGetError() == GL_NO_ERROR);
    view.release();
    glDeleteTextures(1, &texture);
}

}

int runStageSimSelfTest(Engine& engine, const std::string& outputPath) {
    json report = json::object();
    report["renderer"] = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    report["version"] = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    CheckList recorder;
    testCreation(recorder, report);
    {
        StageSimView view;
        if (view.create(640, 360)) {
            testPicture(view, recorder);
            testFrustum(view, recorder);
            testOverlap(view, recorder);
            testEnginePicture(engine, view, recorder);
            testLedWall(engine, view, recorder, report);
            testState(view, recorder);
            testState(view, recorder, StageDepthMode::Improved);
            testState(view, recorder, StageDepthMode::Sorted);
            testRegression(view, recorder, report);
        } else {
            recorder.check("view: create for the scene tests", false, view.error());
        }
    }
    testOracle(recorder, report);
    testImprovedGain(recorder, report);
    testNoDepth(recorder, report);
    testTiming(engine, recorder, report);
    testDepthPerformance(recorder, report);
    testAdditiveOrder(recorder, report);
    recorder.check("no GL error is left", glGetError() == GL_NO_ERROR);

    report["checks"] = recorder.items();
    report["failed"] = recorder.failed();
    report["passed"] = recorder.failed() == 0;
    const std::string text = report.dump(2);
    logLine("Stage simulator self test result:\n" + text);
    if (!outputPath.empty()) {
        std::ofstream out(outputPath);
        out << text << '\n';
    }
    return recorder.failed() == 0 ? 0 : 1;
}

}
