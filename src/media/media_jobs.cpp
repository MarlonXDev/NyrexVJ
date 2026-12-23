#include "media/media_jobs.hpp"

#include "core/background_value.hpp"

#include <chrono>
#include <utility>

namespace nvj::mediajobs {

namespace {

constexpr int kPictureThreads = 2;
constexpr std::size_t kPictureQueue = 2;
constexpr double kPictureStuckSeconds = 10.0;
constexpr int kVideoThreads = 6;
constexpr std::size_t kVideoQueue = 16;
constexpr int kClosingThreads = 4;
constexpr std::size_t kClosingQueue = 4096;

}

JobPool& pictures() {
    static JobPool pool("Picture and scene loading", kPictureThreads, kPictureQueue, kPictureStuckSeconds);
    return pool;
}

JobPool& videos() {
    static JobPool pool("Video opening", kVideoThreads, kVideoQueue);
    return pool;
}

JobPool& closing() {
    static JobPool pool("Video closing", kClosingThreads, kClosingQueue);
    return pool;
}

void relieve() {
    pictures().relieve();
    videos().relieve();
    closing().relieve();
    diskJobs().relieve();
}

int threads() {
    return pictures().threads() + videos().threads() + closing().threads() + diskJobs().threads();
}

void closeLater(std::unique_ptr<VideoDecoder> decoder) {
    if (!decoder) {
        return;
    }
    decoder->requestStop();
    std::shared_ptr<VideoDecoder> held = std::move(decoder);
    closing().post([held = std::move(held)]() mutable { held.reset(); });
}

bool finish(double timeoutSeconds) {
    const auto began = std::chrono::steady_clock::now();
    const auto left = [&]() { return timeoutSeconds - std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(); };
    const bool closed = closing().waitIdle(left());
    const bool picturesDone = pictures().stop(left());
    const bool videosDone = videos().stop(left());
    return closing().stop(left()) && closed && picturesDone && videosDone;
}

}
