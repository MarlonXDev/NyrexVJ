#pragma once

#include "core/media_manager.hpp"
#include "render/clip_library.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace nvj {

enum class MediaTask { None, FolderScan, Relink, Duplicates, CollectPlan, Collect, Externals };

struct MediaScanResult {
    std::string folder;
    media::FolderScan scan;
    std::vector<media::Candidate> candidates;
};

struct MediaRelinkResult {
    size_t relinked = 0;
    size_t alreadyThere = 0;
    size_t failed = 0;
    bool cancelled = false;
    std::vector<std::string> errors;
};

struct MediaExternalResult {
    std::vector<std::string> files;
    size_t folders = 0;
    bool truncated = false;
    bool cancelled = false;
    std::vector<std::string> errors;
};

class MediaManagerSystem {
public:
    ~MediaManagerSystem();

    bool busy() const { return busy_.load(); }
    bool idle() const { return !busy_.load(); }
    MediaTask task() const { return task_.load(); }
    double progress() const;
    std::string detail() const;
    void cancel();
    void shutdown();

    bool startFolderScan(std::vector<media::MissingItem> missing, const std::string& folder);
    bool startRelink(std::vector<std::pair<std::string, std::string>> pairs, const std::string& mediaFolder);
    bool startDuplicates(std::vector<media::HashInput> inputs);
    bool startCollectPlan(std::vector<media::CollectInput> inputs, const std::string& folder);
    bool startCollect(media::CollectPlan plan);
    bool startExternals(std::vector<std::string> folders);
    bool startPresence(std::vector<MediaFileRef> refs);

    std::optional<MediaScanResult> takeScan();
    std::optional<MediaRelinkResult> takeRelink();
    std::optional<media::DuplicateScan> takeDuplicates();
    std::optional<media::CollectPlan> takeCollectPlan();
    std::optional<media::CollectResult> takeCollect();
    std::optional<MediaExternalResult> takeExternals();
    std::optional<std::vector<MediaPresence>> takePresence();

private:
    struct PresenceCheck {
        std::atomic<bool> cancelled{false};
        std::atomic<bool> done{false};
        std::optional<std::vector<MediaPresence>> found;
    };

    bool begin(MediaTask task, const std::string& detail, std::function<void()> job);
    void report(unsigned long long done, unsigned long long total);
    void setDetail(const std::string& text);

    std::thread worker_;
    std::atomic<bool> busy_{false};
    std::atomic<bool> cancel_{false};
    std::atomic<MediaTask> task_{MediaTask::None};
    std::atomic<unsigned long long> done_{0};
    std::atomic<unsigned long long> total_{0};
    mutable std::mutex mutex_;
    std::string detail_;
    std::optional<MediaScanResult> scan_;
    std::optional<MediaRelinkResult> relink_;
    std::optional<media::DuplicateScan> duplicates_;
    std::optional<media::CollectPlan> collectPlan_;
    std::optional<media::CollectResult> collect_;
    std::optional<MediaExternalResult> externals_;
    std::shared_ptr<PresenceCheck> presence_;
};

}
