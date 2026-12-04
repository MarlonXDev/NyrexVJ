#include "check.hpp"

#include "core/spatial_depth.hpp"
#include "core/spatial_math.hpp"
#include "core/stage_sim.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

namespace {

using namespace nvj;

bool near(double a, double b, double tolerance) {
    return std::fabs(a - b) <= tolerance;
}

struct Lcg {
    std::uint64_t state = 0x9e3779b97f4a7c15ull;
    double next() {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        return static_cast<double>(state >> 11) / 9007199254740992.0;
    }
    double range(double low, double high) { return low + (high - low) * next(); }
};

SpatialDevice makeDevice(Vec3f position, float yaw, float pitch, float roll, float fovY, float aspect, float shiftX, float shiftY, float nearPlane, float farPlane) {
    SpatialDevice device;
    device.pose = SpatialPose{position, yaw, pitch, roll};
    device.lens = SpatialLens{fovY, aspect, shiftX, shiftY, nearPlane, farPlane};
    return device;
}

std::vector<SpatialDevice> sampleDevices() {
    return {
        makeDevice({0.0f, 1.5f, 6.0f}, 0.0f, 0.0f, 0.0f, 30.0f, 16.0f / 9.0f, 0.0f, 0.0f, 0.1f, 200.0f),
        makeDevice({2.0f, 3.0f, 8.0f}, 20.0f, -15.0f, 0.0f, 90.0f, 1.0f, 0.0f, 0.0f, 0.1f, 100.0f),
        makeDevice({-3.0f, 1.0f, 12.0f}, -35.0f, 5.0f, 0.0f, 5.0f, 2.4f, 0.0f, 0.0f, 1.0f, 300.0f),
        makeDevice({0.5f, 2.0f, 7.0f}, 0.0f, 0.0f, 0.0f, 40.0f, 16.0f / 9.0f, 0.4f, -0.3f, 0.1f, 150.0f),
        makeDevice({1.0f, 1.5f, 5.0f}, 40.0f, -25.0f, 35.0f, 50.0f, 1.5f, 0.0f, 0.0f, 0.2f, 80.0f),
        makeDevice({0.0f, 10.0f, 0.5f}, -170.0f, -89.0f, 0.0f, 120.0f, 0.25f, 0.0f, 0.0f, 0.05f, 600.0f),
        makeDevice({-7.0f, 0.3f, -2.0f}, 130.0f, 60.0f, -80.0f, 60.0f, 4.0f, -1.0f, 1.0f, 0.5f, 90.0f),
    };
}

void testRoundTrip() {
    double worstWorld = 0.0;
    double worstRay = 0.0;
    double worstDepth = 0.0;
    int points = 0;
    for (const SpatialDevice& device : sampleDevices()) {
        CHECK(validateSpatialDevice(device).empty());
        const double nearPlane = device.lens.nearPlane;
        const double farPlane = device.lens.farPlane;
        const double distances[5] = {nearPlane * 1.6, nearPlane * 4.0, std::sqrt(nearPlane * farPlane), farPlane * 0.5, farPlane * 0.9};
        for (int iy = 0; iy < 7; ++iy) {
            for (int ix = 0; ix < 7; ++ix) {
                const float x = 0.04f + 0.15f * static_cast<float>(ix);
                const float y = 0.04f + 0.15f * static_cast<float>(iy);
                Vec3f origin;
                Vec3f direction;
                CHECK(deviceRay(device, x, y, origin, direction));
                for (double t : distances) {
                    const Vec3f world{origin.x + direction.x * static_cast<float>(t), origin.y + direction.y * static_cast<float>(t), origin.z + direction.z * static_cast<float>(t)};
                    const float depth = eyeDepthOf(device, world);
                    if (depth < device.lens.nearPlane * 1.05f || depth > device.lens.farPlane * 0.98f) {
                        continue;
                    }
                    ++points;
                    const ProjectedPoint p = projectPoint(device, world);
                    CHECK(p.inFront);
                    CHECK(near(p.x, x, 2e-4) && near(p.y, y, 2e-4));
                    CHECK(p.inside);
                    Vec3f back;
                    const bool ok = unprojectPixel(device, p.x, p.y, p.depth, back);
                    CHECK(ok);
                    const double worldError = std::sqrt(std::pow(back.x - world.x, 2.0) + std::pow(back.y - world.y, 2.0) + std::pow(back.z - world.z, 2.0));
                    worstWorld = std::max(worstWorld, worldError / (1.0 + t));
                    CHECK(worldError <= 2e-3 * (1.0 + t));
                    Vec3f rayOrigin;
                    Vec3f rayDirection;
                    CHECK(deviceRay(device, p.x, p.y, rayOrigin, rayDirection));
                    const double length = std::sqrt(std::pow(world.x - rayOrigin.x, 2.0) + std::pow(world.y - rayOrigin.y, 2.0) + std::pow(world.z - rayOrigin.z, 2.0));
                    const Vec3f viaRay{rayOrigin.x + rayDirection.x * static_cast<float>(length), rayOrigin.y + rayDirection.y * static_cast<float>(length), rayOrigin.z + rayDirection.z * static_cast<float>(length)};
                    const double rayError = std::sqrt(std::pow(viaRay.x - world.x, 2.0) + std::pow(viaRay.y - world.y, 2.0) + std::pow(viaRay.z - world.z, 2.0));
                    worstRay = std::max(worstRay, rayError / (1.0 + t));
                    CHECK(rayError <= 1e-3 * (1.0 + t));
                    const double depthError = std::fabs(eyeDepthFromNdc(device.lens, p.depth) - depth);
                    worstDepth = std::max(worstDepth, depthError / (1.0 + depth));
                    CHECK(depthError <= 1e-3 * (1.0 + depth));
                    CHECK(near(ndcDepthFromEye(device.lens, depth), p.depth, 1e-3));
                }
            }
        }
    }
    CHECK(points > 800);
    std::printf("round trip: %d points, worst relative error world %.2e, ray %.2e, depth %.2e\n", points, worstWorld, worstRay, worstDepth);
}

void testDepthMath() {
    SpatialLens lens;
    lens.nearPlane = 0.1f;
    lens.farPlane = 200.0f;
    CHECK(near(eyeDepthFromNdc(lens, -1.0f), 0.1, 1e-5));
    CHECK(near(eyeDepthFromNdc(lens, 1.0f), 200.0, 1e-2));
    CHECK(near(ndcDepthFromEye(lens, 0.1f), -1.0, 1e-5));
    CHECK(near(ndcDepthFromEye(lens, 200.0f), 1.0, 1e-5));
    float previous = -2.0f;
    for (float w = 0.1f; w < 200.0f; w *= 1.3f) {
        const float ndc = ndcDepthFromEye(lens, w);
        CHECK(ndc > previous);
        previous = ndc;
    }
    CHECK(!std::isfinite(ndcDepthFromEye(lens, 0.0f)));

    const double step = 2.0 / 16777216.0;
    for (float w : {0.2f, 1.0f, 5.0f, 20.0f, 100.0f}) {
        const float ndc = ndcDepthFromEye(lens, w);
        const double numeric = static_cast<double>(eyeDepthFromNdc(lens, static_cast<float>(ndc + step))) - static_cast<double>(eyeDepthFromNdc(lens, ndc));
        const double analytic = depthResolution(lens, w, 24);
        CHECK(analytic > 0.0f);
        CHECK(std::fabs(numeric - analytic) <= 0.25 * analytic + 1e-6);
    }
    CHECK(depthResolution(lens, 40.0f, 24) > 15.0f * depthResolution(lens, 10.0f, 24));
    CHECK(depthResolution(lens, 10.0f, 16) > 200.0f * depthResolution(lens, 10.0f, 24));

    SpatialLens tight = lens;
    tight.nearPlane = 8.0f;
    tight.farPlane = 40.0f;
    CHECK(depthResolution(tight, 20.0f, 24) < depthResolution(lens, 20.0f, 24) * 0.05f);
}

void testEdgeCases() {
    const SpatialDevice device = makeDevice({0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.0f, 60.0f, 1.0f, 0.0f, 0.0f, 1.0f, 100.0f);
    const ProjectedPoint behind = projectPoint(device, Vec3f{0.0f, 0.0f, 5.0f});
    CHECK(!behind.inFront && !behind.inside);
    Vec3f world;
    CHECK(!unprojectPixel(device, 0.5f, 0.5f, 5.0f, world));
    CHECK(unprojectPixel(device, 0.5f, 0.5f, -5.0f, world) && eyeDepthOf(device, world) < device.lens.nearPlane);
    CHECK(!unprojectPixel(device, 0.5f, 0.5f, std::numeric_limits<float>::quiet_NaN(), world));
    CHECK(!unprojectPixel(device, 0.5f, 0.5f, std::numeric_limits<float>::infinity(), world));
    CHECK(eyeDepthOf(device, Vec3f{0.0f, 0.0f, 5.0f}) < 0.0f);

    const ProjectedPoint onCamera = projectPoint(device, Vec3f{0.0f, 0.0f, 0.0f});
    CHECK(!onCamera.inFront && !onCamera.inside);
    const ProjectedPoint onNear = projectPoint(device, Vec3f{0.0f, 0.0f, -1.0f});
    CHECK(onNear.inFront && near(onNear.depth, -1.0, 1e-5));
    const ProjectedPoint beforeNear = projectPoint(device, Vec3f{0.0f, 0.0f, -0.9f});
    CHECK(beforeNear.inFront && beforeNear.depth < -1.0f && !beforeNear.inside);
    const ProjectedPoint onFar = projectPoint(device, Vec3f{0.0f, 0.0f, -100.0f});
    CHECK(onFar.inFront && near(onFar.depth, 1.0, 1e-6));
    const ProjectedPoint beyondFar = projectPoint(device, Vec3f{0.0f, 0.0f, -100.5f});
    CHECK(beyondFar.inFront && beyondFar.depth > 1.0f && !beyondFar.inside);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const ProjectedPoint broken = projectPoint(device, Vec3f{nan, 0.0f, -5.0f});
    CHECK(!broken.inside);
    const ProjectedPoint infinite = projectPoint(device, Vec3f{0.0f, 0.0f, -std::numeric_limits<float>::infinity()});
    CHECK(!infinite.inside);

    SpatialDevice flat = device;
    flat.lens.fovY = 0.0f;
    SpatialDevice wide = device;
    wide.lens.fovY = 180.0f;
    SpatialDevice noNear = device;
    noNear.lens.nearPlane = 0.0f;
    SpatialDevice inverted = device;
    inverted.lens.nearPlane = 50.0f;
    inverted.lens.farPlane = 10.0f;
    SpatialDevice noAspect = device;
    noAspect.lens.aspect = 0.0f;
    SpatialDevice notNumber = device;
    notNumber.pose.yaw = nan;
    SpatialDevice hugeShift = device;
    hugeShift.lens.shiftX = 3.0f;
    SpatialDevice faraway = device;
    faraway.pose.position.x = 5000.0f;
    SpatialDevice steep = device;
    steep.pose.pitch = 90.0f;
    for (const SpatialDevice* bad : {&flat, &wide, &noNear, &inverted, &noAspect, &notNumber, &hugeShift, &faraway, &steep}) {
        CHECK(!validateSpatialDevice(*bad).empty());
        CHECK(!fitDepthRange(*bad, {Vec3f{0.0f, 0.0f, -5.0f}}).valid);
        SpatialDevice fixed = *bad;
        normalizeDevice(fixed);
        CHECK(validateSpatialDevice(fixed).empty());
        const ProjectedPoint p = projectPoint(fixed, Vec3f{0.0f, 0.0f, -5.0f});
        CHECK(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.depth));
    }
    CHECK(validateSpatialDevice(device).empty());
}

void testFit() {
    const std::vector<Vec3f> box = {{-10.0f, 0.0f, -10.0f}, {10.0f, 0.0f, -10.0f}, {-10.0f, 6.0f, -10.0f}, {10.0f, 6.0f, -10.0f}, {-10.0f, 0.0f, 10.0f}, {10.0f, 0.0f, 10.0f}, {-10.0f, 6.0f, 10.0f}, {10.0f, 6.0f, 10.0f}};
    SpatialDevice inside = makeDevice({0.0f, 1.7f, 9.0f}, 0.0f, 0.0f, 0.0f, 50.0f, 16.0f / 9.0f, 0.0f, 0.0f, 0.05f, 600.0f);
    const DepthFit insideFit = fitDepthRange(inside, box);
    CHECK(insideFit.valid && near(insideFit.nearPlane, 0.05, 1e-6) && insideFit.farPlane < 40.0f);
    SpatialDevice outside = inside;
    outside.pose = poseLookAt({0.0f, 20.0f, 200.0f}, {0.0f, 2.0f, 0.0f});
    const DepthFit outsideFit = fitDepthRange(outside, box);
    CHECK(outsideFit.valid && outsideFit.nearPlane > 100.0f && outsideFit.farPlane < 260.0f && outsideFit.farPlane >= outsideFit.nearPlane * 1.2f && outsideFit.farPlane > outsideFit.nearPlane * 1.05f);
    CHECK(depthResolution(SpatialLens{50.0f, 16.0f / 9.0f, 0.0f, 0.0f, outsideFit.nearPlane, outsideFit.farPlane}, 200.0f, 24) < 0.002f * depthResolution(outside.lens, 200.0f, 24));
    CHECK(!fitDepthRange(inside, {}).valid);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(!fitDepthRange(inside, {Vec3f{nan, nan, nan}}).valid);
    SpatialDevice narrowFar = inside;
    narrowFar.lens.farPlane = 4.0f;
    CHECK(fitDepthRange(narrowFar, box).farPlane <= 4.0f);

    Lcg random;
    int fitted = 0;
    int clipped = 0;
    int examined = 0;
    for (int i = 0; i < 600; ++i) {
        SpatialDevice device;
        device.pose.position = {static_cast<float>(random.range(-40.0, 40.0)), static_cast<float>(random.range(-5.0, 30.0)), static_cast<float>(random.range(-40.0, 40.0))};
        device.pose.yaw = static_cast<float>(random.range(-180.0, 180.0));
        device.pose.pitch = static_cast<float>(random.range(-80.0, 80.0));
        device.pose.roll = static_cast<float>(random.range(-30.0, 30.0));
        device.lens.fovY = static_cast<float>(random.range(5.0, 110.0));
        device.lens.aspect = static_cast<float>(random.range(0.5, 3.0));
        device.lens.shiftX = static_cast<float>(random.range(-0.5, 0.5));
        device.lens.shiftY = static_cast<float>(random.range(-0.5, 0.5));
        device.lens.nearPlane = 0.05f;
        device.lens.farPlane = 600.0f;
        std::vector<Vec3f> points;
        for (int k = 0; k < 24; ++k) {
            points.push_back({static_cast<float>(random.range(-10.0, 10.0)), static_cast<float>(random.range(0.0, 6.0)), static_cast<float>(random.range(-10.0, 10.0))});
        }
        Vec3f low = points[0];
        Vec3f high = points[0];
        for (const Vec3f& point : points) {
            low = {std::min(low.x, point.x), std::min(low.y, point.y), std::min(low.z, point.z)};
            high = {std::max(high.x, point.x), std::max(high.y, point.y), std::max(high.z, point.z)};
        }
        const DepthFit fit = fitDepthRange(device, points);
        CHECK(fit.valid);
        if (!fit.valid) {
            continue;
        }
        ++fitted;
        CHECK(fit.nearPlane >= device.lens.nearPlane && fit.farPlane <= device.lens.farPlane && fit.farPlane > fit.nearPlane * 1.05f);
        SpatialDevice fittedDevice = device;
        fittedDevice.lens.nearPlane = fit.nearPlane;
        fittedDevice.lens.farPlane = fit.farPlane;
        for (int s = 0; s < 60; ++s) {
            const Vec3f sample{static_cast<float>(random.range(low.x, high.x)), static_cast<float>(random.range(low.y, high.y)), static_cast<float>(random.range(low.z, high.z))};
            if (!projectPoint(device, sample).inside) {
                continue;
            }
            ++examined;
            if (!projectPoint(fittedDevice, sample).inside) {
                ++clipped;
            }
        }
        CHECK(depthResolution(fittedDevice.lens, 10.0f, 24) <= depthResolution(device.lens, 10.0f, 24) * 1.0001f);
    }
    CHECK(fitted == 600);
    CHECK(examined > 1000);
    CHECK(clipped == 0);
    std::printf("fit: %d cameras, %d points checked, %d clipped by the fitted planes\n", fitted, examined, clipped);
}

void testPaintOrder() {
    CHECK(paintOrder({}).empty());
    CHECK(paintOrder({3.0f}) == std::vector<int>{0});
    CHECK((paintOrder({1.0f, 5.0f, 3.0f}) == std::vector<int>{1, 2, 0}));
    CHECK((paintOrder({2.0f, 2.0f, 2.0f}) == std::vector<int>{0, 1, 2}));
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK((paintOrder({1.0f, nan, 3.0f}) == std::vector<int>{1, 2, 0}));
    Lcg random;
    for (int round = 0; round < 50; ++round) {
        std::vector<float> values;
        for (int i = 0; i < 40; ++i) {
            values.push_back(static_cast<float>(std::floor(random.range(0.0, 12.0))));
        }
        const std::vector<int> order = paintOrder(values);
        CHECK(order.size() == values.size());
        for (size_t i = 1; i < order.size(); ++i) {
            const float a = values[static_cast<size_t>(order[i - 1])];
            const float b = values[static_cast<size_t>(order[i])];
            CHECK(a > b || (a == b && order[i - 1] < order[i]));
        }
    }
}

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

SpatialDevice audience(Vec3f from = {0.0f, 1.6f, 9.0f}, Vec3f to = {0.0f, 1.6f, 0.0f}) {
    SpatialDevice device;
    device.pose = poseLookAt(from, to);
    device.lens.fovY = 55.0f;
    device.lens.nearPlane = 0.05f;
    device.lens.farPlane = 600.0f;
    return device;
}

StageSimConfig plainConfig() {
    StageSimConfig config;
    config.settings.showCones = false;
    config.settings.showOutlines = false;
    return config;
}

ReferenceOptions optionsFor(int width, int height, StageDepthMode mode = StageDepthMode::Buffer, float grey = 0.2f) {
    ReferenceOptions options;
    options.width = width;
    options.height = height;
    options.mode = mode;
    options.picture = [grey](float, float) { return ReferenceColour{grey, grey, grey}; };
    return options;
}

int pixelOf(const SpatialDevice& camera, const ReferenceImage& image, const Vec3f& world, int& px, int& py) {
    SpatialDevice aspect = camera;
    aspect.lens.aspect = static_cast<float>(image.width) / static_cast<float>(image.height);
    const ProjectedPoint p = projectPoint(aspect, world);
    px = std::clamp(static_cast<int>(std::floor(p.x * static_cast<float>(image.width))), 0, image.width - 1);
    py = std::clamp(static_cast<int>(std::floor(p.y * static_cast<float>(image.height))), 0, image.height - 1);
    return p.inFront ? 1 : 0;
}

void testReferenceBasics() {
    StageSimConfig config = plainConfig();
    const OutputSet outputs = withProjectors({projectorMap()});
    const StageScene scene = buildStageScene(config, outputs, nullptr);
    const SpatialDevice camera = audience();
    const ReferenceImage image = renderStageReference(config, scene, camera, optionsFor(160, 90));
    CHECK(image.width == 160 && image.height == 90 && image.rgb.size() == 160u * 90u * 3u && image.rays == 160 * 90);
    int px = 0;
    int py = 0;
    pixelOf(camera, image, surfacePoint(SpatialSurface{}, 0.5f, 0.5f), px, py);
    const size_t centre = image.index(px, py);
    CHECK(image.element[centre] == referenceElementSurface(0, 0));
    CHECK(near(image.eyeDepth[centre], 9.0, 2e-3));
    const std::array<float, 3>& base = stageSurfaceBaseColour();
    CHECK(near(image.rgb[centre * 3], base[0] + 0.2, 1e-4) && near(image.rgb[centre * 3 + 1], base[1] + 0.2, 1e-4) && near(image.rgb[centre * 3 + 2], base[2] + 0.2, 1e-4));
    CHECK(image.edge[centre] == 0 && image.ambiguous[centre] == 0);

    int floorHits = 0;
    int backgroundHits = 0;
    for (int x = 0; x < image.width; x += 7) {
        floorHits += image.element[image.index(x, image.height - 1)] == kReferenceElementFloor ? 1 : 0;
        backgroundHits += image.element[image.index(x, 0)] == -1 ? 1 : 0;
    }
    CHECK(floorHits > 15);
    CHECK(backgroundHits > 15);
    const size_t topLeft = image.index(0, 0);
    CHECK(near(image.rgb[topLeft * 3], stageBackgroundColour()[0], 1e-6));
    const size_t bottom = image.index(80, image.height - 1);
    CHECK(near(image.rgb[bottom * 3], stageFloorColour()[0], 1e-6));

    int edges = 0;
    for (size_t i = 0; i < image.edge.size(); ++i) {
        edges += image.edge[i];
    }
    CHECK(edges > 40 && edges < static_cast<int>(image.edge.size()) / 3);

    const ReferenceImage again = renderStageReference(config, scene, camera, optionsFor(160, 90));
    CHECK(again.rgb == image.rgb && again.element == image.element && again.eyeDepth == image.eyeDepth);

    const ReferenceImage tooBig = renderStageReference(config, scene, camera, optionsFor(4000, 4000));
    CHECK(tooBig.width == 0 && tooBig.rgb.empty());
    const ReferenceImage tiny = renderStageReference(config, scene, camera, optionsFor(1, 1));
    CHECK(tiny.width == 1 && tiny.rgb.size() == 3u);

    StageSimConfig hidden = plainConfig();
    hidden.settings.showFloor = false;
    const ReferenceImage noFloor = renderStageReference(hidden, scene, camera, optionsFor(160, 90));
    CHECK(near(noFloor.rgb[noFloor.index(80, 89) * 3], stageBackgroundColour()[0], 1e-6));
}

void testReferenceAgainstRayCast() {
    StageSimConfig config = plainConfig();
    const OutputMapping map = projectorMap();
    const OutputSet outputs = withProjectors({map});
    const StageScene scene = buildStageScene(config, outputs, nullptr);
    const SpatialDevice through = map.spatial.projector;
    ReferenceOptions options = optionsFor(96, 54);
    const ReferenceImage image = renderStageReference(config, scene, through, options);
    int compared = 0;
    int mismatches = 0;
    double worstDepth = 0.0;
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            const float ox = (static_cast<float>(x) + 0.5f) / static_cast<float>(image.width);
            const float oy = (static_cast<float>(y) + 0.5f) / static_cast<float>(image.height);
            const SpatialHit hit = castProjectorRay(map, ox, oy);
            const std::int32_t element = image.element[image.index(x, y)];
            const bool referenceSurface = element >= kReferenceElementSurfaceBase;
            if (image.edge[image.index(x, y)] != 0) {
                continue;
            }
            ++compared;
            if (hit.hit != referenceSurface) {
                ++mismatches;
                continue;
            }
            if (hit.hit) {
                Vec3f origin;
                Vec3f direction;
                deviceRay(through, ox, oy, origin, direction);
                const Vec3f forward = forwardOf(through.pose);
                const double along = direction.x * forward.x + direction.y * forward.y + direction.z * forward.z;
                worstDepth = std::max(worstDepth, std::fabs(hit.distance * along - image.eyeDepth[image.index(x, y)]));
            }
        }
    }
    CHECK(compared > 3000);
    CHECK(mismatches == 0);
    CHECK(worstDepth < 2e-3);
    std::printf("reference against castProjectorRay: %d pixels compared, %d differ, worst depth difference %.2e m\n", compared, mismatches, worstDepth);
}

