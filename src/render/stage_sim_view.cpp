#include "render/stage_sim_view.hpp"

#include "core/log.hpp"
#include "core/spatial_depth.hpp"
#include "core/spatial_math.hpp"
#include "render/gl_util.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nvj {

namespace {

constexpr int kPatternWidth = 512;
constexpr int kPatternHeight = 288;
constexpr float kBodyBack = 0.4f;
constexpr float kBodyHalfWidth = 0.25f;
constexpr float kBodyHalfHeight = 0.1f;
constexpr float kSameGroupTolerance = 0.001f;

const char* const kFlatVertex = R"glsl(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aColor;
uniform mat4 uCamera;
out vec4 vColor;
void main() {
    vColor = aColor;
    gl_Position = uCamera * vec4(aPos, 1.0);
}
)glsl";

const char* const kFlatFragment = R"glsl(#version 330 core
in vec4 vColor;
out vec4 fragColor;
void main() {
    fragColor = vColor;
}
)glsl";

const char* const kSurfaceVertex = R"glsl(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aStq;
layout(location = 2) in vec3 aNormal;
layout(location = 3) in float aTwoSided;
uniform mat4 uCamera;
uniform mat4 uProjector;
uniform vec3 uProjectorPos;
out vec3 vStq;
out vec4 vProj;
out float vFacing;
void main() {
    vStq = aStq;
    vProj = uProjector * vec4(aPos, 1.0);
    vFacing = aTwoSided > 0.5 ? 1.0 : (dot(aNormal, uProjectorPos - aPos) > 0.0 ? 1.0 : 0.0);
    gl_Position = uCamera * vec4(aPos, 1.0);
}
)glsl";

const char* const kSurfaceFragment = R"glsl(#version 330 core
in vec3 vStq;
in vec4 vProj;
in float vFacing;
out vec4 fragColor;
uniform sampler2D uTex;
uniform vec4 uBlend;
uniform vec2 uShape;
uniform float uBrightness;
uniform int uMode;

float ramp(float t) {
    t = clamp(t, 0.0, 1.0);
    float s = t < 0.5 ? 0.5 * pow(2.0 * t, uShape.x) : 1.0 - 0.5 * pow(2.0 * (1.0 - t), uShape.x);
    return pow(s, 1.0 / uShape.y);
}

void main() {
    if (uMode == 0) {
        fragColor = vec4(0.07, 0.075, 0.09, 1.0);
        return;
    }
    if (vProj.w <= 0.0 || vFacing < 0.5 || vStq.z <= 0.0) {
        discard;
    }
    vec2 ndc = vProj.xy / vProj.w;
    if (abs(ndc.x) > 1.0 || abs(ndc.y) > 1.0) {
        discard;
    }
    vec2 uv = vStq.xy / vStq.z;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
        discard;
    }
    vec2 o = vec2(0.5 + 0.5 * ndc.x, 0.5 - 0.5 * ndc.y);
    float f = 1.0;
    if (uBlend.x > 0.0) f *= ramp(o.x / uBlend.x);
    if (uBlend.y > 0.0) f *= ramp((1.0 - o.x) / uBlend.y);
    if (uBlend.z > 0.0) f *= ramp(o.y / uBlend.z);
    if (uBlend.w > 0.0) f *= ramp((1.0 - o.y) / uBlend.w);
    fragColor = vec4(texture(uTex, uv).rgb * f * uBrightness, 1.0);
}
)glsl";

const char* const kPointVertex = R"glsl(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aColor;
uniform mat4 uCamera;
uniform float uSize;
out vec3 vColor;
void main() {
    vColor = aColor.rgb;
    gl_Position = uCamera * vec4(aPos, 1.0);
    gl_PointSize = uSize;
}
)glsl";

const char* const kPointFragment = R"glsl(#version 330 core
in vec3 vColor;
out vec4 fragColor;
void main() {
    fragColor = vec4(max(vColor, vec3(0.035)), 1.0);
}
)glsl";

struct Rgba {
    float r;
    float g;
    float b;
    float a;
};

void pushVertex(std::vector<float>& data, const Vec3f& p, const Rgba& c) {
    data.insert(data.end(), {p.x, p.y, p.z, c.r, c.g, c.b, c.a});
}

void pushLine(std::vector<float>& data, const Vec3f& a, const Vec3f& b, const Rgba& c) {
    pushVertex(data, a, c);
    pushVertex(data, b, c);
}

void pushQuad(std::vector<float>& data, const Vec3f& a, const Vec3f& b, const Vec3f& c, const Vec3f& d, const Rgba& color) {
    pushVertex(data, a, color);
    pushVertex(data, b, color);
    pushVertex(data, c, color);
    pushVertex(data, a, color);
    pushVertex(data, c, color);
    pushVertex(data, d, color);
}

bool sameCorners(const std::array<Vec3f, 4>& a, const std::array<Vec3f, 4>& b) {
    for (size_t i = 0; i < 4; ++i) {
        if (std::fabs(a[i].x - b[i].x) > kSameGroupTolerance || std::fabs(a[i].y - b[i].y) > kSameGroupTolerance || std::fabs(a[i].z - b[i].z) > kSameGroupTolerance) {
            return false;
        }
    }
    return true;
}

float distanceBetween(const Vec3f& a, const Vec3f& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

Vec3f along(const Vec3f& origin, const Vec3f& axis, float amount) {
    return {origin.x + axis.x * amount, origin.y + axis.y * amount, origin.z + axis.z * amount};
}

int vertexCount(const std::vector<float>& data) {
    return static_cast<int>(data.size() / 7u);
}

}

StageSimView::~StageSimView() {
    release();
}

