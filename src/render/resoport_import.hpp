#pragma once

#include "core/composition.hpp"
#include "render/asset_import.hpp"

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace nvj::resoport {

enum class FailureKind { Backup, Space, Copy, Skipped, Mapping, Load, Cancelled, Internal };

struct Failure {
    FailureKind kind = FailureKind::Internal;
    std::string subject;
    std::string reason;
};

const char* failureKindName(FailureKind kind);

enum class Stage { Idle, Reading, Searching, Space, Copying, Backup, RollingBack, Done };

struct Progress {
    std::atomic<bool> cancel{false};
    std::atomic<int> stage{static_cast<int>(Stage::Idle)};
    std::atomic<int> filesDone{0};
    std::atomic<int> filesTotal{0};
    std::atomic<unsigned long long> bytesDone{0};
    std::atomic<unsigned long long> bytesTotal{0};

    void setCurrent(const std::string& text);
    std::string current() const;
    void reset();

private:
    mutable std::mutex mutex_;
    std::string current_;
};

using Importer = std::function<ImportResult(const std::string&, const ImportControl*)>;

struct StageRequest {
    std::vector<std::string> files;
    std::shared_ptr<const Composition> backupOf;
    Importer importer;
};

struct StageResult {
    bool ok = false;
    bool cancelled = false;
    std::vector<Failure> failures;
    std::unordered_map<std::string, std::string> libraryNames;
    int copied = 0;
    int existing = 0;
    int skipped = 0;
    int duplicatesMerged = 0;
    unsigned long long duplicateBytes = 0;
    unsigned long long bytesCopied = 0;
    std::string backupName;
    std::vector<std::string> created;
    int rolledBack = 0;
    int rollbackFailed = 0;
};

using FreeSpace = std::function<bool(const std::string& folderUtf8, unsigned long long& availableBytes)>;

StageResult stageMedia(const StageRequest& request, Progress& progress, const FreeSpace& freeSpace = FreeSpace());

int rollbackCreated(const std::vector<std::string>& created, int& failed);

std::string summarizeFailures(const std::vector<Failure>& failures, size_t shown);

}
