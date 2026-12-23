#include "render/texture_upload.hpp"

#include "media/media_jobs.hpp"

#include <algorithm>
#include <utility>

namespace nvj {

UploadBudget& UploadBudget::instance() {
    static UploadBudget budget;
    return budget;
}

int maxTextureSide() {
    static const int side = []() {
        GLint value = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &value);
        return value > 0 ? static_cast<int>(value) : 4096;
    }();
    return side;
}

bool graphicsMemoryRanOut() {
    bool ranOut = false;
    for (int i = 0; i < 16; ++i) {
        const GLenum problem = glGetError();
        if (problem == GL_NO_ERROR) {
            break;
        }
        ranOut = ranOut || problem == GL_OUT_OF_MEMORY;
    }
    return ranOut;
}

TextureUpload::~TextureUpload() {
    cancel();
}

void TextureUpload::cancel() {
    if (texture_ != 0) {
        glDeleteTextures(1, &texture_);
        texture_ = 0;
        mediajobs::discardLater(std::exchange(image_, SceneImage{}));
    }
    row_ = 0;
}

bool TextureUpload::begin(SceneImage image, bool mipmaps, GLint wrap, std::string& error) {
    cancel();
    const std::size_t bytes = static_cast<std::size_t>(std::max(image.width, 0)) * static_cast<std::size_t>(std::max(image.height, 0)) * 4u;
    if (bytes == 0 || image.rgba.size() < bytes) {
        error = "the file is empty";
        return false;
    }
    if (image.width > maxTextureSide() || image.height > maxTextureSide()) {
        error = "the picture is larger than the graphics card allows";
        return false;
    }
    graphicsMemoryRanOut();
    glGenTextures(1, &texture_);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width, image.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (graphicsMemoryRanOut()) {
        cancel();
        error = "the graphics card ran out of memory";
        return false;
    }
    image_ = std::move(image);
    mipmaps_ = mipmaps;
    row_ = 0;
    return true;
}

bool TextureUpload::step(UploadBudget& budget) {
    if (texture_ == 0) {
        return false;
    }
    const std::size_t stride = static_cast<std::size_t>(image_.width) * 4u;
    const int remaining = image_.height - row_;
    if (remaining > 0) {
        const std::size_t affordable = budget.left() / stride;
        if (affordable == 0) {
            return false;
        }
        const int rows = static_cast<int>(std::min<std::size_t>(affordable, static_cast<std::size_t>(remaining)));
        glBindTexture(GL_TEXTURE_2D, texture_);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, row_, image_.width, rows, GL_RGBA, GL_UNSIGNED_BYTE, image_.rgba.data() + static_cast<std::size_t>(row_) * stride);
        glBindTexture(GL_TEXTURE_2D, 0);
        budget.take(static_cast<std::size_t>(rows) * stride);
        row_ += rows;
        if (row_ < image_.height) {
            return false;
        }
    }
    if (mipmaps_) {
        glBindTexture(GL_TEXTURE_2D, texture_);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    return true;
}

GLuint TextureUpload::take() {
    const GLuint texture = texture_;
    texture_ = 0;
    mediajobs::discardLater(std::exchange(image_, SceneImage{}));
    row_ = 0;
    return texture;
}

bool BufferUpload::begin(GLuint buffer, const void* data, std::size_t bytes) {
    buffer_ = buffer;
    data_ = static_cast<const unsigned char*>(data);
    bytes_ = bytes;
    done_ = 0;
    glBindBuffer(GL_COPY_WRITE_BUFFER, buffer_);
    glBufferData(GL_COPY_WRITE_BUFFER, static_cast<GLsizeiptr>(bytes_), nullptr, GL_STATIC_DRAW);
    glBindBuffer(GL_COPY_WRITE_BUFFER, 0);
    return !graphicsMemoryRanOut();
}

bool BufferUpload::step(UploadBudget& budget) {
    if (done_ < bytes_) {
        const std::size_t portion = std::min(budget.left(), bytes_ - done_);
        if (portion == 0) {
            return false;
        }
        glBindBuffer(GL_COPY_WRITE_BUFFER, buffer_);
        glBufferSubData(GL_COPY_WRITE_BUFFER, static_cast<GLintptr>(done_), static_cast<GLsizeiptr>(portion), data_ + done_);
        glBindBuffer(GL_COPY_WRITE_BUFFER, 0);
        budget.take(portion);
        done_ += portion;
    }
    return done_ >= bytes_;
}

}