void testReferenceOcclusion() {
    StageSimConfig config = plainConfig();
    OutputMapping map = projectorMap();
    for (const SpatialSurface& face : boxSurfaces("Pillar", {0.0f, 1.2f, 2.0f}, 1.0f, 2.4f, 1.0f)) {
        map.spatial.surfaces.push_back(face);
    }
    const OutputSet outputs = withProjectors({map});
    const StageScene scene = buildStageScene(config, outputs, nullptr);
    CHECK(scene.projectors.size() == 1 && scene.projectors[0].mesh.parts.size() == 6);
    const SpatialDevice camera = audience();
    const ReferenceImage image = renderStageReference(config, scene, camera, optionsFor(200, 112));
    int px = 0;
    int py = 0;
    pixelOf(camera, image, {0.0f, 1.2f, 2.5f}, px, py);
    const size_t pillar = image.index(px, py);
    CHECK(image.element[pillar] >= referenceElementSurface(0, 1) && image.element[pillar] <= referenceElementSurface(0, 5));
    CHECK(near(image.eyeDepth[pillar], 6.5, 3e-3));
    pixelOf(camera, image, {0.0f, 1.2f, 0.0f}, px, py);
    CHECK(image.element[image.index(px, py)] == image.element[pillar]);
    pixelOf(camera, image, {1.8f, 1.2f, 0.0f}, px, py);
    const size_t wall = image.index(px, py);
    CHECK(image.element[wall] == referenceElementSurface(0, 0));
    CHECK(near(image.eyeDepth[wall], 9.0, 3e-3));
    int pillarPixels = 0;
    int wallPixels = 0;
    for (size_t i = 0; i < image.element.size(); ++i) {
        pillarPixels += image.element[i] >= referenceElementSurface(0, 1) ? 1 : 0;
        wallPixels += image.element[i] == referenceElementSurface(0, 0) ? 1 : 0;
    }
    CHECK(pillarPixels > 300 && wallPixels > 1000);

    SpatialDevice side = audience({7.5f, 1.4f, 0.8f}, {0.0f, 1.4f, 1.0f});
    const ReferenceImage sideImage = renderStageReference(config, scene, side, optionsFor(200, 112));
    int sidePillar = 0;
    int sideWall = 0;
    for (size_t i = 0; i < sideImage.element.size(); ++i) {
        sidePillar += sideImage.element[i] >= referenceElementSurface(0, 1) ? 1 : 0;
        sideWall += sideImage.element[i] == referenceElementSurface(0, 0) ? 1 : 0;
    }
    CHECK(sidePillar > 0 && sideWall > 0);

    OutputMapping second = projectorMap({2.0f, 1.5f, 6.0f});
    OutputMapping first = projectorMap({-2.0f, 1.5f, 6.0f});
    const OutputSet pair = withProjectors({first, second});
    const StageScene pairScene = buildStageScene(config, pair, nullptr);
    const ReferenceImage pairImage = renderStageReference(config, pairScene, audience(), optionsFor(160, 90, StageDepthMode::Buffer, 0.2f));
    pixelOf(audience(), pairImage, surfacePoint(SpatialSurface{}, 0.5f, 0.5f), px, py);
    const size_t both = pairImage.index(px, py);
    CHECK(near(pairImage.rgb[both * 3], stageSurfaceBaseColour()[0] + 0.4, 2e-3));
    const ReferenceImage singleImage = renderStageReference(config, buildStageScene(config, withProjectors({first}), nullptr), audience(), optionsFor(160, 90, StageDepthMode::Buffer, 0.2f));
    CHECK(near(singleImage.rgb[both * 3], stageSurfaceBaseColour()[0] + 0.2, 2e-3));

    ReferenceOptions bright = optionsFor(160, 90, StageDepthMode::Buffer, 0.9f);
    const ReferenceImage clamped = renderStageReference(config, pairScene, audience(), bright);
    CHECK(near(clamped.rgb[both * 3], 1.0, 1e-6));

    OutputMapping dim = projectorMap();
    dim.brightness = 0.5f;
    const ReferenceImage dimmed = renderStageReference(config, buildStageScene(config, withProjectors({dim}), nullptr), audience(), optionsFor(160, 90));
    CHECK(near(dimmed.rgb[both * 3], stageSurfaceBaseColour()[0] + 0.1, 2e-3));

    OutputMapping blended = projectorMap();
    blended.blend.left = 0.5f;
    const ReferenceImage ramped = renderStageReference(config, buildStageScene(config, withProjectors({blended}), nullptr), blended.spatial.projector, optionsFor(160, 90));
    const size_t leftEdge = ramped.index(14, 45);
    const size_t middle = ramped.index(80, 45);
    CHECK(ramped.rgb[leftEdge * 3] < ramped.rgb[middle * 3] - 0.05f);
}

