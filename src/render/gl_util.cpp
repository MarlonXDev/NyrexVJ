#include "render/gl_util.hpp"

#include "core/log.hpp"
#include "render/program_builder.hpp"

#include <vector>

namespace nvj {

namespace {

GLuint compileStage(GLenum type, const std::string& source, std::string& error) {
    GLuint shader = glCreateShader(type);
    const char* text = source.c_str();
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(static_cast<size_t>(length > 1 ? length : 1), '\0');
        glGetShaderInfoLog(shader, length, nullptr, log.data());
        error += log.data();
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

}

GLuint finishProgram(GLuint vertexShader, GLuint fragmentShader, GLuint program, std::string& error) {
    const auto shaderLog = [](GLuint shader) {
        GLint length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(static_cast<size_t>(length > 1 ? length : 1), '\0');
        glGetShaderInfoLog(shader, length, nullptr, log.data());
        return std::string(log.data());
    };
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        bool compiled = true;
        for (const GLuint shader : {vertexShader, fragmentShader}) {
            GLint ok = 0;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
            if (!ok) {
                compiled = false;
                error += shaderLog(shader);
            }
        }
        if (compiled) {
            GLint length = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
            std::vector<char> log(static_cast<size_t>(length > 1 ? length : 1), '\0');
            glGetProgramInfoLog(program, length, nullptr, log.data());
            error += log.data();
        }
        glDeleteProgram(program);
        program = 0;
    }
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    return program;
}

GLuint buildProgram(const std::string& vertexSource, const std::string& fragmentSource, std::string* error) {
    std::string localError;
    std::string& sink = error ? *error : localError;
    GLuint prepared = 0;
    if (programs::take(vertexSource, fragmentSource, prepared, sink)) {
        return prepared;
    }
    GLuint vs = compileStage(GL_VERTEX_SHADER, vertexSource, sink);
    GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragmentSource, sink);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint length = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(static_cast<size_t>(length > 1 ? length : 1), '\0');
        glGetProgramInfoLog(program, length, nullptr, log.data());
        sink += log.data();
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

GLuint buildProgramStages(const std::string& vertexSource, const std::string& fragmentSource, StageLogs& logs) {
    GLuint prepared = 0;
    std::string preparedLog;
    if (programs::take(vertexSource, fragmentSource, prepared, preparedLog) && prepared != 0) {
        return prepared;
    }
    GLuint vs = compileStage(GL_VERTEX_SHADER, vertexSource, logs.vertex);
    GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragmentSource, logs.fragment);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint length = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> log(static_cast<size_t>(length > 1 ? length : 1), '\0');
        glGetProgramInfoLog(program, length, nullptr, log.data());
        logs.link += log.data();
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

namespace {

bool createTarget(RenderTarget& target, int w, int h, GLenum internalFormat, GLenum type, int bytesPerPixel) {
    target.destroy();
    target.width = w;
    target.height = h;
    target.bytesPerPixel = bytesPerPixel;
    glGenTextures(1, &target.texture);
    glBindTexture(GL_TEXTURE_2D, target.texture);
    glTexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(internalFormat), w, h, 0, GL_RGBA, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &target.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0);
    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        logLine("Framebuffer incomplete, status " + std::to_string(status));
        target.destroy();
        return false;
    }
    return true;
}

}

bool RenderTarget::create(int w, int h) {
    return createTarget(*this, w, h, GL_RGBA8, GL_UNSIGNED_BYTE, 4);
}

bool RenderTarget::createFloat(int w, int h) {
    return createTarget(*this, w, h, GL_RGBA16F, GL_HALF_FLOAT, 8);
}

bool RenderTarget::createExact(int w, int h) {
    return createTarget(*this, w, h, GL_RGBA32F, GL_FLOAT, 16);
}

void RenderTarget::destroy() {
    if (fbo) {
        glDeleteFramebuffers(1, &fbo);
        fbo = 0;
    }
    if (texture) {
        glDeleteTextures(1, &texture);
        texture = 0;
    }
    width = 0;
    height = 0;
    bytesPerPixel = 4;
}

void RenderTarget::bind() const {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width, height);
}

void FullscreenTriangle::create() {
    if (!vao_) {
        glGenVertexArrays(1, &vao_);
    }
}

void FullscreenTriangle::destroy() {
    if (vao_) {
        glDeleteVertexArrays(1, &vao_);
        vao_ = 0;
    }
}

void FullscreenTriangle::draw() const {
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

}
