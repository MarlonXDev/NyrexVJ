#pragma once

#include "render/asset_import.hpp"

#include <atomic>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace nvj {

constexpr size_t kMaxFolderClips = 256;

struct FolderImport {
    std::string name;
    std::vector<std::string> clips;
    size_t failed = 0;
    bool truncated = false;
};

struct ImportBatch {
    std::vector<ImportResult> files;
    std::vector<FolderImport> folders;
    bool cancelled = false;
};

class ImportJob {
public:
    ImportJob() = default;
    ~ImportJob();
    ImportJob(const ImportJob&) = delete;
    ImportJob& operator=(const ImportJob&) = delete;

    bool start(std::vector<std::string> paths);
    void cancel() { cancel_.store(true); }
    void stop();
    bool running() const { return running_.load(); }
    unsigned long long doneBytes() const { return done_.load(); }
    unsigned long long totalBytes() const { return total_.load(); }
    std::string current() const;
    std::optional<ImportBatch> take();

private:
    void run(const std::vector<std::string>& paths);
    void setCurrent(const std::string& name);
    ImportResult copy(const std::string& path, const ImportControl& control);

    std::thread worker_;
    std::atomic<bool> running_{false};
    std::atomic<bool> cancel_{false};
    std::atomic<unsigned long long> done_{0};
    std::atomic<unsigned long long> total_{0};
    mutable std::mutex mutex_;
    std::string current_;
    std::optional<ImportBatch> result_;
};

}
