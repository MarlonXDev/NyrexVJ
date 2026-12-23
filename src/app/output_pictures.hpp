#pragma once

#include "core/job_pool.hpp"
#include "render/readback_ring.hpp"

#include <glad/gl.h>

#include <array>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace nvj {

struct SavedSnapshot {
    std::filesystem::path file;
    std::string name;
    bool written = false;
};

class OutputPictures {
public:
    OutputPictures();
    ~OutputPictures();
    OutputPictures(const OutputPictures&) = delete;
    OutputPictures& operator=(const OutputPictures&) = delete;

    bool takeSnapshot(GLuint texture, int width, int height, const std::filesystem::path& file, const std::string& name);
    bool takeSaved(SavedSnapshot& saved);
    std::string monitor(bool preview, bool jpeg, double now);
    void service(GLuint output, GLuint preview, double now);
    void shutdown();

    static void straighten(std::vector<std::uint8_t>& bottomUp, int width, int height);
    static std::string encode(const std::vector<std::uint8_t>& topDown, int width, int height, bool jpeg);

private:
    struct Results;
    struct Feed {
        ReadbackRing ring;
        std::array<double, 2> wantedUntil{-1.0, -1.0};
        double startedAt = -1.0;
        int width = 0;
        int height = 0;
    };

    void serviceFeed(size_t index, GLuint texture, double now);

    std::shared_ptr<Results> results_;
    JobPool jobs_;
    ReadbackRing snapshotRing_;
    std::deque<SavedSnapshot> snapshots_;
    int snapshotWidth_ = 0;
    int snapshotHeight_ = 0;
    std::array<Feed, 2> feeds_;
};

}
