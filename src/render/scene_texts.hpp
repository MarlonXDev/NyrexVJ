#pragma once

#include "core/text_tokens.hpp"
#include "scene3d/scene_model.hpp"
#include "scene3d/text_mesh.hpp"

#include <glad/gl.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <future>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

class SceneTexts {
public:
    struct Shape {
        GLuint vao = 0;
        GLuint vertices = 0;
        GLuint indices = 0;
        GLsizei indexCount = 0;
        GLsizei vertexCount = 0;
        Vec3 centre;
        float radius = 1.0f;
        size_t bytes = 0;
    };

    SceneTexts() = default;
    ~SceneTexts() { release(); }
    SceneTexts(const SceneTexts&) = delete;
    SceneTexts& operator=(const SceneTexts&) = delete;

    void update(const Scene& scene, const TokenValues& values, long long wallSeconds, bool wait);
    void release();
    const Shape* replacement(int mesh) const;
    size_t bytes() const;
    size_t builds() const { return builds_; }

private:
    struct Job {
        std::shared_ptr<Text3dBuilder> builder;
        std::string text;
        std::vector<float> vertices;
        std::vector<std::uint32_t> indices;
        Vec3 centre;
        float radius = 1.0f;
    };
    struct Entry {
        SceneText source;
        std::string current;
        bool replaced = false;
        Shape shape;
        std::shared_ptr<Text3dBuilder> builder;
        std::future<Job> job;
        std::chrono::steady_clock::time_point started{};
    };
    static Job run(std::shared_ptr<Text3dBuilder> builder, const Text3dStyle& style, const std::string& text);
    static void upload(Shape& shape, const Job& job);
    static void drop(Shape& shape);
    void take(Entry& entry);

    std::vector<Entry> entries_;
    size_t builds_ = 0;
};

}