size_t StageSimView::bytes() const {
    size_t total = 0;
    if (fbo_ != 0) {
        total += static_cast<size_t>(width_) * static_cast<size_t>(height_) * (depth_ != 0 ? 8u : 4u);
    }
    total += sceneBytes_;
    if (patternTexture_ != 0) {
        total += static_cast<size_t>(kPatternWidth) * static_cast<size_t>(kPatternHeight) * 4u;
    }
    return total;
}

StageDepthMode StageSimView::effectiveMode() const {
    if (settings_.depthMode == StageDepthMode::Sorted || depth_ == 0) {
        return StageDepthMode::Sorted;
    }
    return settings_.depthMode;
}

bool StageSimView::create(int width, int height, bool withDepth) {
    release();
    error_.clear();
    depthRequested_ = withDepth;
    width_ = std::clamp(width, 64, 2048);
    height_ = std::clamp(height, 36, 1152);

    std::string error;
    flatProgram_ = buildProgram(kFlatVertex, kFlatFragment, &error);
    surfaceProgram_ = flatProgram_ != 0 ? buildProgram(kSurfaceVertex, kSurfaceFragment, &error) : 0;
    pointProgram_ = surfaceProgram_ != 0 ? buildProgram(kPointVertex, kPointFragment, &error) : 0;
    if (pointProgram_ == 0) {
        error_ = error.empty() ? "The stage simulator shaders could not be built" : error;
        release();
        return false;
    }
    flatCamera_ = glGetUniformLocation(flatProgram_, "uCamera");
    surfaceCamera_ = glGetUniformLocation(surfaceProgram_, "uCamera");
    surfaceProjector_ = glGetUniformLocation(surfaceProgram_, "uProjector");
    surfaceProjectorPos_ = glGetUniformLocation(surfaceProgram_, "uProjectorPos");
    surfaceBlend_ = glGetUniformLocation(surfaceProgram_, "uBlend");
    surfaceShape_ = glGetUniformLocation(surfaceProgram_, "uShape");
    surfaceBrightness_ = glGetUniformLocation(surfaceProgram_, "uBrightness");
    surfaceMode_ = glGetUniformLocation(surfaceProgram_, "uMode");
    surfaceTexture_ = glGetUniformLocation(surfaceProgram_, "uTex");
    pointCamera_ = glGetUniformLocation(pointProgram_, "uCamera");
    pointSize_ = glGetUniformLocation(pointProgram_, "uSize");

    GLint previousFbo = 0;
    GLint previousTexture = 0;
    GLint previousRenderbuffer = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFbo);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    glGetIntegerv(GL_RENDERBUFFER_BINDING, &previousRenderbuffer);
    glGenTextures(1, &color_);
    glBindTexture(GL_TEXTURE_2D, color_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width_, height_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (withDepth) {
        while (glGetError() != GL_NO_ERROR) {
        }
        glGenRenderbuffers(1, &depth_);
        glBindRenderbuffer(GL_RENDERBUFFER, depth_);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width_, height_);
        if (glGetError() != GL_NO_ERROR) {
            glDeleteRenderbuffers(1, &depth_);
            depth_ = 0;
        }
    }
    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_, 0);
    if (depth_ != 0) {
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_);
    }
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE && depth_ != 0) {
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, 0);
        glDeleteRenderbuffers(1, &depth_);
        depth_ = 0;
        status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    }
    depthBits_ = 0;
    if (status == GL_FRAMEBUFFER_COMPLETE && depth_ != 0) {
        GLint bits = 0;
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_FRAMEBUFFER_ATTACHMENT_DEPTH_SIZE, &bits);
        depthBits_ = bits > 0 ? bits : kStageDepthBits;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previousFbo));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    glBindRenderbuffer(GL_RENDERBUFFER, static_cast<GLuint>(previousRenderbuffer));
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        error_ = "The stage simulator framebuffer is not complete";
        release();
        return false;
    }
    if (withDepth && depth_ == 0) {
        logLine("The stage simulator preview has no depth buffer; surfaces are drawn from far to near and can be wrong where they overlap");
    }
    glGenQueries(2, queries_);
    queryIndex_ = 0;
    queryPrimed_ = false;
    gpuMillis_ = 0.0;
    cpuMillis_ = 0.0;
    uploadScene();
    return true;
}

void StageSimView::freeScene() {
    if (lineVao_ != 0) {
        glDeleteVertexArrays(1, &lineVao_);
        lineVao_ = 0;
    }
    if (lineVbo_ != 0) {
        glDeleteBuffers(1, &lineVbo_);
        lineVbo_ = 0;
    }
    if (solidVao_ != 0) {
        glDeleteVertexArrays(1, &solidVao_);
        solidVao_ = 0;
    }
    if (solidVbo_ != 0) {
        glDeleteBuffers(1, &solidVbo_);
        solidVbo_ = 0;
    }
    if (surfaceVao_ != 0) {
        glDeleteVertexArrays(1, &surfaceVao_);
        surfaceVao_ = 0;
    }
    if (surfaceVbo_ != 0) {
        glDeleteBuffers(1, &surfaceVbo_);
        surfaceVbo_ = 0;
    }
    if (surfaceIbo_ != 0) {
        glDeleteBuffers(1, &surfaceIbo_);
        surfaceIbo_ = 0;
    }
    if (pointVao_ != 0) {
        glDeleteVertexArrays(1, &pointVao_);
        pointVao_ = 0;
    }
    if (pointPositions_ != 0) {
        glDeleteBuffers(1, &pointPositions_);
        pointPositions_ = 0;
    }
    if (pointColors_ != 0) {
        glDeleteBuffers(1, &pointColors_);
        pointColors_ = 0;
    }
}