void testReferenceViews() {
    StageSimConfig config = plainConfig();
    const OutputSet outputs = withProjectors({projectorMap()});
    const StageScene scene = buildStageScene(config, outputs, nullptr);
    SpatialDevice away = audience({0.0f, 1.6f, 9.0f}, {0.0f, 1.6f, 20.0f});
    const ReferenceImage turned = renderStageReference(config, scene, away, optionsFor(80, 45));
    int surfaces = 0;
    for (std::int32_t element : turned.element) {
        surfaces += element >= kReferenceElementSurfaceBase ? 1 : 0;
    }
    CHECK(surfaces == 0);

    SpatialDevice shortRange = audience();
    shortRange.lens.farPlane = 5.0f;
    const ReferenceImage clippedFar = renderStageReference(config, scene, shortRange, optionsFor(80, 45));
    surfaces = 0;
    for (std::int32_t element : clippedFar.element) {
        surfaces += element >= kReferenceElementSurfaceBase ? 1 : 0;
    }
    CHECK(surfaces == 0);

    SpatialDevice closeRange = audience();
    closeRange.lens.nearPlane = 9.5f;
    closeRange.lens.farPlane = 600.0f;
    const ReferenceImage clippedNear = renderStageReference(config, scene, closeRange, optionsFor(80, 45));
    surfaces = 0;
    for (std::int32_t element : clippedNear.element) {
        surfaces += element >= kReferenceElementSurfaceBase ? 1 : 0;
    }
    CHECK(surfaces == 0);

    SpatialDevice edgeOn = audience({0.0f, 1.6f, 0.0f}, {5.0f, 1.6f, 0.0f});
    const ReferenceImage grazing = renderStageReference(config, scene, edgeOn, optionsFor(80, 45));
    surfaces = 0;
    for (std::int32_t element : grazing.element) {
        surfaces += element >= kReferenceElementSurfaceBase ? 1 : 0;
    }
    CHECK(surfaces <= 45);

    OutputMapping degenerate = projectorMap();
    SpatialSurface line;
    line.corners = {Vec3f{-1.0f, 1.0f, 0.0f}, Vec3f{0.0f, 1.0f, 0.0f}, Vec3f{1.0f, 1.0f, 0.0f}, Vec3f{2.0f, 1.0f, 0.0f}};
    SpatialSurface point;
    point.corners = {Vec3f{0.0f, 1.0f, 1.0f}, Vec3f{0.0f, 1.0f, 1.0f}, Vec3f{0.0f, 1.0f, 1.0f}, Vec3f{0.0f, 1.0f, 1.0f}};
    SpatialSurface broken;
    broken.corners[2].x = std::numeric_limits<float>::quiet_NaN();
    degenerate.spatial.surfaces.push_back(line);
    degenerate.spatial.surfaces.push_back(point);
    degenerate.spatial.surfaces.push_back(broken);
    CHECK(!surfaceUsable(line) && !surfaceUsable(point) && !surfaceUsable(broken));
    const SpatialWorldMesh mesh = buildSpatialWorldMesh(degenerate);
    CHECK(mesh.surfaces == 1 && mesh.parts.size() == 1 && mesh.parts[0].surface == 0);
    const StageScene degenerateScene = buildStageScene(config, withProjectors({degenerate}), nullptr);
    const ReferenceImage degenerateImage = renderStageReference(config, degenerateScene, audience(), optionsFor(80, 45));
    for (float value : degenerateImage.rgb) {
        CHECK(std::isfinite(value) && value >= 0.0f && value <= 1.0f);
    }
}

