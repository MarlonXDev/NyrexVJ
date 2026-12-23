#include "app/output_pictures.hpp"

#include <stb_image_write.h>

#include <algorithm>
#include <fstream>
#include <utility>

namespace nvj {

namespace {

constexpr double kMonitorKeepSeconds = 5.0;
constexpr double kMonitorRefreshSeconds = 0.4;
constexpr size_t kMaxSnapshotsWaiting = 3;
constexpr int kJpegQuality = 88;

void appendTo(void* context, void* data, int size) {
    static_cast<std::string*>(context)->append(static_cast<const char*>(data), static_cast<size_t>(size));
}

}

struct OutputPictures::Results {
    std::mutex mutex;
    std::deque<SavedSnapshot> saved;
    std::array<std::array<std::string, 2>, 2> pictures;
    std::array<bool, 2> encoding{};
};

OutputPictures::OutputPictures() : results_(std::make_shared<Results>()), jobs_("Saving pictures", 1, 8) {}

OutputPictures::~OutputPictures() = default;

void OutputPictures::straighten(std::vector<std::uint8_t>& bottomUp, int width, int height) {
    const size_t row = static_cast<size_t>(width) * 4u;
    for (int y = 0; y < height / 2; ++y) {
        std::swap_ranges(bottomUp.begin() + static_cast<std::ptrdiff_t>(static_cast<size_t>(y) * row), bottomUp.begin() + static_cast<std::ptrdiff_t>(static_cast<size_t>(y + 1) * row), bottomUp.begin() + static_cast<std::ptrdiff_t>(static_cast<size_t>(height - 1 - y) * row));
    }
    for (size_t i = 3; i < bottomUp.size(); i += 4) {
        bottomUp[i] = 255;
    }
}

std::string OutputPictures::encode(const std::vector<std::uint8_t>& topDown, int width, int height, bool jpeg) {
    std::string out;
    const int ok = jpeg ? stbi_write_jpg_to_func(appendTo, &out, width, height, 4, topDown.data(), kJpegQuality) : stbi_write_png_to_func(appendTo, &out, width, height, 4, topDown.data(), width * 4);
    return ok != 0 ? out : std::string();
}

bool OutputPictures::takeSnapshot(GLuint texture, int width, int height, const std::filesystem::path& file, const std::string& name) {
    if (snapshots_.size() >= kMaxSnapshotsWaiting || (!snapshots_.empty() && !snapshotRing_.fits(width, height, false))) {
        return false;
    }
    if (!snapshotRing_.prepare(width, height, false) || !snapshotRing_.readTexture(texture, false)) {
        return false;
    }
    snapshotWidth_ = width;
    snapshotHeight_ = height;
    snapshots_.push_back(SavedSnapshot{file, name, false});
    return true;
}

bool OutputPictures::takeSaved(SavedSnapshot& saved) {
    std::lock_guard<std::mutex> lock(results_->mutex);
    if (results_->saved.empty()) {
        return false;
    }
    saved = std::move(results_->saved.front());
    results_->saved.pop_front();
    return true;
}

std::string OutputPictures::monitor(bool preview, bool jpeg, double now) {
    Feed& feed = feeds_[preview ? 1 : 0];
    feed.wantedUntil[jpeg ? 1 : 0] = now + kMonitorKeepSeconds;
    std::lock_guard<std::mutex> lock(results_->mutex);
    return results_->pictures[preview ? 1 : 0][jpeg ? 1 : 0];
}

void OutputPictures::serviceFeed(size_t index, GLuint texture, double now) {
    Feed& feed = feeds_[index];
    const std::array<bool, 2> wanted{now < feed.wantedUntil[0], now < feed.wantedUntil[1]};
    if (!wanted[0] && !wanted[1]) {
        if (feed.ring.allocated()) {
            feed.ring.release();
            std::lock_guard<std::mutex> lock(results_->mutex);
            results_->pictures[index] = {};
        }
        return;
    }
    std::vector<std::uint8_t> pixels;
    if (feed.ring.copyNext(pixels)) {
        {
            std::lock_guard<std::mutex> lock(results_->mutex);
            results_->encoding[index] = true;
        }
        const bool posted = jobs_.tryPost([results = results_, pixels = std::move(pixels), wanted, index, width = feed.width, height = feed.height]() mutable {
            struct AtEnd {
                Results& results;
                size_t index;
                ~AtEnd() {
                    std::lock_guard<std::mutex> lock(results.mutex);
                    results.encoding[index] = false;
                }
            } atEnd{*results, index};
            straighten(pixels, width, height);
            std::array<std::string, 2> encoded;
            for (size_t format = 0; format < encoded.size(); ++format) {
                if (wanted[format]) {
                    encoded[format] = encode(pixels, width, height, format == 1);
                }
            }
            std::lock_guard<std::mutex> lock(results->mutex);
            results->pictures[index] = std::move(encoded);
        });
        if (!posted) {
            std::lock_guard<std::mutex> lock(results_->mutex);
            results_->encoding[index] = false;
        }
    }
    if (texture == 0 || feed.ring.waiting() > 0 || now - feed.startedAt < kMonitorRefreshSeconds) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(results_->mutex);
        if (results_->encoding[index]) {
            return;
        }
    }
    GLint width = 0;
    GLint height = 0;
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (width <= 0 || height <= 0 || !feed.ring.prepare(width, height, false) || !feed.ring.readTexture(texture, false)) {
        return;
    }
    feed.width = width;
    feed.height = height;
    feed.startedAt = now;
}

void OutputPictures::service(GLuint output, GLuint preview, double now) {
    serviceFeed(0, output, now);
    serviceFeed(1, preview, now);
    if (snapshots_.empty()) {
        return;
    }
    std::vector<std::uint8_t> pixels;
    const bool copied = snapshotRing_.copyNext(pixels);
    if (!copied && snapshotRing_.waiting() >= snapshots_.size()) {
        return;
    }
    SavedSnapshot snapshot = std::move(snapshots_.front());
    snapshots_.pop_front();
    if (snapshots_.empty()) {
        snapshotRing_.release();
    }
    if (!copied) {
        std::lock_guard<std::mutex> lock(results_->mutex);
        results_->saved.push_back(std::move(snapshot));
        return;
    }
    jobs_.post([results = results_, pixels = std::move(pixels), snapshot = std::move(snapshot), width = snapshotWidth_, height = snapshotHeight_]() mutable {
        straighten(pixels, width, height);
        const std::string png = encode(pixels, width, height, false);
        std::error_code ec;
        std::filesystem::create_directories(snapshot.file.parent_path(), ec);
        std::ofstream out(snapshot.file, std::ios::binary | std::ios::trunc);
        out.write(png.data(), static_cast<std::streamsize>(png.size()));
        out.close();
        snapshot.written = !png.empty() && static_cast<bool>(out);
        std::lock_guard<std::mutex> lock(results->mutex);
        results->saved.push_back(std::move(snapshot));
    });
}

void OutputPictures::shutdown() {
    snapshotRing_.release();
    for (Feed& feed : feeds_) {
        feed.ring.release();
    }
    jobs_.waitIdle(3.0);
    jobs_.stop(1.0);
}

}
