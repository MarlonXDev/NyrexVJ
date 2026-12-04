#include "render/frame_probe.hpp"

#include <chrono>
#include <cstdint>
#include <vector>

namespace nvj {

namespace {

constexpr const char* kVertexSource = R"(#version 330 core
void main() {
    vec2 corner = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
)";

constexpr const char* kFragmentSource = R"(#version 330 core
uniform sampler2D uSource;
out vec4 color;
void main() {
    vec2 grid = vec2(32.0, 18.0);
    vec2 cell = floor(gl_FragCoord.xy) / grid;
    vec2 size = 1.0 / grid;
    vec3 sum = vec3(0.0);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            vec2 at = cell + size * (vec2(float(x), float(y)) + 0.5) / 8.0;
            sum += textureLod(uSource, at, 0.0).rgb;
        }
    }
    color = vec4(sum / 64.0, 1.0);
}
)";

GLuint compile(GLenum type, const char* source, std::string& error) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok == GL_FALSE) {
        char log[512] = {};
        glGetShaderInfoLog(shader, sizeof(log) - 1, nullptr, log);
        error = std::string("the picture probe shader did not compile: ") + log;
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

struct SavedState {
    GLint drawFbo = 0;
    GLint readFbo = 0;
    GLint program = 0;
    GLint vao = 0;
    GLint activeTexture = 0;
    GLint texture = 0;
    GLint viewport[4] = {};
    GLint packBuffer = 0;
    GLboolean blend = GL_FALSE;
    GLboolean depth = GL_FALSE;
    GLboolean scissor = GL_FALSE;
    GLboolean cull = GL_FALSE;

    void save() {
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
        glGetIntegerv(GL_CURRENT_PROGRAM, &program);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &packBuffer);
        blend = glIsEnabled(GL_BLEND);
        depth = glIsEnabled(GL_DEPTH_TEST);
        scissor = glIsEnabled(GL_SCISSOR_TEST);
        cull = glIsEnabled(GL_CULL_FACE);
    }

    void restore() const {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(packBuffer));
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture));
        glActiveTexture(static_cast<GLenum>(activeTexture));
        glUseProgram(static_cast<GLuint>(program));
        glBindVertexArray(static_cast<GLuint>(vao));
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
        glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFbo));
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        const auto set = [](GLenum capability, GLboolean on) {
            if (on == GL_TRUE) {
                glEnable(capability);
            } else {
                glDisable(capability);
            }
        };
        set(GL_BLEND, blend);
        set(GL_DEPTH_TEST, depth);
        set(GL_SCISSOR_TEST, scissor);
        set(GL_CULL_FACE, cull);
    }
};

double millisecondsSince(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

constexpr size_t kReadBytes = kProbeCells * 4;

}

bool FrameProbe::init() {
    if (ready_) {
        return true;
    }
    error_.clear();
    const GLuint vertex = compile(GL_VERTEX_SHADER, kVertexSource, error_);
    const GLuint fragment = vertex != 0 ? compile(GL_FRAGMENT_SHADER, kFragmentSource, error_) : 0;
    if (vertex == 0 || fragment == 0) {
        if (vertex != 0) {
            glDeleteShader(vertex);
        }
        return false;
    }
    program_ = glCreateProgram();
    glAttachShader(program_, vertex);
    glAttachShader(program_, fragment);
    glLinkProgram(program_);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked = 0;
    glGetProgramiv(program_, GL_LINK_STATUS, &linked);
    if (linked == GL_FALSE) {
        error_ = "the picture probe program did not link";
        glDeleteProgram(program_);
        program_ = 0;
        return false;
    }
    sourceUniform_ = glGetUniformLocation(program_, "uSource");

    SavedState saved;
    saved.save();
    glGenVertexArrays(1, &vao_);
    glGenTextures(1, &target_);
    glBindTexture(GL_TEXTURE_2D, target_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kProbeColumns, kProbeRows, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target_, 0);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glGenBuffers(kSlots, buffers_.data());
    for (int i = 0; i < kSlots; ++i) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, buffers_[static_cast<size_t>(i)]);
        glBufferData(GL_PIXEL_PACK_BUFFER, static_cast<GLsizeiptr>(kReadBytes), nullptr, GL_STREAM_READ);
        fences_[static_cast<size_t>(i)] = nullptr;
    }
    saved.restore();
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        error_ = "the picture probe could not create its small framebuffer or pixel buffers";
        release();
        return false;
    }
    head_ = tail_ = pending_ = 0;
    ready_ = true;
    return true;
}

void FrameProbe::release() {
    for (GLsync& fence : fences_) {
        if (fence != nullptr) {
            glDeleteSync(fence);
            fence = nullptr;
        }
    }
    if (buffers_[0] != 0) {
        glDeleteBuffers(kSlots, buffers_.data());
        buffers_.fill(0);
    }
    if (fbo_ != 0) {
        glDeleteFramebuffers(1, &fbo_);
        fbo_ = 0;
    }
    if (target_ != 0) {
        glDeleteTextures(1, &target_);
        target_ = 0;
    }
    if (vao_ != 0) {
        glDeleteVertexArrays(1, &vao_);
        vao_ = 0;
    }
    if (program_ != 0) {
        glDeleteProgram(program_);
        program_ = 0;
    }
    ready_ = false;
    head_ = tail_ = pending_ = 0;
}

bool FrameProbe::capture(GLuint texture, double stamp) {
    if (!ready_ || texture == 0) {
        return false;
    }
    if (pending_ >= kSlots) {
        ++skipped_;
        return false;
    }
    const auto start = std::chrono::steady_clock::now();
    SavedState saved;
    saved.save();
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_);
    glViewport(0, 0, kProbeColumns, kProbeRows);
    glUseProgram(program_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(sourceUniform_, 0);
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo_);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, buffers_[static_cast<size_t>(head_)]);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, kProbeColumns, kProbeRows, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    fences_[static_cast<size_t>(head_)] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    stamps_[static_cast<size_t>(head_)] = stamp;
    saved.restore();
    head_ = (head_ + 1) % kSlots;
    ++pending_;
    ++captures_;
    cost_.add(millisecondsSince(start));
    return true;
}

bool FrameProbe::collect(ProbeFrame& frame, double& stamp) {
    if (!ready_ || pending_ == 0) {
        return false;
    }
    const auto start = std::chrono::steady_clock::now();
    const size_t slot = static_cast<size_t>(tail_);
    const GLenum waited = glClientWaitSync(fences_[slot], GL_SYNC_FLUSH_COMMANDS_BIT, 0);
    if (waited == GL_TIMEOUT_EXPIRED) {
        cost_.add(millisecondsSince(start));
        return false;
    }
    glDeleteSync(fences_[slot]);
    fences_[slot] = nullptr;
    bool filled = false;
    if (waited != GL_WAIT_FAILED) {
        GLint packBuffer = 0;
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &packBuffer);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, buffers_[slot]);
        const void* mapped = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, static_cast<GLsizeiptr>(kReadBytes), GL_MAP_READ_BIT);
        if (mapped != nullptr) {
            const std::uint8_t* bytes = static_cast<const std::uint8_t*>(mapped);
            for (size_t i = 0; i < kProbeCells; ++i) {
                frame.luma[i] = probeLuma(bytes[i * 4], bytes[i * 4 + 1], bytes[i * 4 + 2]);
            }
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
            filled = true;
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(packBuffer));
    }
    stamp = stamps_[slot];
    tail_ = (tail_ + 1) % kSlots;
    --pending_;
    if (filled) {
        ++collected_;
    }
    cost_.add(millisecondsSince(start));
    return filled;
}

}
