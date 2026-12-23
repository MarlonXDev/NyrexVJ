#include "core/path_facts.hpp"

#include <chrono>
#include <system_error>

namespace nvj {

namespace {

constexpr std::size_t kMaxEntries = 128;

PathFact readFact(const std::filesystem::path& path) {
    namespace fs = std::filesystem;
    PathFact fact;
    fact.known = true;
    std::error_code problem;
    const fs::file_status status = fs::status(path, problem);
    fact.exists = !problem && fs::exists(status);
    fact.folder = fact.exists && fs::is_directory(status);
    fact.file = fact.exists && fs::is_regular_file(status);
    fs::path place = path;
    for (int level = 0; level < 8 && !place.empty(); ++level) {
        std::error_code spaceProblem;
        const fs::space_info space = fs::space(place, spaceProblem);
        if (!spaceProblem) {
            fact.spaceKnown = true;
            fact.freeBytes = static_cast<std::uint64_t>(space.available);
            break;
        }
        const fs::path parent = place.parent_path();
        if (parent == place) {
            break;
        }
        place = parent;
    }
    return fact;
}

}

JobPool& diskJobs() {
    static JobPool pool("Disk queries", 2, 32);
    return pool;
}

PathFacts& PathFacts::instance() {
    static PathFacts facts;
    return facts;
}

PathFact PathFacts::look(const std::filesystem::path& path, double maxAgeSeconds) {
    if (path.empty()) {
        return PathFact{};
    }
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (entries_.size() >= kMaxEntries && entries_.find(path) == entries_.end()) {
        auto oldest = entries_.begin();
        for (auto it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->second.usedAt < oldest->second.usedAt) {
                oldest = it;
            }
        }
        entries_.erase(oldest);
    }
    Entry& entry = entries_[path];
    entry.usedAt = now;
    entry.value.refresh(now, maxAgeSeconds, [path]() { return readFact(path); });
    return entry.value.value();
}

}
