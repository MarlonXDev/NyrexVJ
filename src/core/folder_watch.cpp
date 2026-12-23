#include "core/folder_watch.hpp"
#include "core/guarded.hpp"

#include "platform/platform.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <system_error>
#include <thread>

namespace nvj {

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::uint64_t kHashStart = 1469598103934665603ull;
constexpr std::uint64_t kHashPrime = 1099511628211ull;

struct Hash {
    std::uint64_t value = kHashStart;

    void add(std::uint64_t part) {
        value ^= part;
        value *= kHashPrime;
    }

    void add(const std::filesystem::path& path) {
        for (const auto c : path.native()) {
            add(static_cast<std::uint64_t>(c));
        }
    }
};

}

std::uint64_t folderSignature(const WatchedFolders& watched) {
    namespace fs = std::filesystem;
    std::uint64_t sum = 0;
    int seen = 0;
    for (const fs::path& folder : watched.folders) {
        std::error_code problem;
        fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, problem);
        const fs::recursive_directory_iterator end;
        for (; !problem && it != end && seen < watched.maxEntries; it.increment(problem)) {
            ++seen;
            if (it.depth() >= watched.depth) {
                it.disable_recursion_pending();
            }
            std::error_code entryProblem;
            if (!it->is_regular_file(entryProblem) || entryProblem) {
                continue;
            }
            Hash hash;
            hash.add(it->path());
            hash.add(static_cast<std::uint64_t>(it->file_size(entryProblem)));
            const auto time = it->last_write_time(entryProblem);
            hash.add(entryProblem ? 0u : static_cast<std::uint64_t>(time.time_since_epoch().count()));
            sum += hash.value;
        }
    }
    Hash total;
    total.add(sum);
    total.add(static_cast<std::uint64_t>(seen));
    return total.value == 0 ? 1 : total.value;
}

struct FolderWatch::State {
    struct Entry {
        WatchedFolders watched;
        bool enabled = true;
        std::uint64_t signature = 0;
        std::uint64_t taken = 0;
        Clock::time_point due{};
    };

    std::mutex mutex;
    std::condition_variable wake;
    std::condition_variable ended;
    std::vector<Entry> entries;
    bool stopping = false;
    bool finished = false;
    std::thread thread;

    ~State() {
        if (thread.joinable()) {
            thread.detach();
        }
    }
};

FolderWatch::FolderWatch() : state_(std::make_shared<State>()) {}

FolderWatch::~FolderWatch() {
    stop(1.0);
}

void FolderWatch::run(const std::shared_ptr<State>& state) {
    platform::setCurrentThreadBackground(true);
    std::unique_lock<std::mutex> lock(state->mutex);
    while (!state->stopping) {
        const Clock::time_point now = Clock::now();
        Clock::time_point next = now + std::chrono::seconds(1);
        std::size_t due = state->entries.size();
        for (std::size_t i = 0; i < state->entries.size(); ++i) {
            const State::Entry& entry = state->entries[i];
            if (!entry.enabled) {
                continue;
            }
            if (entry.due <= now) {
                due = i;
                break;
            }
            next = std::min(next, entry.due);
        }
        if (due == state->entries.size()) {
            state->wake.wait_until(lock, next);
            continue;
        }
        const WatchedFolders watched = state->entries[due].watched;
        lock.unlock();
        const std::uint64_t signature = folderSignature(watched);
        lock.lock();
        State::Entry& entry = state->entries[due];
        entry.signature = signature;
        entry.due = Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(std::max(watched.everySeconds, 0.05)));
    }
    state->finished = true;
    state->ended.notify_all();
}

int FolderWatch::add(const WatchedFolders& watched, bool enabled) {
    int id = 0;
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        State::Entry entry;
        entry.watched = watched;
        entry.enabled = enabled;
        state_->entries.push_back(std::move(entry));
        id = static_cast<int>(state_->entries.size()) - 1;
        if (!state_->thread.joinable() && !state_->stopping) {
            state_->thread = std::thread(guarded("Folder watch", [state = state_]() { run(state); }));
        }
    }
    state_->wake.notify_all();
    return id;
}

void FolderWatch::setEnabled(int id, bool enabled) {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (id < 0 || static_cast<std::size_t>(id) >= state_->entries.size()) {
        return;
    }
    State::Entry& entry = state_->entries[static_cast<std::size_t>(id)];
    if (entry.enabled == enabled) {
        return;
    }
    entry.enabled = enabled;
    entry.due = {};
    entry.signature = 0;
    entry.taken = 0;
    state_->wake.notify_all();
}

bool FolderWatch::takeChange(int id) {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (id < 0 || static_cast<std::size_t>(id) >= state_->entries.size()) {
        return false;
    }
    State::Entry& entry = state_->entries[static_cast<std::size_t>(id)];
    if (entry.signature == entry.taken) {
        return false;
    }
    entry.taken = entry.signature;
    return true;
}

bool FolderWatch::stop(double timeoutSeconds) {
    std::unique_lock<std::mutex> lock(state_->mutex);
    if (!state_->thread.joinable()) {
        return true;
    }
    state_->stopping = true;
    state_->wake.notify_all();
    const bool finished = state_->ended.wait_for(lock, std::chrono::duration<double>(std::max(timeoutSeconds, 0.0)), [this]() { return state_->finished; });
    std::thread thread = std::move(state_->thread);
    lock.unlock();
    if (finished) {
        thread.join();
    } else {
        thread.detach();
    }
    return finished;
}

}
