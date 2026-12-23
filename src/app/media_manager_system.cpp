#include "app/media_manager_system.hpp"

#include "core/background_value.hpp"
#include "core/guarded.hpp"

#include <algorithm>
#include <filesystem>
#include <set>

namespace nvj {

namespace fs = std::filesystem;

MediaManagerSystem::~MediaManagerSystem() {
    shutdown();
}

double MediaManagerSystem::progress() const {
    const unsigned long long total = total_.load();
    if (total == 0) {
        return -1.0;
    }
    return std::min(1.0, static_cast<double>(done_.load()) / static_cast<double>(total));
}

std::string MediaManagerSystem::detail() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return detail_;
}

void MediaManagerSystem::setDetail(const std::string& text) {
    std::lock_guard<std::mutex> lock(mutex_);
    detail_ = text;
}

void MediaManagerSystem::report(unsigned long long done, unsigned long long total) {
    done_.store(done);
    total_.store(total);
}

void MediaManagerSystem::cancel() {
    cancel_.store(true);
}

void MediaManagerSystem::shutdown() {
    cancel_.store(true);
    if (worker_.joinable()) {
        worker_.join();
    }
    busy_.store(false);
    task_.store(MediaTask::None);
}

bool MediaManagerSystem::begin(MediaTask task, const std::string& detail, std::function<void()> job) {
    if (busy_.load()) {
        return false;
    }
    if (presence_) {
        presence_->cancelled.store(true);
        presence_.reset();
    }
    if (worker_.joinable()) {
        worker_.join();
    }
    cancel_.store(false);
    done_.store(0);
    total_.store(0);
    setDetail(detail);
    task_.store(task);
    busy_.store(true);
    worker_ = std::thread(guarded("Media manager", [this, job = std::move(job)]() {
        struct AtEnd {
            std::atomic<bool>& busy;
            ~AtEnd() { busy.store(false); }
        } atEnd{busy_};
        job();
    }));
    return true;
}

bool MediaManagerSystem::startFolderScan(std::vector<media::MissingItem> missing, const std::string& folder) {
    return begin(MediaTask::FolderScan, folder, [this, missing = std::move(missing), folder]() {
        MediaScanResult result;
        result.folder = folder;
        result.scan = media::scanFolder(media::pathFromText(folder), media::kScanDepth, media::kScanEntries, media::kScanFiles, &cancel_);
        if (!result.scan.cancelled) {
            result.candidates = media::matchMissing(missing, result.scan);
        }
        std::lock_guard<std::mutex> lock(mutex_);
        scan_ = std::move(result);
    });
}

bool MediaManagerSystem::startRelink(std::vector<std::pair<std::string, std::string>> pairs, const std::string& mediaFolder) {
    return begin(MediaTask::Relink, std::string(), [this, pairs = std::move(pairs), mediaFolder]() {
        MediaRelinkResult result;
        const fs::path folder = media::pathFromText(mediaFolder);
        total_.store(pairs.size());
        size_t finished = 0;
        for (const auto& pair : pairs) {
            if (cancel_.load()) {
                result.cancelled = true;
                break;
            }
            setDetail(pair.first);
            const media::RelinkResult one = media::relinkClip(pair.first, pair.second, folder, &cancel_, nullptr);
            if (one.cancelled) {
                result.cancelled = true;
                break;
            }
            if (one.ok) {
                ++(one.alreadyThere ? result.alreadyThere : result.relinked);
            } else {
                ++result.failed;
                if (result.errors.size() < 32) {
                    result.errors.push_back(pair.first + ": " + one.error);
                }
            }
            done_.store(++finished);
        }
        std::lock_guard<std::mutex> lock(mutex_);
        relink_ = std::move(result);
    });
}

bool MediaManagerSystem::startDuplicates(std::vector<media::HashInput> inputs) {
    return begin(MediaTask::Duplicates, std::string(), [this, inputs = std::move(inputs)]() {
        media::DuplicateScan scan = media::findDuplicates(inputs, media::kMaxHashFiles, &cancel_, [this](unsigned long long done, unsigned long long total) { report(done, total); });
        std::lock_guard<std::mutex> lock(mutex_);
        duplicates_ = std::move(scan);
    });
}

