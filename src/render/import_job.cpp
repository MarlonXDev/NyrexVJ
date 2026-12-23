#include "render/import_job.hpp"

#include "core/media_manager.hpp"
#include "core/utf.hpp"
#include "media/media_image.hpp"
#include "render/clip_library.hpp"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <set>

namespace nvj {

namespace {

namespace fs = std::filesystem;

constexpr int kFolderDepth = 3;

struct FolderEntry {
    std::string path;
    bool sequence = false;
    unsigned long long bytes = 0;
};

struct Work {
    std::string path;
    bool folder = false;
    std::vector<FolderEntry> entries;
    bool truncated = false;
};

unsigned long long bytesOf(const fs::path& file) {
    std::error_code ec;
    const auto size = fs::file_size(file, ec);
    return ec ? 0 : static_cast<unsigned long long>(size);
}

Work listFolder(const std::string& path, const std::atomic<bool>& cancel) {
    Work work;
    work.path = path;
    work.folder = true;
    const media::FolderScan scan = media::scanFolder(utf::toPath(path), kFolderDepth, media::kScanEntries, media::kScanFiles, &cancel);
    work.truncated = scan.truncated;
    std::set<fs::path> frames;
    ImageSequence own;
    const bool sequenceItself = findImageSequence(utf::toPath(path), own) && std::none_of(scan.files.begin(), scan.files.end(), [](const media::FoundFile& file) { return file.kind == media::Kind::Video; });
    if (sequenceItself) {
        work.entries.push_back({path, true, 0});
        frames.insert(utf::toPath(path));
    }
    for (const media::FoundFile& file : scan.files) {
        if (file.sequence) {
            work.entries.push_back({file.path, true, 0});
            frames.insert(utf::toPath(file.path));
        }
    }
    for (const media::FoundFile& file : scan.files) {
        const bool frame = file.kind == media::Kind::Image && frames.count(utf::toPath(file.path).parent_path()) > 0;
        if (!file.sequence && !frame && (file.kind == media::Kind::Image || file.kind == media::Kind::Video)) {
            work.entries.push_back({file.path, false, file.bytes});
        }
    }
    std::sort(work.entries.begin(), work.entries.end(), [](const FolderEntry& a, const FolderEntry& b) { return media::foldName(a.path) < media::foldName(b.path); });
    if (work.entries.size() > kMaxFolderClips) {
        work.entries.resize(kMaxFolderClips);
        work.truncated = true;
    }
    for (FolderEntry& entry : work.entries) {
        ImageSequence sequence;
        if (entry.sequence && findImageSequence(utf::toPath(entry.path), sequence)) {
            for (const fs::path& frame : sequenceFiles(sequence.pattern, kMaxSequenceFrames)) {
                entry.bytes += bytesOf(frame);
            }
        }
    }
    return work;
}

std::string clipNameOf(const std::string& target) {
    const std::string file = utf::fromPath(utf::toPath(target).filename());
    const std::string stem = utf::fromPath(utf::toPath(target).stem());
    return isVideoFileName(file) ? videoClipName(stem) : imageClipName(stem);
}

}

ImportJob::~ImportJob() {
    stop();
}

void ImportJob::stop() {
    cancel_.store(true);
    if (worker_.joinable()) {
        worker_.join();
    }
}

std::string ImportJob::current() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_;
}

void ImportJob::setCurrent(const std::string& name) {
    std::lock_guard<std::mutex> lock(mutex_);
    current_ = name;
}

bool ImportJob::start(std::vector<std::string> paths) {
    if (running_.load() || paths.empty()) {
        return false;
    }
    if (worker_.joinable()) {
        worker_.join();
    }
    cancel_.store(false);
    done_.store(0);
    total_.store(0);
    setCurrent(std::string());
    running_.store(true);
    worker_ = std::thread([this, paths = std::move(paths)]() {
        try {
            run(paths);
        } catch (const std::exception& problem) {
            ImportBatch batch;
            ImportResult failed;
            failed.reason = problem.what();
            batch.files.push_back(std::move(failed));
            std::lock_guard<std::mutex> lock(mutex_);
            result_ = std::move(batch);
        }
        running_.store(false);
    });
    return true;
}

ImportResult ImportJob::copy(const std::string& path, const ImportControl& control) {
    setCurrent(utf::fromPath(utf::toPath(path).filename()));
    return importAsset(path, &control);
}

void ImportJob::run(const std::vector<std::string>& paths) {
    std::vector<Work> works;
    unsigned long long total = 0;
    for (const std::string& path : paths) {
        std::error_code ec;
        if (fs::is_directory(utf::toPath(path), ec)) {
            works.push_back(listFolder(path, cancel_));
        } else {
            works.push_back({path, false, {{path, false, bytesOf(utf::toPath(path))}}, false});
        }
        for (const FolderEntry& entry : works.back().entries) {
            total += entry.bytes;
        }
    }
    total_.store(total);

    ImportControl control;
    control.cancel = &cancel_;
    control.progress = [this](unsigned long long bytes) { done_.fetch_add(bytes); };
    ImportBatch batch;
    unsigned long long before = 0;
    for (const Work& work : works) {
        FolderImport folder;
        folder.name = utf::fromPath(utf::toPath(work.path).filename());
        folder.truncated = work.truncated;
        for (const FolderEntry& entry : work.entries) {
            if (cancel_.load()) {
                break;
            }
            if (entry.sequence) {
                const std::string stem = utf::fromPath(utf::toPath(entry.path).stem());
                setCurrent(stem);
                std::string name = videoClipName(stem);
                media::RelinkResult linked = media::relinkClip(name, entry.path, utf::toPath(mediaDirectory()), &cancel_, [this, before](unsigned long long bytes, unsigned long long) { done_.store(before + bytes); });
                for (int number = 2; !linked.ok && !linked.cancelled && !linked.target.empty() && number < 100; ++number) {
                    name = videoClipName(stem + " (" + std::to_string(number) + ")");
                    linked = media::relinkClip(name, entry.path, utf::toPath(mediaDirectory()), &cancel_, [this, before](unsigned long long bytes, unsigned long long) { done_.store(before + bytes); });
                }
                if (linked.ok) {
                    folder.clips.push_back(name);
                } else if (!linked.cancelled) {
                    ++folder.failed;
                }
            } else {
                ImportResult result = copy(entry.path, control);
                if (work.folder) {
                    if (!result.target.empty()) {
                        folder.clips.push_back(clipNameOf(result.target));
                    } else if (result.kind != ImportKind::Cancelled) {
                        ++folder.failed;
                    }
                } else {
                    batch.files.push_back(std::move(result));
                }
            }
            before += entry.bytes;
            done_.store(before);
        }
        if (work.folder) {
            batch.folders.push_back(std::move(folder));
        }
    }
    batch.cancelled = cancel_.load();
    std::lock_guard<std::mutex> lock(mutex_);
    result_ = std::move(batch);
}

std::optional<ImportBatch> ImportJob::take() {
    if (running_.load()) {
        return std::nullopt;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    std::optional<ImportBatch> out = std::move(result_);
    result_.reset();
    return out;
}

}