void StageSimView::release() {
    freeScene();
    if (queries_[0] != 0) {
        glDeleteQueries(2, queries_);
        queries_[0] = queries_[1] = 0;
    }
    if (patternTexture_ != 0) {
        glDeleteTextures(1, &patternTexture_);
        patternTexture_ = 0;
    }
    if (fbo_ != 0) {
        glDeleteFramebuffers(1, &fbo_);
        fbo_ = 0;
    }
    if (color_ != 0) {
        glDeleteTextures(1, &color_);
        color_ = 0;
    }
    if (depth_ != 0) {
        glDeleteRenderbuffers(1, &depth_);
        depth_ = 0;
    }
    if (flatProgram_ != 0) {
        glDeleteProgram(flatProgram_);
        flatProgram_ = 0;
    }
    if (surfaceProgram_ != 0) {
        glDeleteProgram(surfaceProgram_);
        surfaceProgram_ = 0;
    }
    if (pointProgram_ != 0) {
        glDeleteProgram(pointProgram_);
        pointProgram_ = 0;
    }
    width_ = height_ = 0;
    depthBits_ = 0;
    sceneBytes_ = 0;
    pattern_ = StagePicture::Program;
    queryPrimed_ = false;
}

void StageSimView::setScene(const StageSimConfig& input, const StageScene& scene) {
    StageSimConfig config = input;
    normalizeStage(config);
    settings_ = config.settings;
    lineData_.clear();
    solidData_.clear();
    surfaceVertices_.clear();
    surfaceIndices_.clear();
    pointData_.clear();
    projectors_.clear();
    walls_.clear();
    paintGroups_.clear();
    platformFaces_.clear();
    ledCount_ = 0;
    triangleCount_ = 0;

    const StageRoom& room = config.room;
    const Rgba roomColor{0.34f, 0.38f, 0.48f, 1.0f};
    const Rgba gridColor{0.17f, 0.19f, 0.24f, 1.0f};
    const Rgba platformColor{0.72f, 0.74f, 0.80f, 1.0f};
    const Rgba wallColor{0.95f, 0.62f, 0.20f, 1.0f};
    const Rgba projectorColor{0.35f, 0.80f, 1.0f, 1.0f};
    const Rgba coneColor{0.35f, 0.80f, 1.0f, 0.55f};
    const Rgba surfaceColor{0.45f, 0.95f, 0.55f, 1.0f};

    const Vec3f lo = room.low;
    const Vec3f hi = room.high;
    const Vec3f roomCorner[8] = {{lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, hi.z}, {hi.x, hi.y, hi.z}};
    roomLines_.first = vertexCount(lineData_);
    for (int i = 0; i < 8; ++i) {
        for (int bit : {1, 2, 4}) {
            if ((i & bit) == 0) {
                pushLine(lineData_, roomCorner[i], roomCorner[i | bit], roomColor);
            }
        }
    }
    roomLines_.count = vertexCount(lineData_) - roomLines_.first;

    floorLines_.first = vertexCount(lineData_);
    for (float x = std::ceil(lo.x); x <= hi.x + 1e-3f; x += 1.0f) {
        pushLine(lineData_, {x, lo.y, lo.z}, {x, lo.y, hi.z}, gridColor);
    }
    for (float z = std::ceil(lo.z); z <= hi.z + 1e-3f; z += 1.0f) {
        pushLine(lineData_, {lo.x, lo.y, z}, {hi.x, lo.y, z}, gridColor);
    }
    floorLines_.count = vertexCount(lineData_) - floorLines_.first;

    floorSolid_.first = vertexCount(solidData_);
    pushQuad(solidData_, roomCorner[0], roomCorner[1], roomCorner[3], roomCorner[2], {0.045f, 0.05f, 0.065f, 1.0f});
    floorSolid_.count = vertexCount(solidData_) - floorSolid_.first;

    platformLines_.first = vertexCount(lineData_);
    platformSolid_.first = vertexCount(solidData_);
    for (const StagePlatform& platform : config.platforms) {
        if (!platform.enabled) {
            continue;
        }
        const std::array<Vec3f, 8> c = stagePlatformCorners(platform);
        for (int i = 0; i < 8; ++i) {
            for (int bit : {1, 2, 4}) {
                if ((i & bit) == 0) {
                    pushLine(lineData_, c[static_cast<size_t>(i)], c[static_cast<size_t>(i | bit)], platformColor);
                }
            }
        }
        const std::array<float, 4>& fillColor = stagePlatformFillColour();
        const Rgba fill{fillColor[0], fillColor[1], fillColor[2], fillColor[3]};
        const int faces[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
        for (const auto& face : faces) {
            const Vec3f& a = c[static_cast<size_t>(face[0])];
            const Vec3f& b = c[static_cast<size_t>(face[1])];
            const Vec3f& d = c[static_cast<size_t>(face[2])];
            const Vec3f& e = c[static_cast<size_t>(face[3])];
            PlatformFace record;
            record.first = vertexCount(solidData_);
            record.centre = {(a.x + b.x + d.x + e.x) * 0.25f, (a.y + b.y + d.y + e.y) * 0.25f, (a.z + b.z + d.z + e.z) * 0.25f};
            platformFaces_.push_back(record);
            pushQuad(solidData_, a, b, d, e, fill);
        }
    }
    platformLines_.count = vertexCount(lineData_) - platformLines_.first;
    platformSolid_.count = vertexCount(solidData_) - platformSolid_.first;

    wallLines_.first = vertexCount(lineData_);
    wallSolid_.first = vertexCount(solidData_);
    for (const StageWallLayout& wall : scene.walls) {
        const std::array<Vec3f, 4>& c = wall.corners;
        for (size_t k = 0; k < 4; ++k) {
            pushLine(lineData_, c[k], c[(k + 1) % 4], wallColor);
        }
        SpatialSurface surface;
        surface.corners = c;
        const Vec3f normal = surfaceNormal(surface);
        const Vec3f back[4] = {along(c[0], normal, -kStageWallBodyOffset), along(c[1], normal, -kStageWallBodyOffset), along(c[2], normal, -kStageWallBodyOffset), along(c[3], normal, -kStageWallBodyOffset)};
        WallBatch batch;
        batch.bodyFirst = vertexCount(solidData_);
        const std::array<float, 3>& bodyColor = stageWallBodyColour();
        pushQuad(solidData_, back[0], back[1], back[2], back[3], {bodyColor[0], bodyColor[1], bodyColor[2], 1.0f});
        batch.first = ledCount_;
        batch.count = static_cast<int>(wall.pixels.size());
        batch.pitch = wall.pitch;
        batch.centre = {(c[0].x + c[2].x) * 0.5f, (c[0].y + c[2].y) * 0.5f, (c[0].z + c[2].z) * 0.5f};
        for (const Vec3f& p : wall.pixels) {
            pointData_.insert(pointData_.end(), {p.x, p.y, p.z});
        }
        ledCount_ += batch.count;
        walls_.push_back(batch);
    }
    wallLines_.count = vertexCount(lineData_) - wallLines_.first;
    wallSolid_.count = vertexCount(solidData_) - wallSolid_.first;

    projectorLines_.first = vertexCount(lineData_);
    coneLines_.first = vertexCount(lineData_);
    surfaceLines_.first = vertexCount(lineData_);
    std::vector<float> bodyLines;
    std::vector<float> coneData;
    std::vector<float> surfaceData;
    std::vector<std::array<Vec3f, 4>> groupCorners;
    for (const StageProjector& projector : scene.projectors) {
        const SpatialDevice& device = projector.map.spatial.projector;
        const Vec3f forward = forwardOf(device.pose);
        const Vec3f right = rightOf(device.pose);
        const Vec3f up = upOf(device.pose);
        const Vec3f front = device.pose.position;
        const Vec3f rear = along(front, forward, -kBodyBack);
        Vec3f body[8];
        for (int i = 0; i < 8; ++i) {
            const Vec3f base = (i & 4) != 0 ? front : rear;
            const float sx = (i & 1) != 0 ? kBodyHalfWidth : -kBodyHalfWidth;
            const float sy = (i & 2) != 0 ? kBodyHalfHeight : -kBodyHalfHeight;
            body[i] = along(along(base, right, sx), up, sy);
        }
        for (int i = 0; i < 8; ++i) {
            for (int bit : {1, 2, 4}) {
                if ((i & bit) == 0) {
                    pushLine(bodyLines, body[i], body[i | bit], projectorColor);
                }
            }
        }
        for (size_t k = 0; k < 4; ++k) {
            pushLine(coneData, front, projector.coneEnd[k], coneColor);
            pushLine(coneData, projector.coneEnd[k], projector.coneEnd[(k + 1) % 4], coneColor);
        }
        for (const SpatialSurface& surface : projector.map.spatial.surfaces) {
            if (!surfaceUsable(surface)) {
                continue;
            }
            for (size_t k = 0; k < 4; ++k) {
                pushLine(surfaceData, surface.corners[k], surface.corners[(k + 1) % 4], surfaceColor);
            }
        }

        ProjectorBatch batch;
        batch.baseVertex = static_cast<int>(surfaceVertices_.size());
        batch.firstIndex = static_cast<int>(surfaceIndices_.size());
        batch.indexCount = static_cast<int>(projector.mesh.indices.size());
        surfaceVertices_.insert(surfaceVertices_.end(), projector.mesh.vertices.begin(), projector.mesh.vertices.end());
        surfaceIndices_.insert(surfaceIndices_.end(), projector.mesh.indices.begin(), projector.mesh.indices.end());
        triangleCount_ += batch.indexCount / 3;
        batch.matrix = viewProjectionMatrix(device);
        batch.position = device.pose.position;
        batch.blend[0] = projector.map.blend.left;
        batch.blend[1] = projector.map.blend.right;
        batch.blend[2] = projector.map.blend.top;
        batch.blend[3] = projector.map.blend.bottom;
        batch.power = std::clamp(projector.map.blend.power, 1.0f, 4.0f);
        batch.gamma = std::clamp(projector.map.blend.gamma, 1.0f, 3.0f);
        batch.brightness = std::clamp(projector.map.brightness, 0.0f, 1.0f);
        for (const SpatialWorldPart& part : projector.mesh.parts) {
            PaintPart member;
            member.batch = static_cast<int>(projectors_.size());
            member.firstIndex = batch.firstIndex + static_cast<int>(part.firstIndex);
            member.indexCount = static_cast<int>(part.indexCount);
            member.centre = part.centre;
            size_t group = groupCorners.size();
            for (size_t g = 0; g < groupCorners.size(); ++g) {
                if (sameCorners(groupCorners[g], part.corners)) {
                    group = g;
                    break;
                }
            }
            if (group == groupCorners.size()) {
                groupCorners.push_back(part.corners);
                PaintGroup created;
                created.centre = part.centre;
                paintGroups_.push_back(created);
            }
            paintGroups_[group].members.push_back(member);
        }
        projectors_.push_back(batch);
    }
    fitPoints_ = stageDepthPoints(config, scene);
    lineData_.insert(lineData_.end(), bodyLines.begin(), bodyLines.end());
    projectorLines_.count = vertexCount(bodyLines);
    coneLines_.first = projectorLines_.first + projectorLines_.count;
    lineData_.insert(lineData_.end(), coneData.begin(), coneData.end());
    coneLines_.count = vertexCount(coneData);
    surfaceLines_.first = coneLines_.first + coneLines_.count;
    lineData_.insert(lineData_.end(), surfaceData.begin(), surfaceData.end());
    surfaceLines_.count = vertexCount(surfaceData);

    sceneBytes_ = lineData_.size() * sizeof(float) + solidData_.size() * sizeof(float) + surfaceVertices_.size() * sizeof(SpatialWorldVertex) + surfaceIndices_.size() * sizeof(std::uint32_t) + pointData_.size() * sizeof(float) + static_cast<size_t>(ledCount_) * 4u;
    sceneDirty_ = true;
    if (ready()) {
        uploadScene();
    }
}

void StageSimView::uploadScene() {
    if (!ready() || !sceneDirty_) {
        return;
    }
    sceneDirty_ = false;
    freeScene();
    GLint previousVao = 0;
    GLint previousBuffer = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);

    const auto flatBuffer = [](GLuint& vao, GLuint& vbo, const std::vector<float>& data) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(std::max<size_t>(data.size() * sizeof(float), 4u)), data.empty() ? nullptr : data.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), reinterpret_cast<void*>(0));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 7 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));
    };
    flatBuffer(lineVao_, lineVbo_, lineData_);
    flatBuffer(solidVao_, solidVbo_, solidData_);

    glGenVertexArrays(1, &surfaceVao_);
    glGenBuffers(1, &surfaceVbo_);
    glGenBuffers(1, &surfaceIbo_);
    glBindVertexArray(surfaceVao_);
    glBindBuffer(GL_ARRAY_BUFFER, surfaceVbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(std::max<size_t>(surfaceVertices_.size() * sizeof(SpatialWorldVertex), 4u)), surfaceVertices_.empty() ? nullptr : surfaceVertices_.data(), GL_STATIC_DRAW);
    const GLsizei stride = static_cast<GLsizei>(sizeof(SpatialWorldVertex));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(SpatialWorldVertex, x)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(SpatialWorldVertex, s)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(SpatialWorldVertex, nx)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(SpatialWorldVertex, twoSided)));
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, surfaceIbo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(std::max<size_t>(surfaceIndices_.size() * sizeof(std::uint32_t), 4u)), surfaceIndices_.empty() ? nullptr : surfaceIndices_.data(), GL_STATIC_DRAW);

    glGenVertexArrays(1, &pointVao_);
    glGenBuffers(1, &pointPositions_);
    glGenBuffers(1, &pointColors_);
    glBindVertexArray(pointVao_);
    glBindBuffer(GL_ARRAY_BUFFER, pointPositions_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(std::max<size_t>(pointData_.size() * sizeof(float), 4u)), pointData_.empty() ? nullptr : pointData_.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), reinterpret_cast<void*>(0));
    glBindBuffer(GL_ARRAY_BUFFER, pointColors_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(std::max<size_t>(static_cast<size_t>(ledCount_) * 4u, 4u)), nullptr, GL_STREAM_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, 4, reinterpret_cast<void*>(0));

    glBindVertexArray(static_cast<GLuint>(previousVao));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
}

