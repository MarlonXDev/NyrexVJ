#include "render/scene_player.hpp"

#include "core/log.hpp"
#include "media/media_jobs.hpp"
#include "scene3d/geometry_graph.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>
#include <utility>

namespace nvj {

namespace {

double nowMs() {
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double, std::milli>(Clock::now().time_since_epoch()).count();
}

constexpr int kMorphWidth = 2048;
constexpr double kWaitLimitMs = 120000.0;

}

void SceneFrame::setAudio(const AudioFeatures& features, double beatPosition) {
    bass = features.bass;
    mid = features.mid;
    high = features.high;
    level = features.level;
    kick = features.kick;
    beat = beatPosition;
    beatPulse = nvj::beatPulse(beatPosition);
    bands = spectrumBands(features.spectrum.data(), kSpectrumBins);
}

void ScenePlayer::touch() {
    lastUse_ = nowMs();
}

double ScenePlayer::idleSeconds() const {
    return (nowMs() - lastUse_) * 0.001;
}

ScenePlayer::ScenePlayer(std::string label, Loader loader) : label_(std::move(label)), loader_(std::move(loader)) {}

ScenePlayer::~ScenePlayer() {
    pending_.drop(mediajobs::closing());
    freeGpu();
}

void ScenePlayer::start() {
    if (state_ == SceneState::Idle) {
        state_ = SceneState::Loading;
        requestLoad(true);
    }
}

void ScenePlayer::requestLoad(bool urgent) {
    pending_.start(mediajobs::pictures(), [loader = loader_](const std::atomic<bool>& cancelled) { return load(loader, cancelled); }, urgent);
}

void ScenePlayer::prepareMesh(const SceneMesh& mesh, PreparedMesh& out) {
    out.vertices.resize(mesh.positions.size() * kSceneVertexFloats);
    for (size_t i = 0; i < mesh.positions.size(); ++i) {
        float* v = &out.vertices[i * kSceneVertexFloats];
        v[0] = mesh.positions[i].x;
        v[1] = mesh.positions[i].y;
        v[2] = mesh.positions[i].z;
        v[3] = mesh.normals[i].x;
        v[4] = mesh.normals[i].y;
        v[5] = mesh.normals[i].z;
        v[6] = mesh.uvs.empty() ? 0.0f : mesh.uvs[i * 2];
        v[7] = mesh.uvs.empty() ? 0.0f : mesh.uvs[i * 2 + 1];
        for (size_t c = 0; c < 4; ++c) {
            v[8 + c] = mesh.colors.empty() ? 1.0f : mesh.colors[i * 4 + c];
        }
    }
    if (mesh.positions.empty()) {
        return;
    }
    Vec3 low = mesh.positions[0];
    Vec3 high = mesh.positions[0];
    for (const Vec3& point : mesh.positions) {
        low = {std::min(low.x, point.x), std::min(low.y, point.y), std::min(low.z, point.z)};
        high = {std::max(high.x, point.x), std::max(high.y, point.y), std::max(high.z, point.z)};
    }
    out.centre = (low + high) * 0.5f;
    out.radius = std::max(length((high - low) * 0.5f), 1e-4f);
    if (!mesh.joints.empty()) {
        out.skin.resize(mesh.positions.size() * 8);
        for (size_t i = 0; i < mesh.positions.size(); ++i) {
            for (size_t k = 0; k < 4; ++k) {
                out.skin[i * 8 + k] = mesh.joints[i * 4 + k];
                out.skin[i * 8 + 4 + k] = static_cast<uint16_t>(std::lround(std::clamp(mesh.weights[i * 4 + k], 0.0f, 1.0f) * 65535.0f));
            }
        }
    }
    const size_t vertices = mesh.positions.size();
    const size_t targets = std::min(mesh.targets.size(), kSceneMaxMorphTargets);
    if (targets == 0) {
        return;
    }
    const size_t texels = vertices * targets * 2;
    out.morphRows = static_cast<int>((texels + kMorphWidth - 1) / kMorphWidth);
    out.morphTargets = static_cast<int>(targets);
    out.morph.assign(static_cast<size_t>(out.morphRows) * kMorphWidth * 3, 0.0f);
    for (size_t texel = 0; texel < texels; ++texel) {
        const size_t pair = texel / 2;
        const SceneMorphTarget& source = mesh.targets[pair / vertices];
        const std::vector<Vec3>& list = texel % 2 == 0 ? source.positions : source.normals;
        if (list.empty()) {
            continue;
        }
        const Vec3& value = list[pair % vertices];
        out.morph[texel * 3] = value.x;
        out.morph[texel * 3 + 1] = value.y;
        out.morph[texel * 3 + 2] = value.z;
    }
}

ScenePlayer::LoadedScene ScenePlayer::load(const Loader& loader, const std::atomic<bool>& cancelled) {
    const double begin = nowMs();
    LoadedScene loaded;
    GltfLimits limits;
    limits.cancel = &cancelled;
    limits.allowGraphs = geometryGraphsEnabled();
    loaded.file = loader(limits);
    loaded.ok = loaded.file.ok;
    loaded.error = loaded.file.error;
    if (!loaded.ok) {
        return loaded;
    }
    Scene& scene = loaded.file.scene;
    loaded.stats = sceneStats(scene);
    if (loaded.stats.gpuBytes > kSceneMaxGpuBytes) {
        loaded.ok = false;
        loaded.error = "The scene needs too much graphics memory. Needed and limit in MiB: " + std::to_string(loaded.stats.gpuBytes / (1024 * 1024)) + " / " + std::to_string(kSceneMaxGpuBytes / (1024 * 1024));
        return loaded;
    }
    const int animation = scene.animations.empty() ? -1 : 0;
    loaded.sphere = sceneSphere(scene, animation, animation >= 0 ? 12 : 1);
    if (!loaded.sphere.valid) {
        loaded.ok = false;
        loaded.error = "the scene has no objects that can be drawn";
        return loaded;
    }
    const std::vector<bool> premultiplied = premultipliedImages(scene);
    loaded.premultiplied.assign(scene.images.size(), 0);
    for (size_t i = 0; i < scene.images.size(); ++i) {
        if (premultiplied[i]) {
            loaded.premultiplied[i] = 1;
            scene.images[i].rgba = premultiplyRgba(scene.images[i].rgba);
        }
    }
    loaded.meshes.resize(scene.meshes.size());
    for (size_t i = 0; i < scene.meshes.size() && !cancelled.load(); ++i) {
        prepareMesh(scene.meshes[i], loaded.meshes[i]);
    }
    loaded.file.milliseconds = nowMs() - begin;
    return loaded;
}

void ScenePlayer::failWith(const std::string& reason, const char* what) {
    error_ = reason;
    freeGpu();
    mediajobs::discardLater(std::exchange(loaded_, LoadedScene{}));
    state_ = SceneState::Failed;
    logLine("3D scene '" + label_ + "' could not be " + what + ": " + error_);
}

SceneState ScenePlayer::poll(bool urgent) {
    if (state_ == SceneState::Idle) {
        state_ = SceneState::Loading;
    }
    if (state_ != SceneState::Loading) {
        return state_;
    }
    touch();
    if (uploadStage_ == UploadStage::None) {
        if (!pending_.valid()) {
            requestLoad(urgent);
            return state_;
        }
        if (!pending_.ready()) {
            return state_;
        }
        loaded_ = pending_.take();
        loadMs_ = loaded_.file.milliseconds;
        warnings_ = loaded_.file.warnings;
        if (!loaded_.ok) {
            failWith(loaded_.error, "loaded");
            return state_;
        }
        uploadStart_ = nowMs();
        if (!beginUpload()) {
            failWith(error_, "uploaded");
            return state_;
        }
    }
    if (!stepUpload(UploadBudget::instance())) {
        if (!error_.empty()) {
            failWith(error_, "uploaded");
        }
        return state_;
    }
    finishUpload();
    return state_;
}

void ScenePlayer::finishUpload() {
    uploadStage_ = UploadStage::None;
    mediajobs::discardLater(std::exchange(loaded_, LoadedScene{}));
    uploadMs_ = nowMs() - uploadStart_;
    state_ = SceneState::Ready;
    lastUse_ = nowMs();
    for (const std::string& warning : warnings_) {
        logLine("3D scene '" + label_ + "': " + warning);
    }
    logLine("3D scene '" + label_ + "' ready: " + std::to_string(stats_.vertices) + " vertices, " + std::to_string(stats_.triangles) + " triangles, " + std::to_string(stats_.gpuBytes / 1024) + " KiB GPU, load " + std::to_string(static_cast<int>(loadMs_)) + " ms");
}

bool ScenePlayer::wait() {
    UploadBudget& budget = UploadBudget::instance();
    budget.setUnlimited(true);
    const double deadline = nowMs() + kWaitLimitMs;
    while (poll() == SceneState::Loading && nowMs() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    budget.setUnlimited(false);
    return state_ == SceneState::Ready;
}

void ScenePlayer::cancel() {
    if (state_ == SceneState::Loading) {
        pending_.cancel();
    }
}

void ScenePlayer::retry() {
    if (state_ == SceneState::Failed) {
        release();
    }
}

void ScenePlayer::release() {
    pending_.drop(mediajobs::closing());
    freeGpu();
    mediajobs::discardLater(std::exchange(loaded_, LoadedScene{}));
    mediajobs::discardLater(std::exchange(scene_, Scene{}));
    state_ = SceneState::Idle;
    error_.clear();
}

void ScenePlayer::freeGpu() {
    uploadStage_ = UploadStage::None;
    textureUpload_.cancel();
    for (GpuMesh& mesh : meshes_) {
        if (mesh.vao) {
            glDeleteVertexArrays(1, &mesh.vao);
        }
        if (mesh.vbo) {
            glDeleteBuffers(1, &mesh.vbo);
        }
        if (mesh.ebo) {
            glDeleteBuffers(1, &mesh.ebo);
        }
        if (mesh.skinVbo) {
            glDeleteBuffers(1, &mesh.skinVbo);
        }
        if (mesh.morphTex) {
            glDeleteTextures(1, &mesh.morphTex);
        }
    }
    meshes_.clear();
    if (!textures_.empty()) {
        glDeleteTextures(static_cast<GLsizei>(textures_.size()), textures_.data());
        textures_.clear();
        premultiplied_.clear();
    }
}

bool ScenePlayer::beginUpload() {
    stats_ = loaded_.stats;
    scene_ = std::move(loaded_.file.scene);
    animation_ = scene_.animations.empty() ? -1 : 0;
    center_ = loaded_.sphere.center;
    radius_ = loaded_.sphere.radius;
    premultiplied_ = loaded_.premultiplied;
    error_.clear();
    uploadStage_ = UploadStage::Images;
    uploadIndex_ = 0;
    return true;
}

bool ScenePlayer::beginMesh(size_t index) {
    const SceneMesh& mesh = scene_.meshes[index];
    const PreparedMesh& prepared = loaded_.meshes[index];
    GpuMesh gpu;
    gpu.indexCount = static_cast<GLsizei>(mesh.indices.size());
    gpu.vertexCount = static_cast<GLsizei>(mesh.positions.size());
    gpu.material = mesh.material;
    gpu.centre = prepared.centre;
    gpu.radius = prepared.radius;
    glGenVertexArrays(1, &gpu.vao);
    glGenBuffers(1, &gpu.vbo);
    glGenBuffers(1, &gpu.ebo);
    meshes_.push_back(gpu);
    morphRow_ = 0;
    uploadStage_ = UploadStage::Vertices;
    return bufferUpload_.begin(gpu.vbo, prepared.vertices.data(), prepared.vertices.size() * sizeof(float));
}

bool ScenePlayer::finishMesh(size_t index, UploadBudget& budget) {
    const SceneMesh& mesh = scene_.meshes[index];
    const PreparedMesh& prepared = loaded_.meshes[index];
    GpuMesh& gpu = meshes_[index];
    if (uploadStage_ == UploadStage::Vertices) {
        if (!bufferUpload_.step(budget)) {
            return false;
        }
        uploadStage_ = UploadStage::Indices;
        if (!bufferUpload_.begin(gpu.ebo, mesh.indices.data(), mesh.indices.size() * sizeof(uint32_t))) {
            error_ = "the graphics card ran out of memory";
            return false;
        }
    }
    if (uploadStage_ == UploadStage::Indices) {
        if (!bufferUpload_.step(budget)) {
            return false;
        }
        constexpr size_t stride = kSceneVertexFloats * sizeof(float);
        glBindVertexArray(gpu.vao);
        glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
        const int widths[4] = {3, 3, 2, 4};
        size_t offset = 0;
        for (int a = 0; a < 4; ++a) {
            glEnableVertexAttribArray(static_cast<GLuint>(a));
            glVertexAttribPointer(static_cast<GLuint>(a), widths[a], GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride), reinterpret_cast<const void*>(offset * sizeof(float)));
            offset += static_cast<size_t>(widths[a]);
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ebo);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        uploadStage_ = prepared.skin.empty() ? UploadStage::Morph : UploadStage::Skin;
        if (!prepared.skin.empty()) {
            glGenBuffers(1, &gpu.skinVbo);
            if (!bufferUpload_.begin(gpu.skinVbo, prepared.skin.data(), prepared.skin.size() * sizeof(uint16_t))) {
                error_ = "the graphics card ran out of memory";
                return false;
            }
        }
    }
    if (uploadStage_ == UploadStage::Skin) {
        if (!bufferUpload_.step(budget)) {
            return false;
        }
        glBindVertexArray(gpu.vao);
        glBindBuffer(GL_ARRAY_BUFFER, gpu.skinVbo);
        glEnableVertexAttribArray(4);
        glVertexAttribIPointer(4, 4, GL_UNSIGNED_SHORT, 16, nullptr);
        glEnableVertexAttribArray(5);
        glVertexAttribPointer(5, 4, GL_UNSIGNED_SHORT, GL_TRUE, 16, reinterpret_cast<const void*>(8));
        gpu.skinned = true;
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        uploadStage_ = UploadStage::Morph;
    }
    if (prepared.morphRows <= 0) {
        return true;
    }
    if (prepared.morphRows > maxTextureSide()) {
        warnings_.push_back("the morph targets of a mesh are too large for this graphics card and are ignored");
        return true;
    }
    if (gpu.morphTex == 0) {
        glGenTextures(1, &gpu.morphTex);
        glBindTexture(GL_TEXTURE_2D, gpu.morphTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB32F, kMorphWidth, prepared.morphRows, 0, GL_RGB, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);
        if (graphicsMemoryRanOut()) {
            error_ = "the graphics card ran out of memory";
            return false;
        }
    }
    constexpr size_t rowBytes = static_cast<size_t>(kMorphWidth) * 3 * sizeof(float);
    const int rows = static_cast<int>(std::min<size_t>(budget.left() / rowBytes, static_cast<size_t>(prepared.morphRows - morphRow_)));
    if (rows > 0) {
        glBindTexture(GL_TEXTURE_2D, gpu.morphTex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, morphRow_, kMorphWidth, rows, GL_RGB, GL_FLOAT, prepared.morph.data() + static_cast<size_t>(morphRow_) * kMorphWidth * 3);
        glBindTexture(GL_TEXTURE_2D, 0);
        budget.take(static_cast<size_t>(rows) * rowBytes);
        morphRow_ += rows;
    }
    if (morphRow_ < prepared.morphRows) {
        return false;
    }
    gpu.morphTargets = prepared.morphTargets;
    return true;
}

bool ScenePlayer::stepUpload(UploadBudget& budget) {
    if (uploadStage_ == UploadStage::Images) {
        while (uploadIndex_ < scene_.images.size()) {
            if (!textureUpload_.active() && !textureUpload_.begin(std::move(scene_.images[uploadIndex_]), true, GL_REPEAT, error_)) {
                return false;
            }
            if (!textureUpload_.step(budget)) {
                return false;
            }
            textures_.push_back(textureUpload_.take());
            ++uploadIndex_;
        }
        uploadIndex_ = 0;
    }
    while (uploadIndex_ < scene_.meshes.size()) {
        if (meshes_.size() <= uploadIndex_ && !beginMesh(uploadIndex_)) {
            error_ = "the graphics card ran out of memory";
            return false;
        }
        if (!finishMesh(uploadIndex_, budget)) {
            return false;
        }
        ++uploadIndex_;
    }
    for (SceneMesh& mesh : scene_.meshes) {
        mesh.rememberAnimationData();
        std::vector<Vec3>().swap(mesh.positions);
        std::vector<Vec3>().swap(mesh.normals);
        std::vector<float>().swap(mesh.uvs);
        std::vector<float>().swap(mesh.colors);
        std::vector<uint32_t>().swap(mesh.indices);
        std::vector<uint16_t>().swap(mesh.joints);
        std::vector<float>().swap(mesh.weights);
        std::vector<SceneMorphTarget>().swap(mesh.targets);
    }
    std::vector<SceneImage>().swap(scene_.images);
    return true;
}

}