void testMeshParts() {
    OutputMapping map = projectorMap();
    map.spatial.surfaces[0].divisions = 3;
    for (const SpatialSurface& face : boxSurfaces("Box", {0.0f, 1.0f, 2.0f}, 1.0f, 1.0f, 1.0f)) {
        map.spatial.surfaces.push_back(face);
    }
    map.spatial.surfaces[2].enabled = false;
    const SpatialWorldMesh mesh = buildSpatialWorldMesh(map);
    CHECK(mesh.parts.size() == 5 && mesh.surfaces == 5);
    uint32_t expected = 0;
    for (const SpatialWorldPart& part : mesh.parts) {
        CHECK(part.firstIndex == expected && part.indexCount > 0 && part.indexCount % 3u == 0u);
        expected += part.indexCount;
        CHECK(part.surface >= 0 && part.surface < static_cast<int>(map.spatial.surfaces.size()) && map.spatial.surfaces[static_cast<size_t>(part.surface)].enabled);
        CHECK(part.corners == map.spatial.surfaces[static_cast<size_t>(part.surface)].corners);
    }
    CHECK(expected == mesh.indices.size());
    CHECK(mesh.parts[0].indexCount == 3u * 3u * 6u && mesh.parts[1].indexCount == 4u * 4u * 6u);
    OutputMapping off = map;
    off.spatial.enabled = false;
    CHECK(buildSpatialWorldMesh(off).parts.empty());
}

