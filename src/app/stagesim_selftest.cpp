#include "app/stagesim_selftest.hpp"

#include "control/pixel_out.hpp"
#include "core/log.hpp"
#include "core/pixel_map.hpp"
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

void testState(StageSimView& view, CheckList& recorder) {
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
    recorder.check("state: the framebuffer binding is restored", fbo == static_cast<GLint>(own));
    recorder.check("state: the viewport is restored", viewport[0] == 3 && viewport[1] == 4 && viewport[2] == 50 && viewport[3] == 60);
    recorder.check("state: program and vertex array are restored", program == 0 && vao == 0);
    recorder.check("state: depth test and blend flags are restored", glIsEnabled(GL_DEPTH_TEST) == GL_FALSE && glIsEnabled(GL_BLEND) == GL_TRUE);
    recorder.check("state: depth function and blend function are restored", depthFunc == GL_GREATER && src == GL_ONE && dst == GL_ZERO);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &own);
    glDepthFunc(GL_LESS);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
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
        } else {
            recorder.check("view: create for the scene tests", false, view.error());
        }
    }
    testTiming(engine, recorder, report);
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
