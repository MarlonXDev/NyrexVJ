#include "check.hpp"

#include "app/output_pictures.hpp"

#include <glad/gl.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

using namespace nvj;

namespace {

constexpr GLint kWidth = 16;
constexpr GLint kHeight = 8;
constexpr GLuint kPicture = 7;

struct FakeCard {
    bool arrived = true;
    bool mapping = true;
    int reads = 0;
    int maps = 0;
    GLuint names = 0;
    std::vector<std::uint8_t> memory = std::vector<std::uint8_t>(static_cast<std::size_t>(kWidth) * static_cast<std::size_t>(kHeight) * 4u, 90);
};

FakeCard card;

void GLAD_API_PTR getIntegerv(GLenum, GLint* value) {
    *value = 0;
}

void GLAD_API_PTR makeNames(GLsizei count, GLuint* names) {
    for (GLsizei i = 0; i < count; ++i) {
        names[i] = ++card.names;
    }
}

void GLAD_API_PTR dropNames(GLsizei, const GLuint*) {}

void GLAD_API_PTR bind(GLenum, GLuint) {}

void GLAD_API_PTR bufferData(GLenum, GLsizeiptr, const void*, GLenum) {}

void GLAD_API_PTR deleteSync(GLsync) {}

GLboolean GLAD_API_PTR unmapBuffer(GLenum) {
    return GL_TRUE;
}

GLenum GLAD_API_PTR clientWaitSync(GLsync, GLbitfield, GLuint64) {
    return card.arrived ? GL_ALREADY_SIGNALED : GL_TIMEOUT_EXPIRED;
}

void* GLAD_API_PTR mapBufferRange(GLenum, GLintptr, GLsizeiptr, GLbitfield) {
    ++card.maps;
    return card.mapping ? card.memory.data() : nullptr;
}

void GLAD_API_PTR pixelStorei(GLenum, GLint) {}

void GLAD_API_PTR readPixels(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*) {
    ++card.reads;
}

GLsync GLAD_API_PTR fenceSync(GLenum, GLbitfield) {
    return reinterpret_cast<GLsync>(&card);
}

void GLAD_API_PTR framebufferTexture2D(GLenum, GLenum, GLenum, GLuint, GLint) {}

void GLAD_API_PTR readBuffer(GLenum) {}

void GLAD_API_PTR getTexLevelParameteriv(GLenum, GLint, GLenum name, GLint* value) {
    *value = name == GL_TEXTURE_WIDTH ? kWidth : kHeight;
}

void installFakeCard() {
    glad_glGetIntegerv = &getIntegerv;
    glad_glGenBuffers = &makeNames;
    glad_glDeleteBuffers = &dropNames;
    glad_glGenFramebuffers = &makeNames;
    glad_glDeleteFramebuffers = &dropNames;
    glad_glBindBuffer = &bind;
    glad_glBindFramebuffer = &bind;
    glad_glBindTexture = &bind;
    glad_glBufferData = &bufferData;
    glad_glDeleteSync = &deleteSync;
    glad_glUnmapBuffer = &unmapBuffer;
    glad_glClientWaitSync = &clientWaitSync;
    glad_glMapBufferRange = &mapBufferRange;
    glad_glPixelStorei = &pixelStorei;
    glad_glReadPixels = &readPixels;
    glad_glFenceSync = &fenceSync;
    glad_glFramebufferTexture2D = &framebufferTexture2D;
    glad_glReadBuffer = &readBuffer;
    glad_glGetTexLevelParameteriv = &getTexLevelParameteriv;
}

std::string pictureAfter(OutputPictures& pictures, double& now) {
    std::string picture;
    for (int i = 0; i < 3000 && picture.empty(); ++i) {
        now += 0.1;
        picture = pictures.monitor(false, true, now);
        pictures.service(kPicture, 0, now);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return picture;
}

void testMonitorComesBackAfterAPauseDuringARead() {
    card = FakeCard{};
    OutputPictures pictures;
    double now = 100.0;
    CHECK(!pictureAfter(pictures, now).empty());
    card.arrived = false;
    for (int i = 0; i < 3000 && card.reads == card.maps; ++i) {
        now += 0.1;
        pictures.monitor(false, true, now);
        pictures.service(kPicture, 0, now);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    CHECK(card.reads == card.maps + 1);
    now += 60.0;
    pictures.service(kPicture, 0, now);
    CHECK(pictures.monitor(false, true, now).empty());
    card.arrived = true;
    CHECK(!pictureAfter(pictures, now).empty());
    pictures.shutdown();
}

void testMonitorComesBackAfterAFailedRead() {
    card = FakeCard{};
    card.mapping = false;
    OutputPictures pictures;
    double now = 100.0;
    for (int i = 0; i < 20; ++i) {
        now += 0.5;
        CHECK(pictures.monitor(false, true, now).empty());
        pictures.service(kPicture, 0, now);
    }
    CHECK(card.reads > 5);
    card.mapping = true;
    CHECK(!pictureAfter(pictures, now).empty());
    pictures.shutdown();
}

bool waitForSaved(OutputPictures& pictures, SavedSnapshot& saved) {
    for (int i = 0; i < 3000; ++i) {
        pictures.service(0, 0, 1.0);
        if (pictures.takeSaved(saved)) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}

void testSnapshotThatCannotBeReadIsReported() {
    card = FakeCard{};
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "nyrexvj-output-pictures-test";
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
    OutputPictures pictures;
    card.mapping = false;
    CHECK(pictures.takeSnapshot(kPicture, kWidth, kHeight, folder / "first.png", "first"));
    SavedSnapshot saved;
    CHECK(waitForSaved(pictures, saved));
    CHECK(!saved.written && saved.name == "first");
    card.mapping = true;
    CHECK(pictures.takeSnapshot(kPicture, kWidth, kHeight, folder / "second.png", "second"));
    CHECK(waitForSaved(pictures, saved));
    CHECK(saved.written && saved.name == "second");
    CHECK(std::filesystem::exists(folder / "second.png"));
    CHECK(!std::filesystem::exists(folder / "first.png"));
    pictures.shutdown();
    std::filesystem::remove_all(folder, ec);
}

}

int main() {
    installFakeCard();
    testMonitorComesBackAfterAPauseDuringARead();
    testMonitorComesBackAfterAFailedRead();
    testSnapshotThatCannotBeReadIsReported();
    return testing::finish();
}