void testReferencePlatforms() {
    StageSimConfig config = plainConfig();
    StagePlatform platform;
    platform.center = {0.0f, 0.25f, 3.0f};
    platform.size = {4.0f, 0.5f, 3.0f};
    addStagePlatform(config, platform);
    const OutputSet outputs = withProjectors({projectorMap()});
    const StageScene scene = buildStageScene(config, outputs, nullptr);
    const SpatialDevice camera = audience({0.0f, 3.0f, 9.0f}, {0.0f, 0.0f, 3.0f});
    const std::array<float, 4>& fill = stagePlatformFillColour();
    const std::array<float, 3>& floor = stageFloorColour();
    const float alpha = fill[3];

    const ReferenceImage buffer = renderStageReference(config, scene, camera, optionsFor(160, 90, StageDepthMode::Buffer));
    int px = 0;
    int py = 0;
    pixelOf(camera, buffer, {0.0f, 0.5f, 3.0f}, px, py);
    const size_t top = buffer.index(px, py);
    CHECK(buffer.ambiguous[top] == 1 && buffer.element[top] == kReferenceElementFloor);
    const float oneLayer = fill[0] * alpha + floor[0] * (1.0f - alpha);
    CHECK(near(buffer.rgb[top * 3], oneLayer, 1e-4));

    for (StageDepthMode mode : {StageDepthMode::Improved, StageDepthMode::Sorted}) {
        const ReferenceImage better = renderStageReference(config, scene, camera, optionsFor(160, 90, mode));
        CHECK(better.ambiguous[top] == 0);
        const float twoLayers = fill[0] * alpha + oneLayer * (1.0f - alpha);
        CHECK(near(better.rgb[top * 3], twoLayers, 1e-4));
        int ambiguous = 0;
        for (std::uint8_t flag : better.ambiguous) {
            ambiguous += flag;
        }
        CHECK(ambiguous == 0);
    }
    int ambiguousBuffer = 0;
    for (std::uint8_t flag : buffer.ambiguous) {
        ambiguousBuffer += flag;
    }
    CHECK(ambiguousBuffer > 200);

    StageSimConfig hiddenPlatforms = config;
    hiddenPlatforms.settings.showPlatforms = false;
    const ReferenceImage none = renderStageReference(hiddenPlatforms, scene, camera, optionsFor(160, 90));
    CHECK(near(none.rgb[top * 3], floor[0], 1e-6));

    StageSimConfig second = config;
    StagePlatform other = platform;
    other.center = {0.8f, 0.25f, 3.4f};
    addStagePlatform(second, other);
    const ReferenceImage stacked = renderStageReference(second, buildStageScene(second, outputs, nullptr), camera, optionsFor(160, 90, StageDepthMode::Improved));
    pixelOf(camera, stacked, {0.4f, 0.5f, 3.2f}, px, py);
    const size_t overlap = stacked.index(px, py);
    float expected = floor[0];
    for (int i = 0; i < 4; ++i) {
        expected = fill[0] * alpha + expected * (1.0f - alpha);
    }
    CHECK(near(stacked.rgb[overlap * 3], expected, 1e-4));

    StageSimConfig wallBehind = plainConfig();
    StageWall wall;
    wall.center = {2.0f, 1.8f, -0.1f};
    wall.fixture = -1;
    addStageWall(wallBehind, wall);
    const StageScene wallScene = buildStageScene(wallBehind, withProjectors({projectorMap()}), nullptr);
    const SpatialDevice front = audience();
    const ReferenceImage walls = renderStageReference(wallBehind, wallScene, front, optionsFor(200, 112));
    pixelOf(front, walls, surfacePoint(SpatialSurface{}, 0.5f, 0.5f), px, py);
    CHECK(walls.element[walls.index(px, py)] == referenceElementSurface(0, 0));
    pixelOf(front, walls, {1.0f, 1.8f, -0.1f}, px, py);
    CHECK(walls.element[walls.index(px, py)] >= referenceElementSurface(0, 0));
    pixelOf(front, walls, {3.3f, 1.8f, -0.1f}, px, py);
    CHECK(walls.element[walls.index(px, py)] == referenceElementWall(0));
    CHECK(near(walls.rgb[walls.index(px, py) * 3], stageWallBodyColour()[0], 1e-6));
}

