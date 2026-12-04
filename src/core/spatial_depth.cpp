#include "core/spatial_depth.hpp"

#include "core/spatial_math.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace nvj {

namespace {

using spatial::V3;

constexpr double kInfinity = 1e300;
constexpr double kHitTolerance = 1e-9;

struct Triangle {
    V3 p0;
    V3 p1;
    V3 p2;
};

struct SurfaceTriangle {
    Triangle shape;
    const SpatialWorldVertex* v0 = nullptr;
    const SpatialWorldVertex* v1 = nullptr;
    const SpatialWorldVertex* v2 = nullptr;
    int element = 0;
    int projector = 0;
};

struct RayHit {
    double distance = kInfinity;
    double u = 0.0;
    double v = 0.0;
};

bool intersect(const V3& origin, const V3& direction, const Triangle& tri, RayHit& hit) {
    const V3 e1 = tri.p1 - tri.p0;
    const V3 e2 = tri.p2 - tri.p0;
    const V3 p = spatial::cross(direction, e2);
    const double det = spatial::dot(e1, p);
    if (std::fabs(det) < 1e-14) {
        return false;
    }
    const double inv = 1.0 / det;
    const V3 offset = origin - tri.p0;
    const double u = spatial::dot(offset, p) * inv;
    if (u < -kHitTolerance || u > 1.0 + kHitTolerance) {
        return false;
    }
    const V3 q = spatial::cross(offset, e1);
    const double v = spatial::dot(direction, q) * inv;
    if (v < -kHitTolerance || u + v > 1.0 + kHitTolerance) {
        return false;
    }
    const double t = spatial::dot(e2, q) * inv;
    if (t <= 1e-9) {
        return false;
    }
    hit.distance = t;
    hit.u = u;
    hit.v = v;
    return true;
}

Triangle makeTriangle(const Vec3f& a, const Vec3f& b, const Vec3f& c) {
    return {spatial::toV3(a), spatial::toV3(b), spatial::toV3(c)};
}

void addQuad(std::vector<Triangle>& out, const Vec3f& a, const Vec3f& b, const Vec3f& c, const Vec3f& d) {
    out.push_back(makeTriangle(a, b, c));
    out.push_back(makeTriangle(a, c, d));
}

float rampValue(float t, float power, float gamma) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float s = t < 0.5f ? 0.5f * std::pow(2.0f * t, power) : 1.0f - 0.5f * std::pow(2.0f * (1.0f - t), power);
    return std::pow(s, 1.0f / gamma);
}

struct Eye {
    V3 position;
    V3 forward;
    double nearPlane = 0.1;
    double farPlane = 200.0;
};

struct Sample {
    std::int32_t element = -1;
    double depth = 0.0;
    std::array<float, 3> colour{};
    std::uint64_t litMask = 0;
    int faces = 0;
    bool ambiguous = false;
};

}

const std::array<float, 3>& stageBackgroundColour() {
    static const std::array<float, 3> value{0.02f, 0.022f, 0.03f};
    return value;
}

const std::array<float, 3>& stageFloorColour() {
    static const std::array<float, 3> value{0.045f, 0.05f, 0.065f};
    return value;
}

const std::array<float, 3>& stageWallBodyColour() {
    static const std::array<float, 3> value{0.025f, 0.027f, 0.032f};
    return value;
}

const std::array<float, 3>& stageSurfaceBaseColour() {
    static const std::array<float, 3> value{0.07f, 0.075f, 0.09f};
    return value;
}

const std::array<float, 4>& stagePlatformFillColour() {
    static const std::array<float, 4> value{0.45f, 0.47f, 0.55f, 0.55f};
    return value;
}