bool MediaManagerSystem::startCollectPlan(std::vector<media::CollectInput> inputs, const std::string& folder) {
    return begin(MediaTask::CollectPlan, folder, [this, inputs = std::move(inputs), folder]() {
        media::CollectPlan plan = media::planCollect(inputs, media::pathFromText(folder), &cancel_);
        std::lock_guard<std::mutex> lock(mutex_);
        collectPlan_ = std::move(plan);
    });
}

bool MediaManagerSystem::startCollect(media::CollectPlan plan) {
    return begin(MediaTask::Collect, media::textFromPath(plan.folder), [this, plan = std::move(plan)]() {
        media::CollectResult result = media::runCollect(plan, &cancel_, [this](unsigned long long done, unsigned long long total) { report(done, total); });
        std::lock_guard<std::mutex> lock(mutex_);
        collect_ = std::move(result);
    });
}

bool MediaManagerSystem::startExternals(std::vector<std::string> folders) {
    return begin(MediaTask::Externals, std::string(), [this, folders = std::move(folders)]() {
        MediaExternalResult result;
        std::set<std::string> seen;
        total_.store(folders.size());
        size_t finished = 0;
        for (const std::string& folder : folders) {
            if (cancel_.load()) {
                result.cancelled = true;
                break;
            }
            setDetail(folder);
            const media::FolderScan scan = media::scanFolder(media::pathFromText(folder), media::kScanDepth, media::kScanEntries, media::kScanFiles, &cancel_);
            if (!scan.error.empty()) {
                result.errors.push_back(folder + ": " + scan.error);
            }
            ++result.folders;
            result.truncated = result.truncated || scan.truncated;
            for (const media::FoundFile& file : scan.files) {
                if (file.sequence) {
                    continue;
                }
                if (result.files.size() >= kMaxExternalFiles) {
                    result.truncated = true;
                    break;
                }
                if (seen.insert(file.path).second) {
                    result.files.push_back(file.path);
                }
            }
            if (scan.cancelled) {
                result.cancelled = true;
                break;
            }
            done_.store(++finished);
        }
        std::lock_guard<std::mutex> lock(mutex_);
        externals_ = std::move(result);
    });
}

bool MediaManagerSystem::startPresence(std::vector<MediaFileRef> refs) {
    if (busy_.load() || presence_) {
        return false;
    }
    const std::shared_ptr<PresenceCheck> check = std::make_shared<PresenceCheck>();
    const bool posted = diskJobs().tryPost([check, refs = std::move(refs)]() {
        struct AtEnd {
            std::atomic<bool>& done;
            ~AtEnd() { done.store(true); }
        } atEnd{check->done};
        std::vector<MediaPresence> present;
        present.reserve(refs.size());
        for (const MediaFileRef& ref : refs) {
            if (check->cancelled.load()) {
                return;
            }
            present.push_back(readMediaPresence(ref));
        }
        check->found = std::move(present);
    });
    if (posted) {
        presence_ = check;
    }
    return posted;
}

std::optional<MediaScanResult> MediaManagerSystem::takeScan() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::optional<MediaScanResult> out = std::move(scan_);
    scan_.reset();
    return out;
}

std::optional<MediaRelinkResult> MediaManagerSystem::takeRelink() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::optional<MediaRelinkResult> out = std::move(relink_);
    relink_.reset();
    return out;
}

std::optional<media::DuplicateScan> MediaManagerSystem::takeDuplicates() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::optional<media::DuplicateScan> out = std::move(duplicates_);
    duplicates_.reset();
    return out;
}

std::optional<media::CollectPlan> MediaManagerSystem::takeCollectPlan() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::optional<media::CollectPlan> out = std::move(collectPlan_);
    collectPlan_.reset();
    return out;
}

std::optional<media::CollectResult> MediaManagerSystem::takeCollect() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::optional<media::CollectResult> out = std::move(collect_);
    collect_.reset();
    return out;
}

std::optional<MediaExternalResult> MediaManagerSystem::takeExternals() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::optional<MediaExternalResult> out = std::move(externals_);
    externals_.reset();
    return out;
}

std::optional<std::vector<MediaPresence>> MediaManagerSystem::takePresence() {
    if (!presence_ || !presence_->done.load()) {
        return std::nullopt;
    }
    const std::shared_ptr<PresenceCheck> check = std::move(presence_);
    presence_.reset();
    return std::move(check->found);
}

}
