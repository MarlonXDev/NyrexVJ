#include "render/program_builder.hpp"

#include "render/gl_util.hpp"

#include <algorithm>
#include <thread>
#include <unordered_map>

namespace nvj::programs {

namespace {

constexpr std::uint64_t kUnusedFrames = 1800;

enum class Step { Compile, Link, Finish };

struct Prepared {
    std::string fragment;
    std::size_t vertexBytes = 0;
    GLuint vertexShader = 0;
    GLuint fragmentShader = 0;
    GLuint program = 0;
    Step step = Step::Compile;
    std::uint64_t born = 0;
};

std::unordered_map<Key, Prepared>& waiting() {
    static std::unordered_map<Key, Prepared> list;
    return list;
}

std::uint64_t frame = 0;

void add(Key& hash, const std::string& text) {
    for (const char c : text) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 1099511628211ull;
    }
    hash ^= 0xffu;
    hash *= 1099511628211ull;
}

void compile(GLuint shader, const std::string& source) {
    const char* text = source.c_str();
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
}

void link(Prepared& item) {
    item.program = glCreateProgram();
    glAttachShader(item.program, item.vertexShader);
    glAttachShader(item.program, item.fragmentShader);
    glLinkProgram(item.program);
}

void destroy(Prepared& item) {
    if (item.program != 0) {
        glDeleteProgram(item.program);
    }
    if (item.vertexShader != 0) {
        glDeleteShader(item.vertexShader);
    }
    if (item.fragmentShader != 0) {
        glDeleteShader(item.fragmentShader);
    }
    item = Prepared{};
}

}

bool compilesInBackground() {
    return GLAD_GL_ARB_parallel_shader_compile != 0 || GLAD_GL_KHR_parallel_shader_compile != 0;
}

void limitCompilerThreads() {
    if (!compilesInBackground()) {
        return;
    }
    const GLuint threads = std::clamp(std::thread::hardware_concurrency() / 4u, 1u, 4u);
    if (glMaxShaderCompilerThreadsARB) {
        glMaxShaderCompilerThreadsARB(threads);
    } else if (glMaxShaderCompilerThreadsKHR) {
        glMaxShaderCompilerThreadsKHR(threads);
    }
}

Key keyOf(const std::string& vertexSource, const std::string& fragmentSource) {
    Key hash = 1469598103934665603ull;
    add(hash, vertexSource);
    add(hash, fragmentSource);
    return hash;
}

Key prepare(const std::string& vertexSource, const std::string& fragmentSource) {
    const Key key = keyOf(vertexSource, fragmentSource);
    Prepared& item = waiting()[key];
    if (item.vertexShader != 0) {
        return key;
    }
    item.fragment = fragmentSource;
    item.vertexBytes = vertexSource.size();
    item.born = frame;
    item.vertexShader = glCreateShader(GL_VERTEX_SHADER);
    compile(item.vertexShader, vertexSource);
    item.fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    compile(item.fragmentShader, fragmentSource);
    item.step = Step::Link;
    if (compilesInBackground()) {
        link(item);
        item.step = Step::Finish;
    }
    return key;
}

bool ready(Key key) {
    const auto found = waiting().find(key);
    if (found == waiting().end()) {
        return true;
    }
    Prepared& item = found->second;
    if (item.step == Step::Link) {
        link(item);
        item.step = Step::Finish;
        return false;
    }
    if (!compilesInBackground()) {
        return true;
    }
    GLint done = 0;
    glGetProgramiv(item.program, GL_COMPLETION_STATUS_KHR, &done);
    return done != 0;
}

bool take(const std::string& vertexSource, const std::string& fragmentSource, GLuint& program, std::string& error) {
    if (waiting().empty()) {
        return false;
    }
    const auto found = waiting().find(keyOf(vertexSource, fragmentSource));
    if (found == waiting().end() || found->second.vertexBytes != vertexSource.size() || found->second.fragment != fragmentSource) {
        return false;
    }
    Prepared item = found->second;
    waiting().erase(found);
    if (item.step == Step::Link) {
        link(item);
    }
    program = finishProgram(item.vertexShader, item.fragmentShader, item.program, error);
    return true;
}

void advance() {
    ++frame;
    if (frame % 120 != 0) {
        return;
    }
    for (auto it = waiting().begin(); it != waiting().end();) {
        if (frame - it->second.born > kUnusedFrames) {
            destroy(it->second);
            it = waiting().erase(it);
        } else {
            ++it;
        }
    }
}

void dropAll() {
    for (auto& item : waiting()) {
        destroy(item.second);
    }
    waiting().clear();
}

std::size_t pending() {
    return waiting().size();
}

}
