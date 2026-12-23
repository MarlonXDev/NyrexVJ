#pragma once

#include "core/gpu_diag.hpp"

#include <algorithm>
#include <cstdint>

namespace nvj {

constexpr std::uint64_t kMinPicturePreloadBytes = 256ull * gpudiag::kMiB;
constexpr std::uint64_t kMaxPicturePreloadBytes = 1024ull * gpudiag::kMiB;
constexpr std::uint64_t kUnknownPictureBytes = 64ull * gpudiag::kMiB;

inline std::uint64_t picturePreloadLimit(const gpudiag::DriverMemory& driver) {
    return driver.hasTotal ? std::clamp<std::uint64_t>(driver.totalBytes / 8, kMinPicturePreloadBytes, kMaxPicturePreloadBytes) : kMaxPicturePreloadBytes / 2;
}

class PicturePlan {
public:
    PicturePlan(std::uint64_t limit, std::uint64_t loadedBytes, bool onlyNeeded) : limit_(limit), loaded_(loadedBytes), onlyNeeded_(onlyNeeded) {}

    void need(std::uint64_t knownBytes) { kept_ += expected(knownBytes); }

    bool keep(std::uint64_t knownBytes) {
        const std::uint64_t bytes = expected(knownBytes);
        if (onlyNeeded_ || kept_ + bytes > limit_) {
            return false;
        }
        kept_ += bytes;
        return true;
    }

    bool visit(bool alreadyLoading) {
        if (alreadyLoading) {
            return true;
        }
        if (visited_ || overLimit()) {
            return false;
        }
        visited_ = true;
        return true;
    }

    bool overLimit() const { return loaded_ > std::max(kept_, limit_); }

private:
    static std::uint64_t expected(std::uint64_t knownBytes) { return knownBytes > 0 ? knownBytes : kUnknownPictureBytes; }

    std::uint64_t limit_ = 0;
    std::uint64_t loaded_ = 0;
    std::uint64_t kept_ = 0;
    bool onlyNeeded_ = false;
    bool visited_ = false;
};

}