void testSettingsJson() {
    StageSimConfig config;
    const std::string text = stageToJson(config);
    const nlohmann::json doc = nlohmann::json::parse(text);
    CHECK(doc["settings"].find("depth") == doc["settings"].end());
    CHECK(doc["settings"].find("showOutlines") == doc["settings"].end());
    StageSimConfig parsed;
    CHECK(stageFromJson(text, parsed) && parsed == config && parsed.settings.depthMode == StageDepthMode::Buffer && parsed.settings.showOutlines);

    for (StageDepthMode mode : {StageDepthMode::Buffer, StageDepthMode::Improved, StageDepthMode::Sorted}) {
        StageSimConfig changed;
        changed.settings.depthMode = mode;
        changed.settings.showOutlines = false;
        StageSimConfig back;
        CHECK(stageFromJson(stageToJson(changed), back));
        CHECK(back == changed && back.settings.depthMode == mode && !back.settings.showOutlines);
        CHECK(std::string(stageDepthModeName(mode)).size() > 3);
        StageDepthMode named = StageDepthMode::Buffer;
        CHECK(stageDepthModeFromName(stageDepthModeName(mode), named) && named == mode);
    }
    StageDepthMode unchanged = StageDepthMode::Improved;
    CHECK(!stageDepthModeFromName("painter", unchanged) && unchanged == StageDepthMode::Improved);

    nlohmann::json old = doc;
    old["settings"].erase("picture");
    StageSimConfig fromOld;
    CHECK(stageConfigFromJson(old, fromOld) && fromOld.settings.depthMode == StageDepthMode::Buffer && fromOld.settings.showOutlines);

    nlohmann::json wrong = doc;
    wrong["settings"]["depth"] = "painter";
    StageSimConfig refused;
    CHECK(!stageConfigFromJson(wrong, refused));
    wrong["settings"]["depth"] = 2;
    CHECK(!stageConfigFromJson(wrong, refused));
    wrong["settings"]["depth"] = "sorted";
    wrong["settings"]["showOutlines"] = "no";
    CHECK(!stageConfigFromJson(wrong, refused));

    StageSimConfig wild;
    wild.settings.depthMode = static_cast<StageDepthMode>(77);
    normalizeStage(wild);
    CHECK(wild.settings.depthMode == StageDepthMode::Sorted);
    wild.settings.depthMode = static_cast<StageDepthMode>(-4);
    normalizeStage(wild);
    CHECK(wild.settings.depthMode == StageDepthMode::Buffer);

    StageSimConfig changedDefault;
    changedDefault.settings.depthMode = StageDepthMode::Improved;
    CHECK(!isDefaultStage(changedDefault) && isDefaultStage(StageSimConfig{}));
    StageSimConfig future = config;
    nlohmann::json newer = nlohmann::json::parse(stageToJson(future));
    newer["settings"]["somethingNew"] = 5;
    CHECK(stageConfigFromJson(newer, future));
}