std::vector<std::string> validateSpatialDevice(const SpatialDevice& device) {
    std::vector<std::string> problems;
    const SpatialPose& pose = device.pose;
    const SpatialLens& lens = device.lens;
    const float values[] = {pose.position.x, pose.position.y, pose.position.z, pose.yaw, pose.pitch, pose.roll, lens.fovY, lens.aspect, lens.shiftX, lens.shiftY, lens.nearPlane, lens.farPlane};
    for (float value : values) {
        if (!std::isfinite(value)) {
            problems.push_back("a pose or lens value is not a finite number");
            return problems;
        }
    }
    if (std::fabs(pose.position.x) > kMaxSpatialCoordinate || std::fabs(pose.position.y) > kMaxSpatialCoordinate || std::fabs(pose.position.z) > kMaxSpatialCoordinate) {
        problems.push_back("the position is outside the supported range");
    }
    if (pose.pitch < -89.9f || pose.pitch > 89.9f) {
        problems.push_back("the pitch is not between -89.9 and 89.9 degrees");
    }
    if (lens.fovY < 1.0f || lens.fovY > 120.0f) {
        problems.push_back("the vertical field of view is not between 1 and 120 degrees");
    }
    if (lens.aspect < 0.25f || lens.aspect > 4.0f) {
        problems.push_back("the aspect ratio is not between 0.25 and 4");
    }
    if (std::fabs(lens.shiftX) > 1.5f || std::fabs(lens.shiftY) > 1.5f) {
        problems.push_back("the lens shift is larger than 1.5 pictures");
    }
    if (lens.nearPlane < 0.01f || lens.nearPlane > 10.0f) {
        problems.push_back("the near plane is not between 0.01 and 10 metres");
    }
    if (!(lens.farPlane >= lens.nearPlane * 2.0f)) {
        problems.push_back("the far plane is less than twice the near plane");
    }
    if (lens.farPlane > kStageMaxFar) {
        problems.push_back("the far plane is beyond 5000 metres");
    }
    return problems;
}

float eyeDepthOf(const SpatialDevice& device, const Vec3f& world) {
    const spatial::Mat3 r = spatial::rotationOf(device.pose);
    const V3 e = spatial::mulTransposed(r, spatial::toV3(world) - spatial::toV3(device.pose.position));
    return static_cast<float>(-e.z);
}

float eyeDepthFromNdc(const SpatialLens& lens, float ndcDepth) {
    const spatial::LensTerms t = spatial::lensTerms(lens);
    const double denominator = static_cast<double>(ndcDepth) + t.a;
    if (std::fabs(denominator) < 1e-12) {
        return std::numeric_limits<float>::infinity();
    }
    return static_cast<float>(t.b / denominator);
}

float ndcDepthFromEye(const SpatialLens& lens, float eyeDepth) {
    const spatial::LensTerms t = spatial::lensTerms(lens);
    const double w = static_cast<double>(eyeDepth);
    if (std::fabs(w) < 1e-12) {
        return std::numeric_limits<float>::infinity();
    }
    return static_cast<float>(t.b / w - t.a);
}

float depthResolution(const SpatialLens& lens, float eyeDepth, int bits) {
    const spatial::LensTerms t = spatial::lensTerms(lens);
    const double w = static_cast<double>(eyeDepth);
    const double step = 2.0 * std::ldexp(1.0, -std::clamp(bits, 8, 32));
    if (std::fabs(t.b) < 1e-300) {
        return 0.0f;
    }
    return static_cast<float>(w * w / std::fabs(t.b) * step);
}

bool unprojectPixel(const SpatialDevice& device, float x, float y, float ndcDepth, Vec3f& world) {
    const float w = eyeDepthFromNdc(device.lens, ndcDepth);
    if (!std::isfinite(w) || !(w > 0.0f)) {
        return false;
    }
    const spatial::LensTerms t = spatial::lensTerms(device.lens);
    const double ndcX = 2.0 * static_cast<double>(x) - 1.0;
    const double ndcY = 1.0 - 2.0 * static_cast<double>(y);
    const double depth = static_cast<double>(w);
    const V3 eye{depth * (ndcX + t.shiftX) / t.fx, depth * (ndcY + t.shiftY) / t.fy, -depth};
    const V3 point = spatial::toV3(device.pose.position) + spatial::mul(spatial::rotationOf(device.pose), eye);
    world = spatial::toVec3f(point);
    return std::isfinite(world.x) && std::isfinite(world.y) && std::isfinite(world.z);
}