void StageSimView::setPattern(StagePicture picture) {
    pattern_ = picture;
    if (!ready() || picture == StagePicture::Program) {
        return;
    }
    std::vector<std::uint8_t> rgba;
    fillStagePicture(picture, 0.0, kPatternWidth, kPatternHeight, rgba);
    std::vector<std::uint8_t> flipped(rgba.size());
    const size_t row = static_cast<size_t>(kPatternWidth) * 4u;
    for (int y = 0; y < kPatternHeight; ++y) {
        std::memcpy(&flipped[static_cast<size_t>(kPatternHeight - 1 - y) * row], &rgba[static_cast<size_t>(y) * row], row);
    }
    GLint previousTexture = 0;
    GLint previousAlignment = 4;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);
    if (patternTexture_ == 0) {
        glGenTextures(1, &patternTexture_);
    }
    glBindTexture(GL_TEXTURE_2D, patternTexture_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kPatternWidth, kPatternHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, flipped.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
}

void StageSimView::drawProjectorLit(const ProjectorBatch& batch, int firstIndex, int indexCount) {
    glUniformMatrix4fv(surfaceProjector_, 1, GL_FALSE, batch.matrix.data());
    glUniform3f(surfaceProjectorPos_, batch.position.x, batch.position.y, batch.position.z);
    glUniform4f(surfaceBlend_, batch.blend[0], batch.blend[1], batch.blend[2], batch.blend[3]);
    glUniform2f(surfaceShape_, batch.power, batch.gamma);
    glUniform1f(surfaceBrightness_, batch.brightness);
    glDrawElementsBaseVertex(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, reinterpret_cast<void*>(static_cast<std::uintptr_t>(firstIndex) * sizeof(std::uint32_t)), batch.baseVertex);
}

