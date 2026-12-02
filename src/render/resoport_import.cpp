#include "render/resoport_import.hpp"

#include "core/log.hpp"
#include "core/preset.hpp"
#include "core/resoport.hpp"
#include "render/asset_import.hpp"
#include "render/clip_library.hpp"
#include "scene3d/scene_pack.hpp"

#include <algorithm>
#include <filesystem>
#include <set>
#include <system_error>

namespace nvj::resoport {

namespace {

namespace fs = std::filesystem;

constexpr unsigned long long kSpaceMargin = 16ull * 1024ull * 1024ull;

bool defaultFreeSpace(const std::string& folderUtf8, unsigned long long& availableBytes) {
    std::error_code ec;
    fs::path probe = pathFromUtf8(folderUtf8);
    while (!probe.empty() && !fs::exists(probe, ec)) {
        const fs::path parent = probe.parent_path();
        if (parent == probe) {
            break;
        }
        probe = parent;
    }
    const fs::space_info info = fs::space(probe, ec);
    if (ec) {
        return false;
    }
    availableBytes = static_cast<unsigned long long>(info.available);
    return true;
}

unsigned long long sizeOf(const std::string& file) {
    std::error_code ec;
    const auto size = fs::file_size(pathFromUtf8(file), ec);
    return ec ? 0 : static_cast<unsigned long long>(size);
}

void rollBack(StageResult& result, Progress& progress) {
    progress.stage.store(static_cast<int>(Stage::RollingBack));
    int failed = 0;
    result.rolledBack = rollbackCreated(result.created, failed);
    result.rollbackFailed = failed;
    result.created.clear();
    result.libraryNames.clear();
    result.copied = 0;
    result.bytesCopied = 0;
}

}

const char* failureKindName(FailureKind kind) {
    switch (kind) {
    case FailureKind::Backup:
        return "backup";
    case FailureKind::Space:
        return "space";
    case FailureKind::Copy:
        return "copy";
    case FailureKind::Skipped:
        return "skipped";
    case FailureKind::Mapping:
        return "mapping";
    case FailureKind::Load:
        return "load";
    case FailureKind::Cancelled:
        return "cancelled";
    case FailureKind::Internal:
        return "internal";
    }
    return "internal";
}

void Progress::setCurrent(const std::string& text) {
    const std::lock_guard<std::mutex> lock(mutex_);
    current_ = text;
}

std::string Progress::current() const {
    const std::lock_guard<std::mutex> lock(mutex_);
    return current_;
}

void Progress::reset() {
    cancel.store(false);
    stage.store(static_cast<int>(Stage::Idle));
    filesDone.store(0);
    filesTotal.store(0);
    bytesDone.store(0);
    bytesTotal.store(0);
    setCurrent(std::string());
}

int rollbackCreated(const std::vector<std::string>& created, int& failed) {
    int removed = 0;
    failed = 0;
    for (auto it = created.rbegin(); it != created.rend(); ++it) {
        std::error_code ec;
        const fs::path path = pathFromUtf8(*it);
        if (!fs::exists(path, ec)) {
            continue;
        }
        if (fs::remove(path, ec) && !ec) {
            ++removed;
        } else {
            ++failed;
            logLine("ResoPort rollback: '" + *it + "' could not be removed");
        }
    }
    return removed;
}

std::string summarizeFailures(const std::vector<Failure>& failures, size_t shown) {
    std::string out;
    size_t count = 0;
    for (const Failure& failure : failures) {
        if (count >= shown) {
            out += "\n... " + std::to_string(failures.size() - count) + " more in the report";
            break;
        }
        if (!out.empty()) {
            out += "\n";
        }
        out += std::string(failureKindName(failure.kind)) + ": " + failure.subject;
        if (!failure.reason.empty()) {
            out += " (" + failure.reason + ")";
        }
        ++count;
    }
    return out;
}

namespace {

void runStage(const StageRequest& request, Progress& progress, const FreeSpace& freeSpace, StageResult& result) {
    progress.stage.store(static_cast<int>(Stage::Space));
    const std::set<std::string> unique(request.files.begin(), request.files.end());
    const std::vector<std::string> listed(unique.begin(), unique.end());
    const DedupeResult dedupe = dedupeByContent(listed);
    result.duplicatesMerged = dedupe.merged;
    result.duplicateBytes = dedupe.bytesSaved;

    std::vector<std::string> work;
    unsigned long long total = 0;
    for (const std::string& file : listed) {
        const auto canonical = dedupe.canonical.find(file);
        if (canonical != dedupe.canonical.end() && canonical->second != file) {
            continue;
        }
        work.push_back(file);
        total += sizeOf(file);
    }
    progress.filesTotal.store(static_cast<int>(work.size()));
    progress.bytesTotal.store(total);

    if (progress.cancel.load()) {
        result.cancelled = true;
        result.failures.push_back({FailureKind::Cancelled, std::string(), "cancelled before anything was copied"});
        progress.stage.store(static_cast<int>(Stage::Done));
        return;
    }

    unsigned long long available = 0;
    const FreeSpace& spaceFn = freeSpace ? freeSpace : FreeSpace(defaultFreeSpace);
    if (!work.empty() && spaceFn(mediaDirectory(), available) && available < total + kSpaceMargin) {
        result.failures.push_back({FailureKind::Space, mediaDirectory(), "needs " + std::to_string(total / (1024 * 1024)) + " MiB, " + std::to_string(available / (1024 * 1024)) + " MiB free"});
        progress.stage.store(static_cast<int>(Stage::Done));
        return;
    }

    progress.stage.store(static_cast<int>(Stage::Copying));
    ImportControl control;
    control.cancel = &progress.cancel;
    control.progress = [&progress](unsigned long long bytes) {
        progress.bytesDone.fetch_add(bytes);
    };
    bool aborted = false;
    for (const std::string& file : work) {
        if (progress.cancel.load()) {
            result.cancelled = true;
            aborted = true;
            break;
        }
        progress.setCurrent(pathToUtf8(pathFromUtf8(file).filename()));
        const ImportResult imported = request.importer ? request.importer(file, &control) : importAsset(file, &control);
        if (imported.kind == ImportKind::Cancelled) {
            result.cancelled = true;
            aborted = true;
            break;
        }
        if (imported.kind == ImportKind::Media) {
            result.libraryNames[file] = imported.name;
            if (imported.added) {
                ++result.copied;
                result.bytesCopied += imported.bytes;
                result.created.push_back(imported.target);
            } else {
                ++result.existing;
                progress.bytesDone.fetch_add(imported.bytes);
            }
        } else if (imported.kind == ImportKind::Failed) {
            result.failures.push_back({FailureKind::Copy, imported.name, imported.reason});
            aborted = true;
            break;
        } else {
            ++result.skipped;
            result.failures.push_back({FailureKind::Skipped, imported.name, imported.reason});
            progress.bytesDone.fetch_add(sizeOf(file));
        }
        progress.filesDone.fetch_add(1);
    }
    if (aborted) {
        if (result.cancelled) {
            result.failures.push_back({FailureKind::Cancelled, std::string(), "cancelled while copying"});
        }
        rollBack(result, progress);
        progress.stage.store(static_cast<int>(Stage::Done));
        return;
    }

    if (request.backupOf) {
        progress.stage.store(static_cast<int>(Stage::Backup));
        progress.setCurrent(std::string());
        const std::string name = backupPresetName(stampNow());
        std::string error;
        if (!saveUserPreset(*request.backupOf, name, error)) {
            result.failures.push_back({FailureKind::Backup, name, error});
            rollBack(result, progress);
            progress.stage.store(static_cast<int>(Stage::Done));
            return;
        }
        result.backupName = name;
        for (const std::string& old : backupsToRemove(listUserPresets(), kMaxBackups)) {
            deleteUserPreset(old);
        }
    }

    for (const auto& item : dedupe.canonical) {
        if (item.first != item.second) {
            const auto found = result.libraryNames.find(item.second);
            if (found != result.libraryNames.end()) {
                result.libraryNames[item.first] = found->second;
            }
        }
    }
    result.ok = true;
    progress.stage.store(static_cast<int>(Stage::Done));
    return;
}

}

StageResult stageMedia(const StageRequest& request, Progress& progress, const FreeSpace& freeSpace) {
    StageResult result;
    try {
        runStage(request, progress, freeSpace, result);
    } catch (const std::exception& error) {
        result.ok = false;
        result.failures.push_back({FailureKind::Internal, std::string(), error.what()});
        rollBack(result, progress);
        progress.stage.store(static_cast<int>(Stage::Done));
    } catch (...) {
        result.ok = false;
        result.failures.push_back({FailureKind::Internal, std::string(), "unknown error"});
        rollBack(result, progress);
        progress.stage.store(static_cast<int>(Stage::Done));
    }
    return result;
}

}
