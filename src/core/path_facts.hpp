#pragma once

#include "core/background_value.hpp"

#include <cstdint>
#include <filesystem>
#include <map>

namespace nvj {

struct PathFact {
    bool known = false;
    bool exists = false;
    bool folder = false;
    bool file = false;
    bool spaceKnown = false;
    std::uint64_t freeBytes = 0;
};

class PathFacts {
public:
    static PathFacts& instance();
    PathFact look(const std::filesystem::path& path, double maxAgeSeconds = 2.0);

private:
    struct Entry {
        BackgroundValue<PathFact> value;
        double usedAt = 0.0;
    };

    std::map<std::filesystem::path, Entry> entries_;
};

}
