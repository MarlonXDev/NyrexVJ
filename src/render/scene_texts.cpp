#include "render/scene_texts.hpp"

#include "core/log.hpp"
#include "core/text_layout.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <exception>
#include <system_error>
#include <utility>

namespace nvj {

namespace {

constexpr std::chrono::milliseconds kPause{30};
constexpr size_t kMostJobs = 4;

template <typename Result, typename Work>
void startJob(std::future<Result>& job, Work work) {
    static bool told = false;
    try {
        job = std::async(std::launch::async, std::move(work));
    } catch (const std::system_error& error) {
        if (!told) {
            logLine(std::string("3D text keeps its old letters: ") + error.what());
        }
        told = true;
    }
}

template <typename Result>
void letFinish(std::future<Result> job) {
    static std::vector<std::future<Result>> leaving;
    std::erase_if(leaving, [](const std::future<Result>& other) { return other.wait_for(std::chrono::seconds(0)) == std::future_status::ready; });
    leaving.push_back(std::move(job));
}

}

SceneTexts::Job SceneTexts::run(std::shared_ptr<Text3dBuilder> builder, const Text3dStyle& style, const std::string& text) try {
    Job job;
    job.text = text;
    if (!builder) {
        builder = std::make_shared<Text3dBuilder>();
        std::string ignored;
        if (!builder->open(style, ignored)) {
            return job;
        }
    }
    SceneMesh mesh = builder->build(text::decodeUtf8(text).text, kText3dLiveTriangles).mesh;
    job.builder = std::move(builder);
    if (mesh.indices.empty()) {
        return job;
    }
    job.vertices.reserve(mesh.positions.size() * static_cast<size_t>(kSceneVertexFloats));
    Vec3 lo = mesh.positions.front();
    Vec3 hi = lo;
    for (size_t i = 0; i < mesh.positions.size(); ++i) {
        const Vec3 p = mesh.positions[i];
        const Vec3 n = mesh.normals[i];
        job.vertices.insert(job.vertices.end(), {p.x, p.y, p.z, n.x, n.y, n.z, mesh.uvs[i * 2], mesh.uvs[i * 2 + 1], 1.0f, 1.0f, 1.0f, 1.0f});
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
    }
    job.centre = (lo + hi) * 0.5f;
    job.radius = std::max(length(hi - lo) * 0.5f, 1e-4f);
    job.indices = std::move(mesh.indices);
    return job;
} catch (const std::exception& error) {
    logLine(std::string("3D text could not be built: ") + error.what());
    Job job;
    job.text = text;
    return job;
}

void SceneTexts::drop(Shape& shape) {
    if (shape.vao) {
        glDeleteVertexArrays(1, &shape.vao);
    }
    if (shape.vertices) {
        glDeleteBuffers(1, &shape.vertices);
    }
    if (shape.indices) {
        glDeleteBuffers(1, &shape.indices);
    }
    shape = Shape{};
}

void SceneTexts::upload(Shape& shape, const Job& job) {
    shape.indexCount = static_cast<GLsizei>(job.indices.size());
    shape.vertexCount = static_cast<GLsizei>(job.vertices.size() / static_cast<size_t>(kSceneVertexFloats));
    if (job.indices.empty()) {
        return;
    }
    shape.centre = job.centre;
    shape.radius = job.radius;
    shape.bytes = job.vertices.size() * sizeof(float) + job.indices.size() * sizeof(std::uint32_t);
    const bool fresh = shape.vao == 0;
    if (fresh) {
        glGenVertexArrays(1, &shape.vao);
        glGenBuffers(1, &shape.vertices);
        glGenBuffers(1, &shape.indices);
    }
    glBindVertexArray(shape.vao);
    glBindBuffer(GL_ARRAY_BUFFER, shape.vertices);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(job.vertices.size() * sizeof(float)), job.vertices.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, shape.indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(job.indices.size() * sizeof(std::uint32_t)), job.indices.data(), GL_DYNAMIC_DRAW);
    if (fresh) {
        const GLsizei stride = kSceneVertexFloats * static_cast<GLsizei>(sizeof(float));
        const GLint sizes[] = {3, 3, 2, 4};
        size_t offset = 0;
        for (GLuint slot = 0; slot < 4; ++slot) {
            glEnableVertexAttribArray(slot);
            glVertexAttribPointer(slot, sizes[slot], GL_FLOAT, GL_FALSE, stride, reinterpret_cast<const void*>(offset * sizeof(float)));
            offset += static_cast<size_t>(sizes[slot]);
        }
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void SceneTexts::take(Entry& entry) {
    Job job = entry.job.get();
    entry.current = std::move(job.text);
    if (!job.builder) {
        return;
    }
    entry.replaced = true;
    entry.builder = std::move(job.builder);
    upload(entry.shape, job);
    ++builds_;
}

void SceneTexts::update(const Scene& scene, const TokenValues& values, long long wallSeconds, bool wait) {
    bool same = entries_.size() == scene.texts.size();
    for (size_t i = 0; same && i < entries_.size(); ++i) {
        const SceneText& a = entries_[i].source;
        const SceneText& b = scene.texts[i];
        same = a.mesh == b.mesh && a.text == b.text && a.shown == b.shown && a.style == b.style;
    }
    if (!same) {
        release();
        entries_.resize(scene.texts.size());
        for (size_t i = 0; i < entries_.size(); ++i) {
            entries_[i].source = scene.texts[i];
            entries_[i].current = scene.texts[i].shown;
        }
    }
    std::vector<Entry*> longestWaitFirst;
    size_t running = 0;
    for (Entry& entry : entries_) {
        if (entry.job.valid() && entry.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            take(entry);
        }
        running += entry.job.valid() ? 1 : 0;
        longestWaitFirst.push_back(&entry);
    }
    std::stable_sort(longestWaitFirst.begin(), longestWaitFirst.end(), [](const Entry* a, const Entry* b) { return a->started < b->started; });
    for (Entry* const waiting : longestWaitFirst) {
        Entry& entry = *waiting;
        std::string wanted = expandTextTokens(entry.source.text, values, wallSeconds);
        if (wanted.size() > kText3dMaxBytes * 4) {
            wanted.resize(kText3dMaxBytes * 4);
        }
        entry.replaced = entry.replaced || wanted != entry.current;
        const auto now = std::chrono::steady_clock::now();
        if (!entry.job.valid() && wanted != entry.current && (wait || (running < kMostJobs && now - entry.started >= kPause))) {
            entry.started = now;
            startJob(entry.job, [builder = entry.builder, style = entry.source.style, wanted]() { return run(builder, style, wanted); });
            running += entry.job.valid() ? 1 : 0;
        }
        while (wait && entry.job.valid()) {
            entry.job.wait();
            take(entry);
            if (entry.current != wanted) {
                startJob(entry.job, [builder = entry.builder, style = entry.source.style, wanted]() { return run(builder, style, wanted); });
            }
        }
    }
}

void SceneTexts::release() {
    for (Entry& entry : entries_) {
        if (entry.job.valid()) {
            letFinish(std::move(entry.job));
        }
        drop(entry.shape);
    }
    entries_.clear();
}

const SceneTexts::Shape* SceneTexts::replacement(int mesh) const {
    for (const Entry& entry : entries_) {
        if (entry.source.mesh == mesh && entry.replaced) {
            return &entry.shape;
        }
    }
    return nullptr;
}

size_t SceneTexts::bytes() const {
    size_t total = 0;
    for (const Entry& entry : entries_) {
        total += entry.shape.bytes;
    }
    return total;
}

}