void testScenePoints() {
    StageSimConfig config;
    StagePlatform platform;
    platform.center = {20.0f, 0.25f, 30.0f};
    addStagePlatform(config, platform);
    StageWall wall;
    wall.center = {-3.0f, 2.0f, -0.1f};
    addStageWall(config, wall);
    const OutputSet outputs = withProjectors({projectorMap()});
    const StageScene scene = buildStageScene(config, outputs, nullptr);
    const std::vector<Vec3f> points = stageDepthPoints(config, scene);
    CHECK(points.size() >= 8u + 8u + 4u + 8u + 4u + 4u);
    bool coversPlatform = false;
    bool coversWall = false;
    bool coversProjector = false;
    for (const Vec3f& point : points) {
        coversPlatform = coversPlatform || (point.x > 21.0f && point.z > 31.0f);
        coversWall = coversWall || near(point.x, -5.0, 0.01);
        coversProjector = coversProjector || (near(point.z, 6.5, 0.01) && near(point.y, 2.0, 0.01));
    }
    CHECK(coversPlatform && coversWall && coversProjector);
    const SpatialDevice camera = audience({0.0f, 1.6f, 90.0f}, {0.0f, 1.6f, 0.0f});
    const DepthFit fit = fitDepthRange(camera, points);
    CHECK(fit.valid && fit.nearPlane > 20.0f && fit.farPlane > 90.0f && fit.farPlane < 130.0f);
}

}

int main() {
    testRoundTrip();
    testDepthMath();
    testEdgeCases();
    testFit();
    testPaintOrder();
    testMeshParts();
    testReferenceBasics();
    testReferenceAgainstRayCast();
    testReferenceOcclusion();
    testReferenceViews();
    testReferencePlatforms();
    testSettingsJson();
    testScenePoints();
    return testing::finish();
}