void StageSimView::drawWallPoints(const WallBatch& wall, const SpatialDevice& camera) {
    const float focal = static_cast<float>(height_) * 0.5f / std::tan(std::clamp(camera.lens.fovY, 5.0f, 120.0f) * 0.5f * 3.14159265f / 180.0f);
    const float dx = camera.pose.position.x - wall.centre.x;
    const float dy = camera.pose.position.y - wall.centre.y;
    const float dz = camera.pose.position.z - wall.centre.z;
    const float distance = std::max(0.2f, std::sqrt(dx * dx + dy * dy + dz * dz));
    const float size = std::clamp(wall.pitch * focal / distance * 0.85f, 1.5f, 40.0f);
    glUniform1f(pointSize_, size);
    glDrawArrays(GL_POINTS, wall.first, wall.count);
}

void StageSimView::drawSorted(const SpatialMatrix& cameraMatrix, const SpatialDevice& camera, unsigned int pictureTexture, const std::vector<std::uint8_t>* ledRgba) {
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glUseProgram(flatProgram_);
    glUniformMatrix4fv(flatCamera_, 1, GL_FALSE, cameraMatrix.data());
    glBindVertexArray(solidVao_);
    if (settings_.showFloor && floorSolid_.count > 0) {
        glDrawArrays(GL_TRIANGLES, floorSolid_.first, floorSolid_.count);
    }
    if (settings_.showWalls && ledCount_ > 0 && pointVao_ != 0 && ledRgba != nullptr && ledRgba->size() >= static_cast<size_t>(ledCount_) * 4u) {
        glBindBuffer(GL_ARRAY_BUFFER, pointColors_);
        glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(static_cast<size_t>(ledCount_) * 4u), ledRgba->data());
    }

    struct Item {
        int kind;
        int index;
    };
    std::vector<Item> items;
    std::vector<float> distances;
    const Vec3f eye = camera.pose.position;
    if (settings_.showWalls) {
        for (size_t i = 0; i < walls_.size(); ++i) {
            items.push_back({0, static_cast<int>(i)});
            distances.push_back(distanceBetween(eye, walls_[i].centre));
        }
    }
    for (size_t i = 0; i < paintGroups_.size(); ++i) {
        items.push_back({1, static_cast<int>(i)});
        distances.push_back(distanceBetween(eye, paintGroups_[i].centre));
    }
    if (settings_.showPlatforms) {
        for (size_t i = 0; i < platformFaces_.size(); ++i) {
            items.push_back({2, static_cast<int>(i)});
            distances.push_back(distanceBetween(eye, platformFaces_[i].centre));
        }
    }
    const std::vector<int> order = paintOrder(distances);

    GLuint pictureBinding = pictureTexture;
    glActiveTexture(GL_TEXTURE0);
    for (int position : order) {
        const Item& item = items[static_cast<size_t>(position)];
        if (item.kind == 0) {
            const WallBatch& wall = walls_[static_cast<size_t>(item.index)];
            glUseProgram(flatProgram_);
            glBindVertexArray(solidVao_);
            glDisable(GL_BLEND);
            glDrawArrays(GL_TRIANGLES, wall.bodyFirst, 6);
            if (wall.count > 0 && pointVao_ != 0) {
                glUseProgram(pointProgram_);
                glUniformMatrix4fv(pointCamera_, 1, GL_FALSE, cameraMatrix.data());
                glEnable(GL_PROGRAM_POINT_SIZE);
                glBindVertexArray(pointVao_);
                drawWallPoints(wall, camera);
                glDisable(GL_PROGRAM_POINT_SIZE);
            }
        } else if (item.kind == 1) {
            const PaintGroup& group = paintGroups_[static_cast<size_t>(item.index)];
            if (group.members.empty()) {
                continue;
            }
            glUseProgram(surfaceProgram_);
            glUniformMatrix4fv(surfaceCamera_, 1, GL_FALSE, cameraMatrix.data());
            glUniform1i(surfaceTexture_, 0);
            glBindVertexArray(surfaceVao_);
            glDisable(GL_BLEND);
            glUniform1i(surfaceMode_, 0);
            const PaintPart& first = group.members.front();
            const ProjectorBatch& firstBatch = projectors_[static_cast<size_t>(first.batch)];
            if (first.indexCount > 0) {
                glDrawElementsBaseVertex(GL_TRIANGLES, first.indexCount, GL_UNSIGNED_INT, reinterpret_cast<void*>(static_cast<std::uintptr_t>(first.firstIndex) * sizeof(std::uint32_t)), firstBatch.baseVertex);
            }
            glUniform1i(surfaceMode_, 1);
            glBindTexture(GL_TEXTURE_2D, pictureBinding);
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE);
            for (const PaintPart& member : group.members) {
                if (member.indexCount > 0) {
                    drawProjectorLit(projectors_[static_cast<size_t>(member.batch)], member.firstIndex, member.indexCount);
                }
            }
            glDisable(GL_BLEND);
        } else {
            glUseProgram(flatProgram_);
            glBindVertexArray(solidVao_);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDrawArrays(GL_TRIANGLES, platformFaces_[static_cast<size_t>(item.index)].first, 6);
            glDisable(GL_BLEND);
        }
    }

    glUseProgram(flatProgram_);
    glUniformMatrix4fv(flatCamera_, 1, GL_FALSE, cameraMatrix.data());
    glBindVertexArray(lineVao_);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (settings_.showOutlines) {
        if (settings_.showFloor && floorLines_.count > 0) {
            glDrawArrays(GL_LINES, floorLines_.first, floorLines_.count);
        }
        if (roomLines_.count > 0) {
            glDrawArrays(GL_LINES, roomLines_.first, roomLines_.count);
        }
        if (settings_.showPlatforms && platformLines_.count > 0) {
            glDrawArrays(GL_LINES, platformLines_.first, platformLines_.count);
        }
        if (settings_.showWalls && wallLines_.count > 0) {
            glDrawArrays(GL_LINES, wallLines_.first, wallLines_.count);
        }
        if (projectorLines_.count > 0) {
            glDrawArrays(GL_LINES, projectorLines_.first, projectorLines_.count);
        }
        if (surfaceLines_.count > 0) {
            glDrawArrays(GL_LINES, surfaceLines_.first, surfaceLines_.count);
        }
    }
    if (settings_.showCones && coneLines_.count > 0) {
        glDrawArrays(GL_LINES, coneLines_.first, coneLines_.count);
    }
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
}