DepthFit fitDepthRange(const SpatialDevice& camera, const std::vector<Vec3f>& points) {
    DepthFit fit;
    fit.nearPlane = camera.lens.nearPlane;
    fit.farPlane = camera.lens.farPlane;
    if (points.empty() || !validateSpatialDevice(camera).empty()) {
        return fit;
    }
    V3 low{kInfinity, kInfinity, kInfinity};
    V3 high{-kInfinity, -kInfinity, -kInfinity};
    bool any = false;
    for (const Vec3f& point : points) {
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z)) {
            continue;
        }
        any = true;
        low = {std::min(low.x, static_cast<double>(point.x)), std::min(low.y, static_cast<double>(point.y)), std::min(low.z, static_cast<double>(point.z))};
        high = {std::max(high.x, static_cast<double>(point.x)), std::max(high.y, static_cast<double>(point.y)), std::max(high.z, static_cast<double>(point.z))};
    }
    if (!any) {
        return fit;
    }
    const V3 eye = spatial::toV3(camera.pose.position);
    const V3 nearest{std::clamp(eye.x, low.x, high.x), std::clamp(eye.y, low.y, high.y), std::clamp(eye.z, low.z, high.z)};
    const double nearestDistance = spatial::length(nearest - eye);
    double farthestDistance = 0.0;
    for (int corner = 0; corner < 8; ++corner) {
        const V3 c{(corner & 1) != 0 ? high.x : low.x, (corner & 2) != 0 ? high.y : low.y, (corner & 4) != 0 ? high.z : low.z};
        farthestDistance = std::max(farthestDistance, spatial::length(c - eye));
    }
    const spatial::LensTerms t = spatial::lensTerms(camera.lens);
    const double tanX = (1.0 + std::fabs(t.shiftX)) / t.fx;
    const double tanY = (1.0 + std::fabs(t.shiftY)) / t.fy;
    const double cosine = 1.0 / std::sqrt(1.0 + tanX * tanX + tanY * tanY);
    const double nearFit = 0.9 * nearestDistance * cosine;
    const double farFit = farthestDistance * 1.02 + 0.01;
    const double nearPlane = std::max(static_cast<double>(camera.lens.nearPlane), nearFit);
    const double farPlane = std::min(static_cast<double>(camera.lens.farPlane), farFit);
    if (!(farPlane > nearPlane * 1.05) || !std::isfinite(nearPlane) || !std::isfinite(farPlane)) {
        return fit;
    }
    fit.valid = true;
    fit.nearPlane = static_cast<float>(nearPlane);
    fit.farPlane = static_cast<float>(farPlane);
    return fit;
}

std::vector<Vec3f> stageDepthPoints(const StageSimConfig& config, const StageScene& scene) {
    std::vector<Vec3f> points;
    const Vec3f lo = config.room.low;
    const Vec3f hi = config.room.high;
    for (int corner = 0; corner < 8; ++corner) {
        points.push_back({(corner & 1) != 0 ? hi.x : lo.x, (corner & 2) != 0 ? hi.y : lo.y, (corner & 4) != 0 ? hi.z : lo.z});
    }
    for (const StagePlatform& platform : config.platforms) {
        if (platform.enabled) {
            for (const Vec3f& corner : stagePlatformCorners(platform)) {
                points.push_back(corner);
            }
        }
    }
    for (const StageWallLayout& wall : scene.walls) {
        for (const Vec3f& corner : wall.corners) {
            points.push_back(corner);
        }
    }
    for (const StageProjector& projector : scene.projectors) {
        const Vec3f at = projector.map.spatial.projector.pose.position;
        for (int corner = 0; corner < 8; ++corner) {
            points.push_back({at.x + ((corner & 1) != 0 ? 0.5f : -0.5f), at.y + ((corner & 2) != 0 ? 0.5f : -0.5f), at.z + ((corner & 4) != 0 ? 0.5f : -0.5f)});
        }
        for (const Vec3f& end : projector.coneEnd) {
            points.push_back(end);
        }
        for (const SpatialWorldPart& part : projector.mesh.parts) {
            for (const Vec3f& corner : part.corners) {
                points.push_back(corner);
            }
        }
    }
    return points;
}