void StageSimView::render(const SpatialDevice& cameraInput, unsigned int programTexture, const std::vector<std::uint8_t>* ledRgba) {
    if (!ready()) {
        return;
    }
    const auto cpuStart = std::chrono::steady_clock::now();
    uploadScene();

    const StageDepthMode mode = effectiveMode();
    SpatialDevice camera = cameraInput;
    camera.lens.aspect = static_cast<float>(width_) / static_cast<float>(height_);
    if (mode == StageDepthMode::Improved) {
        const DepthFit fit = fitDepthRange(camera, fitPoints_);
        if (fit.valid) {
            camera.lens.nearPlane = fit.nearPlane;
            camera.lens.farPlane = fit.farPlane;
        }
    }
    lastCamera_ = camera;
    const SpatialMatrix cameraMatrix = viewProjectionMatrix(camera);

    GLint previousFbo = 0;
    GLint previousViewport[4] = {0, 0, 0, 0};
    GLint previousProgram = 0;
    GLint previousVao = 0;
    GLint previousBuffer = 0;
    GLint previousTexture = 0;
    GLint previousActive = GL_TEXTURE0;
    GLint previousDepthFunc = GL_LESS;
    GLboolean previousDepthMask = GL_TRUE;
    GLint previousBlendSrcRgb = GL_SRC_ALPHA;
    GLint previousBlendDstRgb = GL_ONE_MINUS_SRC_ALPHA;
    GLint previousBlendSrcAlpha = GL_SRC_ALPHA;
    GLint previousBlendDstAlpha = GL_ONE_MINUS_SRC_ALPHA;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFbo);
    glGetIntegerv(GL_VIEWPORT, previousViewport);
    glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVao);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &previousActive);
    glGetIntegerv(GL_DEPTH_FUNC, &previousDepthFunc);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &previousDepthMask);
    glGetIntegerv(GL_BLEND_SRC_RGB, &previousBlendSrcRgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &previousBlendDstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &previousBlendSrcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &previousBlendDstAlpha);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    const GLboolean wasDepth = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean wasBlend = glIsEnabled(GL_BLEND);
    const GLboolean wasCull = glIsEnabled(GL_CULL_FACE);
    const GLboolean wasScissor = glIsEnabled(GL_SCISSOR_TEST);
    const GLboolean wasOffset = glIsEnabled(GL_POLYGON_OFFSET_FILL);
    const GLboolean wasPointSize = glIsEnabled(GL_PROGRAM_POINT_SIZE);

    if (queries_[0] != 0) {
        glBeginQuery(GL_TIME_ELAPSED, queries_[queryIndex_]);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glViewport(0, 0, width_, height_);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glClearColor(0.02f, 0.022f, 0.03f, 1.0f);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    GLuint pictureTexture = programTexture;
    if (pattern_ != StagePicture::Program && patternTexture_ != 0) {
        pictureTexture = patternTexture_;
    }

    if (mode == StageDepthMode::Sorted) {
        drawSorted(cameraMatrix, camera, pictureTexture, ledRgba);
    } else {
        glUseProgram(flatProgram_);
        glUniformMatrix4fv(flatCamera_, 1, GL_FALSE, cameraMatrix.data());
        glBindVertexArray(solidVao_);
        if (settings_.showFloor && floorSolid_.count > 0) {
            glDrawArrays(GL_TRIANGLES, floorSolid_.first, floorSolid_.count);
        }
        if (settings_.showWalls && wallSolid_.count > 0) {
            glDrawArrays(GL_TRIANGLES, wallSolid_.first, wallSolid_.count);
        }

        glUseProgram(surfaceProgram_);
        glUniformMatrix4fv(surfaceCamera_, 1, GL_FALSE, cameraMatrix.data());
        glUniform1i(surfaceTexture_, 0);
        glBindVertexArray(surfaceVao_);
        glUniform1i(surfaceMode_, 0);
        for (const ProjectorBatch& batch : projectors_) {
            if (batch.indexCount > 0) {
                glDrawElementsBaseVertex(GL_TRIANGLES, batch.indexCount, GL_UNSIGNED_INT, reinterpret_cast<void*>(static_cast<std::uintptr_t>(batch.firstIndex) * sizeof(std::uint32_t)), batch.baseVertex);
            }
        }
        glUniform1i(surfaceMode_, 1);
        glBindTexture(GL_TEXTURE_2D, pictureTexture);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-1.0f, -1.0f);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        for (const ProjectorBatch& batch : projectors_) {
            if (batch.indexCount > 0) {
                drawProjectorLit(batch, batch.firstIndex, batch.indexCount);
            }
        }
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);

        if (settings_.showWalls && ledCount_ > 0 && pointVao_ != 0) {
            if (ledRgba != nullptr && ledRgba->size() >= static_cast<size_t>(ledCount_) * 4u) {
                glBindBuffer(GL_ARRAY_BUFFER, pointColors_);
                glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(static_cast<size_t>(ledCount_) * 4u), ledRgba->data());
            }
            glUseProgram(pointProgram_);
            glUniformMatrix4fv(pointCamera_, 1, GL_FALSE, cameraMatrix.data());
            glEnable(GL_PROGRAM_POINT_SIZE);
            glBindVertexArray(pointVao_);
            for (const WallBatch& wall : walls_) {
                if (wall.count > 0) {
                    drawWallPoints(wall, camera);
                }
            }
            glDisable(GL_PROGRAM_POINT_SIZE);
        }

        glUseProgram(flatProgram_);
        glBindVertexArray(lineVao_);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        if (settings_.showOutlines && settings_.showFloor && floorLines_.count > 0) {
            glDrawArrays(GL_LINES, floorLines_.first, floorLines_.count);
        }
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LEQUAL);
        if (settings_.showOutlines) {
            if (roomLines_.count > 0) {
                glDrawArrays(GL_LINES, roomLines_.first, roomLines_.count);
            }
            if (settings_.showPlatforms && platformLines_.count > 0) {
                glDrawArrays(GL_LINES, platformLines_.first, platformLines_.count);
            }
            if (settings_.showWalls && wallLines_.count > 0) {
                glDrawArrays(GL_LINES, wallLines_.first, wallLines_.count);
            }
            if (projectorLines_.count > 0) {
                glDrawArrays(GL_LINES, projectorLines_.first, projectorLines_.count);
            }
            if (surfaceLines_.count > 0) {
                glDrawArrays(GL_LINES, surfaceLines_.first, surfaceLines_.count);
            }
        }
        glDepthMask(GL_FALSE);
        if (settings_.showCones && coneLines_.count > 0) {
            glDrawArrays(GL_LINES, coneLines_.first, coneLines_.count);
        }
        if (settings_.showPlatforms && platformSolid_.count > 0) {
            glBindVertexArray(solidVao_);
            if (mode == StageDepthMode::Improved) {
                std::vector<float> distances;
                distances.reserve(platformFaces_.size());
                for (const PlatformFace& face : platformFaces_) {
                    distances.push_back(distanceBetween(camera.pose.position, face.centre));
                }
                glEnable(GL_POLYGON_OFFSET_FILL);
                glPolygonOffset(-1.0f, -1.0f);
                for (int index : paintOrder(distances)) {
                    glDrawArrays(GL_TRIANGLES, platformFaces_[static_cast<size_t>(index)].first, 6);
                }
                glDisable(GL_POLYGON_OFFSET_FILL);
            } else {
                glDrawArrays(GL_TRIANGLES, platformSolid_.first, platformSolid_.count);
            }
        }
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
    }

    if (queries_[0] != 0) {
        glEndQuery(GL_TIME_ELAPSED);
        const int other = 1 - queryIndex_;
        if (queryPrimed_) {
            GLint available = 0;
            glGetQueryObjectiv(queries_[other], GL_QUERY_RESULT_AVAILABLE, &available);
            if (available != 0) {
                GLuint64 nanos = 0;
                glGetQueryObjectui64v(queries_[other], GL_QUERY_RESULT, &nanos);
                const double millis = static_cast<double>(nanos) / 1.0e6;
                gpuMillis_ = gpuMillis_ == 0.0 ? millis : gpuMillis_ * 0.8 + millis * 0.2;
            }
        }
        queryPrimed_ = true;
        queryIndex_ = other;
    }

    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    glActiveTexture(static_cast<GLenum>(previousActive));
    glUseProgram(static_cast<GLuint>(previousProgram));
    glBindVertexArray(static_cast<GLuint>(previousVao));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previousFbo));
    glViewport(previousViewport[0], previousViewport[1], previousViewport[2], previousViewport[3]);
    glDepthFunc(static_cast<GLenum>(previousDepthFunc));
    glDepthMask(previousDepthMask);
    glBlendFuncSeparate(static_cast<GLenum>(previousBlendSrcRgb), static_cast<GLenum>(previousBlendDstRgb), static_cast<GLenum>(previousBlendSrcAlpha), static_cast<GLenum>(previousBlendDstAlpha));
    if (wasDepth) {
        glEnable(GL_DEPTH_TEST);
    } else {
        glDisable(GL_DEPTH_TEST);
    }
    if (wasBlend) {
        glEnable(GL_BLEND);
    } else {
        glDisable(GL_BLEND);
    }
    if (wasCull) {
        glEnable(GL_CULL_FACE);
    }
    if (wasScissor) {
        glEnable(GL_SCISSOR_TEST);
    }
    if (wasOffset) {
        glEnable(GL_POLYGON_OFFSET_FILL);
    }
    if (wasPointSize) {
        glEnable(GL_PROGRAM_POINT_SIZE);
    }
    const double millis = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - cpuStart).count();
    cpuMillis_ = cpuMillis_ == 0.0 ? millis : cpuMillis_ * 0.8 + millis * 0.2;
}

bool StageSimView::readDepth(std::vector<float>& depth) const {
    if (!ready() || depth_ == 0) {
        return false;
    }
    depth.assign(static_cast<size_t>(width_) * static_cast<size_t>(height_), 1.0f);
    GLint previousRead = 0;
    GLint previousAlignment = 4;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
    glGetIntegerv(GL_PACK_ALIGNMENT, &previousAlignment);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width_, height_, GL_DEPTH_COMPONENT, GL_FLOAT, depth.data());
    glPixelStorei(GL_PACK_ALIGNMENT, previousAlignment);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousRead));
    return true;
}

bool StageSimView::readPixels(std::vector<std::uint8_t>& rgba) const {
    if (!ready()) {
        return false;
    }
    rgba.assign(static_cast<size_t>(width_) * static_cast<size_t>(height_) * 4u, 0);
    GLint previousRead = 0;
    GLint previousAlignment = 4;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousRead);
    glGetIntegerv(GL_PACK_ALIGNMENT, &previousAlignment);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width_, height_, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glPixelStorei(GL_PACK_ALIGNMENT, previousAlignment);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousRead));
    return true;
}

}