std::vector<int> paintOrder(const std::vector<float>& distances) {
    std::vector<int> order(distances.size());
    std::iota(order.begin(), order.end(), 0);
    const auto key = [&](int i) {
        const float value = distances[static_cast<size_t>(i)];
        return std::isnan(value) ? std::numeric_limits<float>::infinity() : value;
    };
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return key(a) > key(b); });
    return order;
}

ReferenceImage renderStageReference(const StageSimConfig& config, const StageScene& scene, const SpatialDevice& cameraInput, const ReferenceOptions& options) {
    ReferenceImage image;
    image.width = std::clamp(options.width, 1, 4096);
    image.height = std::clamp(options.height, 1, 4096);
    if (static_cast<long long>(image.width) * image.height > kReferenceMaxPixels) {
        image.width = 0;
        image.height = 0;
        return image;
    }
    const size_t count = static_cast<size_t>(image.width) * static_cast<size_t>(image.height);
    image.rgb.assign(count * 3u, 0.0f);
    image.eyeDepth.assign(count, 0.0f);
    image.element.assign(count, -1);
    image.ambiguous.assign(count, 0);
    image.edge.assign(count, 0);

    SpatialDevice camera = cameraInput;
    camera.lens.aspect = static_cast<float>(image.width) / static_cast<float>(image.height);
    const ReferencePicture picture = options.picture ? options.picture : ReferencePicture([](float, float) { return ReferenceColour{0.5f, 0.5f, 0.5f}; });
    const StageViewSettings& settings = config.settings;

    std::vector<Triangle> floorTriangles;
    if (settings.showFloor) {
        const Vec3f lo = config.room.low;
        const Vec3f hi = config.room.high;
        addQuad(floorTriangles, {lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z});
    }
    std::vector<std::vector<Triangle>> wallTriangles;
    std::vector<int> wallElements;
    if (settings.showWalls) {
        int index = 0;
        for (const StageWallLayout& wall : scene.walls) {
            SpatialSurface surface;
            surface.corners = wall.corners;
            const Vec3f normal = surfaceNormal(surface);
            std::array<Vec3f, 4> back{};
            for (size_t k = 0; k < 4; ++k) {
                back[k] = {wall.corners[k].x - normal.x * kStageWallBodyOffset, wall.corners[k].y - normal.y * kStageWallBodyOffset, wall.corners[k].z - normal.z * kStageWallBodyOffset};
            }
            std::vector<Triangle> quad;
            addQuad(quad, back[0], back[1], back[2], back[3]);
            wallTriangles.push_back(quad);
            wallElements.push_back(referenceElementWall(index));
            ++index;
        }
    }
    std::vector<SurfaceTriangle> surfaceTriangles;
    std::vector<std::vector<size_t>> projectorTriangles(scene.projectors.size());
    for (size_t pi = 0; pi < scene.projectors.size(); ++pi) {
        const SpatialWorldMesh& mesh = scene.projectors[pi].mesh;
        for (size_t part = 0; part < mesh.parts.size(); ++part) {
            const SpatialWorldPart& range = mesh.parts[part];
            for (uint32_t k = range.firstIndex; k + 2 < range.firstIndex + range.indexCount; k += 3) {
                const SpatialWorldVertex* a = &mesh.vertices[mesh.indices[k]];
                const SpatialWorldVertex* b = &mesh.vertices[mesh.indices[k + 1]];
                const SpatialWorldVertex* c = &mesh.vertices[mesh.indices[k + 2]];
                SurfaceTriangle tri;
                tri.shape = makeTriangle({a->x, a->y, a->z}, {b->x, b->y, b->z}, {c->x, c->y, c->z});
                tri.v0 = a;
                tri.v1 = b;
                tri.v2 = c;
                tri.element = referenceElementSurface(static_cast<int>(pi), static_cast<int>(part));
                tri.projector = static_cast<int>(pi);
                projectorTriangles[pi].push_back(surfaceTriangles.size());
                surfaceTriangles.push_back(tri);
            }
        }
    }
    std::vector<std::vector<std::array<Triangle, 2>>> platformQuads;
    if (settings.showPlatforms) {
        for (const StagePlatform& platform : config.platforms) {
            if (!platform.enabled) {
                continue;
            }
            const std::array<Vec3f, 8> c = stagePlatformCorners(platform);
            const int faces[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
            std::vector<std::array<Triangle, 2>> box;
            for (const auto& f : faces) {
                box.push_back({makeTriangle(c[static_cast<size_t>(f[0])], c[static_cast<size_t>(f[1])], c[static_cast<size_t>(f[2])]), makeTriangle(c[static_cast<size_t>(f[0])], c[static_cast<size_t>(f[2])], c[static_cast<size_t>(f[3])])});
            }
            platformQuads.push_back(box);
        }
    }

    struct ProjectorShading {
        spatial::LensTerms lens;
        spatial::Mat3 rotation;
        V3 position;
        float blend[4];
        float power;
        float gamma;
        float brightness;
    };
    std::vector<ProjectorShading> shading;
    for (const StageProjector& projector : scene.projectors) {
        const SpatialDevice& device = projector.map.spatial.projector;
        ProjectorShading s;
        s.lens = spatial::lensTerms(device.lens);
        s.rotation = spatial::rotationOf(device.pose);
        s.position = spatial::toV3(device.pose.position);
        s.blend[0] = projector.map.blend.left;
        s.blend[1] = projector.map.blend.right;
        s.blend[2] = projector.map.blend.top;
        s.blend[3] = projector.map.blend.bottom;
        s.power = std::clamp(projector.map.blend.power, 1.0f, 4.0f);
        s.gamma = std::clamp(projector.map.blend.gamma, 1.0f, 3.0f);
        s.brightness = std::clamp(projector.map.brightness, 0.0f, 1.0f);
        shading.push_back(s);
    }

    Eye eye;
    eye.position = spatial::toV3(camera.pose.position);
    eye.forward = spatial::toV3(forwardOf(camera.pose));
    eye.nearPlane = static_cast<double>(camera.lens.nearPlane);
    eye.farPlane = static_cast<double>(camera.lens.farPlane);

    std::vector<Sample> samples(count);
    std::vector<RayHit> projectorBest(scene.projectors.size());
    std::vector<size_t> projectorBestTriangle(scene.projectors.size());
    std::vector<double> faceDepths;

    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            Vec3f originF;
            Vec3f directionF;
            Sample& sample = samples[image.index(x, y)];
            sample.colour = stageBackgroundColour();
            if (!deviceRay(camera, (static_cast<float>(x) + 0.5f) / static_cast<float>(image.width), (static_cast<float>(y) + 0.5f) / static_cast<float>(image.height), originF, directionF)) {
                continue;
            }
            ++image.rays;
            const V3 origin = spatial::toV3(originF);
            const V3 direction = spatial::toV3(directionF);
            const double cosine = spatial::dot(direction, eye.forward);
            const auto depthOf = [&](double distance) { return distance * cosine; };
            const auto inRange = [&](double depth) { return depth >= eye.nearPlane && depth <= eye.farPlane; };

            double bestDepth = kInfinity;
            int bestKind = 0;
            int bestElement = -1;
            RayHit hit;
            for (const Triangle& tri : floorTriangles) {
                ++image.triangleTests;
                if (intersect(origin, direction, tri, hit) && inRange(depthOf(hit.distance)) && depthOf(hit.distance) < bestDepth) {
                    bestDepth = depthOf(hit.distance);
                    bestKind = 1;
                    bestElement = kReferenceElementFloor;
                }
            }
            for (size_t w = 0; w < wallTriangles.size(); ++w) {
                for (const Triangle& tri : wallTriangles[w]) {
                    ++image.triangleTests;
                    if (intersect(origin, direction, tri, hit) && inRange(depthOf(hit.distance)) && depthOf(hit.distance) < bestDepth) {
                        bestDepth = depthOf(hit.distance);
                        bestKind = 2;
                        bestElement = wallElements[w];
                    }
                }
            }
            for (size_t pi = 0; pi < scene.projectors.size(); ++pi) {
                projectorBest[pi] = RayHit{};
                for (size_t index : projectorTriangles[pi]) {
                    const SurfaceTriangle& tri = surfaceTriangles[index];
                    ++image.triangleTests;
                    if (!intersect(origin, direction, tri.shape, hit) || !inRange(depthOf(hit.distance))) {
                        continue;
                    }
                    if (hit.distance < projectorBest[pi].distance) {
                        projectorBest[pi] = hit;
                        projectorBestTriangle[pi] = index;
                    }
                    if (depthOf(hit.distance) < bestDepth) {
                        bestDepth = depthOf(hit.distance);
                        bestKind = 3;
                        bestElement = tri.element;
                    }
                }
            }

            const double depthForTolerance = bestDepth < kInfinity ? bestDepth : 1.0;
            const double resolution = static_cast<double>(depthResolution(camera.lens, static_cast<float>(depthForTolerance), kStageDepthBits));
            std::array<float, 3> colour = stageBackgroundColour();
            if (bestKind == 1) {
                colour = stageFloorColour();
            } else if (bestKind == 2) {
                colour = stageWallBodyColour();
            } else if (bestKind == 3) {
                colour = stageSurfaceBaseColour();
                const double litTolerance = 4.0 * resolution + 1e-5 * bestDepth;
                for (size_t pi = 0; pi < scene.projectors.size(); ++pi) {
                    if (projectorBest[pi].distance >= kInfinity || depthOf(projectorBest[pi].distance) > bestDepth + litTolerance) {
                        continue;
                    }
                    const SurfaceTriangle& tri = surfaceTriangles[projectorBestTriangle[pi]];
                    const double b1 = projectorBest[pi].u;
                    const double b2 = projectorBest[pi].v;
                    const double b0 = 1.0 - b1 - b2;
                    const V3 world = origin + direction * projectorBest[pi].distance;
                    const ProjectorShading& s = shading[pi];
                    const auto facingAt = [&](const SpatialWorldVertex* v) {
                        if (v->twoSided > 0.5f) {
                            return 1.0;
                        }
                        const V3 toProjector = s.position - V3{static_cast<double>(v->x), static_cast<double>(v->y), static_cast<double>(v->z)};
                        return spatial::dot(V3{static_cast<double>(v->nx), static_cast<double>(v->ny), static_cast<double>(v->nz)}, toProjector) > 0.0 ? 1.0 : 0.0;
                    };
                    const double facing = b0 * facingAt(tri.v0) + b1 * facingAt(tri.v1) + b2 * facingAt(tri.v2);
                    const double sCoord = b0 * tri.v0->s + b1 * tri.v1->s + b2 * tri.v2->s;
                    const double tCoord = b0 * tri.v0->t + b1 * tri.v1->t + b2 * tri.v2->t;
                    const double qCoord = b0 * tri.v0->q + b1 * tri.v1->q + b2 * tri.v2->q;
                    const spatial::Clip clip = spatial::toClip(s.lens, s.rotation, s.position, world);
                    if (clip.w <= 0.0 || facing < 0.5 || qCoord <= 0.0) {
                        continue;
                    }
                    const double ndcX = clip.x / clip.w;
                    const double ndcY = clip.y / clip.w;
                    if (std::fabs(ndcX) > 1.0 || std::fabs(ndcY) > 1.0) {
                        continue;
                    }
                    const double u = sCoord / qCoord;
                    const double v = tCoord / qCoord;
                    if (u < 0.0 || u > 1.0 || v < 0.0 || v > 1.0) {
                        continue;
                    }
                    const float ox = static_cast<float>(0.5 + 0.5 * ndcX);
                    const float oy = static_cast<float>(0.5 - 0.5 * ndcY);
                    float factor = 1.0f;
                    if (s.blend[0] > 0.0f) {
                        factor *= rampValue(ox / s.blend[0], s.power, s.gamma);
                    }
                    if (s.blend[1] > 0.0f) {
                        factor *= rampValue((1.0f - ox) / s.blend[1], s.power, s.gamma);
                    }
                    if (s.blend[2] > 0.0f) {
                        factor *= rampValue(oy / s.blend[2], s.power, s.gamma);
                    }
                    if (s.blend[3] > 0.0f) {
                        factor *= rampValue((1.0f - oy) / s.blend[3], s.power, s.gamma);
                    }
                    const ReferenceColour texel = picture(static_cast<float>(u), static_cast<float>(v));
                    colour[0] += texel.r * factor * s.brightness;
                    colour[1] += texel.g * factor * s.brightness;
                    colour[2] += texel.b * factor * s.brightness;
                    sample.litMask |= (pi < 64 ? (1ull << pi) : 0ull);
                }
                for (float& channel : colour) {
                    channel = std::min(channel, 1.0f);
                }
            }

            if (!platformQuads.empty()) {
                faceDepths.clear();
                const double faceTolerance = 4.0 * resolution + 1e-6 * depthForTolerance;
                for (const std::vector<std::array<Triangle, 2>>& box : platformQuads) {
                    for (const std::array<Triangle, 2>& quad : box) {
                        double nearestFace = kInfinity;
                        for (const Triangle& tri : quad) {
                            ++image.triangleTests;
                            RayHit faceHit;
                            if (intersect(origin, direction, tri, faceHit) && inRange(depthOf(faceHit.distance))) {
                                nearestFace = std::min(nearestFace, depthOf(faceHit.distance));
                            }
                        }
                        if (nearestFace >= kInfinity) {
                            continue;
                        }
                        const double gap = nearestFace - bestDepth;
                        const bool coincident = bestDepth < kInfinity && std::fabs(gap) <= faceTolerance;
                        if (coincident && options.mode == StageDepthMode::Buffer) {
                            sample.ambiguous = true;
                            continue;
                        }
                        if (nearestFace <= bestDepth + (coincident ? faceTolerance : 0.0)) {
                            faceDepths.push_back(nearestFace);
                        }
                    }
                }
                std::sort(faceDepths.begin(), faceDepths.end(), [](double a, double b) { return a > b; });
                const std::array<float, 4>& fill = stagePlatformFillColour();
                for (size_t k = 0; k < faceDepths.size(); ++k) {
                    for (size_t c = 0; c < 3; ++c) {
                        colour[c] = fill[c] * fill[3] + colour[c] * (1.0f - fill[3]);
                    }
                }
                sample.faces = static_cast<int>(faceDepths.size());
            }

            sample.element = bestElement;
            sample.depth = bestDepth < kInfinity ? bestDepth : 0.0;
            sample.colour = colour;
        }
    }

    for (size_t i = 0; i < count; ++i) {
        image.rgb[i * 3] = samples[i].colour[0];
        image.rgb[i * 3 + 1] = samples[i].colour[1];
        image.rgb[i * 3 + 2] = samples[i].colour[2];
        image.eyeDepth[i] = static_cast<float>(samples[i].depth);
        image.element[i] = samples[i].element;
        image.ambiguous[i] = samples[i].ambiguous ? 1 : 0;
    }
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            const Sample& here = samples[image.index(x, y)];
            bool differs = false;
            for (int dy = -1; dy <= 1 && !differs; ++dy) {
                for (int dx = -1; dx <= 1 && !differs; ++dx) {
                    const int nx = x + dx;
                    const int ny = y + dy;
                    if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= image.width || ny >= image.height) {
                        continue;
                    }
                    const Sample& other = samples[image.index(nx, ny)];
                    differs = other.element != here.element || other.litMask != here.litMask || other.faces != here.faces || other.ambiguous != here.ambiguous;
                }
            }
            image.edge[image.index(x, y)] = differs ? 1 : 0;
        }
    }
    return image;
}

}
